#pragma once
// Safe WAV/OGG decoding, PCM16 mono normalization, and custom Voices/ directory scanning.
#include "catalog.h"
#include <algorithm>
#include <cmath>

namespace system_voice {
using Bytes = std::vector<BYTE>;
constexpr DWORD maxBytes = 8 * 1024 * 1024;
constexpr DWORD maxSeconds = 15;
constexpr wchar_t userRoot[] = L"MBAACC_CN\\Voices\\";

// A 255-unit component can exceed MAX_PATH under a Steam library. Only
// extend an already-absolute game root, never a value supplied by the INI.
inline std::wstring customRoot(std::wstring root) {
    std::replace(root.begin(), root.end(), L'/', L'\\');
    if (root.compare(0, 4, L"\\\\?\\") == 0) {
        return root;
    }
    if (root.compare(0, 2, L"\\\\") == 0) {
        return L"\\\\?\\UNC\\" + root.substr(2);
    }
    return root.size() >= 3 && root[1] == L':' && root[2] == L'\\' ? L"\\\\?\\" + root : root;
}

inline Bytes readClip(const std::wstring& root, const std::wstring& relative) {
    if (root.empty() || relative.empty()) {
        return {};
    }
    i18n::FileHandle file{CreateFileW((root + relative).c_str(), GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    if (file.value == INVALID_HANDLE_VALUE || GetFileType(file.value) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(file.value, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || info.nFileSizeHigh ||
        info.nFileSizeLow < 32 || info.nFileSizeLow > maxBytes) {
        return {};
    }
    Bytes raw(info.nFileSizeLow);
    DWORD offset = 0;
    while (offset < info.nFileSizeLow) {
        DWORD n{};
        if (!ReadFile(file.value, raw.data() + offset, info.nFileSizeLow - offset, &n, nullptr) ||
            !n) {
            return {};
        }
        offset += n;
    }
    return raw;
}

inline bool validFormat(DWORD rate, unsigned channels, DWORD frames) noexcept {
    return rate >= 8000 && rate <= 96000 && (channels == 1 || channels == 2) && frames &&
           frames <= rate * maxSeconds;
}

inline Bytes initWave(DWORD rate, DWORD frames) {
    Bytes result(44 + static_cast<size_t>(frames) * 2);
    auto put = [&](size_t i, DWORD n) {
        std::memcpy(result.data() + i, &n, 4);
    };
    std::memcpy(result.data(), "RIFF", 4);
    put(4, 36 + frames * 2);
    std::memcpy(result.data() + 8, "WAVEfmt ", 8);
    put(16, 16);
    put(20, 1 | (1u << 16)); // WAVE_FORMAT_PCM, mono
    put(24, rate);
    put(28, rate * 2);
    put(32, 2 | (16u << 16)); // block align, bits per sample
    std::memcpy(result.data() + 36, "data", 4);
    put(40, frames * 2);
    return result;
}

// Always rebuild a minimal PCM16 mono RIFF. MBAA's 067510 parser searches
// for "fmt " and "data" without bounds. Never pass it player-provided headers.
template <class Sample>
inline Bytes makeWave(DWORD rate, unsigned channels, DWORD frames, Sample sample) {
    if (!validFormat(rate, channels, frames)) {
        return {};
    }
    Bytes result = initWave(rate, frames);
    BYTE* dst = result.data() + 44;
    if (channels == 2) {
        for (DWORD i = 0; i < frames; ++i) {
            const int left = sample(i * 2);
            const int right = sample(i * 2 + 1);
            const short pcm = static_cast<short>((left + right) / 2);
            std::memcpy(dst + static_cast<size_t>(i) * 2, &pcm, 2);
        }
    } else {
        for (DWORD i = 0; i < frames; ++i) {
            const short pcm = static_cast<short>(sample(i));
            std::memcpy(dst + static_cast<size_t>(i) * 2, &pcm, 2);
        }
    }
    return result;
}

constexpr WORD kWaveFormatIeeeFloat = 0x0003;
constexpr WORD kWaveFormatExtensible = 0xFFFE;

inline WORD resolveWaveFormat(const BYTE* fmt, DWORD fmtSize, WORD bits) noexcept {
    const WORD format = i18n::readUnaligned<WORD>(fmt);
    if (format != kWaveFormatExtensible) {
        return format;
    }
    static constexpr BYTE kWaveSubformatTail[12] = {
        0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};
    if (fmtSize < 40 || i18n::readUnaligned<WORD>(fmt + 16) < 22 ||
        i18n::readUnaligned<WORD>(fmt + 18) > bits ||
        memcmp(fmt + 28, kWaveSubformatTail, sizeof(kWaveSubformatTail)) != 0) {
        return 0;
    }
    const DWORD subFormat = i18n::readUnaligned<DWORD>(fmt + 24);
    return (subFormat == WAVE_FORMAT_PCM || subFormat == kWaveFormatIeeeFloat)
               ? static_cast<WORD>(subFormat)
               : WORD{0};
}

template <class Float> inline int floatSampleToPcm16(const BYTE* data, DWORD index) noexcept {
    const Float s = i18n::readUnaligned<Float>(data + static_cast<size_t>(index) * sizeof(Float));
    if (!std::isfinite(s)) {
        return 0;
    }
    const Float clamped = std::clamp(s, Float(-1), Float(1));
    return static_cast<int>(std::lround(clamped * Float(32767)));
}

inline Bytes decodeWave(const Bytes& raw) {
    if (raw.size() < 44 || memcmp(raw.data(), "RIFF", 4) || memcmp(raw.data() + 8, "WAVE", 4)) {
        return {};
    }
    const DWORD size = i18n::readUnaligned<DWORD>(raw.data() + 4);
    if (size < 36 || size > raw.size() - 8) {
        return {};
    }
    const BYTE *fmt = nullptr, *data = nullptr;
    DWORD fmtSize = 0, length = 0;
    for (size_t p = 12; p <= size;) {
        const auto chunk = raw.data() + p;
        const DWORD n = i18n::readUnaligned<DWORD>(chunk + 4);
        if (n > size - p) {
            return {};
        }
        if (!memcmp(chunk, "fmt ", 4) && n >= 16) {
            fmt = chunk + 8;
            fmtSize = n;
        } else if (!memcmp(chunk, "data", 4)) {
            data = chunk + 8;
            length = n;
        }
        const size_t pad = n & 1u;
        if (size - p - n < pad) {
            break;
        }
        p += 8 + n + pad;
    }
    if (!fmt || !data || !length) {
        return {};
    }
    const auto channels = i18n::readUnaligned<WORD>(fmt + 2);
    const auto rate = i18n::readUnaligned<DWORD>(fmt + 4);
    const auto bits = i18n::readUnaligned<WORD>(fmt + 14);
    const WORD format = resolveWaveFormat(fmt, fmtSize, bits);
    if (channels != 1 && channels != 2) {
        return {};
    }
    const bool validBits =
        format == WAVE_FORMAT_PCM
            ? (bits == 8 || bits == 16 || bits == 24 || bits == 32)
            : (format == kWaveFormatIeeeFloat && (bits == 32 || bits == 64));
    if (!validBits) {
        return {};
    }
    const unsigned width = bits / 8, stride = width * channels;
    if (stride != i18n::readUnaligned<WORD>(fmt + 12) || length % stride) {
        return {};
    }
    const DWORD frames = length / stride;
    if (format == kWaveFormatIeeeFloat) {
        if (width == 4) {
            return makeWave(rate, channels, frames, [&](DWORD i) -> int {
                return floatSampleToPcm16<float>(data, i);
            });
        }
        return makeWave(rate, channels, frames, [&](DWORD i) -> int {
            return floatSampleToPcm16<double>(data, i);
        });
    }
    if (channels == 1 && width == 2) {
        if (!validFormat(rate, 1, frames)) {
            return {};
        }
        Bytes result = initWave(rate, frames);
        std::memcpy(result.data() + 44, data, length);
        return result;
    }
    if (width == 1) {
        return makeWave(rate, channels, frames, [&](DWORD i) -> int {
            return (int(data[i]) - 128) * 256;
        });
    }
    return makeWave(rate, channels, frames, [&](DWORD i) -> int {
        return i18n::readUnaligned<short>(data + static_cast<size_t>(i) * width + width - 2);
    });
}

inline Bytes decodeVorbis(const Bytes& raw) {
    if (raw.size() < 32 || raw.size() > 0x7FFFFFFFu || memcmp(raw.data(), "OggS", 4)) {
        return {};
    }
    // vn_ingame/runtime/audio.h already owns the stb_vorbis implementation.
    std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> decoder(
        stb_vorbis_open_memory(raw.data(), static_cast<int>(raw.size()), nullptr, nullptr),
        stb_vorbis_close);
    if (!decoder) {
        return {};
    }
    const auto info = stb_vorbis_get_info(decoder.get());
    const auto frames = stb_vorbis_stream_length_in_samples(decoder.get());
    if (info.channels <= 0 || !validFormat(info.sample_rate, static_cast<unsigned>(info.channels), frames)) {
        return {};
    }
    std::vector<short> pcm(static_cast<size_t>(frames) * static_cast<size_t>(info.channels));
    const int got = stb_vorbis_get_samples_short_interleaved(
        decoder.get(), info.channels, pcm.data(), static_cast<int>(pcm.size()));
    if (got != static_cast<int>(frames) ||
        stb_vorbis_get_error(decoder.get()) != VORBIS__no_error) {
        return {};
    }
    if (info.channels == 1) {
        Bytes result = initWave(info.sample_rate, frames);
        std::memcpy(result.data() + 44, pcm.data(), static_cast<size_t>(frames) * 2);
        return result;
    }
    return makeWave(info.sample_rate, static_cast<unsigned>(info.channels), frames, [&](DWORD i) {
        return static_cast<int>(pcm[i]);
    });
}

inline Bytes decodeCandidate(const std::wstring& gameRoot, const Voice& voice,
                             const Candidate& file) {
    const auto folder = voice.folder();
    if (folder.empty() || file.filename.size() < 4) {
        return {};
    }
    std::wstring path;
    path.reserve((std::size(userRoot) - 1) + folder.size() + 1 + file.filename.size());
    path.append(userRoot, std::size(userRoot) - 1);
    path.append(folder);
    path.push_back(L'\\');
    path.append(file.filename);
    const auto data = readClip(gameRoot, path);
    if (data.empty()) {
        return {};
    }
    return !_wcsicmp(path.c_str() + path.size() - 4, L".ogg") ? decodeVorbis(data)
                                                              : decodeWave(data);
}

inline Bytes loadCustomWave(const std::wstring& gameRoot, const Voice& voice, int slot) {
    for (const auto& file : voice.candidates) {
        if (file.clip != slot) {
            continue;
        }
        auto wave = decodeCandidate(gameRoot, voice, file);
        if (!wave.empty()) {
            return wave;
        }
    }
    return {};
}

inline Bytes loadWave(const i18n::Catalog& catalog, const Voice& voice, int slot) {
    if (voice.builtin) {
        if (slot < firstSlot || slot > lastSlot || strcmp(voice.builtin, builtinIds[0]) == 0) {
            return {};
        }
        char path[128];
        const int n = _snprintf_s(path, sizeof(path), _TRUNCATE, "common/base/voices/%s/se%03d.wav",
                                  voice.builtin, slot);
        const auto file = n > 0 ? catalog.listed(path) : nullptr;
        return file ? decodeWave(readClip(catalog.gameDirectory, file->relative)) : Bytes{};
    }
    return loadCustomWave(customRoot(catalog.gameDirectory), voice, slot);
}

template <class F> inline void enumerate(const std::wstring& directory, F visit) {
    WIN32_FIND_DATAW item{};

    struct Search {
        HANDLE handle;

        ~Search() {
            if (handle != INVALID_HANDLE_VALUE) {
                FindClose(handle);
            }
        }
    } search{FindFirstFileW((directory + L"*").c_str(), &item)};

    if (search.handle == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (wcscmp(item.cFileName, L".") && wcscmp(item.cFileName, L"..")) {
            visit(item);
        }
    } while (FindNextFileW(search.handle, &item));
}

inline void noteCandidate(Voice& voice, const WIN32_FIND_DATAW& item) {
    if ((item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || item.nFileSizeHigh ||
        item.nFileSizeLow > maxBytes) {
        return;
    }
    const std::wstring_view name(item.cFileName);
    if (name.size() != 5 && name.size() != 6) {
        return;
    }
    const auto extension = name.data() + name.size() - 4;
    const bool ogg = !_wcsicmp(extension, L".ogg");
    if (!ogg && _wcsicmp(extension, L".wav")) {
        return;
    }
    int number = 0;
    for (wchar_t c : name.substr(0, name.size() - 4)) {
        if (c < L'0' || c > L'9') {
            return;
        }
        number = number * 10 + (c - L'0');
    }
    if (number < 1 || number > customCount) {
        return;
    }
    // Prefer WAV, then two digits within each format. Skip broken files at load time.
    const int priority = (ogg ? 2 : 0) + (name.size() == 5 ? 1 : 0);
    voice.candidates.push_back({customClip(number - 1), priority, item.cFileName});
}

inline void scan(const i18n::Catalog& catalog) {
    std::vector<Voice> next;
    next.reserve(std::size(builtinIds));
    for (const char* key : builtinIds) {
        next.push_back({i18n::wideAscii(key), key});
    }
    const auto gameRoot = customRoot(catalog.gameDirectory);
    const auto root = gameRoot + userRoot;
    enumerate(root, [&](const WIN32_FIND_DATAW& dir) {
        if (!(dir.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return;
        }
        Voice voice{std::wstring(customPrefix) + dir.cFileName, nullptr};
        enumerate(root + dir.cFileName + L"\\", [&](const auto& file) {
            noteCandidate(voice, file);
        });
        if (voice.candidates.empty()) {
            return;
        }
        std::sort(voice.candidates.begin(), voice.candidates.end(),
                  [](const Candidate& a, const Candidate& b) {
                      return a.priority != b.priority ? a.priority < b.priority
                                                      : a.filename < b.filename;
                  });
        // Validate actual audio before exposing a folder, even if it has an exact filename.
        for (const auto& file : voice.candidates) {
            if (!decodeCandidate(gameRoot, voice, file).empty()) {
                next.push_back(std::move(voice));
                break;
            }
        }
    });
    std::sort(next.begin() + std::size(builtinIds), next.end(),
              [](const Voice& a, const Voice& b) {
                  return a.id < b.id;
              });
    iniFile = catalog.gameDirectory + L"System\\_App.ini";
    voices.swap(next);
    entry = selected = readSelection();
}
} // namespace system_voice
