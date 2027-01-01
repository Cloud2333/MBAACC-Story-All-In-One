#pragma once
// Drama CD & Radio playback state, native Pause menu bridge, input routing, stage & presentation.
#include "../session.h"
#include "catalog.h"
#include "../vn/preview.h"

inline namespace mbaacc {
// --- Playback State & Audio Clock ---

enum class DramaButton { None, Previous, Next, Replay, Resume, Exit };

struct DramaInput {
    int direction = 0, button = 0;
    unsigned side = 0;
    bool held = false;
};

struct DramaState {
    int requested = -1;
    int playing = -1;
    bool waitForRelease = false;
    bool returnToStory = false;
    DramaButton button = DramaButton::None;
    wchar_t audioPath[MAX_PATH]{};
    const i18n::FileRecord* audioRecord = nullptr;
    drama::Presentation* presentation = nullptr;
    int stage = drama::NoStage;
    int stageSubmitted = drama::NoStage;
    bool stageLoading = false;
    bool stageOwned = false;
    DWORD previousStage = 0;
    BgmCursor clock;
    ULONGLONG sampleAt = 0;
    bool paused = false;
    bool sampleReady = false;
    bool samplePlaying = false;
    unsigned previousKeys = 0;
    bool suppress2pStartOnEnter = false;
    bool focused = false;

    void resetPlayback() noexcept {
        paused = sampleReady = samplePlaying = false;
        requested = playing = -1;
        button = DramaButton::None;
        waitForRelease = false;
        previousKeys = 0;
        suppress2pStartOnEnter = false;
        audioRecord = nullptr;
        audioPath[0] = L'\0';
        clock = {};
        sampleAt = 0;
    }
} g_drama;

bool sampleDramaAudio() {
    const auto previous = g_drama.clock.playedBytes;
    const bool playing = g_drama.clock.sample();
    if (playing && previous != g_drama.clock.playedBytes) {
        g_drama.sampleAt = GetTickCount64();
    }
    return playing;
}

// --- Native Pause Menu Bridge ---

// Isolated instance of the game's PAUSE_MENU (0x4A46D0). Do not enter
// the battle dispatcher: there are no live fighters in the Drama CD menu.
struct DramaPauseMenu {
    BYTE* menu = nullptr;
    BYTE** items = nullptr;
    BYTE** savedEnd = nullptr;
    bool returning = false;

    template <class T> static T& at(BYTE* p, unsigned offset) {
        return mbaa::ref<T>(p, offset);
    }

    template <class Result, class... Args> Result invoke(unsigned method, Args... args) const {
        auto* vtable = at<BYTE*>(menu, 0);
        return at<Result(__thiscall*)(void*, Args...)>(vtable, method)(menu, args...);
    }

    bool open(unsigned side) {
        dispose();
        auto* storage = mbaaNew(0xCC);
        if (!storage) {
            return false;
        }
        menu = reinterpret_cast<BYTE*(__thiscall*)(void*)>(gameImage + kPauseConstructor)(storage);
        at<unsigned>(menu, 0x6C) = side;
        invoke<void>(0x1C); // the stock 1P / 2P heading
        auto** pages = at<BYTE**>(menu, 0x0C);
        auto* page = pages ? *pages : nullptr;
        if (!page) {
            dispose();
            return false;
        }
        auto* first = at<BYTE**>(page, 0x40);
        auto*& end = at<BYTE**>(page, 0x44);
        if (!first || !end || end < first || end - first < 2 || !first[0] || !end[-1]) {
            dispose();
            return false;
        }
        // The first and last entries are CONTINUE and RETURN_TITLE. A prior
        // network session must not change the destination of offline playback.
        if (at<DWORD>(gameImage, 0x3E9C4C) == 1) {
            mbaaStringAssign(end[-1] + 0x20,
                             i18n::readUnaligned<const char*>(gameImage + 0x0A39C6));
            mbaaStringAssign(end[-1] + 0x38, "RETURN_TITLE");
        }
        items = first;
        savedEnd = end;
        std::swap(first[1], end[-1]);
        end = first + 2;
        // Keep the native hint immediately below the two visible rows
        // (same height calculation as 0x4A3B30).
        int height = 80;
        for (auto** it = first; it != end; ++it) {
            height += at<int(__thiscall*)(void*)>(at<BYTE*>(*it, 0), 0x34)(*it);
        }
        if (auto* hint = at<BYTE*>(menu, 0xC4)) {
            at<int>(hint, 0xF0) = 232 + height / 2;
        }
        returning = false;
        return true;
    }

    void dispose() {
        if (!menu) {
            return;
        }
        if (savedEnd) {
            std::swap(items[1], savedEnd[-1]);
            at<BYTE**>(*at<BYTE**>(menu, 0x0C), 0x44) = savedEnd;
        }
        // 0x4A4560 emits a battle command on destruction. Consume it locally,
        // preserving the battle result and ready flag for other game modes.
        auto& result = at<DWORD>(gameImage, 0x1CB660);
        auto& ready = at<DWORD>(gameImage, 0x1CB678);
        const DWORD oldResult = result, oldReady = ready;
        invoke<void>(0, 1);
        result = oldResult;
        ready = oldReady;
        menu = nullptr;
        items = savedEnd = nullptr;
        returning = false;
    }

    void tick(int direction, int button) {
        // The original 0x4A2F15 draw precedes the 0x4A47FA input/update.
        // Its own yes/no page transitions 11 -> 12 only after accepting.
        invoke<void>(0x14);
        invoke<int>(8, direction, button);
        const auto state = at<DWORD>(menu, 0x78);
        if (state == 12) {
            returning = true;
        }
        if (state == 4) {
            g_drama.button = returning ? DramaButton::Exit : DramaButton::Resume;
            dispose();
        }
    }
};

DramaPauseMenu dramaMenu;

// Queue the frozen 4:3 texture below the stock menu rather than painting
// over it at Present. 0x46D300 copies texture, width and height synchronously.
void queuePausedDrama() {
    std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
    if (deviceLost || !g_drama.presentation) {
        return;
    }

    mbaa::NativeTexture sprite{};
    sprite.texture = g_drama.presentation->pausedTexture(
        i18n::global<IDirect3DDevice9*>(mbaa::rva::d3d::kDevice), g_drama.stageSubmitted);
    if (!sprite.texture) {
        return;
    }
    auto* handle = &sprite;
    sprite.w = static_cast<DWORD>(g_drama.presentation->canvasWidth());
    sprite.h = drama::Height;
    const mbaa::Quad box = {0,
                            0,
                            drama::Width,
                            drama::Height,
                            int((sprite.w - drama::Width) / 2),
                            0,
                            drama::Width,
                            drama::Height,
                            -1,
                            0,
                            0x2E0};
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    const auto& video = g_drama.presentation->video();
    if (video && video.texture()) {
        mbaa::NativeTexture film{};
        film.texture = video.texture();
        film.w = video.width();
        film.h = video.height();
        auto* filmHandle = &film;
        const mbaa::Quad crop = {0,
                                 0,
                                 drama::Width,
                                 drama::Height,
                                 int(film.w / 8),
                                 0,
                                 int(film.w * 3 / 4),
                                 int(film.h),
                                 -1,
                                 0,
                                 0x2DF};
        drawQuad(&filmHandle, crop);
    }
    drawQuad(&handle, box);
}

// --- Input Routing & Control Tick ---

DramaInput dramaInput(const BYTE* const* ports, unsigned keyboard, unsigned pressed,
                      bool suppressStart = false) {
    DramaInput event;
    event.held = keyboard != 0;
    // MBAACC's stock keyboard layout maps DIK_RETURN (Enter) to 2P START (ports[1][3]).
    // While Enter is held/pressed, suppress 2P START so Enter sends 1P Confirm (1) instead of 2P Cancel (2).
    const bool enterHeld = ((keyboard | pressed) & 1u) != 0;
    for (unsigned side = 0; side < 2; ++side) {
        const auto* port = ports[side];
        if (!port) {
            continue;
        }
        // 0x476890 maps the first three buttons. 0x4A2CA0 tests bit 2
        // (START); 0x4A47DA maps cancel and START to the same menu action.
        const BYTE start = (side == 1 && (enterHeld || suppressStart)) ? BYTE{0} : port[3];
        event.held |= vn_ingame::menuPadHeld(port) || (start & 1);
        if (!event.button && ((port[1] | port[2] | start) & 2)) {
            event.side = side;
            event.button = ((port[2] | start) & 2) ? 2 : 1;
        }
        if (!event.direction && (port[0x22] & 0x80)) {
            event.direction = port[0x22] & 0x0F;
        }
    }
    if (!event.button) {
        event.button = (pressed & 2) ? 2 : (pressed & 1) ? 1 : 0;
    }
    if (!event.direction) {
        event.direction = (pressed & 4)    ? 8
                          : (pressed & 8)  ? 2
                          : (pressed & 16) ? 4
                          : (pressed & 32) ? 6
                                           : 0;
    }
    return event;
}

void tickDramaControls(const BYTE* const* ports) {
    const bool focused = mbaa::input::Focus::current().local;
    g_drama.focused = focused;

    DramaInput event{};
    if (focused) {
        const unsigned held = mbaa::input::heldKeys(mbaa::input::navigation);
        const unsigned pressed = held & ~g_drama.previousKeys;
        g_drama.previousKeys = held;
        // Also suppress delayed DirectInput 2P START release frames after a fast Enter tap.
        mbaa::input::updateStart(g_drama.suppress2pStartOnEnter, ports[1] ? ports[1][3] : 0,
                                 (held & 1u) != 0);
        event = dramaInput(ports, held, pressed, g_drama.suppress2pStartOnEnter);
    } else {
        g_drama.previousKeys = 0;
        g_drama.suppress2pStartOnEnter = false;
    }
    if (!focused || g_drama.waitForRelease || g_drama.playing < 0) {
        g_drama.waitForRelease = !focused || event.held;
        event = {};
    }
    if (g_drama.playing < 0 || g_drama.button != DramaButton::None) {
        return;
    }
    if (!g_drama.paused && event.button) {
        auto* stream = *reinterpret_cast<BYTE**>(gameImage + kBgmStream);
        if (!stream || !hostBgmBuffer() || !dramaMenu.open(event.side)) {
            logLine("Drama CD: could not initialize native pause menu\r\n");
            g_drama.button = DramaButton::Exit;
            return;
        }
        // The stream's native stop method (0x466CC0) preserves its cursor.
        auto** vtable = *reinterpret_cast<void***>(stream);
        if (FAILED(reinterpret_cast<HRESULT(__thiscall*)(void*)>(vtable[1])(stream))) {
            dramaMenu.dispose();
            logLine("Drama CD: pause failed\r\n");
            return;
        }
        g_drama.waitForRelease = g_drama.paused = true;
        event = {};
    }
    if (dramaMenu.menu) {
        queuePausedDrama();
        dramaMenu.tick(event.direction, event.button);
        return;
    }
    if (event.direction == 8) {
        g_drama.button = DramaButton::Previous;
        g_drama.waitForRelease = true;
    } else if (event.direction == 2) {
        g_drama.button = DramaButton::Next;
        g_drama.waitForRelease = true;
    } else if (event.direction == 4) {
        g_drama.button = DramaButton::Replay;
        g_drama.waitForRelease = true;
    }
}

// --- Native Stage Backdrop ---

void releaseDramaStage() {
    if (g_drama.stageOwned) {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kReleaseQueuedStage)();
        *reinterpret_cast<DWORD*>(gameImage + kLoadedStage) = g_drama.previousStage;
        gameImage[0x3B63D0] = '\0';
        g_drama.stageOwned = false;
    }
    g_drama.stage = drama::NoStage;
    g_drama.stageSubmitted = drama::NoStage;
}

void drawDramaStage() {
    // Resolve the stage and the overlay from one audio position per frame.
    // Waiting until Present to select the stage briefly shows the fallback art.
    int stage = drama::NoStage;
    {
        std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
        if (!g_drama.presentation) {
            return;
        }
        if (!g_drama.paused) {
            g_drama.samplePlaying = sampleDramaAudio();
            g_drama.sampleReady = true;
            g_drama.presentation->advance(g_drama.clock.time(1000));
        }
        stage = g_drama.presentation->stage();
    }
    if (stage != g_drama.stage) {
        releaseDramaStage();
        g_drama.stage = stage;
        if (stage == drama::NoStage) {
            return;
        }

        // Arcade's GB opcode queues and activates the map independently of the match.
        auto& loaded = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
        g_drama.previousStage = loaded;
        g_drama.stageLoading = true;
        gameImage[0x3B63D0] = '\0';
        g_drama.stageOwned = queueNativeStage(static_cast<unsigned>(stage));
        if (g_drama.stageOwned && *reinterpret_cast<const DWORD*>(gameImage + kQueuedStageData)) {
            reinterpret_cast<void(__cdecl*)()>(gameImage + kActivateQueuedStage)();
            if (*reinterpret_cast<const DWORD*>(gameImage + kActiveStageData)) {
                loaded = static_cast<DWORD>(stage);
            } else {
                releaseDramaStage();
            }
        } else {
            releaseDramaStage();
        }
        g_drama.stageLoading = false;
        if (!g_drama.stageOwned) {
            g_drama.stage = stage;
            logLine("Drama CD: unavailable native stage, using the dialogue backdrop\r\n");
        }
    }
    if (!g_drama.stageOwned || !*reinterpret_cast<const DWORD*>(gameImage + kActiveStageData)) {
        return;
    }

    // The stage-only arcade dialogue pass submits the animated map before the host flushes sprites.
    *reinterpret_cast<int*>(gameImage + kStageCameraX) = 0;
    *reinterpret_cast<int*>(gameImage + kStageCameraY) = 0;
    *reinterpret_cast<int*>(gameImage + kStageLayerMode) = 0;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kStoryStageCamera)();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kStoryStageIdentity)();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kStoryStageOrigin)();
    reinterpret_cast<void(__cdecl*)(int, int, int, int)>(gameImage +
                                                         kStoryStageDraw)(0, 0, !g_drama.paused, 0);
    g_drama.stageSubmitted = stage;
}

// --- Chapter Lifecycle & Frame Update ---

// Caller holds overlayDeviceMutex.
bool startDramaChapter(size_t index) {
    if (index >= _countof(kDramaChapters)) {
        return false;
    }
    const auto& chapter = kDramaChapters[index];

    const auto s = i18n::current();
    if (!s || !s->catalog) {
        return false;
    }
    i18n::ScopedResolveMode scope(s, "drama");
    const auto roots = playerRoots(s, "drama");
    const auto* audio = s->catalog->listed("common/drama/chapters/" +
                                           fs::path(chapter.file).generic_string() + ".ogg");
    if (!audio || audio->physical.size() >= _countof(g_drama.audioPath)) {
        return false;
    }
    if (!g_drama.presentation) {
        g_drama.presentation = new drama::Presentation;
    }
    if (!g_drama.presentation->open(roots.common, roots.localized, roots.localeCode, chapter)) {
        return false;
    }

    // The same load and playback calls used by the native ED BP opcode.
    BYTE* slot = gameImage + kBgmTable + kDramaMusicSlot * 0x30;
    BYTE saved[0x30];
    memcpy(saved, slot, sizeof(saved));
    memset(slot + 4, 0, sizeof(saved) - 4);
    constexpr char name[] = "mbaacc_drama";
    memcpy(slot + 0x10, name, sizeof(name));
    g_drama.audioRecord = audio;
    wcscpy_s(g_drama.audioPath, audio->physical.c_str());
    const int loaded =
        reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kStoryBgmTarget)(kDramaMusicSlot);
    memcpy(slot, saved, sizeof(saved));
    g_drama.audioRecord = nullptr;
    g_drama.audioPath[0] = L'\0';
    if (!loaded || !hostBgmBuffer()) {
        return false;
    }
    *reinterpret_cast<int*>(gameImage + 0x3CF218) = kDramaMusicSlot;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kBgmStart)();
    g_drama.playing = static_cast<int>(index);
    g_drama.clock = {};
    g_drama.sampleReady = g_drama.samplePlaying = false;
    g_drama.sampleAt = GetTickCount64();
    g_drama.paused = false;
    return true;
}

// Caller holds overlayDeviceMutex.
void closeDramaPlayback(const char* error = nullptr) {
    if (error) {
        logLine(error);
    }
    dramaMenu.dispose();
    if (g_drama.playing >= 0) {
        if (hostBgmBuffer()) {
            reinterpret_cast<void(__cdecl*)()>(gameImage + kBgmStop)();
        }
        // A paused or lost buffer is already stopped, so the native stop function
        // skips its active flag. Retire only the dedicated chapter slot.
        if (*reinterpret_cast<int*>(gameImage + 0x3CF218) == kDramaMusicSlot) {
            *reinterpret_cast<DWORD*>(gameImage + 0x3D2744) = 0;
        }
    }
    releaseDramaStage();
    delete g_drama.presentation;
    g_drama.presentation = nullptr;
    g_drama.resetPlayback();
    // Dispatch destroyed the old menu (0x4858E9). A held key or lost focus
    // must not block the next 0x485760 tick that rebuilds and draws it.
    g_drama.returnToStory = true;
    gameImage[kVnMenuInitFlag] = 1;
}

const drama::Album& dramaAlbum(const drama::Chapter& chapter) noexcept {
    return chapter.video ? kRadioAlbum : kDramaAlbums[chapter.album];
}

bool dramaAutoContinues(size_t index) {
    const auto& album = dramaAlbum(kDramaChapters[index]);
    return index + 1 < album.first + album.count;
}

bool dramaStreamFinished() {
    // A long frame can hide entire turns of the six-second DirectSound ring.
    // 0x467365 marks the first empty OGG refill *ahead* of playback, then
    // 0x467374 stops the buffer on the next one. Neither signal alone is EOF.
    const auto* stream = *reinterpret_cast<const BYTE* const*>(gameImage + kBgmStream);
    auto* buffer = hostBgmBuffer();
    DWORD status = 0;
    return stream && buffer && buffer == g_drama.clock.buffer &&
           SUCCEEDED(buffer->GetStatus(&status)) &&
           !(status & (DSBSTATUS_PLAYING | DSBSTATUS_BUFFERLOST)) &&
           *reinterpret_cast<const int*>(stream + 0x58) != -1;
}

constexpr DWORD endAudioGrace =
    300; // Allow the last partial refill to end slightly before the cue sheet.

bool dramaAtEnd(DWORD time, DWORD duration, bool playing) {
    return time >= duration ||
           (!playing && (duration - time <= endAudioGrace || dramaStreamFinished()));
}

void updateDramaPlayback(IDirect3DDevice9* device) {
    std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
    if (deviceLost) {
        g_drama.sampleAt = GetTickCount64();
        return;
    }
    const int submittedStage = g_drama.stageSubmitted;
    g_drama.stageSubmitted = drama::NoStage;
    if (g_drama.requested >= 0) {
        const int request = g_drama.requested;
        g_drama.requested = -1;
        if (!startDramaChapter(static_cast<size_t>(request))) {
            closeDramaPlayback("Drama CD: native chapter load failed\r\n");
            return;
        }
    }

    const auto now = GetTickCount64();
    const auto button = g_drama.button;
    g_drama.button = DramaButton::None;
    if (button == DramaButton::Exit) {
        closeDramaPlayback();
        g_drama.returnToStory = false; // native RETURN_TITLE, not a chapter auto-end
        return;
    }
    if (g_drama.playing < 0 || static_cast<size_t>(g_drama.playing) >= _countof(kDramaChapters) ||
        !g_drama.presentation) {
        closeDramaPlayback();
        return;
    }
    if (g_drama.paused) {
        g_drama.sampleReady = false;
        g_drama.sampleAt = now;
        if (g_drama.presentation->video()) {
            g_drama.presentation->draw(device, drama::NoStage, true);
        }
        if (button == DramaButton::Resume) {
            auto* buffer = hostBgmBuffer();
            const auto* stream = *reinterpret_cast<const BYTE* const*>(gameImage + kBgmStream);
            // kBgmStart rewinds to zero. Resume this same buffer at its native
            // cursor using the stream's original playback flags instead.
            if (!buffer || !stream ||
                FAILED(buffer->Play(0, 0, *reinterpret_cast<const DWORD*>(stream + 0x1C)))) {
                closeDramaPlayback("Drama CD: resume failed\r\n");
                return;
            }
            g_drama.paused = false;
            g_drama.waitForRelease = true;
        }
        return; // scene and menu were submitted together before the host flush
    }
    bool focused = g_drama.focused;
    if (!g_drama.sampleReady) {
        focused = mbaa::input::Focus::current().local;
        g_drama.focused = focused;
    }
    if (!focused) {
        g_drama.sampleAt = now;
    }
    const auto& album = dramaAlbum(kDramaChapters[g_drama.playing]);
    size_t requested = static_cast<size_t>(g_drama.playing);
    if (button == DramaButton::Previous) {
        requested = requested == album.first ? album.first + album.count - 1 : requested - 1;
    } else if (button == DramaButton::Next) {
        requested = album.first + (requested - album.first + 1) % album.count;
    }
    if (requested != static_cast<size_t>(g_drama.playing) || button == DramaButton::Replay) {
        g_drama.waitForRelease = true;
        if (!startDramaChapter(requested)) {
            closeDramaPlayback("Drama CD: native chapter change failed\r\n");
            return;
        }
    } else {
        const bool playing = g_drama.sampleReady ? g_drama.samplePlaying : sampleDramaAudio();
        const auto time = g_drama.clock.time(1000);
        if (!g_drama.sampleReady) {
            g_drama.presentation->advance(time);
        }
        if (dramaAtEnd(time, g_drama.presentation->duration(), playing)) {
            if (!dramaAutoContinues(requested)) {
                closeDramaPlayback();
                return;
            }
            if (!startDramaChapter(requested + 1)) {
                closeDramaPlayback("Drama CD: automatic continuation failed\r\n");
                return;
            }
        } else if (now > g_drama.sampleAt && now - g_drama.sampleAt > 2500) {
            closeDramaPlayback("Drama CD: native audio clock stopped\r\n");
            return;
        }
    }
    g_drama.sampleReady = false;
    if (!g_drama.presentation->draw(device, submittedStage) && g_drama.presentation->video() &&
        device->TestCooperativeLevel() == D3D_OK) {
        closeDramaPlayback("Drama: video decode or presentation failed\r\n");
    }
}
} // namespace mbaacc
