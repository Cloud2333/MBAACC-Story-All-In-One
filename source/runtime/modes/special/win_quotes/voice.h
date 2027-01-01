#pragma once
// Private Ogg Vorbis decoding and WinMM single-buffer voice playback for Win Quote Player.
#include "catalog.h"
#include "../controller/session.h"
#include "../../../../../vn_ingame/runtime/audio.h"

namespace special::win_quotes::voice {

// --- Vorbis Clip Decoding ---

struct Clip {
    std::vector<short> pcm;
    unsigned rate{}, channels{}, frames{};
    bool audible{};
};

inline bool decode(const catalog::Bytes& bytes, Clip& clip) noexcept {
    clip = {};
    if (bytes.size() < 4 || bytes.size() > 16u * 1024 * 1024 || memcmp(bytes.data(), "OggS", 4)) {
        return false;
    }
    try {
        int error{};
        std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> decoder{
            stb_vorbis_open_memory(bytes.data(), int(bytes.size()), &error, nullptr),
            stb_vorbis_close};
        if (!decoder) {
            return false;
        }
        const auto info = stb_vorbis_get_info(decoder.get());
        const unsigned frames = stb_vorbis_stream_length_in_samples(decoder.get());
        if (info.channels < 1 || info.channels > 2 || info.sample_rate < 8000 ||
            info.sample_rate > 192000 || !frames || frames > info.sample_rate * 120 ||
            frames > 8u * 1024 * 1024 / unsigned(info.channels)) {
            return false;
        }
        std::vector<short> pcm(frames * info.channels);
        const int decoded = stb_vorbis_get_samples_short_interleaved(decoder.get(), info.channels,
                                                                     pcm.data(), int(pcm.size()));
        // Some MBAC edits have a higher final granule than the decoded PCM.
        // Use the actual sample count, never append the unfilled tail.
        if (decoded <= 0 || unsigned(decoded) > frames ||
            frames - unsigned(decoded) > info.sample_rate / 10 ||
            stb_vorbis_get_error(decoder.get()) != VORBIS__no_error) {
            return false;
        }
        pcm.resize(unsigned(decoded) * info.channels);
        const bool audible = std::any_of(pcm.begin(), pcm.end(), [](short s) {
            return s != 0;
        });
        clip = {std::move(pcm), info.sample_rate, unsigned(info.channels), unsigned(decoded),
                audible};
        return true;
    } catch (...) {
        return false;
    }
}

inline bool load(std::string_view source, Clip& clip) noexcept {
    clip = {};
    try {
        catalog::Bytes bytes;
        // catalog::bytes dispatches stock references to stockpac::read and
        // release references to the active manifest's checked physical file.
        return !source.empty() && data::source(source, true) && catalog::bytes(source, bytes) &&
               decode(bytes, clip);
    } catch (...) {
        return false;
    }
}

// --- Private WinMM Voice Player ---

inline long level(bool focused) noexcept {
    return focused ? (std::clamp)(long(i18n::global<DWORD>(0x3D4DF0)), -10000L, 0L) : -10000L;
}

enum class State { Silent, Playing, Replay };

// A short voice is decoded once. One private WinMM header owns a separate
// scaled copy. No callback, worker, global mixer or native sound slot.
struct Player {
    using Output = vn_ingame::WaveOutput<std::vector<short>, 1>;
    std::unique_ptr<Output, Output::Dispose> output;
    Clip clip;
    std::string source;
    State state{};
    unsigned first{};
    long gain{};
    bool paused{};

    bool succeeded(MMRESULT code, const char* event) const noexcept {
        if (code == MMSYSERR_NOERROR) {
            return true;
        }
        engine::trace(event, source.c_str(), int(code));
        return false;
    }

    bool stop() noexcept {
        state = State::Silent;
        paused = false;
        // Never free driver-owned bytes or launch another cue on failed reset.
        if (output && !output->close()) {
            engine::trace("voice-close-pending", source.c_str());
            if (!output->close()) {
                return false;
            }
        }
        output.reset();
        first = 0;
        return true;
    }

    void close() noexcept {
        if (!stop()) {
            i18n::report("Victory voice teardown pending");
        }
        clip = {};
        source.clear();
    }

    bool done() const noexcept {
        return (static_cast<const volatile WAVEHDR&>(output->headers.front()).dwFlags &
                WHDR_DONE) != 0;
    }

    bool position(unsigned& frame) const noexcept {
        if (!output || !output->device || !clip.channels || first > clip.frames) {
            return false;
        }
        MMTIME pos{};
        pos.wType = TIME_SAMPLES;
        if (!succeeded(waveOutGetPosition(output->device, &pos, sizeof(pos)), "voice-position")) {
            return false;
        }
        unsigned offset{};
        if (pos.wType == TIME_SAMPLES) {
            offset = pos.u.sample;
        } else if (pos.wType == TIME_BYTES) {
            offset = pos.u.cb / (clip.channels * 2);
        } else if (pos.wType == TIME_MS) {
            const uint64_t raw = uint64_t(pos.u.ms) * clip.rate / 1000;
            const unsigned remaining = clip.frames - first;
            offset = raw > remaining ? remaining : unsigned(raw);
        } else {
            return false;
        }
        frame = first + (std::min)(offset, clip.frames - first);
        return true;
    }

    bool submit(unsigned frame, long db) {
        if (!output || !output->device || frame >= clip.frames || !clip.channels || !clip.rate ||
            clip.frames > clip.pcm.size() / clip.channels) {
            return false;
        }
        auto& h = output->headers.front();
        auto& buf = output->buffers.front();
        const auto device = output->device;
        if (h.dwFlags & WHDR_PREPARED) {
            if (!succeeded(waveOutReset(device), "voice-reset") ||
                !succeeded(waveOutUnprepareHeader(device, &h, sizeof(h)), "voice-unprepare")) {
                return false;
            }
        }
        first = frame;
        gain = db;
        const unsigned count = clip.frames - frame;
        const unsigned channels = clip.channels;
        buf.resize(size_t(count) * channels);
        const short* const src = clip.pcm.data() + size_t(frame) * channels;
        short* const dst = buf.data();
        const float volume = vn_ingame::audioGain(db);
        const unsigned fade = (std::max)(1u, clip.rate / 300); // short, sample-aligned attack and release
        const float invFade = volume / float(fade);
        const unsigned midStart = (std::min)(fade, count);
        const unsigned midEnd = count > fade ? count - fade : midStart;
        const auto scaleRange = [&](unsigned begin, unsigned end) noexcept {
            for (unsigned i = begin; i < end; ++i) {
                const float scale = float((std::min)({i, count - i - 1, fade})) * invFade;
                const size_t base = size_t(i) * channels;
                for (unsigned ch = 0; ch < channels; ++ch) {
                    dst[base + ch] = short(float(src[base + ch]) * scale);
                }
            }
        };
        if (midStart < midEnd) {
            scaleRange(0, midStart);
            const size_t flatBegin = size_t(midStart) * channels;
            const size_t flatEnd = size_t(midEnd) * channels;
            for (size_t s = flatBegin; s < flatEnd; ++s) {
                dst[s] = short(float(src[s]) * volume);
            }
            scaleRange(midEnd, count);
        } else {
            scaleRange(0, count);
        }
        h = {};
        h.lpData = reinterpret_cast<char*>(buf.data());
        h.dwBufferLength = DWORD(buf.size() * sizeof(short));
        return succeeded(waveOutPrepareHeader(device, &h, sizeof(h)), "voice-prepare") &&
               succeeded(waveOutWrite(device, &h, sizeof(h)), "voice-write");
    }

    bool open(unsigned frame, long db) noexcept {
        try {
            output.reset(new Output);
            const WORD align = WORD(clip.channels * 2);
            WAVEFORMATEX fmt{
                WAVE_FORMAT_PCM, WORD(clip.channels), clip.rate, clip.rate * align, align, 16, 0};
            if (!succeeded(waveOutOpen(&output->device, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL),
                           "voice-open")) {
                output->device = nullptr;
            }
            if (output->device && submit(frame, db)) {
                state = State::Playing;
                return true;
            }
        } catch (...) {
        }
        stop();
        return false;
    }

    bool play(const std::string& path, bool focused) noexcept {
        if (!stop() || !focused) {
            return false;
        }
        if (path.empty()) {
            close();
            return false;
        }
        if (source != path) {
            source.clear();
            if (!load(path, clip)) {
                engine::trace("voice-decode", path.c_str());
                return false;
            }
            try {
                source = path;
            } catch (...) {
                clip = {};
                return false;
            }
        }
        return clip.audible && open(0, level(true));
    }

    void update(bool focused) noexcept {
        if (!output) {
            return;
        }
        if (state != State::Playing) {
            stop();
            return;
        }
        const long db = level(focused);
        if (!done()) {
            // Keep the cursor in place while unfocused. Submitting silent
            // PCM instead can consume a whole line during a task switch.
            if (!focused && !paused && succeeded(waveOutPause(output->device), "voice-pause")) {
                paused = true;
            }
            if (paused) {
                if (!focused) {
                    return;
                }
                if (!succeeded(waveOutRestart(output->device), "voice-resume")) {
                    unsigned frame = first;
                    position(frame);
                    if (stop() && frame < clip.frames) {
                        open(frame, db);
                    }
                    return;
                }
                paused = false;
            }
            if (db == gain) {
                return;
            }
            // A failed position query leaves the existing header live.
            unsigned frame{};
            if (!position(frame)) {
                return;
            }
            if (frame < clip.frames) {
                try {
                    if (submit(frame, db)) {
                        return;
                    }
                } catch (...) {
                }
                if (stop()) {
                    open(frame, db);
                }
                return;
            }
        }
        if (stop()) {
            state = State::Replay;
        }
    }
};
} // namespace special::win_quotes::voice
