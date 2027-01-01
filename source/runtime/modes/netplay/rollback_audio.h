#pragma once
// Deterministic logical audio clock (IF33), pinned clip durations, commit ledger, and StepScope.
// Game thread only. Source metadata is pinned for the match. No device, file,
// retry loop or wall clock participates in a logical tick.
#include "battle_bridge.h"
#include <cstring>
#include <intrin.h>

namespace netplay::rollback {
using bridge::Byte;
using bridge::Hash;
using bridge::Word;

// --- Audio Constants, Cue Kinds & Slot Classification ---

inline constexpr Word kBitmap = 0x3D47B0, kSoundHistory = 0x3D2750;
inline constexpr Word kSounds = 1500, kVoiceWidth = 250, kFirstVoice = 400;
inline constexpr Word kDirectClips = 64; // pinned extra IDs after the native bitmap
inline constexpr Word kAudioSlots = kSounds + kDirectClips;
inline constexpr Word kSlots = 12;
// Game-thread ID while StepScope is active (0 otherwise). The x86 audio sites
// share this fast gate; non-zero TID checks prevent cross-thread interference.
inline volatile long onlineAudioClock{};

enum class CueKind : Byte {
    Se,
    LocalSe,
    HitSe,
    Voice,
    VoiceStop,
    BgmStart,
    BgmStop,
    Cross,
    Stop,
    GroupStop,
    Volume,
    Announcer,
    Ko
};

constexpr Word voiceBase(Word body) noexcept {
    return kFirstVoice + kVoiceWidth * body;
}

constexpr bool voiceSlot(Word slot) noexcept {
    return slot >= kFirstVoice && slot < voiceBase(4);
}

constexpr bool voiceGroup(Word base) noexcept {
    return voiceSlot(base) && (base - kFirstVoice) % kVoiceWidth == 0;
}

constexpr bool announcerSlot(Word slot) noexcept {
    return slot >= 75 && slot <= 154;
}

// --- Clip Metadata & Pinned Duration Table ---

struct ClipSource {
    // PCM sample frames (all channels), or the decoder's exact trimmed frame count.
    // A zero descriptor means intentionally absent. A failed load must return false.
    Hash samples{};
    Word rate{};
    CueKind kind = CueKind::Se;
    bool loop{};
    bool untimed{}; // Play locally even when DirectSound cannot provide a duration.

    // Match setup only. Supply SDK DSBCAPS and WAVEFORMATEX for an immutable,
    // unpadded, complete PCM buffer. Streaming buffers need decoder metadata.
    template <class Buffer, class Caps, class Format>
    bool readPcm(Buffer& buffer, Caps& caps, Format& format) noexcept {
        caps.dwSize = sizeof caps;
        if (buffer.GetCaps(&caps) < 0 || buffer.GetFormat(&format, sizeof format, nullptr) < 0 ||
            (format.wFormatTag != 1 && format.wFormatTag != 3) || !format.nSamplesPerSec ||
            !format.nBlockAlign || !caps.dwBufferBytes || caps.dwBufferBytes % format.nBlockAlign) {
            return false;
        }
        samples = caps.dwBufferBytes / format.nBlockAlign;
        rate = format.nSamplesPerSec;
        return true;
    }
};

class AudioDurations {
public:
    bool loadStock(const bridge::MatchSetup& match) noexcept;
    struct Clip {
        Word ticks;
        CueKind kind;
        bool loop, untimed;
    };

    // Resolve every slot before the first tick. Missing and untimed buffers
    // have no logical duration, regardless of the physical playback state.
    template <class Loader>
    bool load(Loader loadSlot, Word extra = 0) noexcept {
        if (digest_ || extra > kDirectClips) {
            return false;
        }
        bridge::detail::Fnv hash;
        // Local snapshot identity only. Announcer packs never affect IF33.
        hash.number(kSounds);
        for (Word i = 0; i < kSounds + extra; ++i) {
            ClipSource source{};
            if (!loadSlot(i, source)) {
                return false;
            }
            const auto samples = source.samples;
            const auto rate = source.rate;
            if (((samples == 0) != (rate == 0)) || (!samples && source.loop) ||
                (samples && source.untimed) ||
                samples > (UINT64_MAX - rate) / 60) {
                return false;
            }
            const auto lengthTicks = rate ? (samples * 60 + rate - 1) / rate : 0;
            if (lengthTicks >= UINT32_MAX) {
                return false;
            }
            auto kind = source.kind;
            const bool isAnnouncer = announcerSlot(i);
            if (voiceSlot(i)) {
                kind = CueKind::Voice;
            } else if (isAnnouncer) {
                kind = CueKind::Announcer;
            }
            if (kind != CueKind::Se && kind != CueKind::LocalSe && kind != CueKind::HitSe &&
                kind != CueKind::Voice && kind != CueKind::Announcer && kind != CueKind::Ko &&
                kind != CueKind::Cross && kind != CueKind::BgmStart) {
                return false;
            }
            clips_[i] = {static_cast<Word>(lengthTicks), kind, source.loop, source.untimed};
            if (i >= kSounds || isAnnouncer) {
                continue;
            }
            hash.number(i);
            hash.number(samples, 8);
            hash.number(rate);
            hash.number(lengthTicks);
            hash.byte(static_cast<Byte>(kind));
            hash.byte(source.loop);
            hash.byte(source.untimed);
        }
        for (Word i = kSounds + extra; i < kAudioSlots; ++i) {
            clips_[i] = {};
        }
        digest_ = hash.value ? hash.value : 1; // zero is reserved for an unprepared table
        return true;
    }

    Hash digest() const noexcept {
        return digest_;
    }

    const Clip& operator[](Word slot) const noexcept {
        return clips_[slot];
    }

private:
    Clip clips_[kAudioSlots]{};
    Hash digest_{};
};

// --- Round Announcer & Logical Audio Clock (IF33) ---

// Captured at 121950 time, before the source tick can be overwritten. Focus
// mute and actual Play success are local presentation decisions.
struct RoundCall {
    Word generation{};
    std::int32_t gain{};
    Byte number{}; // 0 for final round, invalid number or non-battle
    bool prefixWindow{}, digitWindow{}, custom{};

    static RoundCall capture(Word generation, std::int32_t gain, int number, bool finalRound,
                             bool prefix, bool digit, float elapsed, bool custom) noexcept {
        constexpr float window = 2.0f / 60.0f;
        const Byte n = !finalRound && number >= 1 && number <= 9 ? static_cast<Byte>(number) : 0;
        return {generation,
                gain,
                n,
                prefix && !digit && elapsed > .5f && elapsed <= .5f + window,
                prefix && digit && elapsed > 1.5f && elapsed <= 1.5f + window,
                custom};
    }
};

struct Cue {
    CueKind kind;
    Word id, source, ordinal;
    Word sourceGeneration{};
    std::int32_t volume{};
    RoundCall round{};

    bool sameKey(const Cue& other) const noexcept {
        return kind == other.kind && id == other.id && source == other.source &&
               sourceGeneration == other.sourceGeneration && ordinal == other.ordinal;
    }

    bool immediate() const noexcept {
        return (kind == CueKind::LocalSe || kind == CueKind::HitSe) && id < kSounds &&
               !voiceSlot(id) && !announcerSlot(id);
    }
};

// Owned by the physical sink. Process committed requests in order, outside
// simulation. Never re-read the current round number, clock or pending flag.
class RoundVoicePlayer {
    Word generation_{};
    Byte pending_{};

public:
    template <class Sink>
    void play(Sink& sink, const Cue& cue) noexcept {
        const auto& c = cue.round;
        if (generation_ != c.generation || !c.custom || cue.id == 89 || cue.id == 86) {
            pending_ = 0;
        }
        generation_ = c.generation;
        if (c.custom && c.number && c.number <= 9) {
            if (cue.id == 75 && !pending_ && c.prefixWindow && sink.tryCombined(c)) {
                pending_ = c.number;
                return;
            }
            if (pending_ == c.number && cue.id == 76u + pending_ && c.digitWindow) {
                pending_ = 0;
                return;
            }
        }
        sink.stock(cue);
    }
};

struct LogicalAudioState {
    Hash durationDigest{};
    Word tick{};
    Word endTick[kAudioSlots]{};
    Word playing[(kAudioSlots + 31) / 32]{};
    Word directVoice{}, music{}; // slot + 1, zero means idle
    std::int32_t volume{};
    Byte history[kSounds]{};
    Byte pending[kSounds]{}; // Round setup can run before a held frame-zero input gate.

    void reset(const AudioDurations& table, Word firstFrame = 0) noexcept {
        *this = {};
        tick = firstFrame;
        durationDigest = table.digest();
    }

    bool active(Word slot) const noexcept {
        return slot < kAudioSlots && (playing[slot / 32] & (1u << (slot % 32))) != 0;
    }

    bool queryIf33(Word base, Word soundId) const noexcept {
        if (!voiceGroup(base)) {
            return false;
        }
        if (soundId != 255) {
            return soundId < kVoiceWidth && active(base + soundId);
        }
        const Word end = base + kVoiceWidth;
        for (Word group = base / 32; group <= (end - 1) / 32; ++group) {
            const Word bits = playing[group];
            if (bits && (bits & rangeMask(group, base, end))) {
                return true;
            }
        }
        return false;
    }

private:
    static constexpr Word rangeMask(Word group, Word first, Word end) noexcept {
        const Word start = group * 32;
        Word mask = UINT32_MAX;
        if (start < first) {
            mask &= UINT32_MAX << (first - start);
        }
        if (start + 32 > end) {
            mask &= UINT32_MAX >> (start + 32 - end);
        }
        return mask;
    }

    template <class Visit>
    void forPlaying(Word first, Word end, Visit visit) noexcept {
        for (Word group = first / 32; group <= (end - 1) / 32; ++group) {
            Word bits = playing[group];
            if (!bits) {
                continue;
            }
            bits &= rangeMask(group, first, end);
            const Word start = group * 32;
            while (bits) {
                unsigned long bit;
                _BitScanForward(&bit, bits);
                visit(start + bit);
                bits &= bits - 1;
            }
        }
    }

    void stop(Word slot) noexcept {
        playing[slot / 32] &= ~(1u << (slot % 32));
        endTick[slot] = 0;
        if (directVoice == slot + 1) {
            directVoice = 0;
        }
        if (music == slot + 1) {
            music = 0;
        }
    }

public:
    bool apply(const AudioDurations& table, const Cue& cue) noexcept {
        const Word slot = cue.id;
        switch (cue.kind) {
        case CueKind::GroupStop:
            if (!voiceGroup(slot)) {
                return false;
            }
            forPlaying(slot, slot + kVoiceWidth, [this](Word i) { stop(i); });
            return true;
        case CueKind::Stop:
            if (slot >= kAudioSlots) {
                return false;
            }
            stop(slot);
            return true;
        case CueKind::VoiceStop:
            if (directVoice) {
                stop(directVoice - 1);
            }
            return true;
        case CueKind::BgmStop:
            if (music) {
                stop(music - 1);
            }
            return true;
        case CueKind::Volume:
            volume = cue.volume; // EF6-15 changes the music bus, not IF33.
            return true;
        default:
            break;
        }
        if (slot >= kAudioSlots) {
            return false;
        }
        const auto& clip = table[slot];
        if (!clip.ticks || clip.kind != cue.kind ||
            (!clip.loop && clip.ticks >= UINT32_MAX - tick)) {
            return false;
        }
        if (cue.kind == CueKind::BgmStart) {
            if (music) {
                stop(music - 1);
            }
            music = slot + 1;
        } else if (cue.kind == CueKind::Voice && slot >= kSounds) {
            if (directVoice) {
                stop(directVoice - 1);
            }
            directVoice = slot + 1;
        }
        playing[slot / 32] |= 1u << (slot % 32);
        endTick[slot] = clip.loop ? UINT32_MAX : tick + clip.ticks;
        return true;
    }

    // [start, end). A paused or rejected native gate does not call this.
    void advance() noexcept {
        ++tick;
        forPlaying(0, kAudioSlots, [this](Word slot) {
            if (endTick[slot] == tick) {
                stop(slot);
            }
        });
    }
};

// --- Per-Frame Audio Journal & Speculative Commit Ledger ---

struct FrameAudio {
    static constexpr Word capacity = 96;
    Cue events[capacity];
    Word count{};
    bool overflow{};

    void begin() noexcept {
        count = 0;
        overflow = false;
    }

    bool contains(const Cue& cue) const noexcept {
        for (Word i = 0; i < count; ++i) {
            if (events[i].sameKey(cue)) {
                return true;
            }
        }
        return false;
    }

    bool add(const Cue& cue) noexcept {
        if (contains(cue)) {
            return true;
        }
        if (count == capacity) {
            return false;
        }
        events[count++] = cue;
        return true;
    }
};

// Never restored. A frame number is unique within the driver's epoch, including
// across round boundaries. Ordinals distinguish multiple intentional retriggers.
class AudioLedger {
    struct Speculation {
        Word frame = UINT32_MAX;
        Word count{};
        Cue sent[FrameAudio::capacity];

        bool contains(const Cue& cue) const noexcept {
            for (Word i = 0; i < count; ++i) {
                if (sent[i].sameKey(cue)) {
                    return true;
                }
            }
            return false;
        }
    } early_[kSlots]{};

    Word next_{};

    // A fallible enqueue returning false terminates the epoch. A void sink
    // guarantees space up front for the entire catch-up burst.
    template <class Host>
    static bool enqueue(Host& host, Hash epoch, Word frame, const Cue& cue) noexcept {
        if constexpr (std::is_void_v<decltype(host.emit(epoch, frame, cue))>) {
            host.emit(epoch, frame, cue);
            return true;
        } else {
            return host.emit(epoch, frame, cue);
        }
    }

public:
    struct Stats {
        Word immediate{}, confirmed{}, suppressed{}, incorrect{};
    } stats;

    // emit enqueues into a bounded physical sink. No native playback here.
    template <class Host>
    bool preview(Host& host, Hash epoch, Word frame, const FrameAudio& audio) noexcept {
        if (frame < next_ || frame - next_ >= kSlots || audio.overflow) {
            return false;
        }
        auto& log = early_[frame % kSlots];
        if (log.frame != frame) {
            log.frame = frame;
            log.count = 0;
        }
        for (Word i = 0; i < audio.count; ++i) {
            const auto& cue = audio.events[i];
            if (!cue.immediate() || log.contains(cue)) {
                continue;
            }
            if (log.count == FrameAudio::capacity) {
                break;
            }
            if (!enqueue(host, epoch, frame, cue)) {
                return false;
            }
            log.sent[log.count++] = cue;
            ++stats.immediate;
        }
        return true;
    }

    template <class Host>
    bool commit(Host& host, Hash epoch, Word frame, const FrameAudio& audio) noexcept {
        if (audio.overflow || frame != next_) {
            return false;
        }
        auto& log = early_[frame % kSlots];
        const bool hasEarly = log.frame == frame;
        const bool checkEarly = hasEarly && log.count != 0;
        Word retained = 0;
        for (Word i = 0; i < audio.count; ++i) {
            const auto& cue = audio.events[i];
            if (checkEarly && cue.immediate() && log.contains(cue)) {
                ++retained;
                continue;
            }
            if (!enqueue(host, epoch, frame, cue)) {
                return false;
            }
            ++stats.confirmed;
        }
        if (hasEarly) {
            stats.suppressed += retained;
            stats.incorrect += log.count - retained;
            log.frame = UINT32_MAX;
            log.count = 0;
        }
        ++next_;
        return true;
    }

    void discardFuture(Word end) noexcept {
        for (auto& log : early_) {
            if (log.frame != UINT32_MAX && log.frame >= end) {
                stats.incorrect += log.count;
                log.frame = UINT32_MAX;
                log.count = 0;
            }
        }
    }
};

// --- StepScope: Game-Thread Native Bitmap/History Isolation ---

// Outer queue and history belong to the host. Between gates the logical copy is
// authoritative. Drain once after a completed tick, before taking the post-state.
class StepScope {
    inline static thread_local StepScope* active_ = nullptr;
    FrameAudio& audio_;
    LogicalAudioState& clock_;
    const AudioDurations& table_;
    Byte* image_{};
    Byte outer_[kSounds], history_[kSounds];
    bool silent_, speculative_, finished_{};
    Word ordinal_{};

    bool record(const Cue& cue) noexcept {
        if (finished_) {
            audio_.overflow = true;
            return false;
        }
        if (audio_.contains(cue)) {
            return true;
        }
        if (!clock_.apply(table_, cue)) {
            audio_.overflow = true;
            return false;
        }
        // Best-effort physical cue recording beyond capacity keeps deterministic
        // IF33 timing intact without faulting crowded 4P Team audio bursts.
        if (audio_.count < FrameAudio::capacity) {
            audio_.events[audio_.count++] = cue;
        }
        return true;
    }

public:
    StepScope(const StepScope&) = delete;
    StepScope& operator=(const StepScope&) = delete;

    StepScope(bridge::MutableImage image, FrameAudio& audio, LogicalAudioState& clock,
              const AudioDurations& table, Word frame, bool silent, bool speculative) noexcept
        : audio_(audio), clock_(clock), table_(table), silent_(silent), speculative_(speculative) {
        if (active_ || !image.view().valid() || frame != clock.tick || !table.digest() ||
            table.digest() != clock.durationDigest || frame == UINT32_MAX) {
            audio.overflow = true;
            return;
        }
        image_ = image.data;
        std::memcpy(outer_, image_ + kBitmap, kSounds);
        std::memcpy(history_, image_ + kSoundHistory, kSounds);
        std::memcpy(image_ + kBitmap, clock.pending, kSounds);
        std::memcpy(image_ + kSoundHistory, clock.history, kSounds);
        active_ = this;
        onlineAudioClock = long(GetCurrentThreadId());
    }

    ~StepScope() {
        if (!image_) {
            return;
        }
        std::memcpy(image_ + kBitmap, outer_, kSounds);
        std::memcpy(image_ + kSoundHistory, history_, kSounds);
        onlineAudioClock = 0;
        active_ = nullptr;
    }

    bool valid() const noexcept {
        return image_ != nullptr;
    }

    static bool active() noexcept {
        return active_ != nullptr;
    }

    static bool silent() noexcept {
        return active_ && active_->silent_;
    }

    static bool speculative() noexcept {
        return active_ && active_->speculative_;
    }

    static bool capture(const Cue& cue) noexcept {
        if (!active_) {
            return false;
        }
        active_->record(cue);
        return true; // consume even on error, never fall through to DirectSound
    }

    static void stopGroup(Word body, Word site) noexcept {
        if (active_) {
            capture({CueKind::GroupStop, body < 4 ? voiceBase(body) : UINT32_MAX, site,
                     active_->ordinal_++});
        }
    }

    static bool queryIf33(Word base, Word soundId) noexcept {
        if (!active_) {
            return false;
        }
        if (!voiceGroup(base) || (soundId >= kVoiceWidth && soundId != 255)) {
            active_->audio_.overflow = true;
            return false;
        }
        return active_->clock_.queryIf33(base, soundId);
    }

    void holdRequests() noexcept {
        if (!image_) {
            return;
        }
        // 07A370 can warm up a round even if 07A739 subsequently waits for input.
        // The first accepted tick will consume those bitmap requests once.
        std::memcpy(clock_.pending, image_ + kBitmap, kSounds);
        audio_.begin();
    }

    bool finish(RoundCall round = {}) noexcept {
        if (!image_ || finished_ || audio_.overflow) {
            return false;
        }
        static_assert(kSounds % 4 == 0);
        const Byte* requests = image_ + kBitmap;
        bool any = false;
        for (Word base = 0; base < kSounds; base += 4) {
            if (!mbaa::load<Word>(requests, base)) {
                continue;
            }
            for (Word i = base; i < base + 4; ++i) {
                if (requests[i] != 1) {
                    continue;
                }
                any = true; // 12196F also counts a request for an absent slot.
                const auto& clip = table_[i];
                if (!clip.ticks && !clip.untimed) {
                    continue;
                }
                Cue cue{clip.kind, i, UINT32_MAX, 0};
                if (announcerSlot(i)) {
                    cue.round = round;
                }
                // Untimed clips enter the same commit ledger, never the IF33 clock.
                if (clip.untimed) {
                    audio_.add(cue);
                } else if (!record(cue)) {
                    return false;
                }
            }
        }
        if (any) {
            std::memcpy(clock_.history, requests, kSounds);
        }
        std::memset(clock_.pending, 0, kSounds);
        finished_ = true;
        clock_.advance();
        return true;
    }
};

// --- Pinned Stock Audio Duration Tables ---

// Pinned Steam timing metadata only. 0004.p charaselect File1/File2 -> 0002.p
// data/*_selist.txt -> 0005.p se/battle_se, normal_se/se%03d for the common bank.
// Values are ceil(60 * PCM frames / sample rate), or the final Vorbis granule
// at the stream rate. A zero has no stock timing. Private intro additions and
// G666 use the project's fixed fff8bfab8109ecf8a6fe metadata. Never consult
// the installed overrides or a device to decide a gameplay branch.
namespace stock_audio {
struct Bank {
    Byte cid;
    bool partner;
    std::uint16_t ticks[kVoiceWidth];
};
struct IntroClip {
    Byte cid, slot;
    std::uint16_t ticks;
};
// clang-format off
inline constexpr std::uint16_t normal[] = {
        21,34,49,23,24,38,44,35,29,66,24,20,28,61,71,91,45,44,0,0,10,24,9,89,47,
        76,20,6,27,8,87,53,49,33,48,66,121,47,49,32,7,7,24,24,17,22,0,0,0,0,
        53,76,81,0,0,0,0,0,0,0,24,0,0,0,0,0,0,0,0,0,25,
};
inline constexpr Bank banks[] = {
    {0, false, { // sion
        9,10,14,33,16,18,32,26,34,14,46,25,41,75,40,19,11,22,18,33,42,16,25,53,25,
        11,25,42,10,32,12,32,11,87,137,57,92,0,0,42,35,0,17,43,30,28,34,28,102,95,
        92,104,46,9,30,10,77,31,34,12,45,35,22,22,9,36,23,27,29,29,28,54,36,31,102,
        32,114,65,47,119,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,96,86,
        120,72,37,0,0,75,0,0,0,0,0,0,0,43,41,70,43,30,22,0,32,42,0,116,0,
        0,30,74,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        67,69,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,46,20,38,27,0,0,0,0,0,32,0,0,0,0,46,0,0,0,0,30,24,50,43,41,
    }},
    {1, false, { // arc
        0,0,0,0,0,170,158,0,0,0,0,0,0,0,0,0,170,21,40,36,50,59,61,58,33,
        29,39,45,15,42,61,44,17,18,37,0,0,43,64,58,73,47,29,20,0,24,0,38,0,0,
        52,42,37,38,57,49,47,0,0,38,37,38,0,45,0,0,0,31,32,59,38,38,36,40,74,
        35,35,0,47,50,32,0,70,46,19,19,20,31,137,70,125,0,0,0,0,0,0,0,99,161,
        30,36,36,28,25,28,25,29,38,50,29,15,15,16,41,22,32,45,22,45,29,72,120,143,100,
        0,217,41,0,52,0,0,37,52,52,0,0,0,0,0,144,130,100,234,182,159,188,103,108,129,
        187,59,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        121,131,0,0,0,0,0,50,43,40,34,33,26,0,0,94,83,0,60,62,73,0,0,0,0,
        0,0,0,0,47,0,0,25,41,37,38,39,50,0,0,0,0,0,0,0,49,49,46,
    }},
    {2, false, { // ciel
        11,12,12,12,0,13,13,19,16,42,85,17,45,35,39,12,34,36,12,45,37,37,53,45,70,
        0,44,11,46,80,0,47,42,80,26,50,40,38,0,0,0,36,99,201,122,91,0,0,0,0,
        0,179,134,178,107,51,15,37,0,0,0,0,0,0,0,0,18,0,23,23,24,0,0,25,0,
        17,15,0,0,0,0,46,116,36,35,34,22,45,166,96,70,174,0,0,0,0,31,94,165,122,
        33,62,0,0,0,0,40,47,0,0,0,0,0,0,0,0,0,0,0,0,0,0,55,0,0,
        0,0,0,25,0,0,46,0,36,61,68,81,0,0,44,37,0,44,0,62,48,42,36,0,0,
        32,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        171,89,0,0,0,0,0,0,0,0,41,41,19,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,193,88,0,38,49,92,68,140,68,111,134,123,153,48,46,28,47,
    }},
    {3, false, { // akiha
        10,17,34,34,12,52,0,48,148,81,66,36,23,32,37,28,14,30,74,75,60,96,94,0,40,
        76,56,38,0,0,0,0,46,11,52,0,60,50,57,0,0,0,13,74,125,55,0,0,0,0,
        0,0,0,0,0,0,149,0,0,0,74,122,135,197,149,0,72,72,66,83,124,0,0,0,0,
        0,0,81,116,31,0,54,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,130,145,139,
        0,0,0,0,0,0,0,34,0,66,53,0,0,0,48,44,44,0,0,0,50,48,0,0,0,
        61,62,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,88,0,0,0,0,0,0,77,0,0,0,0,0,0,
        103,80,0,0,0,0,29,45,28,37,35,25,0,12,10,36,0,0,0,0,0,40,52,47,0,
        0,0,0,0,0,0,0,0,0,13,35,33,40,57,0,0,0,0,163,
    }},
    {4, false, { // hisui
        16,15,21,17,25,72,53,17,0,0,19,33,11,28,23,21,0,71,66,58,11,28,48,26,24,
        29,38,48,38,0,0,0,0,26,27,49,34,0,0,0,0,0,70,98,139,0,136,76,102,93,
        43,29,40,0,0,57,53,61,49,53,0,0,0,47,57,0,0,0,0,0,110,105,79,63,129,
        81,0,23,48,45,0,0,0,0,0,0,0,0,0,0,0,0,0,0,70,29,95,95,0,79,
        0,99,81,176,0,0,49,72,71,0,22,0,0,51,41,0,0,45,0,59,49,94,47,51,69,
        72,119,0,0,0,0,1036,55,91,0,0,0,14,0,11,10,36,52,57,34,55,0,18,17,31,
        16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        93,92,79,0,0,29,52,33,46,62,32,35,0,0,0,108,93,122,134,54,50,0,0,0,101,
        99,0,0,0,33,49,38,45,39,0,244,
    }},
    {4, true, { // kohaku
        15,14,11,43,20,59,21,0,0,0,17,54,40,29,14,37,50,0,17,13,33,24,78,81,92,
        88,0,22,50,51,0,0,0,18,0,51,70,54,75,25,53,0,0,46,0,0,86,82,0,66,
        52,26,0,78,2346,2675,1277,155,186,166,110,143,95,112,109,101,222,65,90,70,67,80,70,47,80,
        84,0,0,0,0,102,0,0,0,0,0,56,45,22,0,84,13,50,75,18,21,84,0,166,126,
        124,47,56,151,95,53,161,55,34,22,88,47,87,43,181,91,218,68,124,0,0,0,27,0,39,
        49,0,70,29,0,68,54,70,52,150,64,0,86,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        55,115,0,0,0,0,44,0,0,0,44,19,37,0,0,128,71,297,0,0,0,0,0,0,0,
        0,0,0,0,248,76,51,69,70,23,222,54,53,53,178,143,123,124,47,75,0,47,0,59,32,
    }},
    {5, false, { // hisui
        16,15,21,17,25,72,53,17,0,0,19,33,11,28,23,21,0,71,66,58,11,28,48,26,24,
        29,38,48,38,0,0,0,0,26,27,49,34,0,0,0,0,0,70,98,139,0,136,76,102,93,
        43,29,40,0,0,57,53,61,49,53,0,0,0,47,57,0,0,0,0,0,110,105,79,63,129,
        81,0,23,48,45,0,0,0,0,0,0,0,0,0,0,0,0,0,0,70,29,95,95,0,79,
        0,99,81,176,0,0,49,72,71,0,22,0,0,51,41,0,0,45,0,59,49,94,47,51,69,
        72,119,0,0,0,0,1036,55,91,0,0,0,14,0,11,10,36,52,57,34,55,0,18,17,31,
        16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        93,92,79,0,0,29,52,33,46,62,32,35,0,0,0,108,93,122,134,54,50,0,0,0,101,
        99,0,0,0,33,49,38,45,39,0,244,
    }},
    {6, false, { // kohaku
        15,14,11,43,20,59,21,0,0,0,17,54,40,29,14,37,50,0,17,13,33,24,78,81,92,
        88,0,22,50,51,0,0,0,18,0,51,70,54,75,25,53,0,0,46,0,0,86,82,0,66,
        52,26,0,78,2346,2675,1277,155,186,166,110,143,95,112,109,101,222,65,90,70,67,80,70,47,80,
        84,0,0,0,0,102,0,0,0,0,0,56,45,22,0,84,13,50,75,18,21,84,0,166,126,
        124,47,56,151,95,53,161,55,34,22,88,47,87,43,181,91,218,68,124,0,0,0,27,0,39,
        49,0,70,29,0,68,54,70,52,150,64,0,86,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        55,115,0,0,0,0,44,0,0,0,44,19,37,0,0,128,71,297,0,0,0,0,0,0,0,
        0,0,0,0,248,76,51,69,70,23,222,54,53,53,178,143,123,124,47,75,0,47,0,59,32,
    }},
    {7, false, { // shiki
        11,117,55,166,20,0,0,0,0,0,0,0,0,0,0,126,101,25,26,19,31,0,38,33,19,
        10,0,0,0,24,0,0,0,0,0,0,42,36,42,21,11,34,20,24,0,0,12,0,0,0,
        32,23,25,33,28,32,0,21,51,0,18,191,10,40,0,0,0,0,0,24,27,41,22,0,0,
        35,0,50,0,24,178,38,0,0,0,0,0,0,0,0,34,31,0,72,120,240,259,0,52,180,
        14,26,9,23,22,27,21,51,34,18,13,11,16,25,16,28,22,20,15,24,25,32,15,17,34,
        0,0,0,0,57,40,21,0,0,0,80,136,142,148,99,108,69,56,171,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        97,0,0,0,0,0,0,0,0,0,18,22,28,0,0,82,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,29,21,0,99,132,0,0,88,57,126,150,28,32,31,38,47,
    }},
    {8, false, { // miyako
        14,29,15,12,0,0,44,36,31,52,48,75,130,29,58,56,67,20,26,14,0,37,35,18,31,
        42,0,0,71,67,79,57,71,51,26,52,56,57,0,0,0,0,0,13,36,42,37,0,37,0,
        90,0,135,0,162,0,62,0,0,0,0,0,0,0,62,0,51,0,0,0,122,130,45,0,56,
        42,28,47,0,36,39,0,0,0,0,0,0,0,10,0,0,0,0,0,72,91,72,11,66,136,
        0,17,23,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,22,28,0,0,0,
        0,67,46,67,57,0,0,0,0,0,76,0,0,0,47,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,85,0,0,0,175,113,0,0,0,44,37,43,0,0,87,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,42,37,36,0,0,0,0,44,112,130,278,106,165,107,46,48,56,71,
    }},
    {9, false, { // warakia
        12,88,75,71,55,55,19,0,17,21,15,30,0,0,0,43,59,71,0,0,0,62,62,52,57,
        58,45,65,30,0,100,102,33,108,110,81,99,92,138,77,115,55,38,37,37,72,0,162,0,0,
        17,35,0,0,0,0,0,62,66,65,0,161,0,0,44,55,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,53,0,0,285,158,0,0,0,0,0,0,0,0,0,96,265,88,0,46,76,
        0,92,99,119,99,138,0,72,54,0,66,49,102,0,0,47,20,57,79,0,0,0,101,95,60,
        71,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,70,
        32,160,37,144,37,123,104,0,0,0,45,19,36,0,0,146,0,0,0,0,0,0,0,0,0,
        0,0,0,0,62,35,58,75,57,102,
    }},
    {10, false, { // nero
        147,82,125,166,0,87,223,171,42,39,114,40,23,60,43,0,0,0,53,75,64,70,55,41,0,
        0,66,0,44,22,60,0,0,0,87,71,0,0,223,0,0,32,34,51,63,136,0,0,60,114,
        192,192,165,0,0,0,0,0,0,0,12,30,15,40,23,59,61,16,15,19,11,24,28,80,25,
        41,0,0,0,0,0,0,0,0,0,0,206,115,181,72,120,244,103,110,106,57,15,0,92,65,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        37,125,0,0,0,0,0,0,0,0,40,63,0,0,0,88,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,47,44,23,60,40,0,0,0,67,89,76,161,42,71,145,126,131,93,
    }},
    {11, false, { // v_sion
        209,209,200,181,0,0,0,120,136,94,155,147,30,14,34,0,0,22,0,0,0,0,0,0,0,
        0,49,73,35,26,24,0,33,29,29,18,23,48,0,0,0,0,74,46,0,0,0,0,42,20,
        24,89,28,0,32,0,0,0,83,0,0,0,129,121,34,25,23,21,14,34,14,34,31,37,16,
        10,23,30,25,44,23,53,0,0,0,0,0,0,0,0,0,0,0,0,0,480,75,0,51,117,
        181,70,17,22,31,0,0,0,45,0,0,32,0,67,30,28,30,32,80,28,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,475,0,0,0,0,0,0,26,51,0,0,0,124,78,0,0,0,0,0,0,0,0,
        0,0,77,0,0,0,0,0,0,0,0,0,77,17,24,42,10,12,0,0,0,30,44,34,61,
    }},
    {12, false, { // warc
        0,189,93,235,0,0,0,43,82,55,311,23,19,70,0,19,32,94,23,19,0,0,0,0,49,
        68,69,22,61,53,28,52,44,0,0,0,37,51,65,54,0,0,56,71,37,51,65,0,68,94,
        74,64,49,70,31,115,50,115,48,75,123,96,280,0,0,45,14,37,30,36,25,45,27,33,18,
        16,23,30,103,52,28,0,0,0,0,0,0,0,0,0,0,0,181,0,244,100,217,0,71,165,
        157,0,0,0,0,0,0,0,0,80,0,0,0,0,38,73,0,0,0,0,86,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        96,0,0,0,0,0,0,0,35,21,53,58,0,0,0,128,121,0,0,0,0,0,0,0,0,
        0,0,0,25,29,47,37,67,70,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,164,
    }},
    {13, false, { // akaakiha
        71,124,157,149,120,0,129,74,66,70,187,33,50,48,54,24,27,13,33,9,13,0,0,0,38,
        49,25,53,25,36,34,61,55,52,23,0,33,61,36,129,0,0,0,53,33,34,36,104,35,66,
        56,97,41,52,72,18,67,212,145,181,0,34,12,32,13,33,39,15,42,47,23,10,11,17,38,
        14,53,56,0,0,244,72,181,143,0,0,0,0,0,0,0,0,0,0,0,0,0,0,247,130,
        71,60,60,0,0,0,0,0,0,0,0,0,0,0,0,52,0,0,0,0,0,0,0,0,0,
        47,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,67,0,0,
        47,39,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,134,95,0,0,0,
        0,212,0,0,0,0,0,0,0,0,52,0,0,0,0,130,87,0,0,0,0,0,0,0,0,
        0,0,0,13,36,52,61,55,54,0,135,120,72,
    }},
    {14, false, { // m_hisui
        0,137,0,0,53,52,56,69,190,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,67,54,136,111,11,47,181,91,64,89,0,156,140,0,0,0,0,144,198,57,
        54,53,66,0,0,0,0,0,64,62,69,55,0,0,39,114,0,0,88,111,0,0,0,0,0,
        48,71,112,64,0,90,91,124,124,122,122,146,111,36,72,244,38,103,83,0,96,0,0,120,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,42,53,0,0,0,78,0,105,0,0,101,0,
        99,73,101,123,99,0,113,67,89,111,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        181,34,0,0,0,166,247,0,0,0,44,49,51,0,0,68,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,46,58,62,100,114,78,0,0,0,0,0,0,50,168,157,166,
    }},
    {15, false, { // nanaya
        0,124,158,219,201,157,125,140,157,122,159,35,25,27,27,24,12,32,14,11,11,24,0,0,0,
        0,27,53,42,35,0,0,0,63,16,31,23,48,15,45,40,63,0,44,12,0,0,30,0,0,
        22,37,73,35,35,52,75,0,0,0,8,10,10,20,11,19,18,37,23,37,19,14,23,17,39,
        39,32,0,0,0,259,52,120,72,0,0,0,0,0,0,0,0,0,0,0,240,0,0,110,92,
        0,31,31,0,0,0,0,0,0,0,0,32,14,0,36,0,45,15,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,117,130,0,0,0,
        0,57,64,0,63,0,0,0,0,0,28,0,0,0,0,60,0,0,0,0,0,0,0,0,0,
        0,0,0,16,23,31,32,48,63,0,0,0,0,0,0,125,389,209,0,0,39,168,191,47,72,
    }},
    {16, false, { // g_akiha
        165,106,170,125,173,193,99,155,117,135,48,34,56,78,175,252,132,171,30,39,52,52,53,51,56,
        63,58,58,78,107,84,42,60,82,72,84,86,81,60,99,103,153,244,130,143,91,0,0,0,0,
        109,0,0,0,0,72,0,0,0,0,65,0,0,0,0,85,80,0,0,0,174,145,
    }},
    {17, false, { // satsuki
        0,0,0,0,0,159,154,154,0,182,196,92,0,0,28,15,31,21,0,30,49,16,22,0,0,
        0,0,60,37,15,40,29,39,44,0,35,0,55,19,67,37,0,28,36,48,67,0,0,0,29,
        0,47,67,21,53,62,83,58,0,0,122,61,73,133,49,81,0,0,0,0,15,29,28,24,16,
        31,27,41,30,17,15,0,25,27,31,21,0,0,0,0,0,0,0,0,0,120,0,648,0,116,
        181,0,0,35,0,0,0,67,73,35,17,52,69,0,0,0,0,0,0,0,0,0,49,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        115,114,0,0,0,0,108,0,28,48,48,32,38,23,0,93,0,0,0,42,37,37,67,0,54,
        30,147,92,0,0,170,133,150,227,0,0,0,13,37,55,19,65,0,48,40,0,52,48,65,85,
    }},
    {18, false, { // len
        0,35,11,18,0,0,19,43,0,103,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,42,35,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,93,62,49,130,480,50,33,
    }},
    {19, false, { // p_ciel
        60,125,115,103,131,174,158,101,92,75,95,148,88,83,95,91,108,98,18,18,22,23,31,19,39,
        26,25,41,57,32,47,23,52,46,25,18,49,49,26,46,35,22,23,46,54,77,22,41,49,35,
        47,16,37,50,31,44,57,0,0,34,47,58,71,62,42,89,38,76,48,56,18,54,56,80,34,
        37,60,53,28,30,32,35,39,49,59,56,47,51,55,75,51,46,55,60,50,44,43,40,117,83,
        63,25,44,23,28,168,33,26,29,34,34,31,33,37,36,42,40,41,45,50,42,67,68,117,80,
        60,91,410,0,0,22,44,0,0,0,0,0,0,0,0,52,0,0,0,0,34,0,0,0,0,
        49,0,0,0,0,0,0,0,0,0,47,55,60,0,0,0,0,0,0,0,367,351,145,70,145,
        70,72,63,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,49,107,76,42,48,43,
    }},
    {20, false, { // neco
        0,107,121,91,217,144,123,31,27,45,61,0,0,21,26,42,45,46,42,0,35,92,91,126,142,
        0,0,0,0,0,130,88,69,217,11,91,100,0,0,0,47,90,75,48,48,41,71,17,78,79,
        67,101,75,156,81,72,56,69,81,0,103,75,31,95,37,67,110,60,59,61,72,20,27,70,233,
        51,39,0,65,29,63,0,0,0,0,0,0,0,0,0,0,0,0,0,0,100,0,0,0,158,
        224,154,0,0,0,0,0,0,0,0,149,225,0,0,0,0,0,0,34,41,38,68,72,75,59,
        50,72,143,119,64,64,72,76,51,62,0,0,161,0,0,273,0,0,0,0,0,0,0,0,0,
        119,119,0,0,0,61,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        191,
    }},
    {22, false, { // aoko
        0,141,145,65,208,115,137,28,46,10,26,0,9,12,0,0,0,47,38,50,63,66,63,54,0,
        0,11,0,0,31,51,64,0,0,0,0,75,44,17,12,25,30,73,120,46,84,68,0,32,37,
        0,221,0,0,28,19,0,0,0,0,35,39,39,45,67,44,24,22,30,10,11,15,0,0,0,
        0,0,0,0,0,181,72,91,244,120,0,0,0,0,0,0,0,0,0,0,0,0,0,148,176,
        0,9,9,11,11,12,28,145,103,363,90,0,0,0,0,0,0,0,0,0,0,0,0,24,29,
        0,0,0,0,0,0,0,0,36,26,41,65,0,0,0,0,0,0,0,0,0,14,54,62,70,
        0,0,0,0,0,0,0,0,0,0,52,60,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,147,74,0,0,0,
        78,32,41,80,45,56,19,19,19,43,131,96,100,115,0,104,81,107,0,0,19,45,24,63,51,
        43,68,0,0,0,0,0,0,0,0,37,40,41,39,35,50,65,
    }},
    {23, false, { // wlen
        0,144,77,150,103,103,0,0,0,0,0,0,0,60,48,74,63,0,41,22,0,66,0,0,0,
        0,0,0,75,43,0,60,43,56,0,100,113,83,0,52,38,18,20,13,14,0,48,0,20,16,
        37,53,54,111,50,76,23,46,48,35,54,47,35,62,48,45,54,40,48,38,38,30,64,56,0,
        99,27,35,31,144,46,95,113,0,180,71,107,0,71,65,50,174,93,0,0,648,0,50,33,162,
        126,71,102,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,26,20,0,0,0,0,0,0,0,0,
        129,70,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,56,67,57,68,59,32,41,88,58,30,39,64,0,61,46,67,47,0,22,28,41,46,41,22,
        55,58,59,82,44,0,61,57,0,0,30,33,58,67,75,61,0,27,46,47,49,43,58,0,51,
        0,62,0,50,48,81,64,36,68,62,58,39,134,88,0,51,42,33,130,63,148,110,136,
    }},
    {25, false, { // nechaos
        0,118,116,86,83,122,119,40,33,32,25,0,0,23,30,55,34,30,65,46,41,104,180,164,164,
        181,0,0,0,0,103,60,68,186,11,0,0,77,0,0,63,7,62,0,0,0,71,33,37,0,
        115,181,244,67,93,89,9,19,60,0,30,41,60,88,53,0,28,45,66,146,98,121,91,83,53,
        82,63,57,68,64,81,68,70,78,85,126,90,86,62,65,59,46,64,71,124,95,72,0,0,285,
        0,57,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,78,0,0,0,0,
        36,40,53,72,51,74,72,119,93,76,61,71,51,51,50,59,83,43,128,81,47,49,40,65,113,
        77,74,83,0,68,81,68,
    }},
    {27, false, { // g_chaos
        66,130,69,55,217,91,100,246,94,47,136,0,0,47,0,0,0,0,0,0,61,53,110,137,117,
        86,133,133,124,61,167,186,164,187,147,44,46,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,167,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,46,
    }},
    {28, false, { // kishima
        94,43,0,0,0,0,0,0,0,75,68,29,0,28,48,94,0,44,36,16,17,18,16,0,26,
        0,0,0,0,0,17,11,16,14,0,0,0,0,0,0,15,11,78,0,0,0,0,28,31,32,
        28,0,31,37,38,28,23,32,40,41,31,32,0,58,37,37,39,0,0,0,67,0,0,0,0,
        0,0,0,64,66,53,16,15,15,0,72,150,91,0,0,14,14,15,0,0,0,0,0,177,104,
        28,35,57,29,42,35,36,0,17,22,0,17,22,0,0,0,60,45,79,0,0,31,0,36,37,
        65,0,74,38,37,46,42,74,17,22,28,22,37,0,0,49,138,38,206,47,71,36,42,30,42,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,112,0,0,0,0,18,40,0,0,0,
        44,98,130,72,95,122,33,35,0,0,0,0,49,76,0,43,17,0,0,0,0,0,0,53,35,
    }},
    {29, false, { // s_akiha
        90,149,146,75,92,34,143,83,134,138,86,165,197,9,10,10,12,13,0,0,61,18,21,36,27,
        34,43,61,0,0,0,0,22,45,13,31,50,48,47,0,28,0,0,0,72,56,0,17,22,55,
        44,28,29,22,25,45,36,32,20,0,0,0,75,15,46,39,55,50,36,53,92,82,47,73,65,
        69,0,67,0,32,64,46,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,145,
        0,0,0,0,45,48,60,68,82,75,32,57,63,45,43,69,33,31,33,64,54,15,40,55,74,
        77,0,0,54,0,0,0,0,78,134,162,171,0,142,214,129,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,54,45,0,18,0,36,82,76,194,169,
        169,193,169,203,182,156,72,0,143,0,0,0,0,0,0,38,45,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,38,61,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,47,49,53,30,0,0,0,0,0,0,0,0,0,0,0,0,0,49,53,52,49,
    }},
    {30, false, { // ries
        119,111,117,84,93,164,73,153,185,148,143,0,207,0,0,12,11,14,19,13,14,35,44,27,41,
        47,19,36,61,0,0,47,0,0,0,0,62,68,49,35,35,0,31,34,30,68,111,0,38,33,
        33,37,66,64,67,27,48,49,11,33,72,38,36,21,9,32,34,62,54,0,0,0,0,12,12,
        32,13,0,19,66,85,75,63,112,141,72,78,0,0,0,0,37,57,35,63,65,55,0,242,111,
        37,60,42,36,36,0,0,76,0,0,0,0,53,47,39,0,0,90,0,0,38,94,42,0,0,
        69,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,118,96,0,0,0,
        0,112,0,0,0,36,293,42,114,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        396,174,259,181,98,143,0,69,89,0,80,0,93,56,81,139,49,107,138,42,48,43,31,46,37,
    }},
    {31, false, { // roa
        212,172,174,223,139,217,220,193,181,203,0,15,12,15,11,19,25,24,38,29,47,62,37,37,21,
        43,65,47,39,0,0,0,15,59,51,64,67,46,57,0,29,41,82,54,72,72,57,80,15,27,
        27,22,9,12,10,21,15,23,22,20,62,0,26,37,39,42,39,25,61,86,0,0,0,108,78,
        54,53,78,0,0,0,0,53,62,68,19,19,68,0,0,0,0,0,0,0,0,0,0,0,163,
        41,42,70,0,72,90,0,0,0,78,0,0,0,0,87,0,37,27,31,25,42,23,29,26,33,
        75,34,0,110,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,156,0,0,0,0,
        124,250,199,150,0,0,0,0,0,0,20,20,51,0,0,206,227,17,0,0,89,20,0,0,0,
        42,42,0,693,122,367,351,
    }},
    {32, false, { // hermes
        179,233,205,116,206,65,223,83,88,65,99,63,81,75,86,130,95,99,71,161,253,215,61,51,69,
        116,109,76,89,168,119,64,68,120,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,75,0,0,0,
        47,121,149,121,242,83,186,314,210,244,91,
    }},
    {33, false, { // ryougi
        120,65,92,101,181,188,199,219,209,62,57,106,102,139,91,18,99,13,14,17,29,23,34,22,31,
        41,52,16,50,52,66,35,15,17,32,36,39,38,34,31,45,40,38,46,48,39,32,16,13,11,
        25,38,16,33,17,0,0,111,12,32,19,13,58,49,19,59,90,28,35,48,0,43,29,38,48,
        87,10,15,33,85,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,121,111,
        0,0,0,0,0,19,0,19,0,0,0,27,0,0,0,0,0,0,0,0,11,12,15,0,0,
        12,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,36,49,26,23,36,43,0,16,36,39,0,44,42,35,0,27,28,28,24,
        29,28,31,23,126,93,31,54,66,40,11,30,18,29,44,34,27,57,58,76,59,64,65,38,54,
        54,32,101,67,64,111,90,185,173,0,0,0,0,0,0,0,0,0,0,134,259,97,120,314,50,
    }},
    {34, false, { // m_hisui_m
        142,130,143,122,114,29,35,52,157,152,130,132,194,195,225,155,173,216,175,231,183,208,118,34,44,
        35,35,43,45,51,67,0,136,111,11,47,181,0,64,89,78,89,96,51,51,72,77,54,54,48,
        49,72,69,60,69,45,33,0,50,50,52,43,0,0,37,44,59,66,92,80,63,48,84,65,77,
        75,53,68,59,0,64,63,89,84,93,102,126,126,36,72,244,0,103,83,0,0,0,0,120,168,
        122,75,88,103,0,91,72,35,61,73,53,45,68,150,71,67,75,45,76,93,94,59,84,72,66,
        91,72,46,69,58,64,123,125,59,87,65,72,89,120,61,76,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,34,0,0,0,0,0,0,0,0,47,58,53,0,0,84,112,0,0,0,0,0,0,162,98,
        75,132,0,91,0,57,59,59,55,59,0,0,0,0,0,0,0,36,
    }},
    {34, true, { // neco_p
        0,107,121,91,217,144,123,31,27,45,61,0,0,21,26,42,45,0,42,0,35,92,0,126,142,
        162,192,99,123,117,130,88,69,217,11,91,100,0,0,0,47,90,75,48,48,41,71,17,78,79,
        67,101,75,156,81,72,56,69,81,0,103,75,31,95,37,67,110,60,59,61,72,20,27,70,233,
        51,39,0,65,29,63,0,0,0,0,0,0,0,0,0,0,0,0,0,0,100,0,0,0,158,
        0,154,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,34,41,38,68,72,75,59,
        50,72,143,119,0,0,0,0,51,0,0,0,161,0,0,0,54,45,58,148,98,79,0,0,0,
        0,0,0,0,0,61,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,191,0,0,0,0,
        131,0,67,91,84,56,55,91,128,86,67,54,46,62,
    }},
    {35, false, { // kohaku_m
        15,14,11,43,20,59,21,0,0,0,17,54,40,29,14,37,50,0,17,13,33,24,78,81,92,
        0,0,22,50,51,0,0,0,18,0,51,70,54,0,0,0,0,0,46,0,0,86,82,0,0,
        0,26,0,78,2346,2675,1277,155,186,166,110,143,0,0,0,0,222,0,0,70,67,80,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,56,0,22,0,84,13,50,75,18,21,84,0,166,126,
        124,47,56,151,95,53,0,55,34,22,0,47,87,0,181,91,218,68,0,0,0,0,27,0,39,
        49,0,70,29,0,68,54,0,0,0,0,0,86,0,0,107,135,121,161,154,96,100,110,132,204,
        219,131,148,138,155,53,64,82,72,76,123,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,55,115,0,0,0,
        173,99,137,119,172,188,47,0,0,0,44,19,37,0,0,128,71,297,0,0,0,0,0,0,0,
        0,57,80,96,0,0,51,69,70,23,0,54,53,53,0,0,0,0,47,75,0,47,0,59,32,
    }},
    {35, true, { // m_hisui_p
        0,137,0,0,53,52,56,69,190,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,67,54,136,111,0,47,181,91,64,89,0,0,0,0,0,0,0,0,0,0,
        0,53,66,0,0,0,0,0,64,62,69,0,0,0,39,0,0,0,88,111,0,0,0,0,0,
        48,71,112,64,0,90,91,0,0,0,0,146,111,36,72,0,38,103,0,0,96,0,0,120,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,42,53,0,0,0,78,0,105,0,0,0,0,
        99,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        181,34,0,0,0,0,0,0,0,0,44,49,51,0,0,68,136,100,159,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,50,
    }},
    {51, false, { // p_arc
        172,226,169,196,169,184,199,160,90,227,129,190,187,199,244,286,145,24,16,16,28,39,28,34,43,
        54,46,52,56,67,78,52,13,41,49,57,74,29,30,31,34,33,46,55,42,55,76,59,84,83,
        66,28,55,71,48,72,35,20,31,27,26,32,35,75,0,28,44,37,74,63,89,102,53,97,83,
        80,66,73,66,61,98,33,53,61,59,61,57,59,57,63,34,76,0,0,0,0,0,0,0,0,
        237,0,0,0,0,0,0,0,0,0,72,0,0,0,0,29,29,0,0,0,93,72,0,143,0,
        0,0,0,0,0,100,217,0,0,0,0,0,0,0,0,29,39,0,0,0,70,0,0,0,0,
        166,194,176,222,169,187,0,0,0,0,59,57,0,0,0,61,59,0,0,0,37,43,0,0,0,
        87,0,0,0,0,0,0,0,0,0,0,0,0,0,0,37,40,47,61,46,41,50,48,42,51,
        58,45,44,44,50,50,53,53,47,43,40,49,41,46,45,69,57,165,61,84,82,24,59,70,65,
        106,65,87,107,98,292,63,167,168,120,137,56,62,183,203,190,145,120,0,0,145,143,120,648,29,
    }},
};
inline constexpr IntroClip intros[] = {
    {1, 46, 249},
    {1, 248, 211},
    {2, 48, 136},
    {2, 49, 118},
    {3, 52, 80},
    {3, 248, 67},
    {5, 248, 141},
    {6, 225, 156},
    {6, 226, 169},
    {7, 236, 91},
    {7, 237, 78},
    {7, 248, 177},
    {7, 249, 150},
    {8, 41, 69},
    {13, 248, 190},
    {14, 45, 201},
    {14, 46, 216},
    {16, 95, 179},
    {34, 222, 150},
};
// clang-format on
} // namespace stock_audio

inline bool AudioDurations::loadStock(const bridge::MatchSetup& match) noexcept {
    const stock_audio::Bank* groups[4]{};
    const Word activeSlots = bridge::activeSlotCount(match);
    for (Word body = 0; body < 4; ++body) {
        const bool partner = match.mode == bridge::Mode::Duel && body >= 2;
        if (!partner && body >= activeSlots) {
            continue;
        }
        const Word slot = partner ? body - 2 : body;
        const auto cid = match.seats[bridge::seatForSlot(match.mode, slot)].cid;
        for (const auto& bank : stock_audio::banks) {
            if (cid == bank.cid && partner == bank.partner) {
                groups[body] = &bank;
                break;
            }
        }
        if (!partner && !groups[body]) {
            return false;
        }
    }
    std::uint16_t introTicks[2][kVoiceWidth]{};
    if (match.intro.subSeed) {
        for (const auto& extra : stock_audio::intros) {
            if (static_cast<Word>(extra.slot) >= kVoiceWidth) {
                continue;
            }
            for (Word body = 0; body < 2; ++body) {
                if (groups[body] && groups[body]->cid == extra.cid &&
                    !introTicks[body][extra.slot]) {
                    introTicks[body][extra.slot] = extra.ticks;
                }
            }
        }
    }
    return load([&](Word id, ClipSource& source) noexcept {
        Word ticks = 0;
        if (voiceSlot(id)) {
            const Word body = (id - kFirstVoice) / kVoiceWidth;
            const Word slot = id - voiceBase(body);
            if (const auto* bank = groups[body]) {
                ticks = bank->ticks[slot];
                if (!ticks && body < 2) {
                    ticks = introTicks[body][slot];
                }
            }
        } else if (id < std::size(stock_audio::normal)) {
            ticks = stock_audio::normal[id];
        }
        // The table is already rounded to simulation frames. Unmapped cues
        // still enter the presentation ledger, including local announcers.
        source.samples = ticks;
        source.rate = ticks ? 60 : 0;
        source.untimed = !ticks;
        return true;
    });
}
} // namespace netplay::rollback
