#pragma once
// Heroine12 44.1 kHz stereo WinMM audio mixer (2 BGM slots, 3 SE slots, Ogg Vorbis cache, headless clock).

#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../../../../vn_ingame/runtime/audio.h"

namespace heroine12 {

class AudioMixer {
  public:
    static constexpr int SampleRate = 44100;
    static constexpr int Channels = 2;
    static constexpr int BufferFrames = 1024; // ~23ms latency
    static constexpr int BufferCount = 4;
    static constexpr int BgmSlots = 2;
    static constexpr int SeSlots = 3;

    struct DecodedPcm {
        int sampleRate = SampleRate;
        int channels = 1;
        std::vector<int16_t> samples; // interleaved
    };

    // --- Lifecycle & Configuration ---

    AudioMixer() = default;
    AudioMixer(const AudioMixer&) = delete;
    AudioMixer& operator=(const AudioMixer&) = delete;

    ~AudioMixer() {
        shutdown();
    }

    void setHeadless(bool headless) {
        headless_ = headless;
    }

    void setHostVolumes(long bgmHundredthsDb, long seHundredthsDb) {
        if (bgmDb_ != bgmHundredthsDb) {
            bgmDb_ = bgmHundredthsDb;
            hostBgmGain_.store(vn_ingame::audioGain(bgmDb_), std::memory_order_relaxed);
        }
        if (seDb_ != seHundredthsDb) {
            seDb_ = seHundredthsDb;
            hostSeGain_.store(vn_ingame::audioGain(seDb_), std::memory_order_relaxed);
        }
    }

    bool init() {
        if (headless_) {
            return true;
        }
        // The game thread owns device creation and teardown. Only the worker refills it.
        if (output_->device && running_.load()) {
            return true;
        }
        if (output_->device) {
            closeOutput();
            if (output_->device) {
                return false;
            }
        }
        WAVEFORMATEX fmt{};
        fmt.wFormatTag = WAVE_FORMAT_PCM;
        fmt.nChannels = Channels;
        fmt.nSamplesPerSec = SampleRate;
        fmt.wBitsPerSample = 16;
        fmt.nBlockAlign = fmt.nChannels * (fmt.wBitsPerSample / 8);
        fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        output_->ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!output_->ready) {
            return false;
        }
        if (waveOutOpen(&output_->device, WAVE_MAPPER, &fmt,
                        reinterpret_cast<DWORD_PTR>(output_->ready), 0,
                        CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            output_->device = nullptr;
            closeOutput();
            return false;
        }
        for (int i = 0; i < BufferCount; ++i) {
            auto& buffer = output_->buffers[i];
            auto& header = output_->headers[i];
            buffer.fill(0);
            header = {};
            header.lpData = reinterpret_cast<LPSTR>(buffer.data());
            header.dwBufferLength = static_cast<DWORD>(buffer.size() * sizeof(int16_t));
            if (waveOutPrepareHeader(output_->device, &header, sizeof(header)) !=
                    MMSYSERR_NOERROR ||
                waveOutWrite(output_->device, &header, sizeof(header)) != MMSYSERR_NOERROR) {
                closeOutput();
                return false;
            }
        }
        running_.store(true);
        try {
            worker_ = std::thread(&AudioMixer::refill, this);
        } catch (...) {
            closeOutput();
            return false;
        }
        return true;
    }

    void closeOutput() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            running_.store(false);
            clearChannelsLocked();
        }
        if (output_->ready) {
            SetEvent(output_->ready);
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        if (!output_->close()) {
            OutputDebugStringA("Heroine12: waveOut teardown pending\n");
        }
    }

    void shutdown() {
        closeOutput();
        std::lock_guard<std::mutex> lock(mutex_);
        cache_.clear();
    }

    void stopAll() {
        std::lock_guard<std::mutex> lock(mutex_);
        clearChannelsLocked();
    }

    // Freeze the playback clocks with the script on pause, backlog and focus
    // loss. Do not disturb an independent, script-authored [pausebgm].
    void suspend(bool value) {
        std::lock_guard<std::mutex> lock(mutex_);
        suspended_ = value;
    }

    static std::shared_ptr<DecodedPcm> decodeOgg(const std::filesystem::path& path) {
        auto pcm = std::make_shared<DecodedPcm>();
        player_common::VorbisInfo info{};
        if (!player_common::decodeVorbisFile(path, pcm->samples, info)) {
            return nullptr;
        }
        pcm->sampleRate = static_cast<int>(info.sampleRate);
        pcm->channels = info.channels;
        return pcm;
    }

  private:
    template <class Start> bool startAudio(const std::filesystem::path& path, Start start) {
        auto pcm = loadCached(path);
        if (!pcm) {
            return false;
        }
        if (!init()) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (!headless_ && !running_.load()) {
            return false;
        }
        return start(pcm);
    }

  public:
    // --- BGM Controls ---

    bool playBgm(const std::filesystem::path& path, const std::string& key, bool loop,
                 float volume = 1.0f, unsigned fadeInMs = 0, unsigned startMs = 0) {
        return startAudio(path, [&](const auto& pcm) {
            if (!bgm_[0].start(pcm, key, loop, volume, fadeInMs, startMs)) {
                return false;
            }
            bgm_[1].reset();
            return true;
        });
    }

    bool xchgBgm(const std::filesystem::path& path, const std::string& key, bool loop, float volume,
                 unsigned timeMs, unsigned overlapMs = 0, unsigned startMs = 0) {
        return startAudio(path, [&](const auto& pcm) {
            const bool crossfade = timeMs && bgm_[0].active && !bgm_[0].paused;
            const unsigned delayMs = crossfade && overlapMs < timeMs ? timeMs - overlapMs : 0;
            Channel next;
            if (!next.start(pcm, key, loop, volume, crossfade ? timeMs : 0, startMs, delayMs)) {
                return false;
            }
            if (crossfade) {
                bgm_[1] = std::move(bgm_[0]);
                bgm_[1].delayFrames = 0.0;
                bgm_[1].beginFade(0.0f, timeMs, true);
            } else {
                bgm_[1].reset();
            }
            bgm_[0] = std::move(next);
            return true;
        });
    }

    void fadeOutBgm(unsigned timeMs) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& ch : bgm_) {
            if (!ch.active) {
                continue;
            }
            if (ch.fading && ch.stopOnFadeEnd) {
                ch.reset();
            } else {
                ch.delayFrames = 0.0;
                ch.beginFade(0.0f, timeMs, true);
            }
        }
    }

    void fadeBgm(float targetVol, unsigned timeMs) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (bgm_[0].active) {
            bgm_[0].beginFade(targetVol, timeMs, false);
        }
    }

    void stopBgm() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& ch : bgm_) {
            ch.reset();
        }
    }

    void pauseBgm() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& ch : bgm_) {
            if (ch.active) {
                ch.paused = true;
            }
        }
    }

    void resumeBgm() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& ch : bgm_) {
            if (ch.active) {
                ch.paused = false;
            }
        }
    }

    void setBgmVolume(float vol) {
        std::lock_guard<std::mutex> lock(mutex_);
        bgm_[0].gain = clampGain(vol);
        bgm_[0].fading = false;
    }

    // --- SE Controls ---

    static constexpr int clampSeBuf(int buf) noexcept {
        return (buf < 0 || buf >= SeSlots) ? 0 : buf;
    }

    bool playSe(int buf, const std::filesystem::path& path, const std::string& key,
                bool loop = false, float volume = 1.0f, unsigned fadeInMs = 0) {
        buf = clampSeBuf(buf);
        return startAudio(path, [&](const auto& pcm) {
            return se_[buf].start(pcm, key, loop, volume, fadeInMs, 0);
        });
    }

    void stopSe(int buf) {
        buf = clampSeBuf(buf);
        std::lock_guard<std::mutex> lock(mutex_);
        se_[buf].reset();
    }

    void fadeOutSe(int buf, unsigned timeMs) {
        buf = clampSeBuf(buf);
        std::lock_guard<std::mutex> lock(mutex_);
        if (se_[buf].active) {
            se_[buf].beginFade(0.0f, timeMs, true);
        }
    }

    void setSeVolume(int buf, float vol) {
        buf = clampSeBuf(buf);
        std::lock_guard<std::mutex> lock(mutex_);
        se_[buf].gain = clampGain(vol);
        se_[buf].fading = false;
    }

    // --- Wait & Sync Queries ---

    bool waitingForSound(bool music, bool fade, int buf) const {
        buf = clampSeBuf(buf);
        std::lock_guard<std::mutex> lock(mutex_);
        const auto pending = [fade](const auto& ch) {
            return ch.active && !ch.paused && (fade ? ch.fading : !ch.loop);
        };
        return music ? std::any_of(bgm_.begin(), bgm_.end(), pending) : pending(se_[buf]);
    }

    void finishFade(bool music, int buf) {
        buf = clampSeBuf(buf);
        std::lock_guard<std::mutex> lock(mutex_);
        auto finish = [](auto& ch) {
            if (!ch.fading) {
                return;
            }
            ch.delayFrames = 0;
            ch.beginFade(ch.fadeEnd, 0, ch.stopOnFadeEnd);
        };
        if (music) {
            for (auto& ch : bgm_) {
                finish(ch);
            }
        } else {
            finish(se_[buf]);
        }
    }

    bool bgmPositionMsIfKey(std::string_view expectedKey, unsigned& outMs) const {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!bgm_[0].active || bgm_[0].key != expectedKey || !bgm_[0].pcm ||
            bgm_[0].pcm->sampleRate <= 0) {
            return false;
        }
        outMs = static_cast<unsigned>(bgm_[0].framePos * 1000.0 / bgm_[0].pcm->sampleRate);
        return true;
    }

    // Advance virtual playback clocks in headless mode
    void tickHeadless(unsigned dtMs) {
        if (!headless_) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (suspended_) {
            return;
        }
        const double frames = static_cast<double>(dtMs) * SampleRate / 1000.0;
        for (auto& b : bgm_) {
            b.advanceHeadless(frames);
        }
        for (auto& s : se_) {
            s.advanceHeadless(frames);
        }
    }

  private:
    // --- Channel Mixing & Worker Thread ---

    static float clampGain(float v) noexcept {
        return std::isfinite(v) ? (std::clamp)(v, 0.0f, 1.0f) : 0.0f;
    }

    struct Channel {
        std::shared_ptr<DecodedPcm> pcm;
        std::string key;
        bool active = false;
        bool paused = false;
        bool loop = false;
        double framePos = 0.0;
        double delayFrames = 0.0;
        float gain = 1.0f;
        bool fading = false;
        float fadeStart = 1.0f;
        float fadeEnd = 1.0f;
        double fadeFrames = 0.0;
        double fadeElapsed = 0.0;
        bool stopOnFadeEnd = false;

        void reset() {
            pcm.reset();
            key.clear();
            active = paused = loop = fading = stopOnFadeEnd = false;
            framePos = delayFrames = fadeFrames = fadeElapsed = 0.0;
            gain = 1.0f;
        }

        bool start(const std::shared_ptr<DecodedPcm>& data, const std::string& k, bool lp,
                   float vol, unsigned fadeInMs, unsigned startMs, unsigned delayMs = 0) {
            if (!data || data->channels <= 0 || data->sampleRate <= 0) {
                return false;
            }
            const double position = static_cast<double>(startMs) * data->sampleRate / 1000.0;
            const double total =
                static_cast<double>(data->samples.size() / static_cast<size_t>(data->channels));
            if (!total || (!lp && position >= total)) {
                return false;
            }
            reset();
            pcm = data;
            key = k;
            active = true;
            loop = lp;
            vol = clampGain(vol);
            framePos = position >= total ? std::fmod(position, total) : position;
            delayFrames = static_cast<double>(delayMs) * SampleRate / 1000.0;
            if (fadeInMs > 0) {
                gain = 0.0f;
                beginFade(vol, fadeInMs, false);
            } else {
                gain = vol;
            }
            return true;
        }

        void beginFade(float targetVol, unsigned timeMs, bool stopAfter) {
            targetVol = clampGain(targetVol);
            if (timeMs == 0) {
                gain = targetVol;
                fading = false;
                if (stopAfter) {
                    reset();
                }
                return;
            }
            fading = true;
            fadeStart = gain;
            fadeEnd = targetVol;
            fadeFrames = static_cast<double>(timeMs) * SampleRate / 1000.0;
            fadeElapsed = 0.0;
            stopOnFadeEnd = stopAfter;
        }

        // Returns false if the channel stopped at the end of a fade-out.
        bool advanceFade(double outFrames) {
            fadeElapsed += outFrames;
            if (fadeElapsed >= fadeFrames) {
                gain = fadeEnd;
                fading = false;
                if (stopOnFadeEnd) {
                    reset();
                    return false;
                }
            } else {
                gain = fadeStart +
                       (fadeEnd - fadeStart) * static_cast<float>(fadeElapsed / fadeFrames);
            }
            return true;
        }

        void advanceHeadless(double outFrames) {
            if (!active || paused || !pcm) {
                return;
            }
            if (delayFrames > 0.0) {
                if (delayFrames >= outFrames) {
                    delayFrames -= outFrames;
                    return;
                }
                outFrames -= delayFrames;
                delayFrames = 0.0;
            }
            if (fading && !advanceFade(outFrames)) {
                return;
            }
            const size_t total = pcm->samples.size() / static_cast<size_t>(pcm->channels);
            if (total == 0) {
                reset();
                return;
            }
            const double step = static_cast<double>(pcm->sampleRate) / SampleRate;
            framePos += outFrames * step;
            if (framePos >= static_cast<double>(total)) {
                if (loop) {
                    framePos = std::fmod(framePos, static_cast<double>(total));
                } else {
                    reset();
                }
            }
        }

        bool mixInto(float* dstStereo, int outFrames, float masterGain) {
            if (!active || paused || !pcm) {
                return false;
            }
            const size_t total = pcm->samples.size() / static_cast<size_t>(pcm->channels);
            if (total == 0) {
                reset();
                return false;
            }
            int i = 0;
            if (delayFrames > 0.0) {
                if (delayFrames >= static_cast<double>(outFrames)) {
                    delayFrames -= static_cast<double>(outFrames);
                    return false;
                }
                i = static_cast<int>(std::ceil(delayFrames));
                delayFrames = 0.0;
                if (i >= outFrames) {
                    return false;
                }
            }
            const double totalD = static_cast<double>(total);
            const double step = static_cast<double>(pcm->sampleRate) / SampleRate;
            const int chs = pcm->channels;
            const size_t chStride = static_cast<size_t>(chs);
            const int16_t* src = pcm->samples.data();
            bool mixed = false;

            auto mixRange = [&](auto mixSample) {
                float sampleGain = gain * masterGain;
                for (; i < outFrames; ++i) {
                    if (fading) {
                        if (!advanceFade(1.0)) {
                            return;
                        }
                        sampleGain = gain * masterGain;
                    }
                    mixSample(static_cast<size_t>(framePos), dstStereo + i * 2, sampleGain);
                    mixed = true;
                    framePos += step;
                    if (framePos >= totalD) {
                        if (loop) {
                            framePos -= totalD;
                            if (framePos >= totalD) {
                                framePos = std::fmod(framePos, totalD);
                            }
                        } else {
                            reset();
                            return;
                        }
                    }
                }
            };
            if (chs == 1) {
                mixRange([src](size_t sIdx, float* dst, float scale) {
                    const float v = static_cast<float>(src[sIdx]) * scale;
                    dst[0] += v;
                    dst[1] += v;
                });
            } else {
                mixRange([src, chStride](size_t sIdx, float* dst, float scale) {
                    const size_t base = sIdx * chStride;
                    dst[0] += static_cast<float>(src[base]) * scale;
                    dst[1] += static_cast<float>(src[base + 1]) * scale;
                });
            }
            return mixed;
        }
    };

    std::shared_ptr<DecodedPcm> loadCached(const std::filesystem::path& path) {
        const auto& cacheKey = path.native();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = cache_.find(cacheKey);
            if (it != cache_.end()) {
                return it->second;
            }
        }
        auto pcm = decodeOgg(path);
        if (!pcm) {
            return nullptr;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        // The 69 shipped cues total about 80 MiB of decoded mono PCM.
        if (cache_.size() >= 80) {
            cache_.clear();
        }
        cache_[cacheKey] = pcm;
        return pcm;
    }

    void clearChannelsLocked() {
        suspended_ = false;
        for (auto& b : bgm_) {
            b.reset();
        }
        for (auto& s : se_) {
            s.reset();
        }
    }

    void refill() {
        refillLoop();
        // Serialize both failure publication and channel retirement with play*.
        std::lock_guard<std::mutex> lock(mutex_);
        running_.store(false);
        clearChannelsLocked();
    }

    // WinMM callbacks cannot safely call waveOutWrite. An auto-reset event can
    // coalesce completions, so drain all returned buffers in submission order.
    void refillLoop() {
        size_t next = 0;
        while (running_.load() && WaitForSingleObject(output_->ready, INFINITE) == WAIT_OBJECT_0) {
            while (running_.load()) {
                const volatile DWORD& flags = output_->headers[next].dwFlags;
                if (!(flags & WHDR_DONE)) {
                    break;
                }
                mixBuffer(output_->buffers[next].data());
                if (!running_.load()) {
                    return;
                }
                if (waveOutWrite(output_->device, &output_->headers[next], sizeof(WAVEHDR)) !=
                    MMSYSERR_NOERROR) {
                    return;
                }
                next = (next + 1) % BufferCount;
            }
        }
    }

    void mixBuffer(int16_t* out) {
        float accum[BufferFrames * Channels]{};
        const float bg = hostBgmGain_.load(std::memory_order_relaxed);
        const float sg = hostSeGain_.load(std::memory_order_relaxed);
        bool anyMixed = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!suspended_) {
                for (auto& b : bgm_) {
                    if (b.mixInto(accum, BufferFrames, bg)) {
                        anyMixed = true;
                    }
                }
                for (auto& s : se_) {
                    if (s.mixInto(accum, BufferFrames, sg)) {
                        anyMixed = true;
                    }
                }
            }
        }
        if (!anyMixed) {
            std::fill_n(out, BufferFrames * Channels, int16_t{0});
            return;
        }
        for (int i = 0; i < BufferFrames * Channels; ++i) {
            const float clamped = (std::clamp)(accum[i], -32767.0f, 32767.0f);
            out[i] = static_cast<int16_t>(clamped);
        }
    }

    long bgmDb_ = 0, seDb_ = 0;
    std::thread worker_;
    mutable std::mutex mutex_;
    std::atomic<bool> running_{false};
    bool headless_ = false;
    bool suspended_ = false;
    std::atomic<float> hostBgmGain_{1.0f};
    std::atomic<float> hostSeGain_{1.0f};
    using Output = vn_ingame::WaveOutput<std::array<int16_t, BufferFrames * Channels>, BufferCount>;
    std::unique_ptr<Output, Output::Dispose> output_{new Output};
    std::array<Channel, BgmSlots> bgm_{};
    std::array<Channel, SeSlots> se_{};
    std::unordered_map<std::wstring, std::shared_ptr<DecodedPcm>> cache_;
};

} // namespace heroine12
