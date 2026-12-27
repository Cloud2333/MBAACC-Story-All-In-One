#pragma once

#include <windows.h>
#include <objidl.h>
#include <d3d9.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "../../vn_ingame/runtime/pad.h"
#include "../../vn_ingame/runtime/player_common.h"
#include "../../vn_ingame/third_party/json.hpp"
#include "heroine12_audio.h"
#include "heroine12_vm.h"

#pragma comment(lib, "gdiplus.lib")

namespace heroine12 {

inline constexpr CLSID PngEncoder{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};

enum class Screen {
    Title,
    Story,
    Characters,
    Clock,
    Chapter,
};

struct PalaceInfo {
    int id = 1;
    std::wstring buttonFile, heading, subtitle;
    bool hasBattle = false;
    int clockX = 0; // original 1102x832 coords
    int clockY = 0;
};

struct StoryParagraph {
    std::string style;
    std::wstring text;
};

struct CachedBitmap {
    std::vector<std::unique_ptr<Gdiplus::Bitmap>> frames;
    std::vector<unsigned> delaysMs;
    unsigned totalDurationMs = 0;
    int width = 0;
    int height = 0;
    int inkTop = -1;
    int inkBottom = -1;

    size_t frameIndex(unsigned tickMs) const {
        if (frames.size() <= 1) return 0;
        if (totalDurationMs > 0 && delaysMs.size() == frames.size()) {
            unsigned t = tickMs % totalDurationMs;
            for (size_t i = 0; i < frames.size(); ++i) {
                if (t < delaysMs[i]) return i;
                t -= delaysMs[i];
            }
            return frames.size() - 1;
        }
        return (tickMs / 600u) % frames.size();
    }

    Gdiplus::Bitmap* frameAt(unsigned tickMs) const {
        return frames.empty() ? nullptr : frames[frameIndex(tickMs)].get();
    }
};

// Fast-forward skip gate for Ctrl / sustained Right hold.
struct InputEdges {
    bool skipArmed = false;
    ULONGLONG rightSince = 0;

    void reset() { *this = InputEdges{}; }

    bool fastForward(bool ctrl, bool right, bool allowed, ULONGLONG now) {
        if (!allowed || (!ctrl && !right)) {
            skipArmed = !ctrl && !right;
            rightSince = 0;
            return false;
        }
        if (!skipArmed) return false;
        if (!right) rightSince = 0;
        else if (!rightSince) rightSince = now;
        return ctrl || (rightSince && now - rightSince >= 350);
    }
};

class Player {
    struct FrameSignature;
    using LayerFrames = std::array<size_t, 1 + ScriptVM::NumImages + ScriptVM::NumMsgs>;
public:
    static constexpr int Width = 800;
    static constexpr int Height = 600;

    Player() = default;
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;
    ~Player() { close(); }

    void setHeadless(bool headless) {
        headless_ = headless;
        audio_.setHeadless(headless);
    }

    void setHostVolumes(long bgmDb, long seDb) {
        audio_.setHostVolumes(bgmDb, seDb);
    }

    bool open(const std::filesystem::path& commonRoot, const std::filesystem::path& rootDir,
              const std::string& localeCode, const std::filesystem::path& savesDir) {
        close();
        if (localeCode != "jpn" && localeCode != "eng" && localeCode != "zh" &&
            localeCode != "kor" && localeCode != "rus") return false;
        locale_ = localeCode;
        commonRoot_ = commonRoot;
        if (!loadManifest(rootDir / L"manifest.json")) return false;
        {
            Gdiplus::GdiplusStartupInput input;
            if (Gdiplus::GdiplusStartup(&gdiToken_, &input, nullptr) != Gdiplus::Ok) return false;
        }
        root_ = rootDir;
        auto pickFont = [](std::initializer_list<const wchar_t*> candidates) -> const wchar_t* {
            for (const wchar_t* name : candidates) {
                if (availableFont(name)) return name;
            }
            return nullptr;
        };
        if (locale_ == "jpn") fontName_ = pickFont({L"Yu Gothic", L"Meiryo", L"MS Gothic", L"MS PGothic"});
        else if (locale_ == "eng") fontName_ = pickFont({L"Segoe UI", L"Arial"});
        else if (locale_ == "kor") fontName_ = pickFont({L"Malgun Gothic", L"Gulim", L"Dotum"});
        else if (locale_ == "rus") fontName_ = pickFont({L"Segoe UI", L"Arial", L"Tahoma"});
        else fontName_ = pickFont({L"Microsoft YaHei", L"Microsoft YaHei UI", L"SimHei", L"SimSun"});
        if (!fontName_) { close(); return false; }
        savePath_ = savesDir / L"heroine12.json";

        loadProgress();

        if (!initCanvas()) {
            close();
            return false;
        }

        vm_.setLocale(locale_);
        vm_.setAudio(&audio_, commonRoot_ / L"sound");
        vm_.setEmbDisplayMap(std::move(embDisplayMap_));
        vm_.setYokokuSubtitles(std::move(yokokuSubs_));
        vm_.setProviders({
            [this](const std::string& key) -> std::pair<int, int> {
                const auto* bmp = getChapterImage(key);
                return bmp ? std::make_pair(bmp->width, bmp->height) : std::make_pair(0, 0);
            },
            [this](const std::wstring& text, const FontState& font) -> double {
                return measureGlyphWidth(text, font);
            }
        });

        screen_ = Screen::Title;
        titleSel_ = 1;
        clockSel_ = nextUnclearedPalaceIndex();
        titleHover_.fill(0.0f);
        titleHover_[1] = 1.0f;
        clockHover_.fill(0.0f);
        if (clockSel_ >= 0 && clockSel_ < 13) clockHover_[static_cast<size_t>(clockSel_)] = 1.0f;
        storyScroll_ = 0.0f;
        storyMaxScroll_ = 800.0f;
        charaScroll_ = 0.0f;
        charaMaxScroll_ = 800.0f;
        scrollClamped_ = false;
        pauseOpen_ = pauseConfirm_ = confirmYes_ = false;
        pauseSel_ = 0;
        backlogOpen_ = false;
        backlogScrollY_ = backlogMaxScrollY_ = 0.0f;
        autoPlay_ = hideUi_ = fastForwardActive_ = false;
        clockBackdrop_.reset();
        transFromGen_ = 0;
        transFromFrames_ = {};
        lastDrawn_ = {};
        dirty_ = true;
        lastViewRect_ = {};
        exitRequested_ = false;
        elapsedMs_ = 0;
        elapsedAccum_ = 0.0;
        opened_ = true;
        return true;
    }

    void close() {
        opened_ = false;
        audio_.shutdown();
        embDisplayMap_.clear();
        yokokuSubs_.clear();
        cleared_.clear();
        backlogItems_.clear();
        palaces_.clear();
        storyParagraphs_.clear();
        ui_.clear();
        focused_ = true;
        releaseTexture();
        chapterBitmaps_.clear();
        missingImages_.clear();
        hasRetryableMisses_ = false;
        hubBitmaps_.clear();
        titleBackdrop_.reset();
        clockBackdrop_.reset();
        frameBuf_.reset();
        transFromBuf_.reset();
        transToBuf_.reset();
        measureFmt_.reset();
        measureGfx_.reset();
        measureBmp_.reset();
        fonts_.clear();
        advances_.clear();
        inkBounds_.clear();
        centeredInkCache_.clear();
        subtitleText_.clear();
        subtitleLines_.clear();
        fontName_ = nullptr;
        scrollClamped_ = false;
        elapsedMs_ = 0;
        elapsedAccum_ = 0.0;
        transFromGen_ = 0;
        transFromFrames_ = {};
        lastDrawn_ = {};
        dirty_ = true;
        if (gdiToken_) {
            Gdiplus::GdiplusShutdown(gdiToken_);
            gdiToken_ = 0;
        }
        // Reset may allocate a JS environment. Release graphics and audio first,
        // even on the exception path from Present.
        vm_.setYokokuSubtitles({});
        vm_.setEmbDisplayMap({});
        vm_.setAudio(nullptr, {});
        vm_.setProviders({});
        vm_.reset();
    }

    void releaseTexture() {
        if (texture_) {
            texture_->Release();
            texture_ = nullptr;
        }
        device_ = nullptr;
        lastViewRect_ = {};
        bufferW_ = bufferH_ = 0;
        dirty_ = true;
    }

    bool isOpen() const { return opened_; }
    bool exitRequested() const { return exitRequested_; }
    Screen screen() const { return screen_; }
    const ScriptVM& vm() const { return vm_; }
    ScriptVM& vm() { return vm_; }
    const std::set<int>& clearedPalaces() const { return cleared_; }
    enum class InputScreen : unsigned {
        Inactive = 0,
        Title,
        Story,
        Characters,
        Clock,
        ChapterReading,
        ChapterChoices,
        Pause,
        PauseConfirm,
        Backlog,
        HideUi,
    };

    bool reading() const {
        return screen_ == Screen::Chapter && !hideUi_ && !pauseOpen_ && !backlogOpen_ && !vm_.hasButtons();
    }
    InputScreen inputScreen() const {
        if (!opened_) return InputScreen::Inactive;
        switch (screen_) {
        case Screen::Title:      return InputScreen::Title;
        case Screen::Story:      return InputScreen::Story;
        case Screen::Characters: return InputScreen::Characters;
        case Screen::Clock:      return InputScreen::Clock;
        case Screen::Chapter:
            if (hideUi_) return InputScreen::HideUi;
            if (pauseOpen_) return pauseConfirm_ ? InputScreen::PauseConfirm : InputScreen::Pause;
            if (backlogOpen_) return InputScreen::Backlog;
            return vm_.hasButtons() ? InputScreen::ChapterChoices : InputScreen::ChapterReading;
        }
        return InputScreen::Inactive;
    }
#ifdef HEROINE12_VM_AUDIT
    friend struct PlayerAudit;
    const auto& auditSubtitle(const std::wstring& text) {
        layoutSubtitle(text);
        return subtitleLines_;
    }
    double auditSubtitleWidth(const std::wstring& text) { return measureGlyphWidth(text, subtitleFont_); }
    void auditHideInk(bool hide) { hideInk_ = hide; dirty_ = true; }
    size_t auditUploadCount() const { return uploadCount_; }
    bool auditLocaleBold(const FontState& f) {
        const auto& font = glyphFont(f);
        Gdiplus::FontFamily family;
        wchar_t name[LF_FACESIZE]{};
        return (font.GetStyle() & Gdiplus::FontStyleBold) && font.GetFamily(&family) == Gdiplus::Ok &&
               family.GetFamilyName(name, 0x0409) == Gdiplus::Ok && std::wcscmp(name, uiFontName()) == 0;
    }
#endif

    void setFocused(bool focused) {
        if (focused_ == focused) return;
        vm_.resetAutoTimer();
        focused_ = focused;
        audio_.suspend(!focused_ || pauseOpen_ || backlogOpen_ || hideUi_);
    }

    // Programmatic navigation for offline simulation/tests
    void enterScreen(Screen s) {
        if (s != Screen::Chapter) {
            audio_.stopAll();
            vm_.reset();
            pauseOpen_ = backlogOpen_ = false;
            autoPlay_ = fastForwardActive_ = false;
        }
        hideUi_ = false;
        pauseConfirm_ = false;
        screen_ = s;
        if (s == Screen::Title) {
            titleHover_.fill(0.0f);
            if (titleSel_ >= 0 && titleSel_ < 4) titleHover_[static_cast<size_t>(titleSel_)] = 1.0f;
        }
        if (s == Screen::Clock) {
            clockHover_.fill(0.0f);
            if (clockSel_ >= 0 && clockSel_ < 13) clockHover_[static_cast<size_t>(clockSel_)] = 1.0f;
        }
        if (s == Screen::Story) storyScroll_ = 0.0f;
        if (s == Screen::Characters) charaScroll_ = 0.0f;
        transFromGen_ = 0;
        transFromFrames_ = {};
        dirty_ = true;
    }

    bool startPalace(int palaceIndex) {
        if (palaceIndex < 0 || static_cast<size_t>(palaceIndex) >= palaces_.size()) return false;
        clockSel_ = palaceIndex;
        const auto& p = palaces_[static_cast<size_t>(palaceIndex)];
        wchar_t fname[32];
        swprintf_s(fname, L"%02d.json", p.id);
        audio_.stopAll();
        chapterBitmaps_.clear();
        for (auto it = missingImages_.begin(); it != missingImages_.end();) {
            if (!it->first.first) it = missingImages_.erase(it);
            else ++it;
        }
        hasRetryableMisses_ = std::any_of(missingImages_.begin(), missingImages_.end(), [](const auto& kv) {
            return kv.second.attempts < MaxImageAttempts;
        });
        if (!vm_.loadChapter(root_ / L"chapters" / fname, p.id)) {
            enterScreen(Screen::Clock);
            return false;
        }
        autoPlay_ = hideUi_ = fastForwardActive_ = false;
        screen_ = Screen::Chapter;
        pauseOpen_ = false;
        backlogOpen_ = false;
        backlogItems_.clear();
        backlogScrollY_ = backlogMaxScrollY_ = 0;
        pauseConfirm_ = false;
        transFromGen_ = 0;
        transFromFrames_ = {};
        dirty_ = true;
        // Run initial setup frame immediately so opening screen / Start button appears!
        vm_.update(0.0, false, false);
        if (vm_.fault() != ScriptVM::Fault::None) {
            enterScreen(Screen::Clock);
            return false;
        }
        return true;
    }

    void onMouseWheel(int delta) {
        if (!opened_ || !focused_ || !delta || hideUi_ || pauseOpen_) return;
        const float steps = static_cast<float>(delta) / WHEEL_DELTA;
        if (screen_ == Screen::Story)
            storyScroll_ = (std::clamp)(storyScroll_ - steps * 90, 0.0f, storyMaxScroll_);
        else if (screen_ == Screen::Characters)
            charaScroll_ = (std::clamp)(charaScroll_ - steps * 160, 0.0f, charaMaxScroll_);
        else if (screen_ == Screen::Chapter) {
            if (backlogOpen_) backlogScrollY_ = (std::clamp)(backlogScrollY_ - steps * 72, 0.0f, backlogMaxScrollY_);
            else if (delta > 0) openBacklog();
        }
    }

    void tick(double dtMs, vn_ingame::PadInput pad, bool fastForwardHeld = false,
              bool mouseMoved = false, double mouseVx = -1.0, double mouseVy = -1.0,
              bool mouseLeftClick = false, bool mouseRightClick = false) {
        if (!opened_ || !focused_ || !std::isfinite(dtMs) || dtMs < 0.0) return;
        elapsedAccum_ += (std::min)(dtMs, static_cast<double>(UINT_MAX));
        const double wholeMs = std::floor(elapsedAccum_);
        elapsedAccum_ -= wholeMs;
        const unsigned stepMs = wholeMs >= static_cast<double>(UINT_MAX)
            ? UINT_MAX
            : static_cast<unsigned>(wholeMs);
        elapsedMs_ += stepMs;
        if (headless_) audio_.tickHeadless(stepMs);

        // Exact main.js hover crossfade timing: 300ms fade-in, 100ms fade-out!
        const float stepIn = static_cast<float>((std::max)(0.0, dtMs) / 300.0);
        const float stepOut = static_cast<float>((std::max)(0.0, dtMs) / 100.0);
        if (screen_ == Screen::Title) {
            handleTitleInput(pad, mouseMoved, mouseVx, mouseVy, mouseLeftClick, mouseRightClick);
            for (int i = 0; i < 4; ++i) {
                float& h = titleHover_[static_cast<size_t>(i)];
                h = (i == titleSel_) ? (std::min)(1.0f, h + stepIn) : (std::max)(0.0f, h - stepOut);
            }
            return;
        }
        if (screen_ == Screen::Story) {
            if (mouseLeftClick) pad = panelClick(mouseVx, mouseVy, storyScroll_, storyMaxScroll_, 754, 86, 484);
            handleStoryInput(pad, mouseRightClick);
            return;
        }
        if (screen_ == Screen::Characters) {
            if (mouseLeftClick) pad = panelClick(mouseVx, mouseVy, charaScroll_, charaMaxScroll_, 777, 68, 514);
            handleCharactersInput(pad, mouseRightClick);
            return;
        }
        if (screen_ == Screen::Clock) {
            handleClockInput(pad, mouseMoved, mouseVx, mouseVy, mouseLeftClick, mouseRightClick);
            for (int i = 0; i < 13; ++i) {
                float& h = clockHover_[static_cast<size_t>(i)];
                h = (i == clockSel_) ? (std::min)(1.0f, h + stepIn) : (std::max)(0.0f, h - stepOut);
            }
            return;
        }

        // Screen::Chapter
        if (hideUi_) {
            if (mouseLeftClick || mouseRightClick || pad != vn_ingame::PadInput::None) hideUi_ = false;
            audio_.suspend(hideUi_);
            return;
        }
        if (pauseOpen_) {
            if (mouseMoved || mouseLeftClick) {
                const bool hit = hoverPause(mouseVx, mouseVy);
                if (mouseLeftClick) pad = hit ? vn_ingame::PadInput::Confirm : vn_ingame::PadInput::None;
            }
            handlePauseInput(pad, mouseRightClick);
            audio_.suspend(pauseOpen_ || backlogOpen_ || hideUi_);
            return;
        }
        if (backlogOpen_) {
            if (mouseLeftClick) pad = panelClick(mouseVx, mouseVy, backlogScrollY_, backlogMaxScrollY_, 762, 72, 488);
            handleBacklogInput(pad, mouseRightClick);
            audio_.suspend(backlogOpen_);
            return;
        }

        if (mouseRightClick || pad == vn_ingame::PadInput::Back) {
            vm_.resetAutoTimer();
            pauseOpen_ = true;
            pauseConfirm_ = false;
            pauseSel_ = 0;
            audio_.suspend(true);
            return;
        }
        if (mouseMoved && mouseVx >= 0.0 && mouseVy >= 0.0) {
            vm_.onMouseMove(mouseVx, mouseVy);
        }
        const bool readingBefore = reading();
        if (mouseLeftClick && mouseVx >= 0.0 && mouseVy >= 0.0) {
            autoPlay_ = false;
            vm_.onMouseClick(mouseVx, mouseVy);
        } else {
            switch (pad) {
            case vn_ingame::PadInput::Confirm:
                autoPlay_ = false;
                vm_.onConfirm();
                break;
            case vn_ingame::PadInput::Up:
                if (vm_.hasButtons()) vm_.onMoveSelection(-1);
                else { openBacklog(); return; }
                break;
            case vn_ingame::PadInput::Down:
                if (vm_.hasButtons()) vm_.onMoveSelection(+1);
                break;
            case vn_ingame::PadInput::Left:
                if (vm_.hasButtons()) vm_.onMoveSelection(-1);
                else autoPlay_ = !autoPlay_;
                break;
            case vn_ingame::PadInput::Right:
                if (vm_.hasButtons()) vm_.onMoveSelection(+1);
                break;
            default:
                break;
            }
        }

        const bool effFastForward = fastForwardHeld && readingBefore && reading();
        fastForwardActive_ = effFastForward;
        vm_.update(dtMs, autoPlay_, effFastForward);
        if (vm_.fault() != ScriptVM::Fault::None) {
            enterScreen(Screen::Clock);
            return;
        }
        if (vm_.finished()) {
            const int doneId = vm_.chapterId();
            if (doneId >= 1 && doneId <= 13) {
                cleared_.insert(doneId);
                saveProgress();
                // Advance cursor to next palace for effortless sequential playthrough!
                if (doneId < 13) clockSel_ = doneId; // 0-based index of doneId+1
            }
            audio_.stopAll();
            vm_.reset();
            screen_ = Screen::Clock;
        }
    }

    // Render current 800x600 virtual frame into frameBuf_ (also usable headlessly to save PNG!)
    bool renderToFrameBuffer() {
        if (!opened_ || !frameBuf_) return false;
        return renderSnapshot(computeFrameSignature());
    }

private:
    bool renderSnapshot(const FrameSignature& snapshot) {
        Gdiplus::Graphics g(frameBuf_.get());
        if (g.GetLastStatus() != Gdiplus::Ok) return false;
        setupGraphics(g);

        switch (screen_) {
        case Screen::Title:      renderTitle(g); break;
        case Screen::Story:      renderStory(g); break;
        case Screen::Characters: renderCharacters(g); break;
        case Screen::Clock:      renderClock(g); break;
        case Screen::Chapter:    renderChapter(g, snapshot); break;
        }
        return true;
    }

public:
    // Save current 800x600 frameBuf_ to PNG (for offline verification / visual audits)
    bool saveFramePng(const std::filesystem::path& outPath) {
        if (!renderToFrameBuffer()) return false;

        std::filesystem::create_directories(outPath.parent_path());
        return frameBuf_->Save(outPath.c_str(), &PngEncoder, nullptr) == Gdiplus::Ok;
    }

    // Present onto MBAACC's D3D9 device inside the centered 4:3 viewport (preserving 16:9 side panels!)
    bool draw(IDirect3DDevice9* device) {
        if (!device || !opened_) return false;
        if (device != device_) {
            releaseTexture();
            device_ = device;
        }
        if (hasRetryableMisses_) retryMissingImages(GetTickCount64());
        auto currentSig = computeFrameSignature();
        if (dirty_ || !texture_ || currentSig != lastDrawn_) {
            if (!texture_) {
                if (FAILED(device->CreateTexture(Width, Height, 1, 0, D3DFMT_A8R8G8B8,
                                                 D3DPOOL_MANAGED, &texture_, nullptr))) {
                    return false;
                }
            }
            scrollClamped_ = false;
            if (!renderSnapshot(currentSig)) return false;
            if (!player_common::uploadBitmapToTexture(*frameBuf_, texture_, Width, Height,
                                                      [this] { releaseTexture(); })) {
                return false;
            }
            lastDrawn_ = std::move(currentSig);
            dirty_ = scrollClamped_;
#ifdef HEROINE12_VM_AUDIT
            ++uploadCount_;
#endif
        }

        D3DVIEWPORT9 view{};
        if (FAILED(device->GetViewport(&view)) || !view.Width || !view.Height) return false;
        // The 4:3 viewport can be inset in a wider backbuffer. Get its actual
        // dimensions rather than assuming symmetric margins or client pixels.
        IDirect3DSurface9* target = nullptr;
        if (FAILED(device->GetRenderTarget(0, &target))) return false;
        D3DSURFACE_DESC desc{};
        const HRESULT described = target->GetDesc(&desc);
        target->Release();
        if (FAILED(described)) return false;

        player_common::D3D9StateBlockGuard backup(device);
        if (!backup) return false;

        bool drawn = false;
        if (SUCCEEDED(device->BeginScene())) {
            const float scale = (std::min)(view.Width / float(Width), view.Height / float(Height));
            const float x = view.X + (view.Width - Width * scale) * 0.5f - 0.5f;
            const float y = view.Y + (view.Height - Height * scale) * 0.5f - 0.5f;
            const float right = x + Width * scale;
            const float bottom = y + Height * scale;
            lastViewRect_ = {std::round(x + 0.5f), std::round(y + 0.5f),
                             std::round(right + 0.5f), std::round(bottom + 0.5f)};
            bufferW_ = static_cast<float>(desc.Width);
            bufferH_ = static_cast<float>(desc.Height);

            player_common::begin2DPass(device, false, D3DTEXF_LINEAR);
            device->SetTexture(0, texture_);
            drawn = player_common::drawTexturedQuad(device, x, y, right, bottom);
            device->EndScene();
        }
        return drawn;
    }

    bool mapClientToVirtual(float cx, float cy, float clientW, float clientH, double& vx, double& vy) const {
        if (clientW <= 0 || clientH <= 0 || !bufferW_ || !bufferH_) return false;
        return mapClientToVirtual(cx * bufferW_ / clientW, cy * bufferH_ / clientH, vx, vy);
    }

    // Backbuffer coordinates, also valid when the client is at native scale.
    bool mapClientToVirtual(float cx, float cy, double& vx, double& vy) const {
        const float w = lastViewRect_.right - lastViewRect_.left;
        const float h = lastViewRect_.bottom - lastViewRect_.top;
        if (w <= 1.0f || h <= 1.0f) return false;
        if (cx < lastViewRect_.left || cx >= lastViewRect_.right ||
            cy < lastViewRect_.top || cy >= lastViewRect_.bottom) return false;
        vx = (cx - lastViewRect_.left) * Width / w;
        vy = (cy - lastViewRect_.top) * Height / h;
        return true;
    }

private:
    struct ViewRectF { float left = 0, top = 0, right = 0, bottom = 0; };

    bool initCanvas() {
        frameBuf_ = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
        transFromBuf_ = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
        transToBuf_ = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
        measureBmp_ = std::make_unique<Gdiplus::Bitmap>(64, 64, PixelFormat32bppARGB);
        if (!frameBuf_ || !transFromBuf_ || !transToBuf_ || !measureBmp_ ||
            frameBuf_->GetLastStatus() != Gdiplus::Ok || transFromBuf_->GetLastStatus() != Gdiplus::Ok ||
            transToBuf_->GetLastStatus() != Gdiplus::Ok || measureBmp_->GetLastStatus() != Gdiplus::Ok)
            return false;
        measureGfx_ = std::make_unique<Gdiplus::Graphics>(measureBmp_.get());
        if (!measureGfx_ || measureGfx_->GetLastStatus() != Gdiplus::Ok) return false;
        setupGraphics(*measureGfx_);
        if (measureGfx_->GetLastStatus() != Gdiplus::Ok) return false;
        measureFmt_ = std::make_unique<Gdiplus::StringFormat>(Gdiplus::StringFormat::GenericTypographic());
        return measureFmt_ && measureFmt_->GetLastStatus() == Gdiplus::Ok &&
            measureFmt_->SetFormatFlags(measureFmt_->GetFormatFlags() |
                Gdiplus::StringFormatFlagsMeasureTrailingSpaces) == Gdiplus::Ok;
    }

    static void setupGraphics(Gdiplus::Graphics& g) {
        g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    }

    static bool availableFont(const wchar_t* name) {
        Gdiplus::FontFamily family(name);
        return family.GetLastStatus() == Gdiplus::Ok && family.IsStyleAvailable(Gdiplus::FontStyleBold);
    }
    const wchar_t* uiFontName() const { return fontName_; }
    const wchar_t* inkSample() const {
        return (locale_ == "eng" || locale_ == "rus") ? L"Hg" : locale_ == "kor" ? L"가" : L"国";
    }
    const std::wstring& ui(const char* key) const { return ui_.at(key); }
    std::filesystem::path artPath(const wchar_t* dir, const std::wstring& name) const {
        auto path = root_ / dir / name;
        std::error_code error;
        return std::filesystem::is_regular_file(path, error) ? path : commonRoot_ / dir / name;
    }

    static bool bitmapDimensions(double width, double height, int& w, int& h) {
        // GDI+ takes signed INT dimensions and byte stride. Validate before narrowing.
        if (!std::isfinite(width) || !std::isfinite(height) || width <= 0 || height <= 0 ||
            width > INT_MAX / 4 || height > INT_MAX) return false;
        const size_t cols = static_cast<size_t>(std::ceil(width));
        const size_t rows = static_cast<size_t>(std::ceil(height));
        if (cols > SIZE_MAX / sizeof(uint32_t) / rows || cols * rows > 16u * 1024 * 1024) return false;
        w = static_cast<int>(cols);
        h = static_cast<int>(rows);
        return true;
    }

    static uint32_t fontKey(const FontState& f) {
        return (static_cast<uint32_t>(fontPixels(f.size)) << 2) | (f.bold ? 2u : 0u) | (f.italic ? 1u : 0u);
    }

    const Gdiplus::Font& glyphFont(const FontState& f) {
        auto& font = fonts_[fontKey(f)];
        if (!font) {
            const int style = (f.bold ? Gdiplus::FontStyleBold : 0) | (f.italic ? Gdiplus::FontStyleItalic : 0);
            const auto family = uiFontName();
            font = std::make_unique<Gdiplus::Font>(family, static_cast<float>(fontPixels(f.size)), style, Gdiplus::UnitPixel);
            if (!font || font->GetLastStatus() != Gdiplus::Ok)
                font = std::make_unique<Gdiplus::Font>(uiFontName(), static_cast<float>(fontPixels(f.size)),
                    f.bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            if (!font || font->GetLastStatus() != Gdiplus::Ok) {
                font.reset();
                throw std::runtime_error("Heroine12 font creation failed");
            }
        }
        return *font;
    }

    double measureGlyphWidth(const std::wstring& text, const FontState& f) {
        if (!measureGfx_ || !measureFmt_) return static_cast<double>(text.size()) * fontPixels(f.size);
        const auto& font = glyphFont(f);
        auto& widths = advances_[&font];
        if (text.size() == 1) {
            auto it = widths.find(text[0]);
            if (it != widths.end()) return it->second;
        }
        Gdiplus::RectF box{};
        if (text.size() > INT_MAX || measureGfx_->MeasureString(text.c_str(), static_cast<INT>(text.size()), &font,
                Gdiplus::PointF(0, 0), measureFmt_.get(), &box) != Gdiplus::Ok ||
            !std::isfinite(box.Width) || box.Width < 0) return 0;
        double width = box.Width;
        if (width < 1 && !text.empty()) width = text[0] == L'\u3000' ? f.size : f.size * 0.35;
        if (text.size() == 1) widths[text[0]] = width;
        return width;
    }

    // GDI+ MeasureString includes cell leading and descent. Cache actual
    // grid-fitted glyph pixels once per font, excluding shadows and whitespace.
    std::pair<int, int> measureInk(const std::wstring& text, const FontState& f) {
        const auto& font = glyphFont(f);
        auto& bounds = inkBounds_[&font];
        const auto it = bounds.find(text);
        if (it != bounds.end()) return it->second;
        constexpr int pad = 4;
        int w, h;
        const double width = measureGlyphWidth(text, f);
        if (width <= 0 || !bitmapDimensions(width + 2 * pad, 2 * fontPixels(f.size) + 2 * pad, w, h)) return {};
        std::vector<uint32_t> pixels(static_cast<size_t>(w) * h);
        {
            Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(pixels.data()));
            if (bmp.GetLastStatus() != Gdiplus::Ok) return {};
            Gdiplus::Graphics g(&bmp);
            if (g.GetLastStatus() != Gdiplus::Ok) return {};
            setupGraphics(g);
            Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
            if (g.DrawString(text.c_str(), -1, &font, Gdiplus::PointF(float(pad), float(pad)),
                         Gdiplus::StringFormat::GenericTypographic(), &white) != Gdiplus::Ok) return {};
        }
        int top = h, bottom = 0;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                if ((pixels[static_cast<size_t>(y) * w + x] >> 24) < 64) continue;
                top = (std::min)(top, y);
                bottom = y + 1;
                break;
            }
        }
        return bounds[text] = bottom ? std::make_pair(top - pad, bottom - pad) : std::make_pair(0, 0);
    }

    bool loadManifest(const std::filesystem::path& path) try {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        if (j.is_discarded() || !j.is_object()) return false;

        if (j.contains("ui")) {
            if (j.at("locale") != locale_) return false;
            for (const auto& entry : legacyPlayerLabels()) {
                auto label = utf8ToWide(j.at("ui").at(entry.first).get<std::string>());
                if (label.empty()) return false;
                ui_.emplace(entry.first, std::move(label));
            }
        } else {
            if (commonRoot_ != path.parent_path() || locale_ != "zh") return false;
            ui_ = legacyPlayerLabels();
        }
        if (ui("pause").find(L"%d") == std::wstring::npos) return false;
        palaces_.clear();
        if (auto it = j.find("palaces"); it != j.end() && it->is_array()) {
            for (const auto& row : *it) {
                PalaceInfo p;
                p.id = row.value("id", 0);
                const auto hash = row.value("hash", std::string());
                if (p.id != static_cast<int>(palaces_.size()) + 1 || hash.size() != 32 ||
                    hash.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
                p.buttonFile = L"btn_" + utf8ToWide(hash) + L"_on.png";
                p.heading = utf8ToWide(row.value("name", std::string())) + L"　" +
                            utf8ToWide(row.value("boss", std::string()));
                p.subtitle = utf8ToWide(row.value("ep_title", std::string()));
                auto sub = utf8ToWide(row.value("ep_sub", std::string()));
                if (!sub.empty()) {
                    std::replace(sub.begin(), sub.end(), L'\n', L' ');
                    p.subtitle += L" — " + sub;
                }
                p.hasBattle = row.value("battle", false);
                p.clockX = row.value("x", 0);
                p.clockY = row.value("y", 0);
                palaces_.push_back(std::move(p));
            }
        }
        storyParagraphs_.clear();
        if (auto it = j.find("top_prologue"); it != j.end() && it->is_array()) {
            std::wstring intro;
            for (const auto& line : *it) {
                if (!line.is_string()) continue;
                if (!intro.empty()) intro.push_back(L'\n');
                intro += utf8ToWide(line.get<std::string>());
            }
            if (!intro.empty()) {
                storyParagraphs_.push_back({"intro", std::move(intro)});
                storyParagraphs_.push_back({"bold", ui("prologue")});
            }
        }
        if (auto it = j.find("story_paragraphs"); it != j.end() && it->is_array()) {
            for (const auto& row : *it) {
                StoryParagraph sp;
                sp.style = row.value("style", std::string("normal"));
                sp.text = utf8ToWide(row.value("text", std::string()));
                storyParagraphs_.push_back(std::move(sp));
            }
        }
        embDisplayMap_.clear();
        if (auto it = j.find("emb_display_names"); it != j.end() && it->is_object()) {
            for (auto entry = it->begin(); entry != it->end(); ++entry) {
                if (entry.value().is_string()) embDisplayMap_[entry.key()] = entry.value().get<std::string>();
            }
        }
        yokokuSubs_.clear();
        if (auto it = j.find("yokoku_subtitles"); it != j.end() && it->is_object()) {
            for (auto entry = it->begin(); entry != it->end(); ++entry) {
                if (!entry.value().is_array()) continue;
                const std::string keyHash = md5Hex(entry.key());
                std::vector<ScriptVM::YokokuCue> cues;
                for (const auto& c : entry.value()) {
                    // V2 manifests store the selected translation in the historical
                    // "zh" field, even in non-Chinese packs. Prefer an explicit locale.
                    const auto key = c.contains(locale_) ? locale_ : "zh";
                    cues.push_back({c.value("t", 0u), utf8ToWide(c.value(key, std::string()))});
                }
                yokokuSubs_[keyHash] = std::move(cues);
            }
        }
        return palaces_.size() == 13;
    } catch (const nlohmann::json::exception&) {
        return false;
    }

    void loadProgress() {
        cleared_.clear();
        std::ifstream in(savePath_, std::ios::binary);
        if (!in) return;
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        if (!j.is_object()) return;
        if (auto it = j.find("cleared"); it != j.end() && it->is_array()) {
            for (const auto& v : *it) {
                if (v.is_number_integer() && v >= 1 && v <= 13) cleared_.insert(v.get<int>());
            }
        }
    }

    void saveProgress() const {
        if (savePath_.empty()) return;
        nlohmann::json j;
        j["cleared"] = nlohmann::json::array();
        for (int id : cleared_) j["cleared"].push_back(id);
        if (!player_common::writeAtomicFile(savePath_, [&](std::ofstream& out) { out << j.dump(2); })) {
            OutputDebugStringW(L"Heroine12: progress write failed\n");
        }
    }

    int nextUnclearedPalaceIndex() const {
        for (size_t i = 0; i < palaces_.size(); ++i) {
            if (!cleared_.count(palaces_[i].id)) return static_cast<int>(i);
        }
        return 0;
    }

    static std::unique_ptr<CachedBitmap> loadBitmapFile(const std::filesystem::path& path) {
        auto src = std::make_unique<Gdiplus::Bitmap>(path.c_str());
        if (!src || src->GetLastStatus() != Gdiplus::Ok || !src->GetWidth() || !src->GetHeight()) return nullptr;
        auto cb = std::make_unique<CachedBitmap>();
        if (!bitmapDimensions(src->GetWidth(), src->GetHeight(), cb->width, cb->height)) return {};

        UINT dimCount = src->GetFrameDimensionsCount();
        UINT frameCount = 1;
        GUID dimId = Gdiplus::FrameDimensionTime;
        if (dimCount > 0) {
            std::vector<GUID> dims(dimCount);
            if (src->GetFrameDimensionsList(dims.data(), dimCount) != Gdiplus::Ok) return {};
            dimId = dims[0];
            frameCount = src->GetFrameCount(&dimId);
            if (!frameCount) return {};
        }
        if (src->GetLastStatus() != Gdiplus::Ok) return {};
        // Read native GIF PropertyTagFrameDelay (0x5100) for exact web frame timing (e.g. 600ms)
        std::vector<unsigned> gifDelays;
        if (frameCount > 1) {
            const UINT propSz = src->GetPropertyItemSize(0x5100u);
            if (propSz >= sizeof(Gdiplus::PropertyItem)) {
                std::vector<BYTE> propBuf(propSz);
                auto* pi = reinterpret_cast<Gdiplus::PropertyItem*>(propBuf.data());
                if (src->GetPropertyItem(0x5100u, propSz, pi) == Gdiplus::Ok && pi->value && pi->length >= 4) {
                    const UINT cnt = pi->length / 4;
                    const auto* vals = static_cast<const uint32_t*>(pi->value);
                    for (UINT i = 0; i < cnt && i < frameCount; ++i) {
                        const unsigned ms = vals[i] > 0 ? vals[i] * 10u : 600u;
                        gifDelays.push_back(ms);
                    }
                }
            }
        }
        // Pre-copy frames into independent 32bpp ARGB bitmaps for fast blitting (no file lock held!)
        for (UINT f = 0; f < frameCount && f < 8; ++f) {
            if (frameCount > 1 && src->SelectActiveFrame(&dimId, f) != Gdiplus::Ok) return {};
            auto copy = std::make_unique<Gdiplus::Bitmap>(cb->width, cb->height, PixelFormat32bppARGB);
            if (!copy || copy->GetLastStatus() != Gdiplus::Ok) return {};
            Gdiplus::Graphics cg(copy.get());
            if (cg.GetLastStatus() != Gdiplus::Ok ||
                cg.SetCompositingMode(Gdiplus::CompositingModeSourceCopy) != Gdiplus::Ok ||
                cg.DrawImage(src.get(), 0, 0, cb->width, cb->height) != Gdiplus::Ok) return {};
            cb->frames.push_back(std::move(copy));
            if (frameCount > 1) {
                const unsigned d = (f < gifDelays.size()) ? gifDelays[f] : 600u;
                cb->delaysMs.push_back(d);
                cb->totalDurationMs += d;
            }
        }
        // Measure opaque vertical ink bounds once for small UI/cursor sprites.
        if (!cb->frames.empty() && cb->width <= 64 && cb->height <= 64) {
            Gdiplus::Rect rect(0, 0, cb->width, cb->height);
            Gdiplus::BitmapData bd{};
            if (cb->frames[0]->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) == Gdiplus::Ok) {
                const auto* base = static_cast<const BYTE*>(bd.Scan0);
                int top = cb->height, bottom = 0;
                for (int y = 0; y < cb->height; ++y) {
                    const auto* row = reinterpret_cast<const uint32_t*>(base + static_cast<ptrdiff_t>(y) * bd.Stride);
                    for (int x = 0; x < cb->width; ++x) {
                        if ((row[x] >> 24) >= 64u) {
                            top = (std::min)(top, y);
                            bottom = y + 1;
                            break;
                        }
                    }
                }
                if (cb->frames[0]->UnlockBits(&bd) != Gdiplus::Ok) return {};
                if (bottom > top) {
                    cb->inkTop = top;
                    cb->inkBottom = bottom;
                }
            } else return {};
        }
        return cb;
    }

    // Key misses by resolved leaf so a different mapping retries immediately.
    // Bound retries per (hub, leaf) and only mark dirty when a missing image actually recovers.
    struct ImageMiss {
        int attempts = 0;
        ULONGLONG nextRetryAt = 0;
    };
    static constexpr int MaxImageAttempts = 3; // initial load + 2 retries
    std::map<std::pair<bool, std::wstring>, ImageMiss> missingImages_;
    bool hasRetryableMisses_ = false;

    void retryMissingImages(ULONGLONG now) {
        bool anyRetryable = false;
        for (auto it = missingImages_.begin(); it != missingImages_.end();) {
            if (it->second.attempts >= MaxImageAttempts) {
                ++it;
                continue;
            }
            if (now < it->second.nextRetryAt) {
                anyRetryable = true;
                ++it;
                continue;
            }
            const bool hub = it->first.first;
            const auto& leaf = it->first.second;
            auto bitmap = loadBitmapFile(artPath(hub ? L"hub" : L"image", leaf));
            if (bitmap) {
                if (hub) hubBitmaps_[leaf] = std::move(bitmap);
                it = missingImages_.erase(it);
                dirty_ = true;
            } else {
                ++it->second.attempts;
                it->second.nextRetryAt = now + 250;
                if (it->second.attempts < MaxImageAttempts) anyRetryable = true;
                ++it;
            }
        }
        hasRetryableMisses_ = anyRetryable;
    }

    std::unique_ptr<CachedBitmap> tryImage(bool hub, const std::wstring& leaf) {
        const auto now = GetTickCount64();
        const auto key = std::make_pair(hub, leaf);
        auto it = missingImages_.find(key);
        if (it != missingImages_.end() &&
            (it->second.attempts >= MaxImageAttempts || now < it->second.nextRetryAt)) {
            return {};
        }
        auto bitmap = loadBitmapFile(artPath(hub ? L"hub" : L"image", leaf));
        if (!bitmap) {
            if (it == missingImages_.end()) {
                missingImages_.emplace(key, ImageMiss{1, now + 250});
                hasRetryableMisses_ = true;
            } else {
                ++it->second.attempts;
                it->second.nextRetryAt = now + 250;
            }
        } else if (it != missingImages_.end()) {
            missingImages_.erase(it);
            dirty_ = true;
        }
        return bitmap;
    }

    const CachedBitmap* getHubImage(const std::wstring& filename) {
        auto it = hubBitmaps_.find(filename);
        if (it != hubBitmaps_.end()) return it->second.get();
        auto cb = tryImage(true, filename);
        if (!cb) return nullptr;
        const auto* ptr = cb.get();
        hubBitmaps_[filename] = std::move(cb);
        return ptr;
    }

    // The VM folds storage, frame, button and wait-glyph keys when it loads them.
    const CachedBitmap* getChapterImage(const std::string& k) {
        auto it = chapterBitmaps_.find(k);
        if (it != chapterBitmaps_.end()) return it->second.get();
        std::string rel = vm_.resolveImageFile(k);
        if (rel.empty()) return nullptr;
        const auto pos = rel.find_last_of("/\\");
        const std::string leaf = (pos != std::string::npos) ? rel.substr(pos + 1) : rel;
        auto cb = tryImage(false, utf8ToWide(leaf));
        if (!cb) return nullptr;
        const auto* ptr = cb.get();
        chapterBitmaps_[k] = std::move(cb);
        return ptr;
    }

    // ---- Hub Input Handlers ----
    void handleTitleInput(vn_ingame::PadInput pad, bool mouseMoved, double vx, double vy, bool click, bool rclick) {
        if (rclick || pad == vn_ingame::PadInput::Back) { exitRequested_ = true; return; }
        // 3 jewel buttons + purple star-gem back button
        const Gdiplus::RectF hit[4] = {
            {186, 448, 114, 118}, // Story
            {330, 428, 140, 146}, // Challenge (Zodiac Clock)
            {500, 448, 114, 118}, // Characters
            {708, 504, 70,  73},  // Back to Story Menu
        };
        if (mouseMoved && vx >= 0 && vy >= 0) {
            for (int i = 0; i < 4; ++i) {
                if (vx >= hit[i].X && vx <= hit[i].X + hit[i].Width &&
                    vy >= hit[i].Y && vy <= hit[i].Y + hit[i].Height) {
                    titleSel_ = i;
                    break;
                }
            }
        }
        if (click && vx >= 0 && vy >= 0) {
            for (int i = 0; i < 4; ++i) {
                if (vx >= hit[i].X && vx <= hit[i].X + hit[i].Width &&
                    vy >= hit[i].Y && vy <= hit[i].Y + hit[i].Height) {
                    titleSel_ = i;
                    activateTitleChoice();
                    return;
                }
            }
        }
        if (pad == vn_ingame::PadInput::Left || pad == vn_ingame::PadInput::Up) {
            titleSel_ = (titleSel_ + 3) % 4;
        } else if (pad == vn_ingame::PadInput::Right || pad == vn_ingame::PadInput::Down) {
            titleSel_ = (titleSel_ + 1) % 4;
        } else if (pad == vn_ingame::PadInput::Confirm) {
            activateTitleChoice();
        }
    }

    void activateTitleChoice() {
        if (titleSel_ == 0) enterScreen(Screen::Story);
        else if (titleSel_ == 1) enterScreen(Screen::Clock);
        else if (titleSel_ == 2) enterScreen(Screen::Characters);
        else exitRequested_ = true;
    }

    static vn_ingame::PadInput panelClick(double x, double y, float& scroll, float limit,
                                           float barX, float top, float height) {
        using Input = vn_ingame::PadInput;
        if (x >= 674 && x < 754 && y >= 25 && y < 60) return Input::Back;
        if (y < top || y >= top + height || x < 28 || x > barX + 10) return Input::None;
        if (x >= barX - 10) {
            scroll = limit * (std::clamp)(static_cast<float>((y - top - 16) / (height - 32)), 0.0f, 1.0f);
            return Input::None;
        }
        return y < top + height * 0.5f ? Input::Up : Input::Down;
    }

    void drawPanelBack(Gdiplus::Graphics& g, bool close = false) {
        Gdiplus::Font font(uiFontName(), 15.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush bg(close ? Gdiplus::Color(165, 60, 64, 100) : Gdiplus::Color(205, 255, 243, 216));
        Gdiplus::Pen border(Gdiplus::Color(200, 193, 153, 80));
        g.FillRectangle(&bg, 674, 27, 80, 30);
        g.DrawRectangle(&border, 674, 27, 80, 30);
        drawCenteredButtonText(g, close ? ui("close") : ui("back"), font, Gdiplus::RectF(674.0f, 27.0f, 80.0f, 30.0f),
                               close ? Gdiplus::Color(255, 253, 235, 182) : Gdiplus::Color(255, 112, 60, 29),
                               Gdiplus::Color(0, 0, 0, 0), 0);
    }

    void handleStoryInput(vn_ingame::PadInput pad, bool rclick) {
        if (rclick || pad == vn_ingame::PadInput::Back) { screen_ = Screen::Title; return; }
        if (pad == vn_ingame::PadInput::Down) storyScroll_ = (std::min)(storyMaxScroll_, storyScroll_ + 90.0f);
        else if (pad == vn_ingame::PadInput::Up) storyScroll_ = (std::max)(0.0f, storyScroll_ - 90.0f);
        else if (pad == vn_ingame::PadInput::Right) storyScroll_ = (std::min)(storyMaxScroll_, storyScroll_ + 260.0f);
        else if (pad == vn_ingame::PadInput::Left) storyScroll_ = (std::max)(0.0f, storyScroll_ - 260.0f);
        else if (pad == vn_ingame::PadInput::Confirm) {
            if (storyScroll_ >= storyMaxScroll_ - 20.0f) screen_ = Screen::Title;
            else storyScroll_ = (std::min)(storyMaxScroll_, storyScroll_ + 260.0f);
        }
    }

    void handleCharactersInput(vn_ingame::PadInput pad, bool rclick) {
        if (rclick || pad == vn_ingame::PadInput::Back) { screen_ = Screen::Title; return; }
        if (pad == vn_ingame::PadInput::Down || pad == vn_ingame::PadInput::Right) {
            charaScroll_ = (std::min)(charaMaxScroll_, charaScroll_ + 160.0f);
        } else if (pad == vn_ingame::PadInput::Up || pad == vn_ingame::PadInput::Left) {
            charaScroll_ = (std::max)(0.0f, charaScroll_ - 160.0f);
        } else if (pad == vn_ingame::PadInput::Confirm) {
            if (charaScroll_ >= charaMaxScroll_ - 10.0f) screen_ = Screen::Title;
            else charaScroll_ = (std::min)(charaMaxScroll_, charaScroll_ + 160.0f);
        }
    }

    static Gdiplus::RectF palaceRect(const PalaceInfo& p, const CachedBitmap& image) {
        constexpr float sx = 596.0f / 1102.0f, sy = 450.0f / 832.0f;
        return {102 + p.clockX * sx, 70 + p.clockY * sy, image.width * sx, image.height * sy};
    }

    int palaceAt(double x, double y) {
        for (size_t i = palaces_.size(); i-- > 0;) {
            const auto& p = palaces_[i];
            const auto* image = getHubImage(p.buttonFile);
            if (!image || image->width <= 0 || image->height <= 0) continue;
            const auto rect = palaceRect(p, *image);
            if (x < rect.X || y < rect.Y || x >= rect.GetRight() || y >= rect.GetBottom()) continue;
            const int px = (std::clamp)(static_cast<int>((x - rect.X) * image->width / rect.Width),
                                        0, image->width - 1);
            const int py = (std::clamp)(static_cast<int>((y - rect.Y) * image->height / rect.Height),
                                        0, image->height - 1);
            Gdiplus::Color pixel;
            if (image->frameAt(0)->GetPixel(px, py, &pixel) == Gdiplus::Ok && pixel.GetA() > 16)
                return static_cast<int>(i);
        }
        return -1;
    }

    void handleClockInput(vn_ingame::PadInput pad, bool mouseMoved, double vx, double vy, bool click, bool rclick) {
        if (rclick || pad == vn_ingame::PadInput::Back) { enterScreen(Screen::Title); return; }
        if (mouseMoved || click) {
            const int hit = palaceAt(vx, vy);
            if (hit >= 0) clockSel_ = hit;
            if (click && hit >= 0) { startPalace(hit); return; }
        }
        const int n = static_cast<int>(palaces_.size());
        if (pad == vn_ingame::PadInput::Right || pad == vn_ingame::PadInput::Down) {
            clockSel_ = (clockSel_ + 1) % n;
        } else if (pad == vn_ingame::PadInput::Left || pad == vn_ingame::PadInput::Up) {
            clockSel_ = (clockSel_ + n - 1) % n;
        } else if (pad == vn_ingame::PadInput::Confirm) {
            startPalace(clockSel_);
        }
    }

    struct BacklogEntry {
        std::wstring text;
        float top, height;
    };
    static constexpr float BacklogWidth = 704, BacklogHeight = 488;
    static Gdiplus::RectF backlogLayout(float y) {
        return {44, y, BacklogWidth, 32767};
    }
    void openBacklog() {
        vm_.resetAutoTimer();
        backlogOpen_ = true;
        audio_.suspend(true);
        backlogItems_.clear();
        if (!measureGfx_) throw std::runtime_error("Heroine12 graphics unavailable");
        Gdiplus::Font font(uiFontName(), 16.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        float y = 0;
        for (auto& text : vm_.historySnapshot()) {
            Gdiplus::RectF bounds{};
            measureGfx_->MeasureString(text.c_str(), -1, &font, backlogLayout(0), &bounds);
            const float height = std::ceil(bounds.Height);
            backlogItems_.push_back({std::move(text), y, height});
            y += height + 10;
        }
        backlogMaxScrollY_ = (std::max)(0.0f, y - BacklogHeight);
        backlogScrollY_ = backlogMaxScrollY_;
    }

    void handleBacklogInput(vn_ingame::PadInput pad, bool rclick) {
        if (rclick || pad == vn_ingame::PadInput::Back || pad == vn_ingame::PadInput::Confirm) {
            backlogOpen_ = false;
            return;
        }
        if (pad == vn_ingame::PadInput::Up) onMouseWheel(WHEEL_DELTA);
        else if (pad == vn_ingame::PadInput::Down) onMouseWheel(-WHEEL_DELTA);
    }

    bool hoverPause(double x, double y) {
        if (pauseConfirm_) {
            if (y < 306 || y >= 348 || x < 250 || x >= 550 || (x >= 390 && x < 410)) return false;
            confirmYes_ = x < 390;
        } else {
            if (x < 236 || x >= 564 || y < 157 || y >= 451 || std::fmod(y - 157, 42) >= 34) return false;
            pauseSel_ = static_cast<int>((y - 157) / 42);
        }
        return true;
    }

    void handlePauseInput(vn_ingame::PadInput pad, bool rclick) {
        using Input = vn_ingame::PadInput;
        if (pauseConfirm_) {
            if (rclick || pad == Input::Back) pauseConfirm_ = false;
            else if (pad == Input::Left || pad == Input::Right || pad == Input::Up || pad == Input::Down)
                confirmYes_ = !confirmYes_;
            else if (pad == Input::Confirm) {
                pauseConfirm_ = false;
                if (confirmYes_) {
                    if (pauseSel_ == 5) enterScreen(Screen::Clock);
                    else { pauseOpen_ = false; audio_.stopAll(); vm_.reset(); exitRequested_ = true; }
                }
            }
            return;
        }
        if (rclick || pad == vn_ingame::PadInput::Back) { pauseOpen_ = false; return; }
        constexpr int kItems = 7;
        if (pad == vn_ingame::PadInput::Up) pauseSel_ = (pauseSel_ + kItems - 1) % kItems;
        else if (pad == vn_ingame::PadInput::Down) pauseSel_ = (pauseSel_ + 1) % kItems;
        else if (pad == vn_ingame::PadInput::Confirm) {
            switch (pauseSel_) {
            case 0: pauseOpen_ = false; break;
            case 1: autoPlay_ = !autoPlay_; break;
            case 2: pauseOpen_ = false; openBacklog(); break;
            case 3: pauseOpen_ = false; hideUi_ = true; break;
            case 4:
                if (vm_.canSkipWait()) { pauseOpen_ = false; vm_.forceSkipWait(); }
                break;
            case 5: case 6: pauseConfirm_ = true; confirmYes_ = false; break;
            }
        }
    }

    // ---- Rendering Helpers ----
    static void drawOutlinedTextBrushes(Gdiplus::Graphics& g, const std::wstring& text,
                                        const Gdiplus::Font& font, float x, float y,
                                        Gdiplus::SolidBrush& fillBrush, Gdiplus::SolidBrush& outlineBrush,
                                        int outlinePx = 2, const Gdiplus::StringFormat* fmt = nullptr) {
        if (text.empty()) return;
        if (outlinePx > 0) {
            for (int dy = -outlinePx; dy <= outlinePx; ++dy) {
                for (int dx = -outlinePx; dx <= outlinePx; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    if (dx * dx + dy * dy > outlinePx * outlinePx + 1) continue;
                    g.DrawString(text.c_str(), -1, &font, Gdiplus::PointF(x + dx, y + dy), fmt, &outlineBrush);
                }
            }
        }
        g.DrawString(text.c_str(), -1, &font, Gdiplus::PointF(x, y), fmt, &fillBrush);
    }

    static void drawOutlinedText(Gdiplus::Graphics& g, const std::wstring& text,
                                 const Gdiplus::Font& font, float x, float y,
                                 Gdiplus::Color fill, Gdiplus::Color outline, int outlinePx = 2,
                                 const Gdiplus::StringFormat* fmt = nullptr) {
        if (text.empty()) return;
        Gdiplus::SolidBrush ob(outline);
        Gdiplus::SolidBrush fb(fill);
        drawOutlinedTextBrushes(g, text, font, x, y, fb, ob, outlinePx, fmt);
    }

    // Measure exact rendered glyph ink bounds once per (text, size, style) so
    // button labels center cleanly both horizontally and vertically inside any rect.
    Gdiplus::RectF measureButtonInk(const std::wstring& text, const Gdiplus::Font& font) {
        if (!std::isfinite(font.GetSize()) || font.GetSize() <= 0 || font.GetSize() > MaxFontPixels) return {};
        const int sizeTenths = static_cast<int>(std::lround(font.GetSize() * 10.0f));
        const int style = static_cast<int>(font.GetStyle());
        const auto key = std::make_tuple(text, sizeTenths, style);
        const auto it = centeredInkCache_.find(key);
        if (it != centeredInkCache_.end()) return it->second;

        Gdiplus::RectF box{};
        if (!measureGfx_ || text.size() > INT_MAX ||
            measureGfx_->MeasureString(text.c_str(), static_cast<INT>(text.size()), &font, Gdiplus::PointF(0, 0),
                Gdiplus::StringFormat::GenericTypographic(), &box) != Gdiplus::Ok ||
            box.Width < 0 || box.Height < 0) return {};
        constexpr int pad = 6;
        int w, h;
        if (!bitmapDimensions(double(box.Width) + 2 * pad,
                double((std::max)(box.Height, font.GetSize() * 1.8f)) + 2 * pad, w, h)) return {};
        std::vector<uint32_t> pixels(static_cast<size_t>(w) * h, 0);
        {
            Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(pixels.data()));
            if (bmp.GetLastStatus() != Gdiplus::Ok) return {};
            Gdiplus::Graphics g(&bmp);
            if (g.GetLastStatus() != Gdiplus::Ok) return {};
            setupGraphics(g);
            Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
            if (g.DrawString(text.c_str(), -1, &font, Gdiplus::PointF(static_cast<float>(pad), static_cast<float>(pad)),
                         Gdiplus::StringFormat::GenericTypographic(), &white) != Gdiplus::Ok) return {};
        }
        int minX = w, maxX = -1, minY = h, maxY = -1;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                if ((pixels[static_cast<size_t>(y) * w + x] >> 24) < 64) continue;
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
        Gdiplus::RectF ink = (maxX >= minX && maxY >= minY)
            ? Gdiplus::RectF(static_cast<float>(minX - pad), static_cast<float>(minY - pad),
                             static_cast<float>(maxX - minX + 1), static_cast<float>(maxY - minY + 1))
            : Gdiplus::RectF(0.0f, 0.0f, box.Width, box.Height);
        return centeredInkCache_[key] = ink;
    }

    void drawCenteredButtonText(Gdiplus::Graphics& g, const std::wstring& text,
                                const Gdiplus::Font& font, const Gdiplus::RectF& rect,
                                Gdiplus::Color fill, Gdiplus::Color outline, int outlinePx = 1) {
        if (text.empty()) return;
        const Gdiplus::RectF ink = measureButtonInk(text, font);
        if ((ink.Width > rect.Width - 6 || ink.Height > rect.Height - 4) && font.GetSize() > 10.0f) {
            Gdiplus::Font smaller(uiFontName(), font.GetSize() - 1.0f, font.GetStyle(), Gdiplus::UnitPixel);
            drawCenteredButtonText(g, text, smaller, rect, fill, outline, outlinePx);
            return;
        }
        // On a half-pixel tie, leave the spare pixel to the right for the outline.
        const float drawX = std::floor(rect.X + (rect.Width - ink.Width) * 0.5f - ink.X);
        const float drawY = std::round(rect.Y + (rect.Height - ink.Height) * 0.5f - ink.Y);
        drawOutlinedText(g, text, font, drawX, drawY, fill, outline, outlinePx,
                         Gdiplus::StringFormat::GenericTypographic());
    }

    static void drawBitmapAlpha(Gdiplus::Graphics& g, Gdiplus::Bitmap* bmp, const Gdiplus::RectF& dst, float alpha,
                                float srcX = 0.0f, float srcWidth = 0.0f) {
        if (!bmp || alpha <= 0.002f) return;
        if (alpha >= 0.998f) {
            if (srcWidth > 0.0f)
                g.DrawImage(bmp, dst, srcX, 0.0f, srcWidth, static_cast<float>(bmp->GetHeight()), Gdiplus::UnitPixel);
            else
                g.DrawImage(bmp, dst);
            return;
        }
        Gdiplus::ImageAttributes ia;
        player_common::setAlphaAttributes(ia, alpha);
        g.DrawImage(bmp, dst, srcX, 0.0f, srcWidth > 0.0f ? srcWidth : static_cast<float>(bmp->GetWidth()),
                    static_cast<float>(bmp->GetHeight()), Gdiplus::UnitPixel, &ia);
    }

    void drawCroppedBg(Gdiplus::Graphics& g, const wchar_t* name) {
        const auto* bg = getHubImage(name);
        if (!bg || !bg->frameAt(0)) return;
        // Center-crop 2260x1080 cleanly to exact 4:3 (1440x1080) so stars/nebula never stretch!
        const float targetAspect = float(Width) / float(Height);
        float srcW = static_cast<float>(bg->width);
        float srcH = static_cast<float>(bg->height);
        float srcX = 0.0f, srcY = 0.0f;
        if (srcW / srcH > targetAspect) {
            const float nw = srcH * targetAspect;
            srcX = (srcW - nw) * 0.5f;
            srcW = nw;
        } else {
            const float nh = srcW / targetAspect;
            srcY = (srcH - nh) * 0.5f;
            srcH = nh;
        }
        g.DrawImage(bg->frameAt(0), Gdiplus::RectF(0.0f, 0.0f, float(Width), float(Height)),
                    srcX, srcY, srcW, srcH, Gdiplus::UnitPixel);
    }

    // Ornate champagne-gold double-line cosmic glass frame matching the Zodiac Clock border
    static void drawOrnateCosmicBox(Gdiplus::Graphics& g, float x, float y, float w, float h, BYTE bgAlpha = 220) {
        Gdiplus::LinearGradientBrush fill(Gdiplus::PointF(x, y), Gdiplus::PointF(x, y + h),
                                          Gdiplus::Color(bgAlpha, 10, 12, 42),
                                          Gdiplus::Color(bgAlpha, 4, 5, 22));
        g.FillRectangle(&fill, x, y, w, h);
        Gdiplus::Pen outerPen(Gdiplus::Color(235, 232, 200, 120), 1.8f);
        Gdiplus::Pen innerPen(Gdiplus::Color(145, 168, 138, 76), 1.0f);
        g.DrawRectangle(&outerPen, x, y, w, h);
        g.DrawRectangle(&innerPen, x + 4.0f, y + 4.0f, w - 8.0f, h - 8.0f);
        // Subtle gold corner accents
        Gdiplus::SolidBrush corner(Gdiplus::Color(235, 248, 224, 150));
        const float cs = 5.0f;
        g.FillRectangle(&corner, x - 1.0f, y - 1.0f, cs, cs);
        g.FillRectangle(&corner, x + w - cs + 1.0f, y - 1.0f, cs, cs);
        g.FillRectangle(&corner, x - 1.0f, y + h - cs + 1.0f, cs, cs);
        g.FillRectangle(&corner, x + w - cs + 1.0f, y + h - cs + 1.0f, cs, cs);
    }

    Gdiplus::Bitmap* ensureTitleBackdrop() {
        if (titleBackdrop_) return titleBackdrop_.get();
        const auto* bg = getHubImage(L"bg_body02.jpg");
        const auto* top = getHubImage(L"top.jpg");
        if (!bg || !bg->frameAt(0) || !top || !top->frameAt(0)) return nullptr;

        // top.jpg (900x1021) is cut pixel-for-pixel from bg_body02.jpg (2260x1080) at x=(bgW-900)/2=680, y=0.
        // Composite upper 602px of top.jpg (all 5 heroines + golden logo + subtitle, above prose)
        // directly onto bg_body02.jpg at 1:1 native pixel coordinates with ZERO side-feathering on Ciel/Heroine X,
        // then scale the unified canvas cleanly to 800x600!
        constexpr float targetHeroW = 636.0f;
        const float scale = targetHeroW / static_cast<float>(top->width);
        const int cropH = (std::min)(top->height, 602);
        const int srcW = (std::min)(bg->width, static_cast<int>(std::round(static_cast<float>(Width) / scale)));
        const int srcH = (std::min)(bg->height, static_cast<int>(std::round(static_cast<float>(Height) / scale)));
        const int srcX = (bg->width - srcW) / 2;
        const int heroOffX = (bg->width - top->width) / 2 - srcX;

        auto stage = std::make_unique<Gdiplus::Bitmap>(srcW, srcH, PixelFormat32bppARGB);
        {
            if (!stage || stage->GetLastStatus() != Gdiplus::Ok) return nullptr;
            Gdiplus::Graphics sg(stage.get());
            if (sg.GetLastStatus() != Gdiplus::Ok) return nullptr;
            sg.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
            sg.DrawImage(bg->frameAt(0), Gdiplus::Rect(0, 0, srcW, srcH),
                         srcX, 0, srcW, srcH, Gdiplus::UnitPixel);
            sg.DrawImage(top->frameAt(0), Gdiplus::Rect(heroOffX, 0, top->width, cropH),
                         0, 0, top->width, cropH, Gdiplus::UnitPixel);
        }

        auto out = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
        {
            if (!out || out->GetLastStatus() != Gdiplus::Ok) return nullptr;
            Gdiplus::Graphics og(out.get());
            if (og.GetLastStatus() != Gdiplus::Ok) return nullptr;
            og.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
            og.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            og.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            og.DrawImage(stage.get(), Gdiplus::Rect(0, 0, Width, Height),
                         0, 0, srcW, srcH, Gdiplus::UnitPixel);
        }
        titleBackdrop_ = std::move(out);
        return titleBackdrop_.get();
    }

    Gdiplus::Bitmap* ensureClockBackdrop() {
        if (clockBackdrop_) return clockBackdrop_.get();
        const auto* bg = getHubImage(L"bg_body02.jpg");
        const auto* logo = getHubImage(L"img_logo03.png");
        const auto* clk = getHubImage(L"bg_db63b7e51abcf05f33deaad6a6440acd.jpg");
        if (!bg || !bg->frameAt(0) || !logo || !logo->frameAt(0) || !clk || !clk->frameAt(0)) return nullptr;

        auto out = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
        if (!out || out->GetLastStatus() != Gdiplus::Ok) return nullptr;
        {
            Gdiplus::Graphics og(out.get());
            if (og.GetLastStatus() != Gdiplus::Ok) return nullptr;
            setupGraphics(og);
            og.Clear(Gdiplus::Color(255, 2, 0, 54));
            drawCroppedBg(og, L"bg_body02.jpg");
            const float lh = 60.0f;
            const float lw = logo->width * (lh / float(logo->height));
            og.DrawImage(logo->frameAt(0), Gdiplus::RectF((Width - lw) * 0.5f, 4.0f, lw, lh));
            og.DrawImage(clk->frameAt(0), Gdiplus::RectF(102.0f, 70.0f, 596.0f, 450.0f));
        }
        clockBackdrop_ = std::move(out);
        return clockBackdrop_.get();
    }

    // ---- Hub Screens Rendering ----
    void renderTitle(Gdiplus::Graphics& g) {
        g.Clear(Gdiplus::Color(255, 2, 0, 54));
        if (auto* backdrop = ensureTitleBackdrop()) {
            g.DrawImage(backdrop, Gdiplus::Rect(0, 0, Width, Height));
        } else {
            drawCroppedBg(g, L"bg_body02.jpg");
        }

        // 3 iconic star-jewel medallions + purple back star-gem (exact main.js 300ms/100ms crossfade!)
        const wchar_t* offFiles[4] = {L"nav_story_off.png", L"nav_challenge_off.png", L"nav_character_off.png", L"btn_back_off.png"};
        const wchar_t* onFiles[4]  = {L"nav_story_on.png",  L"nav_challenge_on.png",  L"nav_character_on.png",  L"btn_back_on.png"};
        const Gdiplus::RectF baseRects[4] = {
            {186, 448, 114, 118},
            {330, 428, 140, 146},
            {500, 448, 114, 118},
            {708, 504, 70,  73},
        };
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(elapsedMs_) * 0.006f);
        for (int i = 0; i < 4; ++i) {
            const float hv = titleHover_[static_cast<size_t>(i)];
            const float lift = 1.0f + 0.055f * hv;
            const float rw = baseRects[i].Width * lift;
            const float rh = baseRects[i].Height * lift;
            const Gdiplus::RectF rc(
                baseRects[i].X + (baseRects[i].Width - rw) * 0.5f,
                baseRects[i].Y + (baseRects[i].Height - rh) * 0.5f,
                rw, rh);
            // Soft radial starlight aura behind focused jewel (no hard ring or floating arrow!)
            if (hv > 0.02f) {
                Gdiplus::GraphicsPath gp;
                gp.AddEllipse(rc.X - 18.0f, rc.Y - 18.0f, rc.Width + 36.0f, rc.Height + 36.0f);
                Gdiplus::PathGradientBrush pgb(&gp);
                pgb.SetCenterColor(Gdiplus::Color(static_cast<BYTE>((105 + 45 * pulse) * hv), 255, 232, 138));
                Gdiplus::Color edge(0, 255, 220, 96);
                INT cnt = 1;
                pgb.SetSurroundColors(&edge, &cnt);
                g.FillPath(&pgb, &gp);
            }
            if (const auto* offBmp = getHubImage(offFiles[i])) {
                drawBitmapAlpha(g, offBmp->frameAt(0), rc, 1.0f - hv);
            }
            if (const auto* onBmp = getHubImage(onFiles[i])) {
                drawBitmapAlpha(g, onBmp->frameAt(0), rc, hv);
            }
        }
    }

    void renderStory(Gdiplus::Graphics& g) {
        g.Clear(Gdiplus::Color(255, 255, 229, 229));
        drawCroppedBg(g, L"bg_body01.jpg");

        // Ornate warm parchment scroll matching bg_story.jpg
        Gdiplus::SolidBrush panel(Gdiplus::Color(242, 255, 250, 238));
        Gdiplus::Pen outerPen(Gdiplus::Color(255, 196, 152, 72), 2.5f);
        Gdiplus::Pen innerPen(Gdiplus::Color(160, 212, 174, 102), 1.0f);
        g.FillRectangle(&panel, 36.0f, 16.0f, 728.0f, 568.0f);
        g.DrawRectangle(&outerPen, 36.0f, 16.0f, 728.0f, 568.0f);
        g.DrawRectangle(&innerPen, 41.0f, 21.0f, 718.0f, 558.0f);

        // Header with original logo
        if (const auto* logo = getHubImage(L"img_logo02.png")) {
            const float lh = 48.0f;
            const float lw = logo->width * (lh / float(logo->height));
            g.DrawImage(logo->frameAt(0), Gdiplus::RectF(56.0f, 26.0f, lw, lh));
        }
        Gdiplus::Font titleFont(uiFontName(), 22.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::StringFormat center;
        center.SetAlignment(Gdiplus::StringAlignmentCenter);
        drawOutlinedText(g, ui("story"), titleFont, 400.0f, 36.0f,
                         Gdiplus::Color(255, 112, 60, 29), Gdiplus::Color(180, 255, 248, 224), 1, &center);
        drawPanelBack(g);
        Gdiplus::Pen rulePen(Gdiplus::Color(130, 196, 152, 72), 1.0f);
        g.DrawLine(&rulePen, 56.0f, 78.0f, 744.0f, 78.0f);

        Gdiplus::GraphicsState st = g.Save();
        g.SetClip(Gdiplus::Rect(50, 84, 700, 488));
        float y = 90.0f - storyScroll_;
        Gdiplus::Font bodyFont(uiFontName(), 15.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::Font boldFont(uiFontName(), 16.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

        for (const auto& para : storyParagraphs_) {
            const bool isBold = (para.style != "normal" && para.style != "intro");
            Gdiplus::Color col(255, 99, 75, 33);
            if (para.style == "hasako") col = Gdiplus::Color(255, 204, 0, 0);
            else if (para.style == "satsuki") col = Gdiplus::Color(255, 64, 77, 191);
            else if (para.style == "ries") col = Gdiplus::Color(255, 67, 143, 86);
            else if (para.style == "sion") col = Gdiplus::Color(255, 154, 98, 202);
            else if (para.style == "ciel") col = Gdiplus::Color(255, 232, 98, 0);
            else if (para.style == "heroinex") col = Gdiplus::Color(255, 52, 148, 176);
            else if (para.style == "bold") col = Gdiplus::Color(255, 112, 60, 29);

            const Gdiplus::Font& f = isBold ? boldFont : bodyFont;
            Gdiplus::RectF layout(58.0f, y, 684.0f, 1200.0f);
            Gdiplus::RectF measured{};
            g.MeasureString(para.text.c_str(), -1, &f, layout, &measured);
            if (y + measured.Height >= 78.0f && y <= 576.0f) {
                Gdiplus::SolidBrush br(col);
                g.DrawString(para.text.c_str(), -1, &f, layout, nullptr, &br);
            }
            y += measured.Height + 12.0f;
        }
        // Only the illustrated START-to-GOAL section of the 893 x 1817 page.
        // Preserve its aspect ratio and keep the bottom edge above the guide.
        if (const auto* story = getHubImage(L"bg_story.jpg")) {
            constexpr float width = 628, height = width * 464 / 636;
            const Gdiplus::RectF dst((Width - width) / 2, y, width, height);
            if (dst.GetBottom() > 84 && y < 572)
                g.DrawImage(story->frameAt(0), dst, 128.0f, 1218.0f, 636.0f, 464.0f, Gdiplus::UnitPixel);
            y += height + 4;
        }
        storyMaxScroll_ = (std::max)(0.0f, (y + storyScroll_) - 560.0f);
        if (storyScroll_ > storyMaxScroll_) {
            if (storyScroll_ - storyMaxScroll_ > 0.01f) scrollClamped_ = true;
            storyScroll_ = storyMaxScroll_;
        }
        g.Restore(st);

        if (storyMaxScroll_ > 1.0f) {
            const float ratio = (std::clamp)(storyScroll_ / storyMaxScroll_, 0.0f, 1.0f);
            Gdiplus::SolidBrush track(Gdiplus::Color(60, 140, 100, 50));
            Gdiplus::SolidBrush thumb(Gdiplus::Color(185, 178, 124, 52));
            g.FillRectangle(&track, 752.0f, 86.0f, 5.0f, 484.0f);
            g.FillRectangle(&thumb, 752.0f, 86.0f + ratio * 424.0f, 5.0f, 60.0f);
        }
    }

    void renderCharacters(Gdiplus::Graphics& g) {
        g.Clear(Gdiplus::Color(255, 255, 229, 229));
        drawCroppedBg(g, L"bg_body01.jpg");

        if (const auto* logo = getHubImage(L"img_logo02.png")) {
            const float lh = 52.0f;
            const float lw = logo->width * (lh / float(logo->height));
            g.DrawImage(logo->frameAt(0), Gdiplus::RectF(36.0f, 8.0f, lw, lh));
        }
        Gdiplus::Font titleFont(uiFontName(), 24.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::StringFormat titleCenter;
        titleCenter.SetAlignment(Gdiplus::StringAlignmentCenter);
        drawOutlinedText(g, ui("characters"), titleFont, 400, 16, Gdiplus::Color(255, 112, 60, 29),
                         Gdiplus::Color(240, 255, 250, 226), 2, &titleCenter);
        drawPanelBack(g);

        Gdiplus::GraphicsState st = g.Save();
        g.SetClip(Gdiplus::Rect(0, 64, Width, 524));
        float y = 68.0f - charaScroll_;
        for (int i = 1; i <= 6; ++i) {
            wchar_t fn[32];
            swprintf_s(fn, L"img_chara%02d.jpg", i);
            if (const auto* bmp = getHubImage(fn)) {
                const float w = 732.0f;
                const float h = bmp->height * (w / float(bmp->width));
                if (y + h >= 60.0f && y <= 592.0f) {
                    g.DrawImage(bmp->frameAt(0), Gdiplus::RectF(30.0f, y, w, h));
                }
                y += h + 10.0f;
            }
        }
        charaMaxScroll_ = (std::max)(0.0f, (y + charaScroll_) - 580.0f);
        if (charaScroll_ > charaMaxScroll_) {
            if (charaScroll_ - charaMaxScroll_ > 0.01f) scrollClamped_ = true;
            charaScroll_ = charaMaxScroll_;
        }
        g.Restore(st);

        if (charaMaxScroll_ > 1.0f) {
            const float ratio = (std::clamp)(charaScroll_ / charaMaxScroll_, 0.0f, 1.0f);
            Gdiplus::SolidBrush track(Gdiplus::Color(65, 130, 88, 60));
            Gdiplus::SolidBrush thumb(Gdiplus::Color(195, 196, 140, 66));
            g.FillRectangle(&track, 774.0f, 68.0f, 6.0f, 514.0f);
            g.FillRectangle(&thumb, 774.0f, 68.0f + ratio * 444.0f, 6.0f, 70.0f);
        }
    }

    void renderClock(Gdiplus::Graphics& g) {
        g.Clear(Gdiplus::Color(255, 2, 0, 54));
        constexpr float cx = 102.0f, cy = 70.0f, cw = 596.0f, ch = 450.0f;
        if (auto* backdrop = ensureClockBackdrop()) {
            g.DrawImage(backdrop, Gdiplus::Rect(0, 0, Width, Height));
        } else {
            drawCroppedBg(g, L"bg_body02.jpg");

            // Authentic clock.html top logo!
            if (const auto* logo = getHubImage(L"img_logo03.png")) {
                const float lh = 60.0f;
                const float lw = logo->width * (lh / float(logo->height));
                g.DrawImage(logo->frameAt(0), Gdiplus::RectF((Width - lw) * 0.5f, 4.0f, lw, lh));
            }

            // Authentic Zodiac Clock stone dial (exact 1102:832 ratio, ZERO overlaid number badges or neon circles!)
            if (const auto* clk = getHubImage(L"bg_db63b7e51abcf05f33deaad6a6440acd.jpg")) {
                g.DrawImage(clk->frameAt(0), Gdiplus::RectF(cx, cy, cw, ch));
            }
        }

        // Exact main.js 300ms fade-in / 100ms fade-out luminous stone carving glow on selected palace!
        const float breathe = 0.90f + 0.10f * std::sin(static_cast<float>(elapsedMs_) * 0.006f);
        for (size_t i = 0; i < palaces_.size(); ++i) {
            const float hv = clockHover_[i];
            if (hv <= 0.005f) continue;
            const auto& p = palaces_[i];
            if (const auto* ov = getHubImage(p.buttonFile)) {
                drawBitmapAlpha(g, ov->frameAt(0), palaceRect(p, *ov), hv * breathe);
            }
        }

        // Ornate champagne-gold nameplate matching the exact frame & width of the Zodiac Clock!
        drawOrnateCosmicBox(g, cx, 528.0f, cw, 62.0f, 224);

        if (clockSel_ >= 0 && static_cast<size_t>(clockSel_) < palaces_.size()) {
            const auto& p = palaces_[static_cast<size_t>(clockSel_)];
            Gdiplus::Font fStatus(uiFontName(), 13.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

            Gdiplus::StringFormat right;
            right.SetAlignment(Gdiplus::StringAlignmentFar);
            std::wstring status;
            if (p.hasBattle) status += ui("battle");
            const bool cleared = cleared_.count(p.id) != 0;
            if (cleared) status += ui("cleared");
            wchar_t prog[32];
            swprintf_s(prog, L"%zu / 13", cleared_.size());
            status += prog;

            Gdiplus::RectF statusBox{};
            g.MeasureString(status.c_str(), -1, &fStatus, Gdiplus::PointF(0, 0), &statusBox);
            const float innerW = cw - 32.0f;
            const float headingMaxW = (std::max)(120.0f, innerW - (statusBox.Width + 2.0f) - 14.0f);

            float mainSize = 17.5f;
            while (mainSize > 11.0f) {
                Gdiplus::Font probe(uiFontName(), mainSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                Gdiplus::RectF box{};
                if (g.MeasureString(p.heading.c_str(), -1, &probe, Gdiplus::PointF(0, 0), &box) == Gdiplus::Ok &&
                    box.Width + 2.0f <= headingMaxW) {
                    break;
                }
                mainSize -= 0.5f;
            }
            float subSize = 13.5f;
            while (subSize > 10.5f) {
                Gdiplus::Font probe(uiFontName(), subSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
                Gdiplus::RectF box{};
                if (g.MeasureString(p.subtitle.c_str(), -1, &probe, Gdiplus::PointF(0, 0), &box) == Gdiplus::Ok &&
                    box.Width + 2.0f <= innerW) {
                    break;
                }
                subSize -= 0.5f;
            }

            Gdiplus::Font fMain(uiFontName(), mainSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            Gdiplus::Font fSub(uiFontName(), subSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

            drawOutlinedText(g, p.heading, fMain, cx + 16.0f, 535.0f + (17.5f - mainSize) * 0.5f,
                             Gdiplus::Color(255, 252, 232, 152), Gdiplus::Color(220, 0, 0, 0), 1);

            drawOutlinedText(g, p.subtitle, fSub, cx + 16.0f, 561.0f + (13.5f - subSize) * 0.5f,
                             Gdiplus::Color(245, 236, 238, 248), Gdiplus::Color(220, 0, 0, 0), 1);

            drawOutlinedText(g, status, fStatus, cx + cw - 16.0f, 537.0f,
                             cleared ? Gdiplus::Color(255, 246, 214, 120) : Gdiplus::Color(220, 186, 206, 238),
                             Gdiplus::Color(220, 0, 0, 0), 1, &right);
        }
    }

    // ---- Chapter (AdSphere VM) Rendering ----
    bool isHiddenUiImageLayer(const ImageLayerState& st) {
        if (!st.visible || st.opacity <= 0.001 || st.storage.empty()) return false;
        static constexpr std::string_view kUiOverlays[] = {
            "a63d823c709026dcd735a49e29b4c882", // damaged portrait bandage
            "3679bd80f0ec7700dd7896dfaa2b70c3", // angry
            "9b058df7175aef0e971aa0160e1b78e5", // sweat
            "f1666bae4b6ec49213b3b0a37c151174", // greif
            "9ab6a9e50acb7b203eb074016a2f92f2", // lamp
            "0177245aa10e65249e8abe81b661d930", // notice
            "689160eba995b3dd2fe31a682fabc4ab", // question
            "1b2d5cf5ca9f8aa2c035f2295ec2ea50", // battle UI frame
            "3cfc23ece964bfe9e7d78501bc565f9d", // battle dialogue box
            "3e4f298ceb79d700d50942f9eb027ad9", // battle UI frame + HP boxes
            "8d0e7066401d29eac3700c6bde0a654f", // battle dialogue mask
            "acd87d5e695b5bc8c6f4c07b441706ab", // battle dialogue box
            "b3d7fa2131f119c2984d7e6fdaaf4ad3", // battle UI frame (dark)
        };
        for (const auto hash : kUiOverlays) {
            if (st.storage == hash) return true;
        }
        const auto* cb = getChapterImage(st.storage);
        return cb && cb->width == 176 && cb->height == 176;
    }

    void renderLayerSet(Gdiplus::Graphics& g,
                        const ImageLayerState& base,
                        const std::array<ImageLayerState, ScriptVM::NumImages>& imgs,
                        const std::array<MsgLayerState, ScriptVM::NumMsgs>& msgs,
                        bool drawButtonsAndCursor) {
        drawImageLayer(g, base);
        for (int i = 0; i < ScriptVM::NumImages; ++i) {
            if (hideUi_ && isHiddenUiImageLayer(imgs[i])) continue;
            drawImageLayer(g, imgs[i]);
        }
        if (!hideUi_) for (const auto& msg : msgs) drawMsgLayer(g, msg, drawButtonsAndCursor);
    }

    void drawImageLayer(Gdiplus::Graphics& g, const ImageLayerState& st) {
        if (!st.visible || st.opacity <= 0.001) return;
        if (st.hasFill && st.storage.empty()) {
            Gdiplus::SolidBrush br(Gdiplus::Color(
                static_cast<BYTE>((std::clamp)(st.opacity * 255.0, 0.0, 255.0)),
                static_cast<BYTE>((st.fillColor >> 16) & 0xFF),
                static_cast<BYTE>((st.fillColor >> 8) & 0xFF),
                static_cast<BYTE>(st.fillColor & 0xFF)));
            g.FillRectangle(&br, 0, 0, Width, Height);
            return;
        }
        if (st.storage.empty()) return;
        const auto* cb = getChapterImage(st.storage);
        if (!cb) return;
        Gdiplus::Bitmap* bmp = cb->frameAt(elapsedMs_);
        if (!bmp) return;

        const float cw = static_cast<float>((std::max)(Width, cb->width));
        const float ch = static_cast<float>((std::max)(Height, cb->height));
        const float pivX = (cw - 2.0f * static_cast<float>(st.afx)) * 0.5f;
        const float pivY = (ch - 2.0f * static_cast<float>(st.afy)) * 0.5f;

        Gdiplus::GraphicsState saved = g.Save();
        g.TranslateTransform(static_cast<float>(st.x) + pivX, static_cast<float>(st.y) + pivY);
        if (std::fabs(st.rotate) > 1e-4) {
            // Exact adSphere.js dor = -1 convention!
            g.RotateTransform(static_cast<float>(-st.rotate));
        }
        if (std::fabs(st.zoom - 1.0) > 1e-4) {
            g.ScaleTransform(static_cast<float>(st.zoom), static_cast<float>(st.zoom));
        }
        g.TranslateTransform(-pivX, -pivY);

        if (st.opacity < 0.999) {
            Gdiplus::ImageAttributes ia;
            player_common::setAlphaAttributes(ia, static_cast<float>(st.opacity));
            g.DrawImage(bmp, Gdiplus::Rect(0, 0, cb->width, cb->height),
                        0, 0, cb->width, cb->height, Gdiplus::UnitPixel, &ia);
        } else {
            g.DrawImage(bmp, 0, 0, cb->width, cb->height);
        }
        g.Restore(saved);
    }

    void drawMsgLayer(Gdiplus::Graphics& g, const MsgLayerState& m, bool drawButtonsAndCursor) {
        if (!m.visible) return;
        Gdiplus::GraphicsState saved = g.Save();
        const float pivX = (static_cast<float>(Width) - 2.0f * static_cast<float>(m.afx)) * 0.5f;
        const float pivY = (static_cast<float>(Height) - 2.0f * static_cast<float>(m.afy)) * 0.5f;
        g.TranslateTransform(static_cast<float>(m.x) + pivX, static_cast<float>(m.y) + pivY);
        if (std::fabs(m.rotate) > 1e-4) g.RotateTransform(static_cast<float>(-m.rotate));
        if (std::fabs(m.zoom - 1.0) > 1e-4) g.ScaleTransform(static_cast<float>(m.zoom), static_cast<float>(m.zoom));
        g.TranslateTransform(-pivX, -pivY);

        // 1. Frame (image or colored fill)
        if (m.frameImage && !m.frameStorage.empty()) {
            if (const auto* cb = getChapterImage(m.frameStorage)) {
                if (auto* bmp = cb->frameAt(elapsedMs_)) {
                    drawBitmapAlpha(g, bmp, Gdiplus::RectF(0.0f, 0.0f, float(cb->width), float(cb->height)),
                                    static_cast<float>(m.opacity));
                }
            }
        } else if (m.opacity > 0.001) {
            Gdiplus::SolidBrush br(Gdiplus::Color(
                static_cast<BYTE>((std::clamp)(m.opacity * 255.0, 0.0, 255.0)),
                static_cast<BYTE>((m.bgColor >> 16) & 0xFF),
                static_cast<BYTE>((m.bgColor >> 8) & 0xFF),
                static_cast<BYTE>(m.bgColor & 0xFF)));
            g.FillRectangle(&br, 0, 0, m.width, m.height);
        }

        // Canvas textBaseline="top". Account for the font's internal leading,
        // then apply the web engine's Windows correction only to the base.
        const BYTE textAlpha = static_cast<BYTE>((std::clamp)(m.textOpacity * 255.0, 0.0, 255.0));
        if (textAlpha > 0) {
            const auto fmt = Gdiplus::StringFormat::GenericTypographic();
            auto argbOf = [](uint32_t rgb, BYTE alpha) -> Gdiplus::ARGB {
                return (rgb & 0x00FFFFFFu) | (static_cast<uint32_t>(alpha) << 24);
            };
            // Hoist reusable GDI+ brushes out of the per-glyph loop to avoid hundreds of
            // SolidBrush allocations per rendered dialogue frame.
            Gdiplus::ARGB shadowArgb = 0, fillArgb = 0, edgeArgb = 0;
            Gdiplus::SolidBrush shadowBrush(Gdiplus::Color(0));
            Gdiplus::SolidBrush fillBrush(Gdiplus::Color(0));
            Gdiplus::SolidBrush edgeBrush(Gdiplus::Color(0));
            auto syncBrush = [](Gdiplus::SolidBrush& brush, Gdiplus::ARGB& cached, Gdiplus::ARGB next) {
                if (cached != next) {
                    cached = next;
                    brush.SetColor(Gdiplus::Color(next));
                }
            };
            auto drawRun = [&](const std::wstring& text, const FontState& f, float x, float y) {
                const auto& font = glyphFont(f);
                if (f.shadow && (f.shadowBlur || f.shadowX || f.shadowY)) {
                    // Approximate canvas shadowBlur with a soft four-tap shadow.
                    const float radius = static_cast<float>(f.shadowBlur) * 0.3f;
                    const float sx = x + f.shadowX, sy = y + f.shadowY;
                    const bool dark = (f.color & 0xFFFFFFu) == 0;
                    const BYTE alpha = static_cast<BYTE>(textAlpha * (dark ? 24 : 112) / 255);
                    syncBrush(shadowBrush, shadowArgb, argbOf(f.shadowColor, alpha));
                    for (const auto& pt : {Gdiplus::PointF(sx - radius, sy), Gdiplus::PointF(sx + radius, sy),
                                          Gdiplus::PointF(sx, sy - radius), Gdiplus::PointF(sx, sy + radius)})
                        g.DrawString(text.c_str(), -1, &font, pt, fmt, &shadowBrush);
                }
                syncBrush(fillBrush, fillArgb, argbOf(f.color, textAlpha));
                if (f.edge) syncBrush(edgeBrush, edgeArgb, argbOf(f.edgeColor, textAlpha));
                drawOutlinedTextBrushes(g, text, font, x, y, fillBrush, edgeBrush, f.edge ? 1 : 0, fmt);
            };
#ifdef HEROINE12_VM_AUDIT
            if (!hideInk_)
#endif
            for (const auto& seg : m.segments) {
                const float y = static_cast<float>(seg.y);
                // GridFit can floor a fractional origin. Match the integer
                // origin of the cached raster for automatically centered ink.
                const auto origin = [&](float shift) {
                    return y + (m.dialogueFrame && !m.anchored ? std::round(shift) : shift);
                };
                const float x = static_cast<float>(seg.x + (seg.width - seg.baseWidth) * 0.5);
                drawRun(seg.text, seg.font, x, origin(baseTop(seg.font)));
                if (!seg.ruby.empty()) {
                    auto ruby = seg.font;
                    ruby.size = ruby.rubySize;
                    const float rx = static_cast<float>(seg.x + (seg.width - seg.rubyWidth) * 0.5);
                    const float ry = origin(rubyTop(seg.font)) +
                        (((locale_ == "rus" || locale_ == "eng") && m.dialogueFrame && !m.anchored && seg.y > m.segments.front().y) ? 2.0f : 0.0f);
                    drawRun(seg.ruby, ruby, rx, ry);
                }
            }
        }

        // 3. Interactive 3-state buttons (visible during [trans] crossfade in normal slice 0; interactive highlight only once active!)
        if (!m.buttons.empty() && textAlpha > 0) {
            const bool interactive = drawButtonsAndCursor && vm_.hasButtons();
            const size_t sel = (std::min)(vm_.selectedButton(), m.buttons.size() - 1);
            for (size_t k = 0; k < m.buttons.size(); ++k) {
                const auto& b = m.buttons[k];
                const auto* cb = getChapterImage(b.graphic);
                if (!cb) continue;
                auto* bmp = cb->frameAt(0);
                if (!bmp) continue;
                const int sliceW = cb->width / 3;
                const int sliceX = (interactive && k == sel) ? (2 * sliceW) : 0;
                if (interactive && k == sel && m.buttons.size() > 1) {
                    const float bob = 3.0f * std::sin(static_cast<float>(elapsedMs_) * 0.008f);
                    Gdiplus::Font arrowFont(uiFontName(), 22.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                    drawOutlinedText(g, L"▶", arrowFont,
                                     static_cast<float>(b.x) - 30.0f + bob,
                                     static_cast<float>(b.y + b.h * 0.5) - 14.0f,
                                     Gdiplus::Color(static_cast<BYTE>(textAlpha * 245 / 255), 255, 224, 120),
                                     Gdiplus::Color(static_cast<BYTE>(textAlpha * 220 / 255), 48, 22, 0), 2);
                }
                drawBitmapAlpha(g, bmp, Gdiplus::RectF(static_cast<float>(b.x), static_cast<float>(b.y),
                                                       static_cast<float>(b.w), static_cast<float>(b.h)),
                                static_cast<float>(m.textOpacity), static_cast<float>(sliceX), static_cast<float>(sliceW));
            }
        }

        g.Restore(saved);
    }

    Gdiplus::PointF waitGlyphDrawPos(const CachedBitmap& cb) {
        const auto pos = vm_.waitGlyphPosition(cb.height, cb.width);
        float gx = static_cast<float>(pos.first);
        float gy = static_cast<float>(pos.second);
        const auto& m = vm_.msgFore()[vm_.currentMsgLayer()];
        if (!vm_.glyphFixed() && !m.segments.empty() && cb.inkBottom > cb.inkTop) {
            const auto& last = m.segments.back();
            const bool onBlankLine = m.anchored && m.curX == m.marginL &&
                                     last.y < m.curY + m.activeLineSpacing();
            const float lineY = static_cast<float>(
                m.y + (onBlankLine ? (m.curY + m.activeLineSpacing()) : last.y));
            const float originY = lineY + (m.dialogueFrame && !m.anchored
                ? std::round(baseTop(last.font)) : baseTop(last.font));
            const auto [tTop, tBottom] = measureInk(inkSample(), last.font);
            if (tBottom > tTop) {
                // Align the wait cursor's bottom-most opaque pixel flush with the text's bottom-most pixel.
                gy = std::round(originY + static_cast<float>(tBottom) - static_cast<float>(cb.inkBottom));
                const float minY = static_cast<float>(m.y - cb.inkTop);
                const float maxY = static_cast<float>(m.y + m.height - cb.inkBottom);
                gy = minY <= maxY ? (std::clamp)(gy, minY, maxY) : minY;
            }
        }
        return {gx, gy};
    }

    // The web cursor is an independent image above every canvas, not part
    // of a layer transform or the transition snapshot (adSphere.js:115-117).
    void drawWaitGlyph(Gdiplus::Graphics& g) {
        if (!vm_.showWaitGlyph()) return;
        const auto& m = vm_.msgFore()[vm_.currentMsgLayer()];
        if (!m.visible || !m.buttons.empty() || m.textOpacity <= 0) return;
        const auto* cb = getChapterImage(vm_.isPageWait() ? vm_.glyphPage() : vm_.glyphLine());
        if (!cb) return;
        const auto pos = waitGlyphDrawPos(*cb);
        drawBitmapAlpha(g, cb->frameAt(vm_.waitGlyphMs()),
                        Gdiplus::RectF(pos.X, pos.Y, float(cb->width), float(cb->height)),
                        static_cast<float>(m.textOpacity));
    }

    // The web preview is artwork plus a mixed voice track. Localized captions
    // are an overlay. Keep the illustration visible and avoid orphaned tails.
    void layoutSubtitle(const std::wstring& text) {
        if (text == subtitleText_) return;
        subtitleText_ = text;
        subtitleLines_.clear();
        subtitleFont_.bold = true;
        const bool western = locale_ == "eng" || locale_ == "rus";
        const bool wordWrap = western || locale_ == "kor";
        const double maxWidth = western ? Width - 48.0 : 732.0;
        std::vector<TextCell> cells;
        cells.reserve(text.size());
        size_t newlines = 0;
        for (size_t i = 0; i < text.size();) {
            const size_t end = nextCharacter(text, i);
            auto ch = text.substr(i, end - i);
            i = end;
            if (ch == L"\r") continue;
            if (ch == L"\n") ++newlines;
            cells.emplace_back().ch = std::move(ch);
        }
        for (int size = 23; size >= 14; --size) {
            subtitleFont_.size = size;
            for (auto& cell : cells)
                if (cell.ch != L"\n") cell.width = measureGlyphWidth(cell.ch, subtitleFont_);
            auto rows = wrapRows(cells, maxWidth, 0, 0, true);
            if (rows.empty()) break;
            if (rows.size() > 2 && size > 14 && newlines < 2) continue;
            if (western && size > 14 && !newlines && rows.size() > 1 &&
                std::any_of(rows.begin() + 1, rows.end(), [&](const TextRow& row) {
                    return row.begin > 0 && cells[row.begin - 1].ch != L" ";
                })) continue;
            if (rows.size() == 2 && !newlines) {
                const double total = rows[0].width + rows[1].width;
                double best = 1e9, x = 0;
                for (size_t i = 1; i < cells.size(); ++i) {
                    x += cells[i - 1].width;
                    const wchar_t l = cells[i - 1].ch.back(), r = cells[i].ch.front();
                    // Keep quoted words, contractions and hyphenated names intact.
                    if (wordWrap && l != L' ') continue;
                    if (x > maxWidth || total - x > maxWidth || !legalBreak(l, r) ||
                        (l < 128 && r < 128 && std::isalnum(l) && std::isalnum(r))) continue;
                    const double score = std::abs(total - 2 * x) -
                        (std::wcschr(L"。！？；」》", l) ? 220 : std::wcschr(L"，、：", l) ? 115 : 0);
                    if (score < best) {
                        rows[0] = {0, i, x};
                        rows[1] = {i, cells.size(), total - x};
                        best = score;
                    }
                }
            }
            subtitleLines_.clear();
            bool fits = true;
            for (const auto& row : rows) {
                auto& line = subtitleLines_.emplace_back();
                for (size_t i = row.begin; i < row.end; ++i) line += cells[i].ch;
                // The 2 px outline and offset shadow extend beyond the advance.
                if (measureGlyphWidth(line, subtitleFont_) + (western ? 8.0 : 0.0) > maxWidth) fits = false;
            }
            if (fits) break;
        }
    }

    void drawSubtitle(Gdiplus::Graphics& g, const std::wstring& text) {
        layoutSubtitle(text);
        Gdiplus::StringFormat fmt(Gdiplus::StringFormat::GenericTypographic());
        fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetFormatFlags(fmt.GetFormatFlags() | Gdiplus::StringFormatFlagsNoWrap);
        const auto& font = glyphFont(subtitleFont_);
        const float step = static_cast<float>(subtitleFont_.size + 7);
        float y = Height - 18.0f - step * static_cast<float>(subtitleLines_.size());
        Gdiplus::SolidBrush shadow(Gdiplus::Color(195, 0, 0, 0));
        for (const auto& line : subtitleLines_) {
            g.DrawString(line.c_str(), -1, &font, Gdiplus::PointF(402, y + 3), &fmt, &shadow);
            drawOutlinedText(g, line, font, 400, y, Gdiplus::Color(255, 255, 255, 255),
                             Gdiplus::Color(245, 11, 9, 24), 2, &fmt);
            y += step;
        }
    }

    LayerFrames layerFrames(const ImageLayerState& base,
                             const std::array<ImageLayerState, ScriptVM::NumImages>& imgs,
                             const std::array<MsgLayerState, ScriptVM::NumMsgs>& msgs) {
        LayerFrames frames{};
        // Zero denotes absent, so recovery from a missing image also triggers a redraw.
        const auto sample = [&](size_t slot, const std::string& storage) {
            if (!storage.empty()) {
                if (const auto* cb = getChapterImage(storage)) frames[slot] = 1 + cb->frameIndex(elapsedMs_);
            }
        };
        if (base.visible && base.opacity > 0.001) sample(0, base.storage);
        for (size_t i = 0; i < imgs.size(); ++i) {
            const auto& img = imgs[i];
            if (img.visible && img.opacity > 0.001 && !(hideUi_ && isHiddenUiImageLayer(img)))
                sample(1 + i, img.storage);
        }
        if (!hideUi_) for (size_t i = 0; i < msgs.size(); ++i) {
            const auto& m = msgs[i];
            if (m.visible && m.frameImage && m.opacity > 0.001)
                sample(1 + imgs.size() + i, m.frameStorage);
        }
        return frames;
    }

    Gdiplus::Bitmap* currentWaitGlyphBitmap() {
        if (hideUi_ || !vm_.showWaitGlyph()) return nullptr;
        const auto& m = vm_.msgFore()[vm_.currentMsgLayer()];
        if (!m.visible || !m.buttons.empty() || m.textOpacity <= 0) return nullptr;
        const auto* cb = getChapterImage(vm_.isPageWait() ? vm_.glyphPage() : vm_.glyphLine());
        return cb ? cb->frameAt(vm_.waitGlyphMs()) : nullptr;
    }

    struct FrameSignature {
        Screen screen = Screen::Title;
        int sel = -1;
        std::array<float, 13> hover{};
        float scroll = 0.0f;
        size_t clearedCount = 0;
        uint64_t vmRev = 0;
        unsigned animTime = 0;
        LayerFrames fore{}, from{};
        bool hideUi = false;
        bool pauseOpen = false;
        bool pauseConfirm = false;
        bool confirmYes = false;
        bool backlogOpen = false;
        bool autoPlay = false;
        bool fastForward = false;
        bool canSkipWait = false;
        bool hideInk = false;
        Gdiplus::Bitmap* waitGlyphBmp = nullptr;
        std::wstring yokokuSub;

        bool operator==(const FrameSignature& o) const {
            return screen == o.screen && sel == o.sel && hover == o.hover && scroll == o.scroll &&
                   clearedCount == o.clearedCount && vmRev == o.vmRev && animTime == o.animTime &&
                   hideUi == o.hideUi && pauseOpen == o.pauseOpen && pauseConfirm == o.pauseConfirm &&
                   confirmYes == o.confirmYes && backlogOpen == o.backlogOpen &&
                   autoPlay == o.autoPlay && fastForward == o.fastForward &&
                   canSkipWait == o.canSkipWait && hideInk == o.hideInk &&
                   fore == o.fore && from == o.from &&
                   waitGlyphBmp == o.waitGlyphBmp && yokokuSub == o.yokokuSub;
        }
        bool operator!=(const FrameSignature& o) const { return !(*this == o); }
    };

    FrameSignature computeFrameSignature() {
        FrameSignature sig;
        sig.screen = screen_;
        switch (screen_) {
        case Screen::Title: {
            sig.sel = titleSel_;
            bool pulsing = false;
            for (size_t i = 0; i < titleHover_.size(); ++i) {
                sig.hover[i] = titleHover_[i];
                if (titleHover_[i] > 0.02f) pulsing = true;
            }
            if (pulsing) sig.animTime = elapsedMs_;
            break;
        }
        case Screen::Story:
            sig.scroll = storyScroll_;
            break;
        case Screen::Characters:
            sig.scroll = charaScroll_;
            break;
        case Screen::Clock: {
            sig.sel = clockSel_;
            sig.clearedCount = cleared_.size();
            bool breathing = false;
            for (size_t i = 0; i < clockHover_.size(); ++i) {
                sig.hover[i] = clockHover_[i];
                if (clockHover_[i] > 0.005f) breathing = true;
            }
            if (breathing) sig.animTime = elapsedMs_;
            break;
        }
        case Screen::Chapter: {
            sig.vmRev = vm_.visualRevision();
            sig.hideUi = hideUi_;
            sig.pauseOpen = pauseOpen_;
            sig.pauseConfirm = pauseConfirm_;
            sig.confirmYes = confirmYes_;
            sig.sel = pauseSel_;
            sig.backlogOpen = backlogOpen_;
            sig.scroll = backlogScrollY_;
            sig.autoPlay = autoPlay_;
            sig.fastForward = fastForwardActive_;
            sig.canSkipWait = vm_.canSkipWait();
#ifdef HEROINE12_VM_AUDIT
            sig.hideInk = hideInk_;
#endif
            sig.waitGlyphBmp = currentWaitGlyphBitmap();
            if (!hideUi_) sig.yokokuSub = vm_.currentYokokuSubtitle();
            const auto* btns = vm_.activeButtons();
            const bool bobbing = !hideUi_ && !vm_.trans().active && btns && btns->size() > 1;
            sig.fore = layerFrames(vm_.baseFore(), vm_.imgFore(), vm_.msgFore());
            const auto& tr = vm_.trans();
            if (tr.active) sig.from = layerFrames(tr.fromBase, tr.fromImages, tr.fromMsgs);
            if (bobbing) sig.animTime = elapsedMs_;
            break;
        }
        }
        return sig;
    }

    void renderChapter(Gdiplus::Graphics& g, const FrameSignature& snapshot) {
        g.Clear(Gdiplus::Color(255, 0, 0, 0));
        const auto& tr = vm_.trans();
        const auto& qk = vm_.quake();

        Gdiplus::GraphicsState qSave = g.Save();
        if (qk.active && (std::fabs(qk.curX) > 1e-3 || std::fabs(qk.curY) > 1e-3)) {
            g.TranslateTransform(static_cast<float>(qk.curX), static_cast<float>(qk.curY));
        }

        if (tr.active && transFromBuf_ && transToBuf_) {
#ifdef HEROINE12_VM_AUDIT
            const bool curHideInk = hideInk_;
#else
            const bool curHideInk = false;
#endif
            if (transFromGen_ != tr.generation || transFromHideUi_ != hideUi_ ||
                transFromHideInk_ != curHideInk || transFromFrames_ != snapshot.from) {
                Gdiplus::Graphics gf(transFromBuf_.get());
                if (gf.GetLastStatus() != Gdiplus::Ok) throw std::runtime_error("Heroine12 graphics creation failed");
                setupGraphics(gf);
                gf.Clear(Gdiplus::Color(255, 0, 0, 0));
                renderLayerSet(gf, tr.fromBase, tr.fromImages, tr.fromMsgs, false);
                transFromGen_ = tr.generation;
                transFromHideUi_ = hideUi_;
                transFromHideInk_ = curHideInk;
                transFromFrames_ = snapshot.from;
            }
            {
                Gdiplus::Graphics gt(transToBuf_.get());
                if (gt.GetLastStatus() != Gdiplus::Ok) throw std::runtime_error("Heroine12 graphics creation failed");
                setupGraphics(gt);
                gt.Clear(Gdiplus::Color(255, 0, 0, 0));
                renderLayerSet(gt, vm_.baseFore(), vm_.imgFore(), vm_.msgFore(), false);
            }
            const double rawT = (std::clamp)(tr.elapsedMs / (std::max)(1.0, tr.durationMs), 0.0, 1.0);
            // Exact CSS3 ease-in-out cubic-bezier(0.42, 0, 0.58, 1) used by adSphere.js for blinddown/blindup/slidein!
            const KeySpline cssEaseInOut{0.42, 0.0, 0.58, 1.0};
            if (tr.method == "blinddown") {
                const float et = static_cast<float>(cssEaseInOut.get(rawT));
                g.DrawImage(transFromBuf_.get(), 0, 0, Width, Height);
                constexpr int stripes = 10;
                const int stripH = Height / stripes;
                const int revH = static_cast<int>(std::round(stripH * et));
                if (revH > 0) {
                    for (int s = 0; s < stripes; ++s) {
                        const int sy = s * stripH;
                        g.DrawImage(transToBuf_.get(),
                                    Gdiplus::Rect(0, sy, Width, revH),
                                    0, sy, Width, revH, Gdiplus::UnitPixel);
                    }
                }
            } else if (tr.method == "blindup") {
                const float et = static_cast<float>(cssEaseInOut.get(rawT));
                g.DrawImage(transToBuf_.get(), 0, 0, Width, Height);
                constexpr int stripes = 10;
                const int stripH = Height / stripes;
                const int remH = static_cast<int>(std::round(stripH * (1.0f - et)));
                if (remH > 0) {
                    for (int s = 0; s < stripes; ++s) {
                        const int sy = s * stripH;
                        g.DrawImage(transFromBuf_.get(),
                                    Gdiplus::Rect(0, sy, Width, remH),
                                    0, sy, Width, remH, Gdiplus::UnitPixel);
                    }
                }
            } else if (tr.method == "slidein") {
                const float et = static_cast<float>(cssEaseInOut.get(rawT));
                const int dx = static_cast<int>(std::round(Width * et));
                g.DrawImage(transFromBuf_.get(), dx, 0, Width, Height);
                g.DrawImage(transToBuf_.get(), dx - Width, 0, Width, Height);
            } else {
                // crossfade
                g.DrawImage(transFromBuf_.get(), 0, 0, Width, Height);
                drawBitmapAlpha(g, transToBuf_.get(), Gdiplus::RectF(0.0f, 0.0f, float(Width), float(Height)),
                                static_cast<float>(rawT));
            }
        } else {
            transFromGen_ = 0;
            transFromFrames_ = {};
            renderLayerSet(g, vm_.baseFore(), vm_.imgFore(), vm_.msgFore(), true);
        }

        if (!hideUi_) drawWaitGlyph(g);
        g.Restore(qSave);

        if (hideUi_) return;

        // Subtle auto-play / fast-forward badge
        if ((autoPlay_ || fastForwardActive_) && !pauseOpen_ && !backlogOpen_) {
            drawOrnateCosmicBox(g, 704.0f, 8.0f, 88.0f, 24.0f, 200);
            Gdiplus::Font bf(uiFontName(), 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            drawCenteredButtonText(g, fastForwardActive_ ? ui("fast_forward") : ui("auto"), bf,
                                   Gdiplus::RectF(704.0f, 8.0f, 88.0f, 24.0f),
                                   fastForwardActive_ ? Gdiplus::Color(255, 255, 218, 120) : Gdiplus::Color(255, 224, 242, 255),
                                   Gdiplus::Color(200, 0, 0, 0), 1);
        }
        const auto& ySub = snapshot.yokokuSub;
        if (!ySub.empty()) drawSubtitle(g, ySub);

        if (backlogOpen_) renderBacklog(g);
        if (pauseOpen_) renderPauseMenu(g);
    }

    void renderBacklog(Gdiplus::Graphics& g) {
        Gdiplus::SolidBrush dim(Gdiplus::Color(170, 2, 3, 18));
        g.FillRectangle(&dim, 0, 0, Width, Height);
        drawOrnateCosmicBox(g, 24.0f, 20.0f, 752.0f, 560.0f, 236);

        Gdiplus::Font headFont(uiFontName(), 19.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        drawOutlinedText(g, ui("history"), headFont, 44.0f, 32.0f,
                         Gdiplus::Color(255, 252, 230, 148), Gdiplus::Color(220, 0, 0, 0), 1);
        Gdiplus::Font subFont(uiFontName(), 13.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::StringFormat right;
        right.SetAlignment(Gdiplus::StringAlignmentFar);
        drawPanelBack(g, true);
        drawOutlinedText(g, ui("history_help"), subFont, 655.0f, 36.0f,
                         Gdiplus::Color(200, 195, 206, 235), Gdiplus::Color(220, 0, 0, 0), 1, &right);
        Gdiplus::Pen rulePen(Gdiplus::Color(120, 222, 190, 112), 1.0f);
        g.DrawLine(&rulePen, 40.0f, 62.0f, 760.0f, 62.0f);

        Gdiplus::Font itemFont(uiFontName(), 16.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush br(Gdiplus::Color(245, 238, 242, 255));
        Gdiplus::Pen sep(Gdiplus::Color(55, 210, 195, 140), 1.0f);
        const auto state = g.Save();
        g.SetClip(Gdiplus::RectF(40, 72, 716, BacklogHeight));
        for (const auto& item : backlogItems_) {
            const float y = 72 + item.top - backlogScrollY_;
            if (y + item.height + 10 < 72) continue;
            if (y >= 72 + BacklogHeight) break;
            g.DrawString(item.text.c_str(), -1, &itemFont, backlogLayout(y), nullptr, &br);
            g.DrawLine(&sep, 44.0f, y + item.height + 5, 748.0f, y + item.height + 5);
        }
        g.Restore(state);
        if (backlogMaxScrollY_ > 0) {
            Gdiplus::SolidBrush track(Gdiplus::Color(55, 230, 218, 182)), thumb(Gdiplus::Color(190, 238, 203, 122));
            g.FillRectangle(&track, 759.0f, 72.0f, 5.0f, BacklogHeight);
            g.FillRectangle(&thumb, 759.0f, 72 + (BacklogHeight - 32) * backlogScrollY_ / backlogMaxScrollY_, 5.0f, 32.0f);
        }
    }

    void renderPauseMenu(Gdiplus::Graphics& g) {
        Gdiplus::SolidBrush dim(Gdiplus::Color(160, 2, 3, 18));
        g.FillRectangle(&dim, 0, 0, Width, Height);
        drawOrnateCosmicBox(g, 210.0f, 96.0f, 380.0f, 408.0f, 242);

        Gdiplus::Font tf(uiFontName(), 20.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font mf(uiFontName(), 16.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

        auto titleBuf = ui("pause");
        titleBuf.replace(titleBuf.find(L"%d"), 2, std::to_wstring(vm_.chapterId()));
        drawCenteredButtonText(g, titleBuf, tf, Gdiplus::RectF(236.0f, 102.0f, 328.0f, 40.0f),
                               Gdiplus::Color(255, 252, 230, 148), Gdiplus::Color(220, 0, 0, 0), 1);
        Gdiplus::Pen rulePen(Gdiplus::Color(125, 222, 190, 112), 1.0f);
        g.DrawLine(&rulePen, 236.0f, 146.0f, 564.0f, 146.0f);

        const std::wstring labels[7] = {
            ui("resume"),
            autoPlay_ ? ui("auto_on") : ui("auto_off"),
            ui("open_history"),
            ui("hide_text"),
            ui("skip_wait"),
            ui("return_clock"),
            ui("return_story"),
        };
        for (int i = 0; i < 7; ++i) {
            const float y = 160.0f + i * 42.0f;
            if (i == pauseSel_) {
                Gdiplus::LinearGradientBrush hi(Gdiplus::PointF(236.0f, y), Gdiplus::PointF(564.0f, y),
                                                Gdiplus::Color(35, 235, 198, 96), Gdiplus::Color(35, 235, 198, 96));
                Gdiplus::Color cols[3] = {
                    Gdiplus::Color(25, 232, 192, 92),
                    Gdiplus::Color(195, 232, 192, 92),
                    Gdiplus::Color(25, 232, 192, 92)
                };
                Gdiplus::REAL pos[3] = {0.0f, 0.5f, 1.0f};
                hi.SetInterpolationColors(cols, pos, 3);
                g.FillRectangle(&hi, 236.0f, y - 3.0f, 328.0f, 34.0f);
                Gdiplus::Pen hp(Gdiplus::Color(200, 250, 226, 142), 1.0f);
                g.DrawLine(&hp, 246.0f, y - 3.0f, 554.0f, y - 3.0f);
                g.DrawLine(&hp, 246.0f, y + 31.0f, 554.0f, y + 31.0f);
            }
            const bool disabled = i == 4 && !vm_.canSkipWait();
            drawCenteredButtonText(g, labels[i], mf, Gdiplus::RectF(236.0f, y - 3.0f, 328.0f, 34.0f),
                                   disabled ? Gdiplus::Color(180, 136, 138, 151) :
                                   i == pauseSel_ ? Gdiplus::Color(255, 26, 14, 2) : Gdiplus::Color(245, 235, 238, 250),
                                   i == pauseSel_ ? Gdiplus::Color(100, 255, 248, 210) : Gdiplus::Color(210, 0, 0, 0),
                                   1);
        }
        Gdiplus::Font hf(uiFontName(), 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        drawCenteredButtonText(g, ui("controls"), hf,
                               Gdiplus::RectF(224.0f, 468.0f, 352.0f, 24.0f),
                               Gdiplus::Color(195, 195, 206, 236), Gdiplus::Color(220, 0, 0, 0), 1);
        if (pauseConfirm_) {
            g.FillRectangle(&dim, 0, 0, Width, Height);
            drawOrnateCosmicBox(g, 222, 224, 356, 152, 255);
            drawCenteredButtonText(g, pauseSel_ == 5 ? ui("confirm_clock") : ui("confirm_story"),
                                   mf, Gdiplus::RectF(222.0f, 236.0f, 356.0f, 56.0f),
                                   Gdiplus::Color(255, 255, 241, 207), Gdiplus::Color(255, 0, 0, 0), 1);
            for (int i = 0; i < 2; ++i) {
                const float x = 250.0f + 160.0f * i;
                const bool selected = (i == 0) == confirmYes_;
                Gdiplus::SolidBrush button(selected ? Gdiplus::Color(220, 215, 175, 96) : Gdiplus::Color(200, 61, 68, 102));
                g.FillRectangle(&button, x, 306.0f, 140.0f, 42.0f);
                drawCenteredButtonText(g, i == 0 ? ui("ok") : ui("cancel"), mf, Gdiplus::RectF(x, 306.0f, 140.0f, 42.0f),
                                       Gdiplus::Color(255, 255, 249, 236), Gdiplus::Color(225, 33, 22, 8), 1);
            }
        }
    }

    std::unordered_map<uint32_t, std::unique_ptr<Gdiplus::Font>> fonts_;
    std::unordered_map<const Gdiplus::Font*, std::unordered_map<wchar_t, double>> advances_;
    std::unordered_map<const Gdiplus::Font*, std::unordered_map<std::wstring, std::pair<int, int>>> inkBounds_;
    std::map<std::tuple<std::wstring, int, int>, Gdiplus::RectF> centeredInkCache_;
#ifdef HEROINE12_VM_AUDIT
    bool hideInk_ = false;
    size_t uploadCount_ = 0;
#endif
    bool dirty_ = true;
    bool scrollClamped_ = false;
    FrameSignature lastDrawn_{};
    uint64_t transFromGen_ = 0;
    bool transFromHideUi_ = false;
    bool transFromHideInk_ = false;
    LayerFrames transFromFrames_{};
    std::wstring subtitleText_;
    std::vector<std::wstring> subtitleLines_;
    FontState subtitleFont_;
    bool opened_ = false;
    bool headless_ = false;
    bool focused_ = true;
    bool exitRequested_ = false;
    std::filesystem::path root_, commonRoot_;
    std::string locale_;
    const wchar_t* fontName_ = nullptr;
    std::unordered_map<std::string, std::wstring> ui_;
    std::filesystem::path savePath_;

    ULONG_PTR gdiToken_ = 0;
    IDirect3DDevice9* device_ = nullptr;
    IDirect3DTexture9* texture_ = nullptr;
    ViewRectF lastViewRect_{};
    float bufferW_ = 0, bufferH_ = 0;

    std::unique_ptr<Gdiplus::Bitmap> frameBuf_;
    std::unique_ptr<Gdiplus::Bitmap> transFromBuf_;
    std::unique_ptr<Gdiplus::Bitmap> transToBuf_;
    std::unique_ptr<Gdiplus::Bitmap> measureBmp_;
    std::unique_ptr<Gdiplus::Graphics> measureGfx_;
    std::unique_ptr<Gdiplus::StringFormat> measureFmt_;
    std::unique_ptr<Gdiplus::Bitmap> titleBackdrop_;
    std::unique_ptr<Gdiplus::Bitmap> clockBackdrop_;

    std::unordered_map<std::wstring, std::unique_ptr<CachedBitmap>> hubBitmaps_;
    std::unordered_map<std::string, std::unique_ptr<CachedBitmap>> chapterBitmaps_;

    std::vector<PalaceInfo> palaces_;
    std::vector<StoryParagraph> storyParagraphs_;
    std::unordered_map<std::string, std::string> embDisplayMap_;
    std::unordered_map<std::string, std::vector<ScriptVM::YokokuCue>> yokokuSubs_;
    std::set<int> cleared_;

    Screen screen_ = Screen::Title;
    int titleSel_ = 1;
    int clockSel_ = 0;
    std::array<float, 4> titleHover_{0.0f, 1.0f, 0.0f, 0.0f};
    std::array<float, 13> clockHover_{};
    float storyScroll_ = 0.0f;
    float storyMaxScroll_ = 800.0f;
    float charaScroll_ = 0.0f;
    float charaMaxScroll_ = 800.0f;

    bool pauseOpen_ = false;
    bool pauseConfirm_ = false, confirmYes_ = false;
    int pauseSel_ = 0;
    bool backlogOpen_ = false;
    std::vector<BacklogEntry> backlogItems_;
    float backlogScrollY_ = 0, backlogMaxScrollY_ = 0;
    bool hideUi_ = false;
    bool autoPlay_ = false;
    bool fastForwardActive_ = false;
    unsigned elapsedMs_ = 0;
    double elapsedAccum_ = 0.0;

    AudioMixer audio_;
    ScriptVM vm_;
};

} // namespace heroine12
