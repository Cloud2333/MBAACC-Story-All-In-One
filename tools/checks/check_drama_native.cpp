#define DRAMA_VIDEO_AUDIT
#include "../../source/runtime/hook.cpp"

#include <set>

namespace drama {
struct VideoAudit {
    static bool check(IDirect3DDevice9* device, const std::filesystem::path& common) {
        Video video;
        video.width_ = 2;
        video.height_ = 2;
        video.decodedHeight_ = 4;
        video.stride_ = -12;
        BYTE padded[48]{};
        BYTE* row = padded;
        if (video.firstScanline(row, sizeof(padded) - 1) || row != padded ||
            !video.firstScanline(row, sizeof(padded)) || row != padded + 36) return false;

        // Drop the zero-time preroll. The next real MF sample is now the first
        // available picture and must remain queued through the last earlier ms.
        if (!video.openChapter(common, kDramaChapters[19].file) || !video.next_ ||
            video.nextTime_ <= 0) return false;
        video.current_.Reset();
        const auto first = video.next_;
        const auto pts = video.nextTime_;
        const unsigned due = static_cast<unsigned>((pts + 9999) / 10000);
        if (!video.prepare(device, 0) || !video.prepare(device, due - 1) ||
            video.sampleTime() != -1 || video.next_.Get() != first.Get() || !video.texture()) return false;
        D3DLOCKED_RECT lock{};
        if (FAILED(video.texture()->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return false;
        bool black = true;
        for (UINT y = 0; y < video.height(); ++y) {
            const auto* pixels = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(lock.pBits) + y * lock.Pitch);
            for (UINT x = 0; x < video.width(); ++x) if (pixels[x] & 0xffffff) black = false;
        }
        if (FAILED(video.texture()->UnlockRect(0)) || !black || !video.prepare(device, due) ||
            video.current_.Get() != first.Get() || video.sampleTime() != pts) return false;
        std::printf("PASS padded negative pitch and first PTS %lld held black until %u ms\n", pts, due);
        return true;
    }
};
} // namespace drama

bool saveDramaFrame(IDirect3DDevice9* device, drama::Presentation& player, const std::filesystem::path& path,
                    int submittedStage = drama::NoStage, std::vector<BYTE>* capture = nullptr, bool preserveSides = false) {
    constexpr D3DCOLOR testBackdrop = 0xFF1D8BCC;
    if (submittedStage != drama::NoStage && !preserveSides && FAILED(device->Clear(0, nullptr,
        D3DCLEAR_TARGET, testBackdrop, 1, 0))) return false;
    if (!player.draw(device, submittedStage)) return false;
    IDirect3DSurface9* target = nullptr;
    IDirect3DSurface9* readback = nullptr;
    if (FAILED(device->GetRenderTarget(0, &target))) return false;
    D3DSURFACE_DESC desc{};
    target->GetDesc(&desc);
    bool saved = false;
    if (SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height,
        desc.Format, D3DPOOL_SYSTEMMEM, &readback, nullptr)) &&
        SUCCEEDED(device->GetRenderTargetData(target, readback))) {
        D3DLOCKED_RECT pixels{};
        if (SUCCEEDED(readback->LockRect(&pixels, nullptr, D3DLOCK_READONLY))) {
            saved = path.empty();
            if (!saved) {
                Gdiplus::Bitmap bitmap(desc.Width, desc.Height, pixels.Pitch,
                                       PixelFormat32bppRGB, static_cast<BYTE*>(pixels.pBits));
                const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
                saved = bitmap.GetLastStatus() == Gdiplus::Ok && bitmap.Save(path.c_str(), &png) == Gdiplus::Ok;
            }
            if (capture) {
                capture->resize(desc.Width * desc.Height * 4);
                for (unsigned i = 0; i < desc.Height; ++i)
                    std::memcpy(capture->data() + i * desc.Width * 4,
                                static_cast<const BYTE*>(pixels.pBits) + i * pixels.Pitch, desc.Width * 4);
            }
            if (submittedStage != drama::NoStage && !preserveSides) {
                const auto pixel = [&](unsigned x, unsigned y) {
                    const auto* row = static_cast<const BYTE*>(pixels.pBits) + y * pixels.Pitch;
                    return reinterpret_cast<const D3DCOLOR*>(row)[x] & 0xFFFFFF;
                };
                // The top right is uncovered. The original translucent window must tint the bottom.
                const auto fill = testBackdrop & 0xFFFFFF;
                saved = saved && pixel(630, 12) == fill && pixel(330, 450) != fill &&
                        pixel(330, 332) == 0xFFFFFF && pixel(330, 459) == 0xFFFFFF;
                for (unsigned row = 0; row < 8; ++row)
                    saved = saved && pixel(330, 324 + row) == fill && pixel(330, 460 + row) == fill;
            }
            saved = SUCCEEDED(readback->UnlockRect()) && saved;
        }
    }
    if (readback) readback->Release();
    target->Release();
    return saved;
}

bool checkStockDramaStageCalls(const wchar_t* filename) {
    const auto host = LoadLibraryExW(filename, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!host) return false;
    const auto* base = reinterpret_cast<const BYTE*>(reinterpret_cast<ULONG_PTR>(host) & ~ULONG_PTR{3});
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    const DWORD queue[] = {0x1158CA}, activate[] = {0x1158D6};
    const DWORD camera[] = {0x1148C8}, identity[] = {0x1148CD}, origin[] = {0x1148D2};
    const DWORD stage[] = {0x1148EF}, layers[] = {0x10A0CD};
    const bool matched = dos->e_magic == IMAGE_DOS_SIGNATURE && pe->Signature == IMAGE_NT_SIGNATURE &&
        pe->OptionalHeader.SizeOfImage == kImageSize && pe->FileHeader.TimeDateStamp == kTimeStamp &&
        checkCalls(base, kPauseConstructCalls, kPauseConstructor) &&
        checkCalls(base, kStopBgmCalls, kBgmStop) &&
        checkCalls(base, queue, kQueueStageLoad) && checkCalls(base, activate, kActivateQueuedStage) &&
        checkCalls(base, camera, kStoryStageCamera) && checkCalls(base, identity, kStoryStageIdentity) &&
        checkCalls(base, origin, kStoryStageOrigin) && checkCalls(base, stage, kStoryStageDraw) &&
        checkCalls(base, layers, 0x109AD0);
    FreeLibrary(host);
    return matched;
}

bool checkDramaActions() {
    std::vector<BYTE> image(kImageSize);
    gameImage = image.data();
    BYTE action[0x34]{};
    const BYTE* context = action;
    storyCtxGlobalAddr = reinterpret_cast<DWORD>(&context);
    const auto dispatch = [&](const char* name) {
        std::fill(std::begin(action), std::end(action), BYTE{});
        const auto length = static_cast<DWORD>(strlen(name));
        const DWORD capacity = (std::max)(15ul, length);
        if (length < 16) memcpy(action + 0x1C, name, length + 1);
        else memcpy(action + 0x1C, &name, sizeof(name));
        memcpy(action + 0x2C, &length, sizeof(length));
        memcpy(action + 0x30, &capacity, sizeof(capacity));
        return handleStoryDispatchAction();
    };
    if (_countof(kDramaAlbums) != 2 || kDramaAlbums[0].count != 10 || kDramaAlbums[1].count != 9 ||
        _countof(kDramaChapters) != 21 || !kRadioAlbum.menuLabel || std::strcmp(kRadioAlbum.menuPage, "DRAMA_RADIO") != 0 ||
        kRadioAlbum.first != 19 || kRadioAlbum.count != 2 || dispatch("ARCADE_REACT") != 1 || g_storyEdition != 2) return false;
    for (size_t i = 0; i < _countof(kDramaChapters); ++i) {
        gameImage[kVnMenuInitFlag] = 0;
        dramaRequested = -1;
        if (dispatch(kDramaChapters[i].action) != 2 ||
            dramaRequested != static_cast<int>(i) || !dramaWaitForRelease ||
            g_storyEdition || vnOpenRequested || !gameImage[kVnMenuInitFlag]) return false;
    }
    return dispatch("ARCADE_MBAC") == 1 && g_storyEdition == 1 &&
           dispatch("ARCADE_MODE") == 1 && g_storyEdition == 0;
}

struct DramaPack {
    std::filesystem::path root;
    std::string locale;

    bool open(drama::Presentation& player, const drama::Chapter& chapter) const {
        if (locale.empty()) return player.open(root, chapter);
        const auto common = root / "common/drama";
        if (!player.open(common, root / locale / "drama", locale, chapter)) return false;
        auto audio = common / "chapters" / chapter.file;
        audio += L".ogg";
        return player.locale() == locale && player.audioPath() == audio;
    }
};

bool checkPausedCdReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS params, drama::Presentation& player) {
    const auto capture = [&](std::vector<DWORD>& pixels) {
        auto* texture = player.pausedTexture(device);
        D3DLOCKED_RECT lock{};
        if (!texture || FAILED(texture->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return false;
        for (unsigned y = 0; y < drama::Height; ++y)
            std::memcpy(pixels.data() + y * drama::Width, static_cast<BYTE*>(lock.pBits) + y * lock.Pitch,
                        drama::Width * sizeof(DWORD));
        return SUCCEEDED(texture->UnlockRect(0));
    };
    const auto cells = player.visibleCells(0);
    std::vector<DWORD> before(drama::Width * drama::Height), after(before.size());
    if (player.video() || !cells || !capture(before)) return false;

    // Run the real loss/reset callbacks with empty host font slots. The menu
    // requests its texture before the next Present or any playback advance.
    std::vector<BYTE> host(kImageSize);
    auto* previous = i18n::image;
    i18n::image = host.data();
    dramaPresentation = &player;
    dramaPaused = true;
    onD3dBeforeReset();
    const HRESULT hr = device->Reset(&params);
    afterReset(hr);
    const bool restored = SUCCEEDED(hr) && !deviceLost && capture(after) &&
                          before == after && player.visibleCells(0) == cells;
    dramaPaused = false;
    dramaPresentation = nullptr;
    i18n::image = previous;
    return restored;
}

bool checkPausedVideoReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS params, drama::Presentation& player) {
    const auto captureTex = [&](IDirect3DTexture9* texture, unsigned w, unsigned h, std::vector<DWORD>& pixels) {
        D3DLOCKED_RECT lock{};
        if (!texture || FAILED(texture->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return false;
        pixels.resize(size_t(w) * h);
        for (unsigned y = 0; y < h; ++y)
            std::memcpy(pixels.data() + y * w, static_cast<BYTE*>(lock.pBits) + y * lock.Pitch,
                        w * sizeof(DWORD));
        return SUCCEEDED(texture->UnlockRect(0));
    };
    if (!player.video()) return false;
    const auto cells = player.visibleCells(0);
    const auto pts = player.video().sampleTime();
    std::vector<DWORD> overlayBefore, overlayAfter, videoBefore, videoAfter;
    auto* texBefore = player.pausedTexture(device);
    if (!texBefore || !player.video().texture() ||
        !captureTex(texBefore, unsigned(player.canvasWidth()), drama::Height, overlayBefore) ||
        !captureTex(player.video().texture(), player.video().width(), player.video().height(), videoBefore))
        return false;

    std::vector<BYTE> host(kImageSize);
    auto* previous = i18n::image;
    i18n::image = host.data();
    dramaPresentation = &player;
    dramaPaused = true;
    onD3dBeforeReset();
    const bool released = player.video().texture() == nullptr;
    const HRESULT hr = device->Reset(&params);
    afterReset(hr);
    // pausedTexture(device) alone (before Present/draw) must rebuild both the
    // subtitle overlay and the center 4:3 video texture for queuePausedDrama().
    auto* texAfter = released && SUCCEEDED(hr) && !deviceLost ? player.pausedTexture(device) : nullptr;
    const bool restored = texAfter != nullptr && player.video().texture() != nullptr &&
                          captureTex(texAfter, unsigned(player.canvasWidth()), drama::Height, overlayAfter) &&
                          captureTex(player.video().texture(), player.video().width(), player.video().height(), videoAfter) &&
                          overlayBefore == overlayAfter && videoBefore == videoAfter &&
                          player.visibleCells(0) == cells && player.video().sampleTime() == pts;
    dramaPaused = false;
    dramaPresentation = nullptr;
    i18n::image = previous;
    return restored;
}

bool checkLocaleSwitch(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS& params,
                       const std::filesystem::path& root) {
    drama::Presentation player;
    std::set<std::wstring> names, captions, prompts;
    for (const auto* code : {"jpn", "eng", "zh"}) {
        const DramaPack pack{root, code};
        if (!pack.open(player, kDramaChapters[0]) || player.video() || player.visibleCells(0)) return false;
        const auto& cue = player.timeline().cues.front();
        const std::array<std::wstring, 6> expected[] = {
            {L"一時停止", L"続ける", L"メインメニューへ戻る", L"メインメニューに戻りますか？", L"はい", L"いいえ"},
            {L"PAUSE", L"Resume", L"Return to Main Menu", L"Return to Main Menu?", L"Yes", L"No"},
            {L"暂停", L"继续", L"返回主菜单", L"确定返回主菜单？", L"是", L"否"}
        };
        size_t index = 0;
        for (auto key : {"pause", "resume", "return_title", "confirm_return", "yes", "no"})
            if (player.ui(key) != expected[names.size()][index++]) return false;
        names.insert(cue.speaker);
        captions.insert(cue.text);
        prompts.insert(player.ui("confirm_return"));
        player.setFrame(cue.end - 1);
        if (!saveDramaFrame(device, player, {}) || !checkPausedCdReset(device, params, player)) return false;
        std::printf("PASS %s paused CD: D3D9 Reset, identical texture pixels and reveal count\n", code);
        if (!pack.open(player, kDramaChapters[19])) return false;
        player.setFrame(301000);
        if (!player.video() || !saveDramaFrame(device, player, {}) ||
            !checkPausedVideoReset(device, params, player)) return false;
        std::printf("PASS %s paused Radio video: D3D9 Reset, identical overlay and video textures\n", code);
    }
    if (player.open(root / "common/drama", root / "zh/drama", "eng", kDramaChapters[0]) ||
        player.duration() || player.pausedTexture(device) || player.video() || player.visibleCells(0) ||
        !player.locale().empty() || !player.audioPath().empty()) return false;
    return names.size() == 3 && captions.size() == 3 && prompts.size() == 3;
}

bool checkDramaReturns(IDirect3DDevice9* device, const DramaPack& pack) {
    // Verify auto-continuation across both Drama CD albums AND Radio (radio/01 -> radio/02 -> exit).
    for (size_t i = 0; i < _countof(kDramaChapters); ++i) {
        const bool expectedContinue = (i != 9 && i != 18 && i != 20);
        if (dramaAutoContinues(i) != expectedContinue) return false;
    }
    // Verify live video-to-video handoff (radio/01 -> radio/02) on the same Presentation instance.
    {
        drama::Presentation handoff;
        if (!pack.open(handoff, kDramaChapters[19])) return false;
        handoff.setFrame(handoff.duration() - 1);
        if (!saveDramaFrame(device, handoff, {})) return false;
        if (!pack.open(handoff, kDramaChapters[20])) return false;
        handoff.setFrame(0);
        if (!saveDramaFrame(device, handoff, {})) return false;
    }
    std::vector<BYTE> image(kImageSize);
    gameImage = image.data();
    dramaRequested = -1;
    // Supply the menu tick's cached audio sample. No native stage or sound
    // object is owned by this test, but Present executes the real teardown.
    for (int index : {9, 18, 20, 0}) {
        const bool manual = index == 0;
        dramaPresentation = new drama::Presentation;
        if (!pack.open(*dramaPresentation, kDramaChapters[index])) return false;
        dramaPlaying = index;
        dramaStage = dramaStageSubmitted = dramaPresentation->stage();
        dramaWaitForRelease = true;
        dramaReturnToStory = false;
        gameImage[kVnMenuInitFlag] = 0;
        dramaClock = {};
        dramaClock.bytesPerSecond = 1000;
        dramaClock.playedBytes = dramaPresentation->duration() - 1;
        dramaSampleReady = dramaSamplePlaying = true;
        updateDramaPlayback(device);
        if (!dramaPresentation || dramaPlaying != index || gameImage[kVnMenuInitFlag]) return false;
        dramaSampleReady = dramaSamplePlaying = true;
        if (manual) {
            dramaPaused = true;
            dramaButton = DramaButton::Exit;
        } else {
            ++dramaClock.playedBytes;
        }
        updateDramaPlayback(device);
        if (dramaPlaying != -1 || dramaRequested != -1 || dramaPresentation || dramaPaused ||
            dramaStage != drama::NoStage || dramaStageSubmitted != drama::NoStage ||
            dramaWaitForRelease || dramaReturnToStory != !manual || !gameImage[kVnMenuInitFlag]) return false;
    }
    gameImage = nullptr;
    dramaReturnToStory = false;
    std::puts("Radio auto-continue (01->02), all album/final-video endings and RETURN_TITLE verified");
    return true;
}

bool checkPlaybackButtons() {
    BYTE records[2][0x2C]{};
    const BYTE* ports[] = {records[0], records[1]};
    for (unsigned side = 0; side < 2; ++side) {
        for (int button : {1, 2, 3}) {
            records[side][button] = 3;
            auto e = dramaInput(ports, 0, 0);
            if (e.button != (button == 1 ? 1 : 2) || e.side != side || !e.held) return false;
            records[side][button] = 1;
            e = dramaInput(ports, 0, 0);
            if (!e.held || e.button) return false;
            records[side][button] = 0;
        }
        for (int dir : {2, 4, 8}) {
            records[side][0x22] = BYTE(0x80 | dir);
            if (dramaInput(ports, 0, 0).direction != dir) return false;
            records[side][0x22] = 0;
        }
    }
    return dramaInput(ports, 1, 1).button == 1 && dramaInput(ports, 2, 2).button == 2 &&
        !dramaInput(ports, 2, 0).button && !dramaInput(ports, 0, 0).held;
}

bool playbackFrames(drama::Presentation& player) {
    const auto& timeline = player.timeline();
    unsigned holds = 0;
    for (size_t i = 1; i < timeline.cues.size(); ++i) {
        const auto& last = timeline.cues[i-1];
        const auto& next = timeline.cues[i];
        if (last.nameplate != next.nameplate || last.portrait.empty() ||
            last.begin < timeline.sceneAt(next.begin).begin) continue;
        if (last.slot != next.slot || (last.slot && last.columns != next.columns)) return false;
        if (last.end >= next.begin) continue;
        for (unsigned t : {last.end, (last.end + next.begin) / 2, next.begin - 1}) {
            const auto& span = timeline.spanAt(t);
            if (std::find(span.actors.begin(), span.actors.end(), i-1) == span.actors.end()) return false;
            if (next.begin - last.end > 250 &&
                std::find(span.visible.begin(), span.visible.end(), i-1) != span.visible.end()) return false;
        }
        ++holds;
    }
    if (!timeline.spanAt(timeline.duration).actors.empty()) return false;
    // Deliberately move the audio cursor in uneven bursts and repeat a
    // position. XM counts game updates, and all active lanes share a phase.
    std::array<unsigned, 3> count{};
    std::array<size_t, 3> previous{};
    const unsigned delta[] = {0, 95, 6, 12, 12, 20, 0, 7, 12, 13, 6, 10, 9};
    unsigned tick = 0;
    const bool fast = player.fastReveal();
    for (unsigned t = 0; t < timeline.duration; t += delta[tick % _countof(delta)]) {
        player.advance(t);
        ++tick;
        const unsigned step = drama::edSteps(tick, fast) - drama::edSteps(tick - 1, fast);
        if (step > 1) return false;
        std::array<size_t, 3> active{};
        for (auto id : timeline.activeCues(t)) active[timeline.cues[id].slot] = id + 1;
        for (size_t k = 0; k < active.size(); ++k) {
            if (active[k] != previous[k]) count[k] = 0;
            if (active[k]) count[k] += step;
            if (player.visibleCells(k) != count[k]) return false;
        }
        previous = active;
    }
    std::printf("%u logic ticks and %u same-speaker holds passed.\n", tick, holds);
    return true;
}

bool captionsFit(const drama::Presentation& player, const wchar_t* chapter, unsigned& states) {
    const auto& timeline = player.timeline();
    const bool fast = player.fastReveal();
    const bool single = player.singleStep();
    const auto loc = player.locale();
    if (loc == "eng" && (!fast || !single)) return false;
    if (loc == "jpn" && (fast || !single)) return false;
    if ((loc == "zh" || loc.empty()) && (fast || single)) return false;
    if (drama::edAlpha(1) != 8 || drama::edAlpha(30) != 255 ||
        drama::edMarker(7) || drama::edMarker(8) != 1 || drama::edMarker(16) != 2 ||
        drama::edMarker(24) != 0) return false;
    std::set<unsigned> changes;
    unsigned steps = 0;
    for (const auto& cue : timeline.cues) {
        changes.insert({cue.begin, cue.end - 1, cue.end});
        if (cue.begin) changes.insert(cue.begin - 1);
        if (cue.nameplate.empty() || cue.columns < 1 || cue.slot >= cue.columns) return false;
        // Reference the host loop directly. Never restart the phase or jump >1 char/frame.
        unsigned revealed = 0;
        unsigned tick = cue.begin * 60 / 1000;
        for (unsigned ms = cue.begin; ms < cue.end; ms += 7) {
            while (tick <= ms * 60 / 1000) {
                ++tick;
                const unsigned inc = drama::edSteps(tick, fast) - drama::edSteps(tick - 1, fast);
                if (inc > 1) return false;
                revealed += inc;
            }
            if (drama::edCells(cue, ms, fast) != revealed) return false;
        }
        const auto last = drama::edCells(cue, cue.end - 1, fast);
        const int left = drama::captionX(cue);
        const int right = left + (cue.columns == 3 ? 180 : cue.columns == 2 ? 240 : 480);
        for (unsigned i = 0; i <= last; ++i) {
            bool ok = true;
            auto pen = drama::edText(cue, i, [&](wchar_t c) { return player.glyphWidth(c); }, single,
                [&](wchar_t, int x, int y, int width) {
                    if (x < left || x + width > right || y < 346 || y > 418 || (y - 346) % 36) ok = false;
                });
            ++steps;
            if (pen.finished && cue.slot + 1 < cue.columns &&
                pen.x + 24 > left + (cue.columns == 3 ? 210 : 280)) ok = false;
            if (!ok || (i == last && !pen.finished) ||
                (pen.finished && (pen.x + 24 > (cue.video ? int(drama::VideoWidth) : 640) || pen.y + 24 > 467))) {
                std::fwprintf(stderr, L"Invalid ED prefix %ls @ %u (%u cells)\n", chapter, cue.begin, i);
                return false;
            }
            if (pen.finished) break;
        }
    }
    unsigned breaths = 0, retained = 0;
    changes.insert({0, timeline.duration});
    for (const auto& scene : timeline.scenes) changes.insert(scene.begin);
    for (const auto& cue : timeline.cues) {
        if (!cue.begin) continue;
        const auto& previous = timeline.activeCues(cue.begin - 1);
        for (size_t i : previous) {
            const auto& last = timeline.cues[i];
            if (last.speaker != cue.speaker || last.end > cue.begin || !last.slot ||
                last.begin < timeline.sceneAt(cue.begin).begin || cue.text.empty() || last.text.empty()) continue;
            if (last.slot != cue.slot || last.columns != cue.columns) return false;
            ++retained;
        }
    }
    for (const auto ms : changes) {
        std::vector<size_t> expected;
        unsigned lastEnd = 0;
        const drama::Cue* next = nullptr;
        for (size_t i = 0; i < timeline.cues.size(); ++i) {
            const auto& cue = timeline.cues[i];
            if (cue.begin > ms) { next = &cue; break; }
            if (ms < cue.end) expected.push_back(i);
            else lastEnd = (std::max)(lastEnd, cue.end);
        }
        if (expected.empty() && next && lastEnd && next->begin - lastEnd <= 250 && !next->text.empty()) {
            for (size_t i = 0; i < timeline.cues.size(); ++i) {
                const auto& cue = timeline.cues[i];
                if (cue.end != lastEnd) continue;
                if (cue.text.empty() || cue.begin < timeline.sceneAt(next->begin).begin) {
                    expected.clear();
                    break;
                }
                expected.push_back(i);
            }
            if (ms == lastEnd && !expected.empty()) ++breaths;
        }
        if (timeline.activeCues(ms) != expected) return false;
        unsigned mask = 0;
        for (auto id : timeline.activeCues(ms)) {
            const auto& cue = timeline.cues[id];
            if (mask & (1u << cue.slot)) return false;
            mask |= 1u << cue.slot;
        }
        ++states;
    }
    std::printf("Validated %u reveal states, %u short gaps, %u retained positions\n", steps, breaths, retained);
    return true;
}

// Compare a seek or incremental render with a fresh texture, including a
// paused repeat, a backward seek, marker animation and hardware reset.
bool checkDramaRefresh(IDirect3DDevice9* device, drama::Presentation& player, unsigned base, int stage) {
    std::vector<BYTE> updated, fresh;
    for (unsigned offset : {0u, 50u, 200u, 300u, 440u, 580u, 1450u, 1590u, 1730u, 1870u, 2400u, 2400u, 100u}) {
        player.setFrame(base + offset);
        if (!saveDramaFrame(device, player, {}, stage, &updated)) return false;
        player.releaseTexture();
        if (!saveDramaFrame(device, player, {}, stage, &fresh) || updated != fresh) return false;
    }
    return true;
}

// APM has already composited its two 160x720 panels by Present. Seed the
// actual 16:9 target, then check every pixel outside the central 4:3 image.
bool checkDramaSides(IDirect3DDevice9* device, drama::Presentation& player, const std::filesystem::path& out) {
    IDirect3DSurface9 *saved = nullptr, *wide = nullptr;
    if (FAILED(device->GetRenderTarget(0, &saved))) return false;
    const auto run = [&]() {
        constexpr int w = 1920, h = 1080, side = 240;
        if (FAILED(device->CreateRenderTarget(w, h, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE,
                                              0, FALSE, &wide, nullptr)) ||
            FAILED(device->SetRenderTarget(0, wide))) return false;
        const RECT left{0, 0, side, h}, right{w-side, 0, w, h};
        constexpr DWORD a = 0xFF243261, b = 0xFF483473;
        for (unsigned ms : {15000u, 41000u, 41300u, 42000u}) {
            if (FAILED(device->ColorFill(wide, nullptr, 0xFF010203)) ||
                FAILED(device->ColorFill(wide, &left, a)) || FAILED(device->ColorFill(wide, &right, b))) return false;
            player.setFrame(ms);
            std::vector<BYTE> pixels;
            const auto path = ms == 15000 ? out / L"thought.png" : ms == 41000 ? out / L"reply.png" : std::filesystem::path{};
            if (!saveDramaFrame(device, player, path, drama::NoStage, &pixels, true)) return false;
            for (int y = 0; y < h; ++y) {
                const auto* row = reinterpret_cast<const DWORD*>(pixels.data()) + y*w;
                for (int x = 0; x < side; ++x)
                    if (((row[x] ^ a) & 0xffffff) || ((row[w-1-x] ^ b) & 0xffffff)) return false;
                if ((row[side] & 0xffffff) == 0x010203 || (row[w-1-side] & 0xffffff) == 0x010203)
                    return false;
            }
        }
        return true;
    };
    const bool passed = run();
    device->SetRenderTarget(0, saved);
    if (wide) wide->Release();
    saved->Release();
    return passed;
}

bool checkRadio(IDirect3DDevice9* device, drama::Presentation& player, const std::filesystem::path& out,
                const wchar_t* name) {
    Microsoft::WRL::ComPtr<IDirect3DSurface9> saved, wide;
    if (FAILED(device->GetRenderTarget(0, &saved))) return false;
    const auto run = [&]() {
        constexpr int w = 1920, h = 1080;
        if (FAILED(device->CreateRenderTarget(w, h, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE,
                                              0, FALSE, &wide, nullptr)) ||
            FAILED(device->SetRenderTarget(0, wide.Get()))) return false;
        const std::wstring id = std::filesystem::path(name).filename().native();
        std::vector<unsigned> probes{0u, 91100u, 362000u, 637000u, 720000u, player.duration() - 30u, 16000u};
        if (id == L"02") {
            probes.push_back(688000u);
            probes.push_back(694900u);
        }
        for (const auto& c : player.timeline().comments) probes.push_back((c.start + c.end) / 2);
        for (unsigned ms : probes) {
            constexpr DWORD pattern = 0xFFFD03B5;
            if (FAILED(device->ColorFill(wide.Get(), nullptr, pattern))) return false;
            player.setFrame(ms);
            std::vector<BYTE> original, restored;
            const auto path = out / (id + L"-" + std::to_wstring(ms) + L".png");
            if (!saveDramaFrame(device, player, path, drama::NoStage, &original)) return false;
            const auto pts = player.video().sampleTime();
            const auto lag = LONGLONG(ms) * 10000 - pts;
            if (!player.locale().empty() && (pts < 0 || lag < 0 || lag > 333334)) {
                std::fprintf(stderr, "HD frame outside 30 fps clock at %u ms, PTS %lld\n", ms, pts);
                return false;
            }
            for (int y = 0; y < h; ++y) {
                const auto* row = reinterpret_cast<const DWORD*>(original.data()) + y*w;
                for (int x : {0, 120, 239, 1680, 1800, 1919})
                    if (!((row[x] ^ pattern) & 0xffffff)) return false;
            }
            if (!player.pausedTexture(device) || FAILED(device->ColorFill(wide.Get(), nullptr, pattern)) ||
                !player.draw(device, drama::NoStage, true)) return false;
            Microsoft::WRL::ComPtr<IDirect3DSurface9> memory;
            if (FAILED(device->CreateOffscreenPlainSurface(w, h, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &memory, nullptr)) ||
                FAILED(device->GetRenderTargetData(wide.Get(), memory.Get()))) return false;
            D3DLOCKED_RECT lock{};
            if (FAILED(memory->LockRect(&lock, nullptr, D3DLOCK_READONLY))) return false;
            const auto* line = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(lock.pBits) + lock.Pitch*540);
            bool ok = ((line[8] ^ pattern) & 0xffffff) && ((line[1911] ^ pattern) & 0xffffff) && !((line[960] ^ pattern) & 0xffffff);
            if (FAILED(memory->UnlockRect()) || !ok) return false;
            player.releaseTexture();
            if (!saveDramaFrame(device, player, {}, drama::NoStage, &restored) ||
                restored != original || player.video().sampleTime() != pts) return false;
        }
        return true;
    };
    const bool ok = run();
    device->SetRenderTarget(0, saved.Get());
    return ok;
}


const char* renderDrama(IDirect3DDevice9* device, const DramaPack& pack,
                       const std::filesystem::path& output) {
    drama::Presentation player;
    bool renderedSingle = false, renderedOverlap = false, renderedTriple = false;
    unsigned checked = 0, captionStates = 0, stageScenes = 0, refreshSets = 0;
    bool retained = false;
    std::set<std::wstring> savedPlates;
    for (const auto& chapter : kDramaChapters) {
        std::printf("[%s] %s\n", pack.locale.c_str(), chapter.action);
        if (!pack.open(player, chapter)) return "timed chapter read";
        if (!playbackFrames(player)) return "live tick / continuous cast";
        const auto& timeline = player.timeline();
        if (!captionsFit(player, chapter.file, captionStates)) return "caption wrapping";
        if (chapter.video) {
            if (!pack.locale.empty()) {
                const bool first = checked == 19;
                if (timeline.duration != (first ? 760012u : 774410u) ||
                    timeline.cues.size() != (first ? 173u : 174u) ||
                    timeline.comments.size() != (first ? 10u : 26u) ||
                    std::count_if(timeline.comments.begin(), timeline.comments.end(),
                        [](const auto& note) { return note.fixed; }) != (first ? 1 : 0) ||
                    player.video().width() != 640 || player.video().height() != 360) return "HD timing or comments";
            }
            if (!player.video() || !checkRadio(device, player, output, chapter.file)) return "16:9 playback";
            std::puts("Radio: full-width frames and comment midpoints, pause, seek, texture reset and resume passed");
        }
        for (const auto& scene : timeline.scenes) {
            player.setFrame((std::max)(scene.begin, 500u));
            if (player.stage() != scene.stage) return "chapter stage selection";
            if (scene.stage == drama::NoStage) continue;
            if (!saveDramaFrame(device, player, {}, scene.stage)) return "transparent stage composition";
            if (!stageScenes && !checkDramaRefresh(device, player, (std::max)(scene.begin, 500u), scene.stage))
                return "partial transparent update";
            if (!stageScenes) ++refreshSets;
            ++stageScenes;
        }
        for (const auto& cue : timeline.cues) {
            if ((cue.nameplate == L"amber" || cue.nameplate == L"mask_voice" || cue.nameplate == L"osiris")
                && (cue.columns == 1 || cue.nameplate == L"mask_voice") &&
                savedPlates.insert(cue.nameplate).second) {
                player.setFrame(cue.nameplate == L"mask_voice" ? cue.begin + 7000 : cue.end - 1);
                if (!saveDramaFrame(device, player, output / (cue.nameplate + L".png"))) return "extra nameplate";
            }
            const auto& previous = timeline.activeCues(cue.begin ? cue.begin - 1 : 0);
            if (!retained && cue.columns == 2 && cue.slot == 1 && cue.begin && !cue.portrait.empty() &&
                previous.size() == 1 && timeline.cues[previous.front()].speaker == cue.speaker) {
                player.setFrame(cue.begin - 1);
                if (!saveDramaFrame(device, player, output / L"right-before.png")) return "right before";
                player.setFrame(cue.end - 1);
                if (!saveDramaFrame(device, player, output / L"right-after.png")) return "right after";
                retained = true;
            }
            if (cue.text.empty() || cue.portrait.empty()) continue;
            const auto ms = cue.begin;
            const int backdrop = timeline.sceneAt(ms).stage;
            std::set<std::wstring> portraits, captions;
            for (auto idx : timeline.activeCues(ms)) {
                const auto& active = timeline.cues[idx];
                if (!active.portrait.empty()) portraits.insert(active.speaker);
                if (!active.text.empty()) captions.insert(active.speaker);
            }
            if (portraits == captions && ((!renderedSingle && portraits.size() == 1) ||
                                          (!renderedOverlap && portraits.size() == 2) ||
                                          (!renderedTriple && portraits.size() == 3))) {
                unsigned latest = cue.end - 1;
                for (auto id : timeline.activeCues(ms))
                    latest = (std::min)(latest, timeline.cues[id].end - 1);
                player.setFrame(latest);
                const bool dual = portraits.size() == 2, triple = portraits.size() == 3;
                if (!saveDramaFrame(device, player, output / (triple ? L"triple.png" : dual ? L"overlap.png" : L"single.png"), backdrop))
                    return "playback render target readback";
                std::wprintf(L"%ls  %ls @ %u ms\n", triple ? L"Triple" : dual ? L"Dual" : L"Single", chapter.file, latest);
                if (!checkDramaRefresh(device, player, ms, backdrop)) return "partial caption update";
                ++refreshSets;
                (triple ? renderedTriple : dual ? renderedOverlap : renderedSingle) = true;
            }
        }
        if (!checked) {
            // Sion pauses, then continues without changing her expression.
            const auto& holdA = timeline.cues.at(3);
            const auto& holdB = timeline.cues.at(4);
            if (holdB.begin <= holdA.end + 100) return "hold gap missing";
            const unsigned gapMs = holdB.begin - holdA.end;
            std::vector<BYTE> before, gap, after, repeat;
            player.setFrame(holdA.end - 50);
            if (!saveDramaFrame(device, player, output / L"hold-before.png", drama::NoStage, &before)) return "hold before";
            player.setFrame(holdA.end + gapMs / 2);
            if (!saveDramaFrame(device, player, output / L"hold-gap.png", drama::NoStage, &gap)) return "hold gap";
            const unsigned baseTick = drama::edTick(holdA.end + gapMs / 2);
            const unsigned expectedCells = drama::edSteps(baseTick + 4, player.fastReveal()) -
                                           drama::edSteps(baseTick, player.fastReveal());
            player.advance(holdB.begin);
            if (!saveDramaFrame(device, player, {}, drama::NoStage, &after)) return "hold next";
            for (unsigned i = 0; i < 3; ++i) player.advance(holdB.begin);
            if (!expectedCells || player.visibleCells(0) != expectedCells || !player.pausedTexture(device) ||
                !saveDramaFrame(device, player, {}, drama::NoStage, &after) ||
                !saveDramaFrame(device, player, output / L"hold-next.png", drama::NoStage, &repeat) ||
                repeat != after || player.visibleCells(0) != expectedCells) return "pause or duplicate Present";
            for (const auto* frame : {&gap, &after})
                if (*frame == before || std::memcmp(frame->data(), before.data(),
                    drama::EdWindowTop * drama::Width * 4)) return "portrait blink";
            std::printf("Same portrait pixels before, during and after a %u ms gap. Duplicate Present frozen.\n", gapMs);
            if (!checkDramaSides(device, player, output)) return "widescreen panel preservation";
            std::puts("1920x1080: both 240px panels preserved on 4 frames");
            const auto& first = timeline.cues.front();
            for (unsigned delta : {0u, 50u, 150u, 300u, 800u}) {
                player.setFrame(first.begin + delta);
                if (!saveDramaFrame(device, player, output / (L"ed-" + std::to_wstring(delta) + L".png")))
                    return "ED reveal readback";
            }
        }
        ++checked;
    }
    if (savedPlates.size() != 3) return "missing nameplate previews";
    if (!renderedSingle || !renderedOverlap || !renderedTriple) return "actual single and overlapping caption examples";
    std::printf("%u chapters read by the shipping player. %u caption states fit the ED window.\n",
                checked, captionStates);
    if (!stageScenes) return "no authored native stage scenes";
    if (!retained || refreshSets != 4) return "incomplete visual transitions";
    std::printf("%u incremental frames match full redraws.\n", refreshSets * 13);
    std::printf("%u native stage scene composites preserve the background and draw the ED window.\n", stageScenes);
    return nullptr;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) {
        std::puts("usage: check_drama_native.exe <package> <preview output> <stock MBAA.exe>");
        return 2;
    }
    if (!checkPlaybackButtons()) return 1;
    if (dramaAtEnd(9700, 10000, true) || !dramaAtEnd(9700, 10000, false) ||
        !dramaAtEnd(10000, 10000, true)) return 1;
    if (!checkDramaActions()) {
        std::puts("Native dispatch failed");
        return 1;
    }
    std::puts("21 native chapter dispatches and existing arcade dispatches passed");
    if (!checkStockDramaStageCalls(argv[3])) {
        std::puts("Stock arcade stage call chain did not match");
        return 1;
    }
    std::puts("Stock arcade dialogue stage calls match the production hook");
    auto* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, drama::Width, drama::Height,
                                 nullptr, nullptr, nullptr, nullptr);
    if (!d3d || !window) {
        if (d3d) d3d->Release();
        if (window) DestroyWindow(window);
        return 2;
    }
    D3DPRESENT_PARAMETERS params{};
    params.Windowed = TRUE;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params.hDeviceWindow = window;
    params.BackBufferWidth = drama::Width;
    params.BackBufferHeight = drama::Height;
    params.BackBufferFormat = D3DFMT_X8R8G8B8;
    IDirect3DDevice9* device = nullptr;
    const auto hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device);
    const char* issue = "D3D9 device creation";
    if (SUCCEEDED(hr)) {
        std::filesystem::create_directories(argv[2]);
        const std::filesystem::path root(argv[1]);
        if (std::filesystem::exists(root / "common/drama")) {
            issue = !drama::VideoAudit::check(device,root / "common/drama") ? "first PTS or pitch" :
                    checkLocaleSwitch(device, params, root) ? nullptr : "locale switch / rejection";
            for (const auto* code : {"jpn", "eng", "zh"}) {
                if (issue) break;
                const DramaPack pack{root, code};
                const auto out = std::filesystem::path(argv[2]) / code;
                std::filesystem::create_directories(out);
                issue = checkDramaReturns(device, pack) ? renderDrama(device, pack, out) : "menu return";
            }
            if (!issue) std::puts("PASS: 3 locales x 21 tracks = 63, 0 errors");
        } else {
            const DramaPack pack{root, {}};
            issue = checkDramaReturns(device, pack) ? renderDrama(device, pack, argv[2]) : "menu return";
        }
        device->Release();
    }
    d3d->Release();
    DestroyWindow(window);
    if (issue) {
        std::fprintf(stderr, "Drama verification failed: %s\n", issue);
        return 1;
    }
    return 0;
}
