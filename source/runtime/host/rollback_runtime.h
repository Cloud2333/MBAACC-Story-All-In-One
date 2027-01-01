#pragma once
// Rollback host ports: fighter root pinning, DirectSound audio sink, extension transfer, and telemetry.
#include "../modes/netplay/pinned_objects.h"
#include "../modes/netplay/match_runtime.h"
#include "../modes/prebattle/round.h"
#include "../modes/voice/hotload.h"
#include <dsound.h>

namespace rollback_host {
using namespace netplay::rollback;
namespace bridge = netplay::bridge;
using Buffer = IDirectSoundBuffer;

// --- Loader Observation & DirectSound Playback Sink ---

inline PinnedObjects registry;
inline PinnedObjects::FighterRoot loaded[4]{};
inline Hash resources{}, roundGeneration{}, pinnedGeneration{};
inline Word stage{}, charTable{};
inline void pinPlayback() noexcept;

inline void observeLoad() noexcept {
    const bool onlineBattle = online().ownsBattle();
    if (!gameImage || (!diagnostic && !onlineBattle) || !bridge::detail::isolated(gameImage)) {
        return;
    }
    // Clear stale trail pointers left by any earlier match (MBAA 073745 only zeroes 0x1C0808).
    mbaa::store<Word>(gameImage, 0x1C0808, 0);
    std::memset(gameImage + 0x1C0810, 0, 480u * 0x20u);
    ++resources;
    for (Word i = 0; i < 4; ++i) {
        const auto* slot = gameImage + bridge::fighters + i * bridge::fighterStride;
        loaded[i] = PinnedObjects::FighterRoot::read(slot);
    }
    if (onlineBattle) {
        online().battle().observePorts(g_teamSlotPort);
        pinPlayback(); // Joined loader, before Delay or the confirmed intro can start.
    }
}

// Stock 066C60: object+04 -> vector of IDirectSoundBuffer*, +10 count,
// +14 pan, +18 gain, +1C flags. Both 066C60 and 066CC0 use buffers[0],
// even for a bank with duplicates. Never enter the native Sleep/retry path.
struct Sink {
    struct Channel {
        void* object{};
        Buffer* buffer{};
        int pan{};
        Word flags{};
    };
    Channel clips[kAudioSlots]{};
    RoundVoicePlayer announcer;
    Word plays{}, failures{}, untimed{}, failedSlot{}, pinned{};
    Word clear() noexcept {
        Word released = 0;
        for (auto& clip : clips) {
            if (clip.buffer) {
                clip.buffer->Release();
                ++released;
            }
            clip = {};
        }
        announcer = {};
        plays = failures = untimed = failedSlot = pinned = 0;
        return released;
    }
    bool load(Word i, ClipSource& clip, bool playbackOnly = false) noexcept {
        // An unreadable host descriptor cannot safely be retained.
        __try {
            return readChannel(i, clip, playbackOnly);
        } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                     : EXCEPTION_CONTINUE_SEARCH) {
            clip = {};
            ++failures;
            failedSlot = i;
            return true;
        }
    }
    static bool readTiming(Buffer& buffer, ClipSource& clip) noexcept {
        DSBCAPS caps{};
        WAVEFORMATEX format{};
        if (!clip.readPcm(buffer, caps, format)) {
            return false;
        }
        if (caps.dwFlags & DSBCAPS_CTRLFREQUENCY) {
            DWORD frequency{};
            if (FAILED(buffer.GetFrequency(&frequency))) {
                return false;
            }
            // DirectSound reports playback Hz. ORIGINAL keeps the PCM rate.
            if (frequency != DSBFREQUENCY_ORIGINAL) {
                if (frequency < DSBFREQUENCY_MIN || frequency > DSBFREQUENCY_MAX) {
                    return false;
                }
                clip.rate = frequency;
            }
        }
        return clip.samples * 60 <= Hash(UINT32_MAX - 1) * clip.rate;
    }
    bool readChannel(Word i, ClipSource& clip, bool playbackOnly) noexcept {
        if (i >= kAudioSlots || (i >= kSounds && i - kSounds >= system_voice::combined.size())) {
            return false;
        }
        void* object =
            i < kSounds ? system_voice::sound(i) : system_voice::combined[i - kSounds].get();
        if (!object) {
            return true;
        }
        const auto count = mbaa::load<Word>(object, 0x10);
        auto** buffers = mbaa::load<Buffer**>(object, 4);
        if (!buffers || !count || count > 64 || !buffers[0]) {
            ++failures;
            failedSlot = i;
            return true;
        }
        auto* buffer = buffers[0];
        const auto flags = mbaa::load<Word>(object, 0x1c);
        if (playbackOnly) {
            // The native object is just a sink. Its format, loop flag and
            // playback frequency must never enter the online duration table.
            clip.untimed = true;
        } else if (readTiming(*buffer, clip)) {
            clip.loop = (flags & DSBPLAY_LOOPING) != 0;
        } else {
            clip = {};
            clip.untimed = true;
            ++untimed;
        }
        if (i >= kSounds) {
            clip.kind = CueKind::Announcer;
        }
        const auto pan = mbaa::load<int>(object, 0x14);
        buffer->AddRef();
        ++pinned;
        if (clips[i].buffer) {
            clips[i].buffer->Release();
            if (pinned) {
                --pinned;
            }
        }
        clips[i] = {object, buffer, pan, flags};
        return true;
    }
    bool start(Word slot, int gain) noexcept {
        if (slot >= kAudioSlots) {
            return false;
        }
        auto& c = clips[slot];
        auto* buffer = c.buffer;
        if (!buffer) {
            return false;
        }
        if (FAILED(buffer->Stop()) || FAILED(buffer->SetCurrentPosition(0))) {
            ++failures;
            failedSlot = slot;
            return false;
        }
        buffer->SetVolume(gain);
        buffer->SetPan(c.pan);
        if (FAILED(buffer->Play(0, 0, c.flags))) {
            ++failures;
            failedSlot = slot;
            return false;
        }
        ++plays;
        return true;
    }
    bool tryCombined(const RoundCall& call) noexcept {
        if (!call.number || call.number > system_voice::roundCount) {
            return false;
        }
        return start(kSounds + call.number - 1, call.gain);
    }
    void stock(const Cue& cue) noexcept {
        if (cue.kind == CueKind::GroupStop) {
            if (!voiceGroup(cue.id)) {
                return;
            }
            for (Word i = cue.id; i < cue.id + kVoiceWidth; ++i) {
                if (clips[i].buffer) {
                    clips[i].buffer->Stop();
                }
            }
        } else if (cue.kind == CueKind::Volume) {
            if (i18n::global<void*>(system_voice::soundDevice)) {
                i18n::host<void(__fastcall*)(int)>(0x121880)(cue.volume);
            }
        } else if (cue.kind == CueKind::Stop) {
            if (cue.id < kAudioSlots && clips[cue.id].buffer) {
                clips[cue.id].buffer->Stop();
            }
        } else if (cue.id < kSounds) {
            void* obj = clips[cue.id].object;
            if (obj && obj == system_voice::sound(cue.id)) {
                const auto gain =
                    cue.kind == CueKind::Announcer ? cue.round.gain : mbaa::load<int>(obj, 0x18);
                start(cue.id, gain);
            }
        }
    }
};
inline Sink sink;

// --- Audio Playback & Extension State Transfer ---

inline void pinPlayback() noexcept {
    sink.clear();
    if (i18n::global<void*>(system_voice::soundDevice)) {
        for (Word i = 0; i < kSounds + system_voice::roundCount; ++i) {
            ClipSource ignored{};
            sink.load(i, ignored, true);
        }
    }
}

inline void play(const Cue* cues, Word count) noexcept {
    for (Word i = 0; i < count; ++i) {
        const auto& cue = cues[i];
        if (cue.kind == CueKind::Announcer) {
            sink.announcer.play(sink, cue);
        } else {
            sink.stock(cue);
        }
    }
}
inline RoundCall round(Word generation) noexcept {
    auto* prefix = sink.clips[75].object;
    const auto gain = prefix && prefix == system_voice::sound(75) ? mbaa::load<int>(prefix, 0x18) : 0;
    return RoundCall::capture(generation, gain, i18n::global<int>(0x1B4DD4),
                              i18n::global<int>(0x1B4DD0) != 0, i18n::global<int>(0x3B4BBC) != 0,
                              i18n::global<int>(0x3B4BAC) != 0, i18n::global<float>(0x3B4DB0),
                              !system_voice::suspended && !system_voice::requiresStock());
}
inline bool transfer(Extensions& state, bool restoring) noexcept {
    if (!restoring) {
        state.tag = {};
        state.team = {};
        state.intro = {};
    }
    if (g_tagBattleFlag) {
        state.tag.transfer(g_tag, restoring);
    }
    if (g_teamCircuit) {
        state.team.transfer(g_team, g_teamFrozenMask, g_teamSlotPort, restoring);
    }
    const bridge::MutableImage image{gameImage, bridge::imageSize};
    return state.intro.transfer(g_prebattle, g_introMatch, intro::cross.clock, g_introHot,
                                restoring) &&
           state.intro.transferEvents(image, intro::events, restoring);
}
// --- Rollback Pinning, Stability & Telemetry ---

inline bool cpuStable() noexcept {
    const auto* p = gameImage;
    if (!p) {
        return false;
    }
    // PinnedObjects holds only CPU .ha6 tables (zero GPU/D3D9 pointers), so D3D Reset is safe.
    return resources && resources == pinnedGeneration && !g_introHot && !intro::cross.generation &&
           !g_introLoading.load() && stage == readWord(p + 0x3B6228) &&
           charTable == readWord(p + 0x1c5144);
}
inline bool stable() noexcept {
    return !deviceLost && cpuStable();
}
inline const char* pin(Binding& b, AudioDurations& table) noexcept {
    if (!gameImage || !resources || !bridge::detail::isolated(gameImage)) {
        return "no_joined_loader";
    }
    if (deviceLost) {
        return "device_lost";
    }
    stage = readWord(gameImage + 0x3B6228);
    charTable = readWord(gameImage + 0x1c5144);

    b.resources = pinnedGeneration = resources;
    b.roundGeneration = ++roundGeneration;
    if (!registry.build(b, loaded)) {
        return registry.lastFail();
    }
    b.teamState = g_teamCircuit != 0;
    b.tagState = g_tagBattleFlag != 0;
    if (auto& coord = online(); coord.ownsBattle()) {
        return table.loadStock(coord.battle().setup()) ? nullptr : "invalid_audio_table";
    }
    // The offline sound diagnostic also inspects the installed PCM buffers.
    sink.clear();
    const bool sound = i18n::global<void*>(system_voice::soundDevice) != nullptr;
    const auto load = [sound](Word i, ClipSource& clip) { return !sound || sink.load(i, clip); };
    return table.load(load, system_voice::roundCount) ? nullptr : "invalid_audio_table";
}
inline void summary(const Driver& driver, const char* why, bridge::Exit exit) noexcept {
    const auto& hud = driver.telemetry();
    const auto& audio = driver.audioStats();
    const auto& diff = driver.desync();
    const auto cr = [&](ConfirmReason r) noexcept {
        return hud.confirmReasons[static_cast<std::size_t>(r)];
    };
    netplay::coordinator_detail::appendTelemetryf(
        modDirectory,
        "{\"mode\":\"%s\",\"ping_ms\":%u,\"jitter_ms\":%u,\"delay\":%u,"
        "\"rollback_count\":%u,\"max_depth\":%u,\"frames\":%u,\"exit\":%u,"
        "\"elapsed_ms\":%llu,\"ticks\":%u,\"confirm_waits\":%u,\"depth_waits\":%u,"
        "\"pace_waits\":%u,\"vetoes\":%u,\"skips\":%u,\"replays\":%u,"
        "\"catchups\":%u,\"open_steps\":%u,\"confirmed_steps\":%u,\"backlog_waits\":%u,"
        "\"confirm_by\":{\"inactive\":%u,\"round\":%u,\"scene\":%u,\"phase\":%u,"
        "\"end\":%u,\"pause\":%u,\"tag\":%u,\"ko\":%u,\"obj\":%u,\"fence\":%u},"
        "\"pump_us\":%llu,\"simulation_us\":%llu,\"slow_pumps\":%u,\"slow_simulations\":%u,"
        "\"fallback\":\"%s\",\"audio\":{\"confirmed\":%u,\"early\":%u,\"suppressed\":%u,"
        "\"incorrect\":%u,\"played\":%u,\"failed\":%u,\"untimed\":%u,\"last_slot\":%u},"
        "\"fault\":%u,\"stop\":%u,\"peer\":%u,\"desync_frame\":%u,"
        "\"local\":\"%016llx\",\"remote\":\"%016llx\"}\n",
        hud.syncMode == SyncMode::Rollback ? "rollback" : "delay", hud.pingMs, hud.jitterMs,
        hud.inputDelay, hud.rollbackCount, hud.peakDepth, driver.confirmedEnd(), unsigned(exit),
        hud.elapsedMs, hud.outerTicks, hud.confirmWaits, hud.depthWaits, hud.paceWaits,
        hud.vetoes, hud.skips, hud.replays,
        hud.catchups, hud.openSteps, hud.confirmedSteps, hud.backlogWaits,
        cr(ConfirmReason::Inactive), cr(ConfirmReason::RoundChange),
        cr(ConfirmReason::SceneFlags), cr(ConfirmReason::BattlePhase),
        cr(ConfirmReason::RoundEnd), cr(ConfirmReason::PauseTimer), cr(ConfirmReason::TagSwap),
        cr(ConfirmReason::FighterKo), cr(ConfirmReason::TransitionObj),
        cr(ConfirmReason::Fence),
        hud.pumpUs, hud.simulationUs, hud.slowPumps, hud.slowSimulations,
        why ? why : "", audio.confirmed, audio.immediate, audio.suppressed, audio.incorrect,
        sink.plays, sink.failures, sink.untimed, sink.failedSlot, unsigned(driver.fault()),
        unsigned(driver.stopReason()), unsigned(driver.failedSeat()), diff.frame,
        diff.localDigest, diff.remoteDigest);
    sink.clear();
}
inline void clearAudio() noexcept {
    sink.clear();
}
inline Ports ports() noexcept {
    return {pin, transfer, stable, round, play, summary, clearAudio, cpuStable};
}
} // namespace rollback_host
