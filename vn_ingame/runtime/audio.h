#pragma once

#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include <memory>
#include <mutex>
#pragma warning(push, 0)
#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"
#pragma warning(pop)
#undef C
#undef L
#undef R
#include "player_common.h"

#pragma comment(lib, "winmm.lib")

namespace vn_ingame {

using VorbisDecoder = std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)>;

inline VorbisDecoder openVorbis(const std::filesystem::path& path) {
    FILE* input = nullptr;
    if (_wfopen_s(&input, path.c_str(), L"rb") != 0) return {nullptr, stb_vorbis_close};
    // stb owns the file on both successful decode and failed initialization.
    return {stb_vorbis_open_file(input, 1, nullptr, nullptr), stb_vorbis_close};
}

inline float audioGain(long hundredthsDb) {
    if (hundredthsDb <= -10000) return 0.0f;
    return std::pow(10.0f, static_cast<float>((std::min)(0L, hundredthsDb)) / 2000.0f);
}

inline void attenuatePcm(std::vector<char>& samples, unsigned bits, float gain) {
    if (gain == 1.0f || (bits != 8 && bits != 16 && bits != 24 && bits != 32)) return;
    const unsigned bytes = bits / 8;
    for (size_t offset = 0; offset + bytes <= samples.size(); offset += bytes) {
        if (bytes == 1) {
            const int sample = static_cast<unsigned char>(samples[offset]) - 128;
            samples[offset] = static_cast<char>((std::clamp)(128L + std::lround(sample * gain), 0L, 255L));
        } else {
            // Left-align signed little-endian PCM in a 32-bit integer, including 24-bit WAVs.
            std::int32_t sample = 0;
            std::memcpy(reinterpret_cast<char*>(&sample) + 4 - bytes, samples.data() + offset, bytes);
            const auto scaled = static_cast<std::int32_t>((std::clamp)(sample * static_cast<double>(gain), -2147483648.0, 2147483647.0));
            std::memcpy(samples.data() + offset, reinterpret_cast<const char*>(&scaled) + 4 - bytes, bytes);
        }
    }
}

// WinMM borrows the headers, sample storage and callback event until teardown
// succeeds. Keep their addresses stable across failed close attempts.
template<class Buffer, size_t Count>
struct WaveOutput {
    HWAVEOUT device = nullptr;
    HANDLE ready = nullptr;
    std::array<WAVEHDR, Count> headers{};
    std::array<Buffer, Count> buffers{};

    // A driver may still own a buffer when its player is destroyed. Retry
    // these outputs on subsequent teardowns without allocating in a destructor.
    struct Dispose {
        void operator()(WaveOutput* output) const noexcept {
            static std::mutex mutex;
            static WaveOutput* pending = nullptr;
            std::lock_guard<std::mutex> lock(mutex);
            output->next = pending;
            pending = output;
            for (auto** link = &pending; *link;) {
                auto* item = *link;
                if (item->close()) {
                    *link = item->next;
                    delete item;
                } else {
                    link = &item->next;
                }
            }
        }
    };

    bool close() noexcept {
        if (device) {
            if (waveOutReset(device) != MMSYSERR_NOERROR) return false;
            for (auto& header : headers) {
                if ((header.dwFlags & WHDR_PREPARED) &&
                    waveOutUnprepareHeader(device, &header, sizeof(header)) != MMSYSERR_NOERROR)
                    return false;
            }
            if (waveOutClose(device) != MMSYSERR_NOERROR) return false;
            device = nullptr;
        }
        if (ready) CloseHandle(ready);
        ready = nullptr;
        headers = {};
        return true;
    }
private:
    WaveOutput* next = nullptr;
};

class Track {
public:
    Track() = default;
    Track(const Track&) = delete;
    Track& operator=(const Track&) = delete;

    bool set(const std::filesystem::path& file, bool repeat = false, float cueGain = 1.0f) {
        if (!close()) return false;
        if (file.empty()) return true;
        WAVEFORMATEX format{};
        if (file.extension() == L".ogg") {
            if (!readVorbis(file, format)) return false;
        } else if (!readWave(file, format)) return false;
        attenuatePcm(samples_, format.wBitsPerSample, volume_ * cueGain);
        return play(format, repeat);
    }

    void setVolume(long hundredthsDb) { volume_ = audioGain(hundredthsDb); }

    void fadeOut(unsigned milliseconds) {
        if (!busy() || !milliseconds || !repeat_ || format_.wBitsPerSample != 16) {
            close();
            return;
        }
        MMTIME position{};
        position.wType = TIME_BYTES;
        if (waveOutGetPosition(output_->device, &position, sizeof(position)) != MMSYSERR_NOERROR) {
            close();
            return;
        }
        const auto format = format_;
        const size_t samplesPerFrame = format.nBlockAlign / sizeof(std::int16_t);
        size_t firstFrame;
        if (position.wType == TIME_BYTES) firstFrame = position.u.cb / format.nBlockAlign;
        else if (position.wType == TIME_SAMPLES) firstFrame = position.u.sample;
        else if (position.wType == TIME_MS)
            firstFrame = static_cast<size_t>(std::uint64_t(position.u.ms) * format.nSamplesPerSec / 1000);
        else { close(); return; }
        const auto sourceFrames = samples_.size() / format.nBlockAlign;
        const auto frames = std::uint64_t(milliseconds) * format.nSamplesPerSec / 1000;
        if (!sourceFrames || !frames || frames > maxCueBytes / format.nBlockAlign) {
            close();
            return;
        }
        std::vector<char> fading(static_cast<size_t>(frames) * format.nBlockAlign);
        const double stepFactor = std::pow(10.0, -1.6 / static_cast<double>(frames));
        double gain = 1.0;
        for (size_t frame = 0; frame < frames; ++frame, gain *= stepFactor) {
            const float frameGain = static_cast<float>(gain);
            const size_t input = ((firstFrame + frame) % sourceFrames) * format.nBlockAlign;
            const size_t output = frame * format.nBlockAlign;
            for (size_t channel = 0; channel < samplesPerFrame; ++channel) {
                const auto offset = channel * sizeof(std::int16_t);
                std::int16_t sample;
                std::memcpy(&sample, samples_.data() + input + offset, sizeof(sample));
                sample = static_cast<std::int16_t>(sample * frameGain);
                std::memcpy(fading.data() + output + offset, &sample, sizeof(sample));
            }
        }
        if (!close()) return;
        samples_ = std::move(fading);
        play(format, false);
    }

    bool close() {
        if (!output_->close()) return false;
        clearSamples();
        repeat_ = false;
        return true;
    }

    bool busy() const { return output_->device && !(header_.dwFlags & WHDR_DONE); }

private:
    static constexpr DWORD maxCueBytes = 100 * 1024 * 1024;

    void clearSamples() noexcept {
        std::vector<char>{}.swap(samples_);
    }

    bool play(const WAVEFORMATEX& format, bool repeat) {
        if (waveOutOpen(&output_->device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            output_->device = nullptr;
            clearSamples();
            return false;
        }
        format_ = format;
        repeat_ = repeat;
        header_.lpData = samples_.data();
        header_.dwBufferLength = static_cast<DWORD>(samples_.size());
        if (waveOutPrepareHeader(output_->device, &header_, sizeof(header_)) != MMSYSERR_NOERROR) {
            close();
            return false;
        }
        if (repeat) {
            header_.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
            header_.dwLoops = 0xFFFFFFFF;
        }
        if (waveOutWrite(output_->device, &header_, sizeof(header_)) != MMSYSERR_NOERROR) {
            close();
            return false;
        }
        return true;
    }

    bool readVorbis(const std::filesystem::path& path, WAVEFORMATEX& format) {
        player_common::VorbisInfo info{};
        if (!player_common::decodeVorbisFile(path, samples_, info, maxCueBytes)) return false;
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = static_cast<WORD>(info.channels);
        format.nSamplesPerSec = info.sampleRate;
        format.wBitsPerSample = 16;
        format.nBlockAlign = format.nChannels * 2;
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
        return true;
    }

    bool readWave(const std::filesystem::path& path, WAVEFORMATEX& format) {
        std::ifstream file(path, std::ios::binary);
        char container[12]{};
        if (!file.read(container, sizeof(container)) || memcmp(container, "RIFF", 4) ||
            memcmp(container + 8, "WAVE", 4)) return false;
        bool hasFormat = false;
        char chunk[4];
        DWORD length = 0;
        while (file.read(chunk, 4) && file.read(reinterpret_cast<char*>(&length), 4)) {
            if (length > maxCueBytes) return false;
            if (!memcmp(chunk, "fmt ", 4) && length >= 16) {
                if (!file.read(reinterpret_cast<char*>(&format), 16)) return false;
                file.seekg(length - 16 + (length & 1u), std::ios::cur);
                const auto bits = format.wBitsPerSample;
                hasFormat = format.wFormatTag == WAVE_FORMAT_PCM && format.nChannels > 0 &&
                            (bits == 8 || bits == 16 || bits == 24 || bits == 32) &&
                            format.nBlockAlign == format.nChannels * (bits / 8) &&
                            format.nSamplesPerSec != 0 &&
                            format.nAvgBytesPerSec == std::uint64_t(format.nSamplesPerSec) * format.nBlockAlign;
            } else if (!memcmp(chunk, "data", 4) && hasFormat && length != 0 &&
                       length % format.nBlockAlign == 0) {
                samples_.resize(length);
                if (!file.read(samples_.data(), length)) {
                    clearSamples();
                    return false;
                }
                return true;
            } else file.seekg(length + (length & 1u), std::ios::cur);
        }
        return false;
    }

    using Output = WaveOutput<std::vector<char>, 1>;
    std::unique_ptr<Output, Output::Dispose> output_{new Output};
    WAVEHDR& header_ = output_->headers.front();
    std::vector<char>& samples_ = output_->buffers.front();
    WAVEFORMATEX format_{};
    bool repeat_ = false;
    float volume_ = 1.0f;
};
}
