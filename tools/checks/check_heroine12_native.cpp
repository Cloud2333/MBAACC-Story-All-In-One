// Standalone offline simulator, audio decoder, expression audit & D3D9 offscreen verifier
// for 《小巷子五月［女主角十二宫篇］》 (Heroine12).

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <gdiplus.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "../../vn_ingame/third_party/json.hpp"
#include "../../vn_ingame/runtime/audio.h"
#undef C
#undef L
#undef R
#define HEROINE12_VM_AUDIT
#include "../../source/runtime/heroine12_player.h"

#pragma comment(lib, "d3d9.lib")

namespace fs = std::filesystem;

// One complete audit runs at a time, including the legacy stdin fixtures.
static std::string localeCode;
static fs::path commonRoot;
static bool openPackage(heroine12::Player& player, const fs::path& pkg, const fs::path& saves) {
    return player.open(commonRoot, pkg, localeCode, saves);
}

static const wchar_t* localized(const wchar_t* jp, const wchar_t* en, const wchar_t* zh) {
    return localeCode == "jpn" ? jp : localeCode == "eng" ? en : zh;
}

static bool saveSurfacePng(IDirect3DDevice9* device, IDirect3DSurface9* surface, const fs::path& outPath,
                           unsigned width, unsigned height, bool& sidePanelsIntact, bool& viewportNonBlack,
                           std::vector<uint32_t>* pixels = nullptr) {
    sidePanelsIntact = false;
    viewportNonBlack = false;
    IDirect3DSurface9* sys = nullptr;
    if (FAILED(device->CreateOffscreenPlainSurface(width, height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, nullptr)))
        return false;
    bool ok = false;
    if (SUCCEEDED(device->GetRenderTargetData(surface, sys))) {
        D3DLOCKED_RECT lr{};
        if (SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
            sidePanelsIntact = true;
            size_t nonBlack = 0;
            Gdiplus::Bitmap bmp(width, height, PixelFormat32bppARGB);
            Gdiplus::Rect rc(0, 0, width, height);
            Gdiplus::BitmapData dst{};
            if (bmp.LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &dst) == Gdiplus::Ok) {
                if (pixels) pixels->resize(static_cast<size_t>(width) * height);
                for (unsigned y = 0; y < height; ++y) {
                    const auto* srow = reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(lr.pBits) + y * lr.Pitch);
                    auto* drow = reinterpret_cast<uint32_t*>(static_cast<BYTE*>(dst.Scan0) + y * dst.Stride);
                    for (unsigned x = 0; x < width; ++x) {
                        const uint32_t px = srow[x] | 0xFF000000u;
                        drow[x] = px;
                        if (pixels) (*pixels)[y * width + x] = px;
                        if (x < 160 || x >= 1120) {
                            if ((px & 0x00FFFFFFu) != 0x003A2468u) sidePanelsIntact = false;
                        } else {
                            if ((px & 0x00FFFFFFu) != 0) ++nonBlack;
                        }
                    }
                }
                ok = bmp.UnlockBits(&dst) == Gdiplus::Ok;
                viewportNonBlack = nonBlack > 50000;
                if (ok && !outPath.empty()) {
                    fs::create_directories(outPath.parent_path());
                    ok = bmp.Save(outPath.c_str(), &heroine12::PngEncoder, nullptr) == Gdiplus::Ok;
                }
            }
            ok = SUCCEEDED(sys->UnlockRect()) && ok;
        }
    }
    sys->Release();
    return ok;
}

static std::wstring messageText(const heroine12::MsgLayerState& m);
static bool fixture(heroine12::ScriptVM& vm, const char* src);

namespace heroine12 {
struct PlayerAudit {
    static bool checkLocale(Player& p) {
        FontState sample;
        if (!p.auditLocaleBold(sample)) return false;
        const auto name = fs::path(p.uiFontName()).u8string();
        std::cout << "[PASS] " << localeCode << " font=" << name << "\n";
        if (localeCode == "jpn") return name == "Meiryo" || name == "Yu Gothic";
        if (localeCode == "eng") return name == "Segoe UI" || name == "Arial";
        return name == "Microsoft YaHei";
    }
    static bool checkLabels(Player& p) {
        // Isolate label ink from animated selection backgrounds. Exercise both
        // toggle states and exit prompts even when the default route never does.
        for (const auto* key : {"resume","auto_on","auto_off","open_history","hide_text","skip_wait",
                                "return_clock","return_story","confirm_clock","confirm_story","ok","cancel",
                                "close","back","fast_forward","auto"}) {
            const std::string id(key);
            const bool modal = id == "ok" || id == "cancel";
            const bool question = id.find("confirm_") == 0;
            const bool nav = id == "close" || id == "back";
            const bool badge = id == "fast_forward" || id == "auto";
            const int w = modal ? 140 : question ? 356 : nav ? 80 : badge ? 88 : 328;
            const int h = modal ? 42 : question ? 56 : nav ? 30 : badge ? 24 : 34;
            const float size = nav ? 15.0f : badge ? 12.5f : 16.5f;
            std::vector<uint32_t> data(static_cast<size_t>(w)*h);
            {
                Gdiplus::Bitmap bitmap(w,h,w*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(data.data()));
                Gdiplus::Graphics g(&bitmap);
                p.setupGraphics(g);
                Gdiplus::Font font(p.uiFontName(), size, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                p.drawCenteredButtonText(g,p.ui(key),font,Gdiplus::RectF(0,0,float(w),float(h)),
                                         Gdiplus::Color(255,255,255),Gdiplus::Color(0,0,0),0);
            }
            int l=w,r=-1,t=h,b=-1;
            for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
                if ((data[y*w+x] >> 24) < 64) continue;
                l=(std::min)(l,x); r=(std::max)(r,x);
                t=(std::min)(t,y); b=(std::max)(b,y);
            }
            if (l<=0 || t<=0 || r>=w-1 || b>=h-1 || l>r || t>b ||
                std::abs(l+r+1-w)>1 || std::abs(t+b+1-h)>1) {
                std::cerr << "[FAIL] " << key << " label ink " << l << "," << t << "-" << r << "," << b << "\n";
                return false;
            }
        }
        std::cout << "[PASS] 16 centered labels, horizontal and vertical gap differences <= 1 px\n";
        return true;
    }

    static bool bottomVisible(Player& p) {
        p.onMouseWheel(WHEEL_DELTA);
        if (!p.backlogOpen_ || p.backlogScrollY_ != p.backlogMaxScrollY_) return false;
        const auto snapshot = p.vm().historySnapshot();
        if (p.backlogItems_.size() != snapshot.size()) return false;
        if (!snapshot.empty()) {
            const auto& last = p.backlogItems_.back();
            const float top = last.top - p.backlogScrollY_;
            if (last.text != snapshot.back() || last.height <= 0 || top < 0 ||
                top + last.height > Player::BacklogHeight) return false;
        }
        p.tick(0, vn_ingame::PadInput::Back);
        return !p.backlogOpen_;
    }

    static bool inlineGlyph(Player& p) {
        const auto& vm = p.vm();
        const auto& m = vm.msgFore()[vm.currentMsgLayer()];
        const auto* glyph = p.getChapterImage(vm.isPageWait() ? vm.glyphPage() : vm.glyphLine());
        if (!glyph || !vm.showWaitGlyph() || m.segments.empty()) return false;
        const auto [x, y] = vm.waitGlyphPosition(glyph->height);
        const auto& last = m.segments.back();
        const auto drawPos = p.waitGlyphDrawPos(*glyph);
        const bool inkAligned = glyph->inkBottom <= glyph->inkTop || (
            drawPos.Y + glyph->inkTop >= m.y && drawPos.Y + glyph->inkBottom <= m.y + m.height + 0.01f);
        return x == m.x + last.x + last.width + m.nowStyle.pitch &&
               y == m.y + last.y + m.textOffsetY + m.activeLineHeight() - glyph->height &&
               x >= m.x && y >= m.y && x + glyph->width <= m.x + m.width && y + glyph->height <= m.y + m.height &&
               inkAligned;
    }

    static bool checkDialogueAlignment(Player& p) {
        const auto& vm = p.vm();
        const auto& m = vm.msgFore()[vm.currentMsgLayer()];
        if (!m.visible || !m.dialogueFrame || m.anchored || !vm.showWaitGlyph()) return true;
        const auto* glyph = p.getChapterImage(vm.isPageWait() ? vm.glyphPage() : vm.glyphLine());
        if (!glyph) return false;
        const auto [gx, gy] = vm.waitGlyphPosition(glyph->height);
        const auto drawPos = p.waitGlyphDrawPos(*glyph);
        if (glyph->inkBottom > glyph->inkTop && !m.segments.empty()) {
            const auto& last = m.segments.back();
            const float lineY = static_cast<float>(m.y + last.y + m.textOffsetY);
            const float originY = lineY + std::round(baseTop(last.font));
            const auto [tTop, tBottom] = p.measureInk(p.inkSample(), last.font);
            if (tBottom > tTop && std::fabs((drawPos.Y + glyph->inkBottom) - (originY + tBottom)) > 1.0f)
                return false;
            if (drawPos.Y + glyph->inkTop < m.y || drawPos.Y + glyph->inkBottom > m.y + m.height + 0.01f)
                return false;
        }
        return gx >= m.x && gy >= m.y && gx + glyph->width <= m.x + m.width + 0.01 &&
               gy + glyph->height <= m.y + m.height + 0.01;
    }

    // Probe in an oversized transparent bitmap. The game viewport must not
    // silently discard precisely the ink we need to detect outside the frame.
    template<class Draw>
    static std::array<int,4> ink(Player& p, int y0, int h, Draw draw) {
        constexpr int w = 1024, x0 = -64;
        std::vector<uint32_t> pixels(static_cast<size_t>(w)*h);
        {
            Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(pixels.data()));
            Gdiplus::Graphics g(&bmp);
            p.setupGraphics(g);
            g.TranslateTransform(float(-x0),float(-y0));
            draw(g);
            g.Flush(Gdiplus::FlushIntentionSync);
        }
        int l=w, t=h, r=0, b=0;
        for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
            if (!(pixels[y*w+x] >> 24)) continue;
            l=(std::min)(l,x); t=(std::min)(t,y);
            r=(std::max)(r,x+1); b=(std::max)(b,y+1);
        }
        if (l>=r) return {};
        return {l+x0,t+y0,r+x0,b+y0};
    }

    static auto textInk(Player& p, MsgLayerState m) {
        m.buttons.clear();
        m.frameImage=false;
        m.opacity=0;
        const auto top=int(m.y)-64;
        int bottom=top+128;
        for (const auto& s : m.segments)
            bottom=(std::max)(bottom,int(m.y+s.y+m.textOffsetY)+s.font.size+64);
        return ink(p,top,bottom-top,[&](auto& g){ p.drawMsgLayer(g,m,false); });
    }

    static auto captionInk(Player& p, const std::wstring& text) {
        return ink(p,400,264,[&](auto& g){ p.drawSubtitle(g,text); });
    }

    static auto cursorInk(Player& p) {
        auto& vm=p.vm();
        const auto* cb=p.getChapterImage(vm.isPageWait()?vm.glyphPage():vm.glyphLine());
        if (!cb) throw std::runtime_error("Missing wait cursor");
        auto pos=p.waitGlyphDrawPos(*cb);
        return ink(p,int(pos.Y)-8,cb->height+16,[&](auto& g){
            for (auto& frame : cb->frames)
                p.drawBitmapAlpha(g,frame.get(),Gdiplus::RectF(pos.X,pos.Y,float(cb->width),float(cb->height)),1);
        });
    }
    static bool testScreens(Player& p, const fs::path& dir);
};
} // namespace heroine12

// Compare the exact PNG pixels with a second draw of the same frozen scene
// minus only message ink. This cancels portraits, the animated cursor and
// scenery visible through a half-opacity box, without estimating a baseline.
static bool checkInk(heroine12::Player& player, const heroine12::MsgLayerState& m,
                     const std::vector<uint32_t>& frame, const std::vector<uint32_t>& clean, int expectedRows) {
    if (!m.visible || !m.dialogueFrame || m.segments.empty() || m.height != 154 || m.width != 596) return false;
    std::set<double> rows;
    for (const auto& s : m.segments) {
        if (s.font.size != 26 || !player.auditLocaleBold(s.font)) return false;
        rows.insert(s.y);
    }
    if ((expectedRows && rows.size() != static_cast<size_t>(expectedRows)) || rows.size() > 3) return false;
    const int x0 = 160 + static_cast<int>(std::lround(m.x * 1.2));
    const int x1 = 160 + static_cast<int>(std::lround((m.x + m.width) * 1.2));
    const int y0 = static_cast<int>(std::lround(m.y * 1.2));
    const int y1 = static_cast<int>(std::lround((m.y + m.height) * 1.2));
    if (x0 < 160 || x1 > 1120 || y0 < 0 || y1 > 720) return false;
    int top = y1, bottom = y0, ink = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const size_t i = y * 1280 + x;
            int delta = 0;
            for (int shift : {0, 8, 16})
                delta += std::abs(int((frame[i] >> shift) & 255) - int((clean[i] >> shift) & 255));
            if (delta < 165 * m.textOpacity) continue;
            top = (std::min)(y, top);
            bottom = y + 1;
            ++ink;
        }
    }
    const bool hasTopRuby = std::any_of(m.segments.begin(), m.segments.end(), [&](const auto& s) {
        return !s.ruby.empty() && s.y == *rows.begin();
    });
    const int minTopGap = hasTopRuby ? 6 : 18;
    const bool ok = m.textOffsetY == 0.0 && ink > 100 && top > y0 && bottom < y1 &&
                    (top - y0) >= minTopGap && (top - y0) <= 36;
    std::cout << (ok ? "[PASS]" : "[FAIL]") << " locale bold (top-aligned), " << rows.size()
              << " rows, alpha=" << std::lround(255 * m.textOpacity) << ", D3D9 top/bottom gaps="
              << top - y0 << "/" << y1 - bottom << " px, ink=" << ink << "\n";
    return ok;
}

static bool testD3d9Offscreen(heroine12::Player& player, const fs::path& previewDir, const std::string& firstChapter) {
    HWND hwnd = CreateWindowExW(0, L"STATIC", L"Check", WS_OVERLAPPEDWINDOW,
                                0, 0, 1280, 720, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) return false;

    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) { DestroyWindow(hwnd); return false; }

    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.BackBufferWidth = 1280;
    pp.BackBufferHeight = 720;
    pp.hDeviceWindow = hwnd;

    IDirect3DDevice9* dev = nullptr;
    // Do not let x86 D3D9 change VM arithmetic precision for the next locale.
    HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                   D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &dev);
    if (FAILED(hr)) {
        hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_REF, hwnd,
                               D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &dev);
    }
    if (FAILED(hr) || !dev) {
        d3d->Release();
        DestroyWindow(hwnd);
        std::cerr << "[ERROR] Failed to create D3D9 device hr=0x" << std::hex << hr << std::dec << "\n";
        return false;
    }

    auto renderAndCheck = [&](const wchar_t* tag, int lowerRows = 0, bool dual = false) -> bool {
        // Fill full 1280x720 backbuffer with sentinel color 0xFF3A2468 (simulating 16:9 APM side panels)
        D3DVIEWPORT9 fullView{0, 0, 1280, 720, 0.0f, 1.0f};
        dev->SetViewport(&fullView);
        dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 0x3A, 0x24, 0x68), 1.0f, 0);

        // Set native centered 4:3 viewport inside 1280x720
        D3DVIEWPORT9 gameView{160, 0, 960, 720, 0.0f, 1.0f};
        dev->SetViewport(&gameView);
        if (!player.draw(dev)) {
            std::cerr << "[ERROR] player.draw() failed on " << fs::path(tag).u8string() << "\n";
            return false;
        }
        double vx = 0, vy = 0;
        if (!player.mapClientToVirtual(320, 180, 640, 360, vx, vy) || vx != 400 || vy != 300 ||
            player.mapClientToVirtual(79, 180, 640, 360, vx, vy) ||
            player.mapClientToVirtual(560, 180, 640, 360, vx, vy)) return false;
        IDirect3DSurface9* rt = nullptr;
        if (FAILED(dev->GetRenderTarget(0, &rt))) return false;
        bool sideOk = false, viewOk = false;
        std::vector<uint32_t> frame, clean;
        const bool saved = saveSurfacePng(dev, rt, previewDir / (std::wstring(L"d3d9_") + tag + L".png"),
                                          1280, 720, sideOk, viewOk, lowerRows ? &frame : nullptr);
        bool centered = true;
        if (lowerRows && saved) {
            player.auditHideInk(true);
            bool sides = false, view = false;
            centered = player.draw(dev) && saveSurfacePng(dev, rt, {}, 1280, 720, sides, view, &clean) &&
                       checkInk(player, player.vm().msgFore()[0], frame, clean, lowerRows) &&
                       (!dual || checkInk(player, player.vm().msgFore()[1], frame, clean, 0));
            player.auditHideInk(false);
        }
        rt->Release();
        if (!saved || !sideOk || !viewOk || !centered) {
            std::cerr << "[ERROR] D3D9 verify failed on " << fs::path(tag).u8string()
                      << " saved=" << saved << " sidePanelsIntact=" << sideOk << " viewportNonBlack=" << viewOk << "\n";
            return false;
        }
        std::cout << "[PASS] D3D9 1280x720 offscreen + side panels intact: d3d9_"
                  << fs::path(tag).u8string() << ".png\n";
        return true;
    };

    bool allOk = true;
    player.enterScreen(heroine12::Screen::Title);
    allOk = allOk && renderAndCheck(L"01_title");

    player.enterScreen(heroine12::Screen::Story);
    allOk = allOk && renderAndCheck(L"02_story");

    player.enterScreen(heroine12::Screen::Characters);
    allOk = allOk && renderAndCheck(L"03_characters");

    player.enterScreen(heroine12::Screen::Clock);
    allOk = allOk && renderAndCheck(L"04_clock");

    // Start Chapter 1, click Start button, advance to first VN dialogue, capture D3D9
    if (player.startPalace(0)) {
        using Input = vn_ingame::PadInput;
        if (!firstChapter.empty()) {
            std::istringstream stream(firstChapter);
            if (!player.vm().loadChapter(stream, 1)) allOk = false;
            player.vm().update(0);
        }
        player.tick(900.0, Input::None); // allow the start menu transition to settle
        if (!player.vm().isStoppedAtButtons()) allOk = false;
        player.tick(16.0, Input::Confirm);
        for (int s = 0; s < 30; ++s) {
            player.tick(500.0, vn_ingame::PadInput::None);
            if (player.vm().isWaitingClick()) break;
        }
        allOk = renderAndCheck(L"05_ch01_vn", 3) && allOk;

        // Advance into Ch01 battle command selection
        bool reachedButtons = false, capturedDual = false, capturedSingle = false;
        heroine12::InputEdges gate;
        constexpr unsigned right = vn_ingame::menuInputBit(Input::Right);
        for (int s = 0; s < 800; ++s) {
            if (player.vm().isStoppedAtButtons() && player.vm().activeButtons()->size() >= 2) {
                reachedButtons = true;
                break;
            }
            const auto& vm = player.vm();
            const auto& low = vm.msgFore()[0];
            const auto& up = vm.msgFore()[1];
            if (!capturedSingle && vm.isWaitingClick() && !vm.trans().active &&
                messageText(low) == localized(L"ならッ………！！", L"Then...!!", L"那就………！！") && low.textOpacity == 1) {
                player.tick(0, Input::None);
                capturedSingle = renderAndCheck(L"05a_ch01_single", 1);
            }
            if (!capturedDual && vm.isWaitingClick() && !vm.trans().active &&
                messageText(low) == localized(L"ならッ………！！", L"Then...!!", L"那就………！！") && messageText(up).find(localized(L"けど、それはそれ！　これはこれ！！", L"But that's one thing!!", L"可是，一码归一码！！")) != std::wstring::npos) {
                player.tick(0, Input::None);
                capturedDual = low.visible && up.visible && std::abs(low.textOpacity-128.0/255.0)<1e-6 &&
                    low.opacity == low.textOpacity && up.textOpacity == 1.0 && up.opacity == 1.0 &&
                    player.saveFramePng(previewDir / "ch01_ayaka_satsuki.png") && renderAndCheck(L"05b_ch01_dual", 1, true);
                if (capturedDual) std::cout << "[PASS] Ch01 dialogue 206-212, lower alpha=128 top=255\n";
            }
            player.tick(200.0, gate.filter(Input::Right, right, true, player.reading()), true);
        }
        if (!capturedDual) { std::cerr << "[FAIL] Missing translucent Ch01 dual dialogue\n"; allOk=false; }
        if (!capturedSingle) { std::cerr << "[FAIL] Missing single-line Ch01 dialogue\n"; allOk=false; }
        if (reachedButtons) {
            allOk = allOk && renderAndCheck(L"06_ch01_battle_select");
            // Pause and resume at selection, then send a mouse click and confirm on the same frame.
            auto& vm=player.vm();
            const size_t menuPc=vm.pc();
            for (int repeat=0; repeat<6; ++repeat) {
                player.tick(110, gate.filter(Input::Right, right, true, player.reading()));
                if (vm.selectedButton()!=0) { std::cerr << "[FAIL] held Right changed battle choice\n"; allOk=false; }
            }
            gate.filter(Input::None,0,true,player.reading());
            player.tick(16, gate.filter(Input::Right,right,true,player.reading()));
            if (vm.selectedButton()!=1) allOk=false;
            player.tick(16, Input::Left);
            if (vm.onMouseClick(5,5) || !vm.hasButtons()) { std::cerr << "[FAIL] stray click\n"; allOk=false; }
            player.tick(16.0,Input::Back);
            player.tick(100.0,Input::None,true);
            player.tick(16.0,Input::Back);
            if (vm.pc()!=menuPc || !vm.hasButtons()) allOk=false;
            const auto b=vm.activeButtons()->at(1);
            player.tick(16.0,Input::Confirm,false,true,b.x+b.w/2,b.y+b.h/2,true);
            if (vm.hasButtons() || vm.clickButton(0)) allOk=false;
            player.tick(16.0,Input::Confirm); // skips transition only
            for (int s = 0; s < 60; ++s) {
                player.tick(100.0, vn_ingame::PadInput::None);
                if (player.vm().isWaitingClick()) break;
            }
            const auto& hud=vm.msgFore()[0];
            if (messageText(hud).find(L"HP:200")==std::wstring::npos ||
                messageText(hud).find(L"HP:150")==std::wstring::npos || hud.textOpacity!=1 || hud.opacity!=0 ||
                messageText(vm.msgFore()[1]).find(localized(L"シオン", L"Sion", L"紫苑"))==std::wstring::npos) {
                std::cerr << "[FAIL] Ch01 HUD or double-confirm command\n";
                allOk=false;
            }
            allOk = allOk && renderAndCheck(L"07_ch01_battle_action");
            player.onMouseWheel(WHEEL_DELTA);
            const auto battleHistory = vm.historySnapshot();
            if (battleHistory.empty() || battleHistory.back().find(localized(L"シオン", L"Sion", L"紫苑")) == std::wstring::npos ||
                !renderAndCheck(L"07a_ch01_battle_backlog")) allOk=false;
            player.tick(0,Input::Back);
            const size_t actionPc=vm.pc(), steps=vm.executedSteps();
            // Pause the live action and ensure no commands, waits or menus advance.
            player.tick(16.0, vn_ingame::PadInput::Back);
            player.tick(500.0, Input::None, true);
            allOk = allOk && renderAndCheck(L"08_pause_menu");
            player.tick(16.0, Input::Back);
            if (vm.pc()!=actionPc || vm.executedSteps()!=steps) allOk=false;
            for (int i=0;i<500 && !vm.hasButtons();++i) player.tick(200,Input::None,true);
            if (!vm.hasButtons() || vm.activeButtons()->size()!=3 ||
                messageText(vm.msgFore()[0]).find(L"HP:180")==std::wstring::npos) {
                std::cerr << "[FAIL] resume during battle\n"; allOk=false;
            }
        } else {
            std::cerr << "[ERROR] Ch01 did not reach battle command buttons\n";
            allOk = false;
        }
    } else {
        allOk = false;
    }

    // The translated Ch01 continuation can occupy either two or three rows.
    // Also exercise a two-line block with ruby, separated by a timed gesture.
    auto& scene = player.vm();
    if (!fixture(scene,R"json({"script":[{"name":"nowait"},
        {"name":"position","vars":{"frame":"f1b82dad18cd21384abd3419d6965099","left":"190","top":"408",
                                   "visible":"1","opacity":"255","marginl":"13","margint":"12","marginb":"22"}},
        {"name":"font","vars":{"size":"26","color":"0x000000","rubysize":"12","rubyoffset":"-1"}},
        {"name":"style","vars":{"linespacing":"15"}},
        {"name":"text","vars":{"text":"{五月|さつき}，你能赢吗！？"}},
        {"name":"wait","vars":{"time":"100"}},
        {"name":"text","vars":{"text":"\n不，我非赢不可！"}},{"name":"p"}]})json")) allOk = false;
    const double initialOffset = scene.msgFore()[0].textOffsetY;
    scene.update(100);
    if (!scene.isPageWait() || initialOffset != scene.msgFore()[0].textOffsetY ||
        !renderAndCheck(L"05c_two_rows_ruby", 2)) {
        std::cerr << "[FAIL] Ruby or text block jumped across a gesture\n";
        allOk = false;
    }

    // Verify dirty-tracking skips redundant uploads on static screens while
    // preserving 100% bit-exact pixel parity against a forced full redraw.
    {
        auto captureD3d = [&](std::vector<uint32_t>& out) -> bool {
            D3DVIEWPORT9 fullView{0, 0, 1280, 720, 0.0f, 1.0f};
            dev->SetViewport(&fullView);
            dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 0x3A, 0x24, 0x68), 1.0f, 0);
            D3DVIEWPORT9 gameView{160, 0, 960, 720, 0.0f, 1.0f};
            dev->SetViewport(&gameView);
            if (!player.draw(dev)) return false;
            IDirect3DSurface9* rt = nullptr;
            if (FAILED(dev->GetRenderTarget(0, &rt))) return false;
            bool sOk = false, vOk = false;
            const bool ok = saveSurfacePng(dev, rt, {}, 1280, 720, sOk, vOk, &out) && sOk;
            rt->Release();
            return ok;
        };
        auto checkStaticParity = [&](const char* label) -> bool {
            std::vector<uint32_t> cached, fresh;
            if (!captureD3d(cached)) { std::cerr << "[FAIL] dirty parity draw1 " << label << "\n"; return false; }
            const size_t uploads = player.auditUploadCount();
            for (int i = 0; i < 4; ++i) {
                player.tick(16.0, vn_ingame::PadInput::None);
                if (!captureD3d(cached)) return false;
            }
            if (player.auditUploadCount() != uploads) {
                std::cerr << "[FAIL] dirty tracking re-uploaded static screen: " << label << "\n";
                return false;
            }
            player.releaseTexture();
            if (!captureD3d(fresh) || cached != fresh) {
                std::cerr << "[FAIL] dirty tracking pixel mismatch: " << label << "\n";
                return false;
            }
            return true;
        };
        player.enterScreen(heroine12::Screen::Story);
        allOk = allOk && checkStaticParity("Story");
        player.enterScreen(heroine12::Screen::Characters);
        allOk = allOk && checkStaticParity("Characters");
        if (player.startPalace(0) && fixture(player.vm(),
            R"json({"imagelist":{"linebreak":"./image/linebreak.gif"},"script":[
                {"name":"nowait"},{"name":"position","vars":{"opacity":"255","color":"0x102030","visible":"1"}},
                {"name":"text","vars":{"text":"Static idle VN page."}},{"name":"l"}]})json")) {
            allOk = allOk && checkStaticParity("ChapterIdleCursorSameFrame");
            // Advance past the 600 ms GIF frame boundary and verify cursor flip updates pixels accurately.
            const size_t beforeFlip = player.auditUploadCount();
            player.tick(620.0, vn_ingame::PadInput::None);
            std::vector<uint32_t> flipped, freshFlipped;
            if (!captureD3d(flipped) || player.auditUploadCount() != beforeFlip + 1) {
                std::cerr << "[FAIL] GIF cursor flip did not trigger upload\n";
                allOk = false;
            } else {
                player.releaseTexture();
                if (!captureD3d(freshFlipped) || flipped != freshFlipped) {
                    std::cerr << "[FAIL] GIF cursor flip pixel mismatch\n";
                    allOk = false;
                }
            }
            // Static Pause menu and Backlog over idle VN page.
            player.tick(0.0, vn_ingame::PadInput::Back);
            allOk = allOk && checkStaticParity("PauseMenu");
            player.tick(0.0, vn_ingame::PadInput::Back);
            player.onMouseWheel(WHEEL_DELTA);
            allOk = allOk && checkStaticParity("Backlog");
            player.tick(0.0, vn_ingame::PadInput::Back);
        } else {
            allOk = false;
        }
        // Cached transFromBuf_ pixel parity across multiple transition timestamps.
        if (fixture(player.vm(),
            R"json({"script":[{"name":"position","vars":{"color":"0xaa2222","opacity":"255","visible":"1"}},
                {"name":"backlay"},{"name":"position","vars":{"page":"back","color":"0x22aa44","opacity":"255","visible":"1"}},
                {"name":"trans","vars":{"time":"1000"}},{"name":"wt"},{"name":"l"}]})json")) {
            for (double step : {200.0, 300.0, 300.0}) {
                player.tick(step, vn_ingame::PadInput::None);
                std::vector<uint32_t> cached, fresh;
                if (!captureD3d(cached)) { allOk = false; break; }
                player.releaseTexture();
                if (!captureD3d(fresh) || cached != fresh) {
                    std::cerr << "[FAIL] cached transFromBuf_ pixel mismatch\n";
                    allOk = false;
                    break;
                }
            }
        } else {
            allOk = false;
        }
        if (allOk) std::cout << "[PASS] Dirty-tracking static skip, GIF cursor flip, and cached transFromBuf_ pixel parity\n";
    }

    player.releaseTexture();
    double vx = 0, vy = 0;
    if (player.mapClientToVirtual(320,180,640,360,vx,vy)) allOk=false;
    dev->Release();
    d3d->Release();
    DestroyWindow(hwnd);
    return allOk;
}

using Json = nlohmann::json;
using heroine12::JsVal;
using heroine12::ScriptVM;

// Observe the same Player-driven VM at manual stops and on every route.
// Cache repeated states across routes, including full geometry and glyph data.
struct LayoutAudit {
    using Audit = heroine12::PlayerAudit;
    std::ofstream report;
    std::unordered_set<std::string> seen;
    int errors=0;
    int stops=0;

    explicit LayoutAudit(const fs::path& dir) : report(dir/"layout.jsonl") {
        if (!report) throw std::runtime_error("layout report");
    }

    static std::string utf8(const std::wstring& s) {
        return fs::path(s).u8string();
    }

    using Rect = std::array<int,4>; // half-open virtual pixels

    static bool inside(const Rect& r, const Rect& frame) {
        return r[0]<r[2] && r[1]<r[3] && r[0]>=frame[0] && r[1]>=frame[1] &&
               r[2]<=frame[2] && r[3]<=frame[3];
    }

    void fail(Json& out, const char* reason) {
        ++errors;
        out["errors"].push_back(reason);
        std::cerr<<"[FAIL] "<<localeCode<<" ch="<<out["ch"]<<" pc="<<out["pc"]
                 <<" "<<out["type"]<<": "<<reason<<"\n";
    }

    void check(Json& out, const Rect& frame) {
        out["bounds"]=frame;
        for (const char* k : {"ink","rubyInk","glyph"}) if (out.contains(k)) {
            const auto r=out.at(k).get<Rect>();
            if (!inside(r,frame)) fail(out,k);
        }
        report<<out.dump()<<'\n';
        if (!report) throw std::runtime_error("layout report write failed");
    }

    // The transparent message layer inherits the previous layer height
    // (154 or 600). Its real frame lives in a different PNG on the image
    // layer. The 800x184 window and the full-screen version share borders.
    static Rect battleInterior(const ScriptVM& vm, bool portrait) {
        bool black=false;
        for (const auto& im : vm.imgFore()) if (im.visible && im.opacity>0 &&
            (im.storage=="b3d7fa2131f119c2984d7e6fdaaf4ad3" ||
             im.storage=="8d0e7066401d29eac3700c6bde0a654f")) black=true;
        // Ch10 uses a solid black panel, with no silver bevel.
        return black ? Rect{portrait?180:0,416,800,600} : Rect{portrait?180:16,427,784,589};
    }

    // No released chapter calls battle_face. Drive the same VM with the
    // portrait inset and the real wait GIF so this width stays covered.
    static bool portraitFixture(heroine12::Player& player) {
        auto& vm=player.vm();
        if (!fixture(vm,R"json({"imagelist":{"bt_linebreak":"./image/bt_linebreak.gif"},"script":[
            {"name":"nowait"},{"name":"position","vars":{"opacity":"0","width":"800","left":"0","top":"416",
            "visible":"1","marginb":"30","marginl":"30","marginr":"30","frame":"","margint":"27"}},
            {"name":"position","vars":{"left":"180"}},{"name":"font","vars":{"size":"26"}},
            {"name":"style","vars":{"linespacing":"15"}},{"name":"glyph","vars":{"line":"bt_linebreak"}},
            {"name":"text","vars":{"text":"Heroine X: I can't believe the Twelve Palaces are finally clear!"}},
            {"name":"l"}]})json")) return false;
        const auto& m=vm.msgFore()[0];
        const auto bounds=battleInterior(vm,true);
        if (!vm.showWaitGlyph() || m.x!=180 || m.segments.empty() || m.segments.front().x!=30 ||
            m.segments.back().y<=m.segments.front().y || !inside(Audit::textInk(player,m),bounds) ||
            !inside(Audit::cursorInk(player),bounds)) return false;
        wchar_t prior=0;
        for (const auto& seg:m.segments) {
            if (seg.autoWrapped && prior!=L' ' && prior!=L'-') return false;
            if (m.x+seg.x+seg.width>770.01) return false;
            prior=seg.text.back();
        }
        std::cout<<"[PASS] 560 px portrait fixture, Latin word boundaries and cursor\n";
        return true;
    }


    void observe(heroine12::Player& p, int ch, size_t pc) {
        const auto& vm=p.vm();
        const bool stop=vm.showWaitGlyph();
        if (stop) ++stops;
        for (int layer=0; layer<ScriptVM::NumMsgs; ++layer) {
            const auto& m=vm.msgFore()[layer];
            if (!m.visible || m.textOpacity<=0 || m.x>=800 || m.y>=600 || m.x+m.width<=0 || m.y+m.height<=0) continue;
            const bool cursor=stop && vm.currentMsgLayer()==layer && m.buttons.empty();
            if (m.segments.empty() && !cursor) continue;
            const bool battle=m.y==416 && !m.frameImage;
            const auto window=battleInterior(vm,m.x==180);
            std::string key;
            const auto add=[&](const auto& value) {
                key.append(reinterpret_cast<const char*>(&value),sizeof(value));
            };
            const auto addString=[&](const auto& str) {
                add(str.size());
                key.append(reinterpret_cast<const char*>(str.data()),str.size()*sizeof(str.front()));
            };
            add(ch); add(layer); add(layer==vm.currentMsgLayer()?pc:size_t(-1));
            add(m.x); add(m.y); add(m.width); add(m.height); addString(m.frameStorage);
            add(m.textOffsetY); add(m.textOpacity); add(m.zoom); add(m.rotate);
            add(m.marginL); add(m.marginR); add(m.anchored); add(m.dialogueFrame);
            add(window); add(cursor);
            if (cursor) {
                add(m.curX); add(m.curY); add(vm.isPageWait()); add(vm.glyphFixed());
                addString(vm.isPageWait()?vm.glyphPage():vm.glyphLine());
                const auto pos=vm.waitGlyphPosition(0);
                add(pos.first); add(pos.second);
            }
            for (const auto& s : m.segments) {
                add(s.autoWrapped); add(s.x); add(s.y); add(s.width); add(s.baseWidth); add(s.rubyWidth);
                add(s.font.size); add(s.font.rubySize); add(s.font.rubyOffset);
                add(s.font.bold); add(s.font.italic); add(s.font.shadow); add(s.font.edge);
                add(s.font.shadowX); add(s.font.shadowY); add(s.font.shadowBlur); add(s.font.color);
                addString(s.font.face); addString(s.text); addString(s.ruby);
            }
            if (!seen.insert(std::move(key)).second) continue;
            std::string kind=battle?(m.x==180?"face":"battle"):
                m.frameImage?(m.x==102?(m.anchored?"ending":"narration"):"adv"):"hud";
            Json out={{"ch",ch},{"pc",pc},{"layer",layer},{"type",kind},{"at",vm.pc()},
                {"frame",m.frameStorage},{"box",{m.x,m.y,m.width,m.height}},
                {"margin",{m.marginL,m.marginT,m.marginR,m.marginB}},{"anchor",m.anchored},
                {"scale",{m.zoom,m.rotate}},{"wait",cursor}};
            std::map<double,std::wstring> rows;
            std::map<double,double> ends;
            bool ruby=false;
            wchar_t prior=0;
            const double limit=(std::min)(double(m.width),800.0-m.x)-m.marginR;
            if (m.zoom!=1 || m.rotate!=0) fail(out,"unverified transform");
            for (const auto& s : m.segments) {
                if (s.autoWrapped) {
                    out["auto"].push_back({s.y,utf8(s.text)});
                    if (localeCode=="eng" && prior && prior!=L' ' && prior!=L'-' && prior!=L'‐' && prior!=L'\t')
                        fail(out,"English word split");
                }
                if (!s.text.empty()) prior=s.text.back();
                if ((battle || m.frameImage) && (s.x<m.marginL-0.01 || s.x+s.width>limit+0.01))
                    fail(out,"horizontal text margin");
                rows[s.y]+=s.text;
                ends[s.y]=(std::max)(ends[s.y],s.x+s.width);
                if (!s.ruby.empty()) ruby=true;
            }
            out["rows"]=Json::array();
            for (const auto& [y,line] : rows) out["rows"].push_back({y,ends[y],utf8(line)});
            out["ruby"]=ruby;
            if (!m.segments.empty()) {
                out["size"]=m.segments.front().font.size;
                out["ink"]=Audit::textInk(p,m);
            }
            if (ruby) {
                auto readings=m;
                for (auto& seg:readings.segments) seg.text.clear();
                out["rubyInk"]=Audit::textInk(p,std::move(readings));
            }
            if (cursor) out["glyph"]=Audit::cursorInk(p);
            Rect frame{0,0,800,600};
            if (m.frameImage) {
                if (m.frameStorage!="f1b82dad18cd21384abd3419d6965099" || m.width!=596 || m.height!=154)
                    fail(out,"unknown text frame");
                frame={int(m.x)+2,int(m.y)+2,int(m.x)+m.width-2,int(m.y)+m.height-2};
                if (!inside(frame,{0,0,800,600})) fail(out,"frame outside canvas");
            } else if (battle) {
                frame=window;
                if (rows.size()>3) fail(out,"more than three battle rows");
                if (localeCode=="eng" && out.contains("auto")) fail(out,"unplanned English battle wrap");
            } else if (m.anchored && !m.opacity && m.width==800 && m.y==0) {
                frame[3]=416; // Separately positioned HP and name runs above the message window.
            } else {
                frame={int(m.x),int(m.y),(std::min)(800,int(m.x)+m.width),(std::min)(600,int(m.y)+m.height)};
            }
            if (battle) {
                for (const auto& im : vm.imgFore()) if (im.visible && im.imgW==800)
                    out["windows"].push_back({im.storage,im.x,im.y});
            }
            check(out,frame);
        }
    }

    void caption(heroine12::Player& p, const std::wstring& text, int ch, int ms) {
        auto bounds=Audit::captionInk(p,text);
        Json out={{"ch",ch},{"pc",ms},{"type","yokoku"},{"ink",bounds},{"rows",Json::array()}};
        for (const auto& line:p.auditSubtitle(text))
            out["rows"].push_back({0,p.auditSubtitleWidth(line),utf8(line)});
        check(out,{34,516,766,600});
    }
};


static JsVal member(const JsVal& o, const std::string& name) {
    if (!o.obj) return {};
    const auto it = o.obj->find(name);
    return it == o.obj->end() ? JsVal{} : it->second;
}

static Json asHp(const JsVal& value) {
    if (value.type == JsVal::Type::String) return value.s;
    if (value.type == JsVal::Type::Number) return value.n;
    return nullptr;
}

// Enumerate choices from the live button targets, not a list of known wins.
// Keep the original engine's numeric vs string HP distinctions and every clamp.
// The archived JS trace predates the two inserted commands. Rebase only
// those PCs and the explicitly restored X dialogue, preserving the original
// macro bodies, media arguments, HP writes and results for comparison.
static size_t compiledPc(int ch, size_t oldPc) {
    return oldPc + ((ch == 1 && oldPc >= 881) || (ch == 3 && oldPc >= 33) ? 1u : 0u);
}

static std::vector<size_t> expectedBattleTrace(int ch, const std::string& path, const Json& original) {
    std::vector<size_t> result;
    for (size_t pc : original.get<std::vector<size_t>>()) {
        if (ch == 1 && path == "413020" && pc >= 747 && pc <= 760) {
            // Extra [lr] after X replies, then [er] immediately after the attack.
            switch (pc) {
            case 747: result.push_back(866); break;
            case 749: result.push_back(868); break;
            case 750: result.insert(result.end(), {870, 1337, 871}); break;
            case 752: result.insert(result.end(), {872, 874}); break;
            case 753: break;
            default: result.push_back(pc + 121); break;
            }
        } else result.push_back(compiledPc(ch, pc));
    }
    return result;
}

static bool testBattleRoutes(LayoutAudit& audit, const fs::path& pkg, const fs::path& reference, const fs::path& previews) {
    // Compare the full dispatch and media stream, even if the separate
    // historical web-engine audit is unavailable on a source-only checkout.
    static std::map<std::pair<int,std::string>,std::string> baseline;
    Json web;
    std::ifstream in(reference);
    if (in) in >> web;
    else std::cout << "[INFO] JS comparison unavailable. Run node tools/checks/audit_heroine12_battles.cjs to enable it.\n";
    struct Stage { int ch, paths, wins; };
    const Stage stages[] = {{1,38,36},{3,23,6},{4,120,0},{7,14,4},{10,1,1},{12,1,0},{13,1,0}};
    size_t actions = 0, routes = 0, closedMenus = 0, mediaEvents = 0;
    using Point = std::pair<int,size_t>;
    const std::set<Point> checkpoints = {
        {3,576},{3,577},{3,699},{3,700},{3,776},{3,916},{3,1353},{3,1354},{3,1380},{3,1381},
        {7,292},{7,309},{7,326},{7,343},{7,349},{7,364},{7,365},{7,394},{7,395},
        {10,260},{10,280},{10,281},{13,490},{13,491}};
    std::set<Point> observed;
    Json report = Json::array();
    for (const auto stage : stages) {
        const auto id = (stage.ch < 10 ? "0" : "") + std::to_string(stage.ch);
        const auto chapter = pkg / "chapters" / (id + ".json");
        heroine12::Player routePlayer;
        routePlayer.setHeadless(true);
        if (!openPackage(routePlayer,pkg,previews/"test_saves")) return false;
        auto& vm=routePlayer.vm();
        vm.setAudio(nullptr,{});
        std::vector<std::string> pending{""};
        std::set<std::string> visited;
        size_t wins = 0;
        const Json* expected = nullptr;
        for (const auto& ch : web) if (ch.at("id") == id) expected = &ch.at("paths");
        if (!web.is_null() && !expected) return false;
        std::map<std::string, const Json*> expectedPaths;
        if (expected) for (const auto& route : *expected)
            if (!expectedPaths.emplace(route.at("path").get<std::string>(), &route).second) return false;
        while (!pending.empty()) {
            const std::string prefix = pending.back();
            pending.pop_back();
            size_t lastText=0;
            bool pendingLayout=false;
            vm.onTextLayout=[&](const auto&,bool after){pendingLayout=after;};
            if (!vm.loadChapter(chapter, stage.ch)) return false;
            std::string path;
            std::vector<size_t> trace;
            std::vector<size_t> xLabels, xLines;
            std::vector<std::string> media;
            Json menus = Json::array(), hp = Json::array(), results = Json::array();
            size_t resume = 0;
            size_t badPc = 0;
            double beforeSatsuki = -1, beforeCiel = -1;
            bool retired = false, postWinHit = false;
            auto fail = [&](const std::string& msg) {
                std::cerr << "[FAIL] battle " << id << "/" << path << " pc=" << vm.pc() << " " << msg << "\n";
                return false;
            };
            vm.onArgs = [&](size_t pc, const heroine12::ScriptNode& node, const auto& args) {
                static const std::set<std::string> tags = {"image","button","layopt","move","playse","playbgm",
                    "fadeinbgm","fadeoutbgm","xchgbgm","quake","trans","wait","locate","position","stopse","fadeoutse"};
                if (!resume || !tags.count(node.name)) return;
                std::string event=std::to_string(pc);
                for (const char* key : {"storage","graphic","layer","buf","time","path","affine","o2_path","left","top",
                    "opacity","o2_zoom","o2_rotate","method","accel","x","y","vmax","hmax","delay","frame","target"}) {
                    auto it=args.find(key);
                    if (it!=args.end()) event+="|"+it->first+"="+it->second;
                    else if (node.name=="move" && (!std::strcmp(key,"delay") || !std::strcmp(key,"accel")))
                        event+=std::string("|")+key+"=0";
                    else if (node.name=="trans" && !std::strcmp(key,"method")) event+="|method=universal";
                }
                media.push_back(std::move(event));
            };
            vm.onDispatch = [&](size_t pc, const heroine12::ScriptNode& node) {
                const auto& tag = node.name;
                if (pendingLayout) {
                    audit.observe(routePlayer,stage.ch,lastText);
                    pendingLayout=false;
                }
                if (tag=="text") lastText=pc;
                if (tag == "callbattle") resume = pc + 1;
                if (pc == resume) resume = 0;
                if (!resume) return;
                // Dispatch precedes execution. Sample the caller immediately after each macro returns.
                if (checkpoints.count({stage.ch,pc})) {
                    const auto& state = vm.env().tf;
                    const auto unitHp = [&](const char* name) {
                        return member(member(member(state,"units"),name),"hp").toNumber();
                    };
                    const auto enemyHp = member(member(state,"enemy"),"hp").toNumber();
                    bool ok = false;
                    if (stage.ch == 3) {
                        if (pc==776 || pc==916)
                            ok = enemyHp==550 && member(state,"target").toString()=="赤セイバー";
                        else if (tag=="リーズ_演奏回復") {
                            beforeSatsuki=unitHp("さつき");
                            beforeCiel=unitHp("シエル");
                            ok=unitHp("リーズ")==150;
                        } else {
                            const int amount = pc==577 || pc==700 ? 200 : 100;
                            ok=unitHp("さつき")==beforeSatsuki+(pc==1354 ? 0 : amount) &&
                               unitHp("シエル")==beforeCiel+amount && unitHp("リーズ")==150;
                        }
                    } else if (stage.ch == 7) {
                        if (pc==364 || pc==365 || pc==394 || pc==395)
                            ok=unitHp("リーズ")==((pc==365 || pc==394) ? 50 : 150);
                        else {
                            ok=pc!=349 || tag=="ヒロインＸ_やられ";
                            for (auto name : {"さつき","シオン","リーズ","シエル","ヒロインＸ"})
                                ok=ok && unitHp(name)==0;
                        }
                    } else if (stage.ch == 10) {
                        ok=unitHp("ヘルメス")== (pc==281 ? 0 : 60000);
                    } else if (stage.ch == 13) {
                        ok=pc==490 ? tag=="battle_enemy_damage" && enemyHp>0 :
                                     tag=="さつ神さま_やられ" && enemyHp==0;
                    }
                    if (!ok && !badPc) badPc=pc;
                    observed.insert({stage.ch,pc});
                }
                if (stage.ch == 1 && tag == "label" && (pc == 746 || pc == 865)) xLabels.push_back(pc);
                if (stage.ch == 1 && tag == "text" && pc > 865 && pc < 881 &&
                    !node.vars.at("text").val.empty()) xLines.push_back(pc);
                if (tag == "label" || tag == "macro" || tag == "endmacro" || tag == "else" ||
                    tag == "endif" || tag == "text" || tag == "r" || tag == "ruby") return;
                trace.push_back(pc);
                const auto& tf = vm.env().tf;
                if (stage.ch == 1 && member(tf, "finish").toBool() &&
                    (tag == "battle_unit_damage" || tag == "battle_enemy_damage" || tag == "battle_unit_set"))
                    postWinHit = true;
                if (tag != "eval") return;
                const auto& expr = node.vars.at("o2_exp").val;
                if (expr == "tf.battle_result = 'win';" || expr == "tf.battle_result = 'lose';") {
                    const std::string unit = member(tf, "unit").toString();
                    results.push_back({member(tf,"callback").toString(), member(tf,"select_list").toString(),
                        member(tf,"battle_turn").toNumber(), expr.find("'win'") != std::string::npos ? "win" : "lose",
                        asHp(member(member(tf,"enemy"),"hp")), unit, asHp(member(member(member(tf,"units"),unit),"hp"))});
                }
            };
            // Sample HP immediately after each write, including negative intermediates
            // before the script's next guarded assignment restores zero.
            const auto dispatch = vm.onDispatch;
            bool sample = false;
            vm.onDispatch = [&](size_t pc, const heroine12::ScriptNode& node) {
                if (sample) {
                    const auto& tf = vm.env().tf;
                    const auto units = member(tf, "units");
                    const auto enemy = member(member(tf, "enemy"), "hp");
                    if (units.obj && !units.obj->empty() && !enemy.isUndef()) {
                        Json state = Json::array({asHp(enemy)});
                        for (const char* key : {"さつき","シオン","リーズ","シエル","ヒロインＸ","ヘルメス"}) {
                            const auto unit = member(units,key);
                            if (unit.obj) state.push_back(asHp(member(unit,"hp")));
                        }
                        if (hp.empty() || hp.back() != state) hp.push_back(state);
                    }
                }
                dispatch(pc, node);
                sample = false;
                if (resume && node.name == "eval") {
                    const auto& e = node.vars.at("o2_exp").val;
                    sample = e.find(".hp") != std::string::npos || e.find("tf.enemy=") == 0;
                }
            };
            for (int tick = 0; tick < 20000 && !vm.finished(); ++tick) {
                if (vm.isWaitingClick() || vm.trans().active || vm.hasButtons()) audit.observe(routePlayer,stage.ch,lastText);
                if (vm.trans().active) {
                    for (const auto& m : vm.msgFore()) if (!m.buttons.empty()) {
                        if (vm.hasButtons() || vm.clickButton(0)) return fail("choice accepted during [wt]");
                        ++closedMenus;
                    }
                }
                const auto* buttons = vm.activeButtons();
                if (!buttons) { vm.update(500, false, true); continue; }
                size_t pick = 0;
                const auto& target = buttons->front().target;
                if (target.find("battle_game_lose_retry") != std::string::npos) {
                    if (buttons->size() != 1) return fail("invalid retry menu");
                    retired = true;
                    break;
                }
                if (target.find("unit_selected_") != std::string::npos) {
                    std::string options;
                    for (const auto& b : *buttons) {
                        if (b.target.empty() || options.find(b.target.back()) != std::string::npos ||
                            b.x < 0 || b.y < 0 || b.x+b.w > 800 || b.y+b.h > 600 ||
                            !vm.imagelist().count(b.graphic)) return fail("invalid button");
                        options += b.target.back();
                    }
                    menus.push_back(options);
                    if (path.size() < prefix.size()) pick = options.find(prefix[path.size()]);
                    else for (size_t i=1; i<options.size(); ++i) pending.push_back(path + options[i]);
                    if (pick >= options.size() || path.size() >= 6) return fail("unexpected choice tree");
                    path += options[pick];
                    const auto& m = vm.msgFore()[1];
                    if (!m.visible || m.opacity != 0.0 || m.textOpacity != 1.0) return fail("invisible choices");
                } else if (target.find("battle_game_win_next") != std::string::npos) {
                    if (buttons->size() != 2 || buttons->back().target.find("win_replay") == std::string::npos)
                        return fail("invalid victory menu");
                } else if (target.find("start_scenario") == std::string::npos) return fail("unknown button");
                if (!vm.clickButton(pick) || vm.clickButton(pick)) return fail("double click or bad target");
            }
            if (badPc) {
                std::cerr << "Battle HP/dispatch mismatch at PC " << badPc << "\n";
                return fail("battle regression");
            }
            if ((!vm.finished() && !retired) || vm.evalErrorCount() || results.empty() ||
                !visited.insert(path).second || postWinHit) return fail("stalled, duplicate or post-victory attack");
            const bool won = results.front()[3] == "win";
            if (won) ++wins;
            if ((stage.ch == 1 || stage.ch == 3 || stage.ch == 7) && retired == won) return fail("wrong menu");
            if (stage.ch == 1 && (path == "13020" || path == "413020")) {
                const bool returned = path == "413020";
                if (!won || results.size() != 1 || results.front()[4] != 0 || results.front()[6] != 1000 ||
                    xLabels != std::vector<size_t>{returned ? 865u : 746u} ||
                    xLines != (returned ? std::vector<size_t>{867,869,873,875,878} : std::vector<size_t>{}) ||
                    std::find(trace.begin(),trace.end(),returned ? 881u : 760u) == trace.end() ||
                    std::find(trace.begin(),trace.end(),883u) != trace.end()) return fail("Ayaka X route or fallthrough");
                std::cout << "[PASS] Ch01 " << path << " label=" << xLabels.front()
                          << " return lines=" << xLines.size() << " HP=0/1000\n";
            }
            if (stage.ch == 1 && path == "2031" && (won || !retired)) return fail("2031 should lose");
            if (stage.ch == 3 && won && (results.size() != 2 || results.back()[3] != "win"))
                return fail("missing second fight");
            if (stage.ch == 10 && (!won || hp.back() != Json::array({0,0}))) return fail("scripted self-destruct");
            if (stage.ch == 13 && (results.size()!=2 || results.front()[6]!="1" || results.back()[3]!="win" ||
                results.back()[6]!="99999999")) return fail("finale HP");
            if (expected) {
                const auto found = expectedPaths.find(path);
                if (found == expectedPaths.end()) return fail("unknown route");
                const auto* it = found->second;
                if (it->at("menus")!=menus || it->at("results")!=results || it->at("hp")!=hp) {
                    std::cerr << "got " << menus << " " << results << " " << hp << "\nexpected "
                              << it->at("menus") << " " << it->at("results") << " " << it->at("hp") << "\n";
                    return fail("web state mismatch");
                }
                auto jsMedia = it->at("media").get<std::vector<std::string>>();
                const bool archived = (stage.ch == 1 && it->at("trace").at(1) == 3642) ||
                                      (stage.ch == 3 && it->at("trace").front() == 177);
                if (archived) for (auto& event : jsMedia)
                    event.replace(0, event.find('|'), std::to_string(compiledPc(stage.ch, std::stoul(event))));
                if (jsMedia != media) {
                    size_t k = 0;
                    while (k < jsMedia.size() && k < media.size() && jsMedia[k]==media[k]) ++k;
                    return fail("media argument mismatch, expected " + (k<jsMedia.size()?jsMedia[k]:"end") +
                                " got " + (k<media.size()?media[k]:"end"));
                }
                const auto js = archived ? expectedBattleTrace(stage.ch, path, it->at("trace"))
                                         : it->at("trace").get<std::vector<size_t>>();
                if (js != trace) {
                    size_t k = 0;
                    while (k < js.size() && k < trace.size() && js[k]==trace[k]) ++k;
                    return fail("dispatch #" + std::to_string(k) + " expected=" +
                        std::to_string(k<js.size()?js[k]:0) + " got=" + std::to_string(k<trace.size()?trace[k]:0));
                }
            }
            const auto key = std::make_pair(stage.ch,path);
            const auto state = Json::array({menus,results,hp,trace,media}).dump();
            if (localeCode == "jpn") baseline.emplace(key,state);
            else if (!baseline.empty() && baseline.at(key) != state) {
                const auto& prior = baseline.at(key);
                const size_t offset = std::mismatch(prior.begin(),prior.end(),state.begin(),state.end()).first - prior.begin();
                const size_t from = offset > 60 ? offset-60 : 0;
                std::cerr << "ref " << prior.substr(from,120) << "\nnow " << state.substr(from,120) << "\n";
                return fail("locale route drift");
            }
            actions += trace.size();
            mediaEvents += media.size();
            ++routes;
            report.push_back({{"chapter",id},{"choices",path},{"menus",menus},{"results",results},{"hp",hp},{"steps",trace.size()}});
        }
        if (visited.size() != size_t(stage.paths) || wins != size_t(stage.wins) ||
            (expected && expected->size() != visited.size())) return false;
        std::cout << "[PASS] Battle " << id << " paths=" << visited.size() << " first battle wins=" << wins << "\n";
    }
    if (observed != checkpoints) {
        for (auto point : checkpoints) if (!observed.count(point))
            std::cerr << "[FAIL] unvisited Ch" << point.first << " PC " << point.second << "\n";
        return false;
    }
    std::cout << "[PASS] Ch03 revive/healing, Ch07 shield/wipes, Ch10 Hermes, Ch13 final attack\n";
    std::ofstream(previews / "battle-routes.json") << report.dump(1);
    std::cout << "[PASS] " << routes << " routes, " << actions << " dispatched tags, "
              << mediaEvents << " media commands, " << closedMenus << " early inputs rejected, JS comparison=" << (web.is_null()?"off":"on") << "\n";
    return closedMenus > 0;
}

static bool testExpressionsAndLayers(const fs::path& dir) {
    heroine12::JsEnv env;
    // Match the subset used by the archived chapters, plus ignored operands with side effects.
    const std::string program =
        "f.v=2;sf.a=1;mp.d='10';tf.hp=11;tf.hp-=mp.d;tf.turn=0;tf.cmd=[['x','X']];"
        "tf.sel='';tf.sel+=(tf.sel!=''?'_':'')+tf.cmd[tf.turn++][0];"
        "false && (tf.turn++);true || (tf.turn++);tf.a=0;tf.b=tf.a++ + ++tf.a;tf.a--;"
        "tf.a1=[7];tf.a1[0.9]=4;tf.a1[mp.no]=5;tf.a1[65536]=3;tf.a1[Number('1e999')]=9;"
        "tf.a1.length==1 && tf.a1[0]==7 && !(0.9 in tf.a1) && !(mp.no in tf.a1) &&"
        "typeof(tf.a1[-1])=='undefined' && typeof(tf.a1[0.9])=='undefined' &&"
        "'あ😀中'.length==4 && 'あ😀中'.substr(1,2)=='😀' && 'あ😀中'.substr(-1)=='中' &&"
        "'😀'.substr(0,1)=='�' && 'abc'.substr(mp.no,Number('1e999'))=='abc' &&"
        "tf.hp==1 && tf.sel=='x' && tf.turn==1 && tf.a==1 && tf.b==2 && tf.cmd.length==1 &&"
        "f.v+sf.a*3==5 && (void 0==mp.no || tf.turn++) && typeof(mp.no)=='undefined' &&"
        "Math.floor(400-423/2)==188 && '0'==0 && '0'!==0 && !0 && -1<=0 && 1>=0 &&"
        "('d' in mp) && !('missing' in mp) && tf.turn==1 && (true?1:tf.turn++)==1";
    bool ok = false;
    heroine12::JsParser parser(program,env);
    if (!parser.evalProgram(&ok).toBool() || !ok) return false;

    const auto tmp = dir / "layer-test.json";
    std::ofstream(tmp) << R"({"script":[
      {"name":"layopt","vars":{"layer":"message0","visible":"1","opacity":"128"}},
      {"name":"backlay"},{"name":"trans","vars":{"time":"1"}},{"name":"wt"},{"name":"l"},
      {"name":"position","vars":{"layer":"message0","opacity":"255"}},{"name":"l"},
      {"name":"layopt","vars":{"layer":"message0","opacity":"0"}},
      {"name":"position","vars":{"layer":"message0","opacity":"0","frame":""}},{"name":"l"},
      {"name":"if","vars":{"o2_exp":"false"}},{"name":"eval","vars":{"o2_exp":"tf.v=0"}},
      {"name":"elsif","vars":{"o2_exp":"1<=1"}},{"name":"eval","vars":{"o2_exp":"tf.v=1"}},
      {"name":"else"},{"name":"eval","vars":{"o2_exp":"tf.v=2"}},{"name":"endif"},{"name":"l"}
    ]})";
    ScriptVM vm;
    if (!vm.loadChapter(tmp,1)) return false;
    const auto& m = vm.msgFore()[0];
    vm.update(0);
    if (!vm.trans().active || !m.visible || std::abs(m.textOpacity-128.0/255.0)>1e-6 ||
        vm.trans().fromMsgs[0].textOpacity!=m.textOpacity) return false;
    vm.update(1);
    if (!vm.onConfirm() || m.textOpacity!=1.0 || m.opacity!=1.0) return false;
    if (!vm.onConfirm() || m.textOpacity!=1.0 || m.opacity!=0.0) return false;
    if (!vm.onConfirm() || member(vm.env().tf,"v").toNumber()!=1 || vm.evalErrorCount()) return false;
    if (!vm.onConfirm() || !vm.finished()) return false;
    if (!fixture(vm,R"({"script":[{"name":"position","vars":{"height":"154","width":"596"}},
        {"name":"position","vars":{"height":"1e999","width":"12oops","left":"NaN","top":"1e24"}},
        {"name":"wait","vars":{"time":"5"}}]})") || vm.finished() || m.height!=154 || m.width!=596 ||
        !std::isfinite(m.x) || std::abs(m.y)>INT_MAX) return false;
    vm.update(5);
    if (!vm.finished() || !fixture(vm,R"({"script":[{"name":"text","vars":{"text":"AB"}}]})") ||
        vm.finished()) return false;
    vm.update(100);
    if (!vm.finished() || messageText(m)!=L"AB") return false;
    const auto invalid = dir / "invalid-expression-test.json";
    std::ofstream(invalid) << R"({"script":[{"name":"eval","vars":{"o2_exp":"tf.n=("}},{"name":"l"}]})";
    if (!vm.loadChapter(invalid,1)) return false;
    vm.update(0);
    vm.reset();
    if (vm.evalErrorCount()!=1 || vm.lastEvalError().empty() || !vm.loadChapter(tmp,1) || vm.evalErrorCount()!=0)
        return false;

    // Unbraced if/else and else-if statement chains in JsParser.
    {
        heroine12::JsEnv ifEnv;
        bool ifOk = false;
        const std::string ifProg =
            "if (true) tf.u1=1; else tf.u1=2;"
            "if (false) tf.u2=1; else tf.u2=2;"
            "if (true) tf.u3=1; else if (true) tf.u3=2; else tf.u3=3;"
            "if (false) tf.u4=1; else if (true) tf.u4=2; else tf.u4=3;"
            "if (false) tf.u5=1; else if (false) tf.u5=2; else tf.u5=3;"
            "tf.u1==1 && tf.u2==2 && tf.u3==1 && tf.u4==2 && tf.u5==3";
        heroine12::JsParser ifParser(ifProg, ifEnv);
        if (!ifParser.evalProgram(&ifOk).toBool() || !ifOk) return false;
    }
    // Unclosed [if] tag must be rejected by loadChapter().
    {
        const auto unclosedIf = dir / "unclosed-if-test.json";
        std::ofstream(unclosedIf) << R"({"script":[{"name":"if","vars":{"o2_exp":"false"}},{"name":"eval","vars":{"o2_exp":"tf.bad=1"}}]})";
        if (vm.loadChapter(unclosedIf, 1)) return false;
    }
    std::cout << "[PASS] Expressions, unbraced if/else, unclosed [if] rejection, diagnostic lifetime, if/elsif/else and position/layopt/backlay/trans alpha\n";
    return true;
}

// Exercise shared macros independently, including the Ch13 defeat animation.
static bool testBattleMacroFixture(const fs::path& pkg, const fs::path& tmp) {
    Json chapter;
    std::ifstream(pkg / "chapters" / "01.json") >> chapter;
    auto& nodes = chapter.at("script");
    const std::set<std::string> fixtureNames = {
        "battle_face","battle_face_clear","effect_被ダメージ短","effect_ウィンドウ消去",
        "オシリスの砂＆ヘルメス_やられ","綾香_プロトカリバー","式_退場","式_やられ",
        "メガ桜_退場","さつ神さま_退場","さつ神さま_やられ"};
    Json calls = Json::array();
    for (const char* name : {"battle_face","battle_face_clear","シエル_登場","effect_被ダメージ短",
             "綾香_プロトカリバー","オシリスの砂＆ヘルメス_やられ","式_登場","式_退場","式_登場",
             "式_やられ","メガ桜_登場","メガ桜_退場","さつ神さま_登場","さつ神さま_退場",
             "さつ神さま_登場","さつ神さま_やられ","effect_ウィンドウ消去","s"})
        calls.push_back({{"name",name},{"vars",Json::object()}});
    size_t insertAt = 0;
    for (size_t i=0; i<nodes.size(); ++i) {
        const auto& node = nodes.at(i);
        if (node.at("name")=="face" && node.at("vars").contains("storage"))
            calls[0]["vars"]["storage"] = node.at("vars").at("storage");
        if (node.at("name")=="綾香_登場") { insertAt=i+1; break; }
    }
    if (!insertAt || !calls[0]["vars"].contains("storage")) return false;
    nodes.insert(nodes.begin()+insertAt,calls.begin(),calls.end());
    if (chapter.contains("text_cues") && chapter["text_cues"].is_array()) {
        const size_t shift = calls.size();
        for (auto& cue : chapter["text_cues"]) {
            if (cue["pc"].get<size_t>() >= insertAt) cue["pc"] = cue["pc"].get<size_t>() + shift;
            for (auto& cut : cue["cuts"]) {
                if (cut[0].get<size_t>() >= insertAt) cut[0] = cut[0].get<size_t>() + shift;
            }
        }
    }
    const auto fixture=tmp/"unused-macros.json";
    std::ofstream(fixture) << chapter;
    ScriptVM vm;
    if (!vm.loadChapter(fixture,1)) return false;
    std::map<size_t,std::string> bodies;
    for (size_t i=0;i<nodes.size();++i) {
        if (nodes[i]["name"]=="macro") {
            const auto name=nodes[i]["vars"]["name"]["val"].get<std::string>();
            if (fixtureNames.count(name)) bodies[i+1]=name;
        }
    }
    std::set<std::string> ran;
    vm.onDispatch=[&](size_t pc,const auto&) {
        if (bodies.count(pc)) ran.insert(bodies[pc]);
    };
    for(int i=0;i<5000 && vm.pc()!=insertAt+calls.size();++i) {
        if(vm.hasButtons()) vm.onConfirm();
        else vm.update(500,false,true);
    }
    if (ran!=fixtureNames || vm.pc()!=insertAt+calls.size() || vm.evalErrorCount() ||
        member(member(member(vm.env().tf,"units"),"シエル"),"hp").toNumber()!=200) return false;
    std::cout << "[PASS] 11 battle macros in isolated fixture, Ciel HP 1200 -> 200\n";
    return true;
}

static bool testBattleEdges(const fs::path& pkg) {
    auto nextMenu = [](ScriptVM& vm, const std::string& target) {
        for (int i=0;i<4000 && !vm.finished() && !vm.hasButtons();++i) vm.update(400,false,true);
        auto* bs = vm.activeButtons();
        return bs && bs->front().target.find(target) != std::string::npos && !vm.evalErrorCount();
    };
    auto begin = [&](ScriptVM& vm, const std::string& chapter) {
        return vm.loadChapter(pkg / "chapters" / (chapter+".json"),std::stoi(chapter)) &&
               nextMenu(vm,"start_scenario") && vm.onConfirm() && nextMenu(vm,"unit_selected_");
    };
    auto play = [&](ScriptVM& vm, const std::string& path) {
        for (char slot : path) {
            if (!nextMenu(vm,"unit_selected_")) return false;
            const auto& bs = *vm.activeButtons();
            size_t pick=0;
            while (pick<bs.size() && bs[pick].target.back()!=slot) ++pick;
            if (pick==bs.size() || !vm.clickButton(pick)) return false;
        }
        return true;
    };
    struct Retry { const char *ch, *loss, *win; };
    for (const auto& test : {Retry{"01","2031","13020"},Retry{"01","42031","413020"},
                             Retry{"03","0123","1203"},Retry{"07","0","20134"}}) {
        ScriptVM vm;
        if (!begin(vm,test.ch)) return false;
        const auto& tf=vm.env().tf;
        const double startingHp=member(member(tf,"enemy"),"hp").toNumber();
        const size_t count=vm.activeButtons()->size();
        for (int i=0;i<2;++i) {
            const char* route = i==0 ? test.loss : test.win;
            if (!play(vm,route) || !nextMenu(vm,i==0?"lose_retry":"win_next")) return false;
            if (vm.chapterId()==1 && member(tf,"h12_x_left").toBool() != (*route=='4')) return false;
            if (!vm.clickButton(i) || !nextMenu(vm,"unit_selected_")) return false;
            if (vm.activeButtons()->size()!=count || member(tf,"finish").toBool() ||
                (vm.chapterId()==1 && member(tf,"h12_x_left").toNumber()!=0) ||
                member(tf,"battle_retry").toBool() || !member(tf,"battle_result").toString().empty() ||
                !member(tf,"select_list").toString().empty() || member(tf,"battle_turn").toNumber()!=1 ||
                member(member(tf,"enemy"),"hp").toNumber()!=startingHp ||
                member(member(member(tf,"units"),"さつき"),"hp").toNumber()!=60) return false;
        }
        if (!play(vm,test.win) || !nextMenu(vm,"win_next") || !vm.onConfirm()) return false;
        for (int i=0;i<4000 && !vm.finished();++i) vm.update(400,false,true);
        if (!vm.finished() || vm.evalErrorCount()!=0) return false;
    }
    {
        ScriptVM vm;
        if (!begin(vm,"01")) return false;
        const auto satsuki=member(member(vm.env().tf,"units"),"さつき");
        if (member(satsuki,"hp").toNumber()!=60 || !play(vm,"0") ||
            !nextMenu(vm,"unit_selected_") || member(satsuki,"hp").toNumber()!=60) return false;
    }
    // Inject only into these disposable VMs. No retail chapter starts with these HP values.
    for (bool simultaneous : {false,true}) {
        ScriptVM vm;
        if (!begin(vm,"01")) return false;
        const auto& tf=vm.env().tf;
        const auto unit=member(member(tf,"units"),"シエル");
        (*unit.obj)["hp"]=JsVal::makeNum(simultaneous?10:11);
        if (simultaneous) (*member(tf,"enemy").obj)["hp"]=JsVal::makeNum(10);
        if (!play(vm,"3") || !nextMenu(vm,"win_next") ||
            member(tf,"battle_turn").toNumber()!=1 || member(member(tf,"enemy"),"hp").toNumber()!=0 ||
            member(unit,"hp").toNumber()!=(simultaneous?0:1)) return false;
    }
    std::cout << "[PASS] Ch01/03/07 loss, retry, replay, clear. Ch01 turn-one HP=1 and forced 0/0 fallback\n";
    return true;
}

static std::wstring messageText(const heroine12::MsgLayerState& m) {
    std::wstring text;
    for (const auto& seg : m.segments) text+=seg.text;
    return text;
}

// Recorded from native manual playback of the corrected package. Hash ordered compiled
// indices at [l]/[p], plus the four orphan [lr] calls separately as kind 2.
// Unit selection paths match the site's first complete route for each stage.
static bool testManualPlayback(LayoutAudit& audit, const fs::path& pkg, const fs::path& dir, bool fromStdin, const Json& subtitles,
                               std::string& firstChapter) {
    constexpr uint32_t expected[] = {0x0fcbc547,0x6a15151e,0xd6d4b129,0x023bed55,0x51b27841,
        0x982951ce,0x8dc7bdad,0x8837134c,0x9f50afe9,0xd0218d8c,0x6f547adc,0xda43edbf,0xd9a26e3d};
    constexpr int titleAt[] = {15000,12400,13800,15000,11400,13600,11500,12800,11300,15200,13900,12200};
    heroine12::Player player;
    player.setHeadless(true);
    if (!openPackage(player, pkg, dir / "test_saves")) return false;
    auto& vm = player.vm();
    vm.setAudio(nullptr, {}); // deterministic virtual clock, real mixer tested separately
    if (fromStdin) {
        std::unordered_map<std::string,std::vector<ScriptVM::YokokuCue>> tracks;
        for (auto it = subtitles.begin(); it != subtitles.end(); ++it) {
            for (const auto& cue : it.value())
                tracks[heroine12::md5Hex(it.key())].push_back({cue.at("t").get<unsigned>(),
                    heroine12::utf8ToWide(cue.at("zh").get<std::string>())});
        }
        vm.setYokokuSubtitles(std::move(tracks));
    }
    size_t pages = 0, lines = 0, repaired = 0, previews = 0, fades = 0;
    bool sawED = false, sawRuby = false;
    size_t appends = 0, jumps = 0, bottoms = 0;
    std::set<int> cursors;
    bool angry=false, concurrent=false, layerFive=false, faceTop=false, hfPage=false, hfLine=false;
    std::string heroineX;
    bool equationRuby = false, nameRuby = false;
    bool ch3Title = false, ch3Bgm = false, ch3Scene = false, ch2Face = false, ch6Beat = false;
    bool pendingLayout=false;
    std::vector<double> priorY;
    vm.onTextLayout = [&](const heroine12::MsgLayerState& layer, bool after) {
        pendingLayout=after;
        if (!after) {
            priorY.clear();
            if (layer.visible && layer.textOpacity > 0)
                for (const auto& seg : layer.segments) priorY.push_back(seg.y + layer.textOffsetY);
        } else if (!priorY.empty()) {
            ++appends;
            for (size_t i=0; i<priorY.size(); ++i) {
                if (i >= layer.segments.size() || priorY[i] != layer.segments[i].y + layer.textOffsetY) {
                    ++jumps;
                    break;
                }
            }
        }
    };
    for (int ch = 1; ch <= 13; ++ch) {
        auto fail = [&](const char* message) {
            std::cerr << "[FAIL] manual ch=" << ch << " pc=" << vm.pc() << " " << message << "\n";
            return false;
        };
        if (!player.startPalace(ch - 1)) return fail("start");
        if (fromStdin) {
            // Accept one compact chapter per line for an in-memory builder
            // rehearsal without replacing any file in the installed package.
            std::string input;
            if (!std::getline(std::cin, input)) return fail("missing stdin chapter");
            if (ch == 1) firstChapter = input;
            std::istringstream stream(input);
            if (!vm.loadChapter(stream, ch)) return fail("invalid stdin chapter");
        }
        const std::string path = ch == 1 ? "13020" : ch == 3 ? "1203" : ch == 7 ? "20134" : "";
        const std::string track = std::string("YOKOKU") + (ch < 10 ? "0" : "") + std::to_string(ch);
        const std::string key = heroine12::md5Hex(track);
        size_t turn = 0, previewPc = 0, titleWait = 0, lastText = 0;
        const auto titleKey = heroine12::md5Hex("title-3");
        vm.onDispatch = [&](size_t pc, const auto& node) {
            if (pendingLayout) {
                audit.observe(player,ch,lastText);
                pendingLayout=false;
            }
            const auto& layers=vm.imgFore();
            if (ch==1 && pc==77 && node.name=="utremble")
                angry=layers[2].move.active && !layers[1].move.active;
            if (ch==1 && pc==78)
                concurrent=angry && layers[2].move.active && layers[1].move.active;
            if (ch==2 && pc==107 && node.name=="image" && node.vars.at("layer").val=="5")
                heroineX=layers[0].storage;
            if (ch==2 && pc==108)
                layerFive=!heroineX.empty() && layers[0].storage==heroineX &&
                          layers[5].storage=="b3f54f3161ec85688b11b8a5063bf9ba";
            if (ch==8 && pc==79) faceTop=layers[1].y==111;
            if (node.name == "text") lastText = pc;
            if (ch == 2 && pc == 245 && node.name == "chgface" && node.vars.at("layer").val == "3" &&
                node.vars.at("left").val == "353" && node.vars.at("top").val == "212") ch2Face = true;
            if (ch == 6 && pc == 20 && node.name == "dokkun") ch6Beat = true;
            if (ch == 3 && pc == 35 && node.name == "bg" && ch3Bgm) ch3Scene = true;
        };
        uint32_t hash = 2166136261u;
        vm.onArgs = [&](size_t pc, const auto& node, const auto& args) {
            if (node.name == "playbgm" && args.at("storage") == key) previewPc = pc + 2;
            if (ch == 3 && node.name == "wait" && args.at("time") == "5500" && vm.baseFore().storage == titleKey)
                titleWait = pc + 1;
            if (ch == 3 && pc == 34 && node.name == "fadeinbgm" && ch3Title &&
                args.at("storage") == "ff523d02d30402a08aa30da06969a92d") ch3Bgm = true;
        };
        for (int tick = 0; tick < 12000 && !vm.finished(); ++tick) {
            audit.observe(player,ch,lastText);
            if (vm.isWaitingClick()) {
                const size_t pc = vm.pc() - 1, steps = vm.executedSteps();
                const bool orphan = (ch == 6 && (pc == 191 || pc == 277)) || (ch == 8 && (pc == 41 || pc == 64));
                if (vm.glyphLine()=="hf_linebreak") {
                    if (vm.glyphPage()!="hf_linebreak" || !vm.imagelist().count(vm.glyphPage()) ||
                        !vm.imagelist().count(vm.glyphLine())) return fail("HF glyphs");
                    if (vm.isPageWait()) hfPage=true;
                    else hfLine=true;
                }
                if (orphan && vm.isPageWait()) return fail("orphan [lr] became [p]");
                if (vm.isPageWait()) ++pages;
                else if (orphan) ++repaired;
                else ++lines;
                const size_t originalPc = pc - (compiledPc(ch, pc) - pc);
                hash = (hash ^ (static_cast<uint32_t>(originalPc) * 4 + (orphan ? 2u : vm.isPageWait() ? 1u : 0u))) * 16777619u;
                const auto& m = vm.msgFore()[vm.currentMsgLayer()];
                if (!heroine12::PlayerAudit::bottomVisible(player)) return fail("backlog bottom clipped");
                ++bottoms;
                if (!vm.history().empty()) {
                    const auto& line = vm.history().back();
                    if (line.find(localized(L"１８７８２＋１８７８２＝３７５６４（いやなやついやなやつみなごろし）", L"18782（A jerk） + 18782（A jerk） = 37564（Kill 'em all!）", L"18782＋18782＝37564（讨厌的家伙讨厌的家伙统统杀光啦）")) != std::wstring::npos)
                        equationRuby = true;
                    if (line.find(localized(L"私（エウリュアレ）", L"me（Euryale）", L"我（尤瑞艾莉）")) != std::wstring::npos) nameRuby = true;
                }
                if ((ch == 6 && lastText == 190) || (ch == 9 && lastText == 211)) {
                    if (localeCode=="jpn") {
                        std::vector<double> rows;
                        for (const auto& seg : m.segments) {
                            if (seg.font.size!=26) return fail("Japanese dialogue shrunk below 26 px");
                            if (rows.empty() || rows.back()!=seg.y) rows.push_back(seg.y);
                        }
                        if (rows!=std::vector<double>{27,68,109}) return fail("Japanese dialogue row positions");
                    }
                    if (!heroine12::PlayerAudit::inlineGlyph(player)) return fail("inline cursor outside box");
                    cursors.insert(ch);
                }
                if ((ch == 1 && lastText == 193) || (ch == 8 && lastText == 136) ||
                    (ch == 9 && (lastText == 115 || lastText == 117 || lastText == 122)) ||
                    (ch == 5 && lastText == 54) || (ch == 11 && lastText == 310)) {
                    const auto shot = "wrap_" + std::to_string(ch) + "_" + std::to_string(lastText) + ".png";
                    if (!player.saveFramePng(dir / shot)) return fail("dialogue review frame");
                }
                if (ch == 2 && lastText == 252) {
                    const auto& l0 = vm.imgFore()[0];
                    const auto& l3 = vm.imgFore()[3];
                    if (l0.storage != "f00ad4ffa1750b0bb046757abaab1094" ||
                        l3.storage != "d4fee7df7f344d1dff4f6e0f5591d645" || l3.x != 353.0 || l3.y != 212.0)
                        return fail("ch02 pc252 portrait/layer3 mismatch");
                }
                if (ch == 2 && lastText == 267) {
                    const auto& l0 = vm.imgFore()[0];
                    const auto& l3 = vm.imgFore()[3];
                    if (l0.storage != "d594c1cfbd52544dc29dd7169b3beb0e" || l3.x != 353.0 || l3.y != 212.0)
                        return fail("ch02 pc267 Satsuki covered by layer3");
                    const auto snap = vm.historySnapshot();
                    const auto findLine = [&](const std::wstring& s) -> int {
                        for (size_t i = 0; i < snap.size(); ++i) if (snap[i] == s) return static_cast<int>(i);
                        return -1;
                    };
                    const int iRider = findLine(localized(L"……！!?？", L"...?! ", L"……！！？？"));
                    const int iNarr = findLine(localized(L"避けられるはずの攻撃を\nまともに喰らうから逆に驚き――――", L"She could've dodged! Medusa's so\nshocked her attack actually landed...", L"明明躲得开，却硬吃了这一招，\n反倒把出招的美杜莎吓了一跳——"));
                    const int iSatsuki = findLine(localized(L"体勢を崩した！！", L"She's off balance!!", L"她失去平衡了！！"));
                    if (iRider < 0 || iNarr < 0 || iSatsuki < 0 || !(iRider < iNarr && iNarr < iSatsuki))
                        return fail("ch02 pc267 backlog chronological order");
                    if (!dir.empty()) {
                        if (!player.saveFramePng(dir / "ch02_pc267_fixed.png")) return fail("ch02 pc267 frame");
                        player.onMouseWheel(WHEEL_DELTA);
                        const bool savedLog = player.saveFramePng(dir / "ch02_pc267_backlog.png");
                        player.tick(0, vn_ingame::PadInput::Back);
                        if (!savedLog) return fail("ch02 pc267 backlog frame");
                    }
                }
                if (ch == 4 && lastText == 208 && !dir.empty()) {
                    if (!player.saveFramePng(dir / "ch04_pc208.png")) return fail("ch04 pc208 frame");
                }
                if (!heroine12::PlayerAudit::checkDialogueAlignment(player)) {
                    std::cerr << "last text=" << lastText << " cursor=" << m.curX << "," << m.curY
                              << " box=" << m.width << "," << m.height << "\n";
                    player.saveFramePng(dir/"cursor-overflow.png");
                    return fail("wait glyph outside dialogue frame");
                }
                for (const auto& seg : m.segments) {
                    if (!sawRuby && !seg.ruby.empty() && m.visible) {
                        if (!player.saveFramePng(dir / "inline_ruby.png")) return fail("ruby frame");
                        sawRuby = true;
                    }
                }
                vm.update(30000);
                if (!vm.isWaitingClick() || vm.pc() != pc + 1 || vm.executedSteps() != steps)
                    return fail("advanced without a press");
                if (!vm.onConfirm()) return fail("unresponsive click");
                vm.update(0);
            } else if (const auto* buttons = vm.activeButtons()) {
                size_t pick = 0;
                if (buttons->front().target.find("lose_retry") != std::string::npos) return fail("lost route");
                if (!path.empty() && buttons->front().target.find("unit_selected_") != std::string::npos) {
                    if (turn == path.size()) return fail("extra choice");
                    while (pick < buttons->size() && buttons->at(pick).target.back() != path[turn]) ++pick;
                    ++turn;
                }
                if (!vm.clickButton(pick)) return fail("bad menu");
                vm.update(0);
            } else if (titleWait && vm.pc() == titleWait) {
                if (!vm.baseFore().visible || vm.baseFore().storage != titleKey || vm.baseFore().imgW != 800 ||
                    vm.resolveImageFile(titleKey) != "./image/" + titleKey + ".jpg" ||
                    vm.trans().active || vm.canSkipWait() || !player.saveFramePng(dir / "ch03_title.png"))
                    return fail("missing title-3.jpg");
                vm.forceSkipWait();
                vm.update(5499, false, true);
                if (vm.pc()!=titleWait || vm.baseFore().storage!=titleKey) return fail("short Ch03 title hold");
                ch3Title = true;
                vm.update(1);
                if (!ch3Bgm || !ch3Scene) return fail("Ch03 title did not resume BGM/scene at 5500ms");
                titleWait = 0;
            } else if (ch <= 12 && previewPc && vm.pc() == previewPc) {
                vm.forceSkipWait();
                if (vm.pc() != previewPc) return fail("skipped unskippable preview");
                const auto& art = vm.imgFore()[3];
                const auto& title = vm.imgFore()[4];
                if (art.storage != heroine12::md5Hex("noticeillust-" + std::to_string(ch + 1)) ||
                    title.storage != heroine12::md5Hex("notice-" + std::to_string(ch + 1)))
                    return fail("preview layers");
                const auto& cues = subtitles.at(track);
                const int titleTime = titleAt[ch - 1];
                std::set<int> times{2499,2500,titleTime - 1,titleTime,19999};
                std::vector<std::pair<int, std::wstring>> decoded;
                decoded.reserve(cues.size());
                for (const auto& cue : cues) {
                    const int ms = cue.at("t").get<int>();
                    if (ms < 0 || ms >= 20000) return fail("caption outside voice clip");
                    const auto& text = decoded.emplace_back(ms,
                        heroine12::utf8ToWide(cue.at("zh").get<std::string>())).second;
                    if (!text.empty()) audit.caption(player,text,ch,ms);
                    if (ms) times.insert(ms - 1);
                    times.insert(ms);
                }
                int previous = 0;
                for (int ms : times) {
                    vm.update(ms - previous, false, true);
                    previous = ms;
                    // Last authored match wins, even for duplicate or out-of-order times.
                    std::wstring_view expectedText;
                    for (auto it = decoded.rbegin(); it != decoded.rend(); ++it) {
                        if (ms < it->first) continue;
                        expectedText = it->second;
                        break;
                    }
                    if (vm.currentYokokuSubtitle() != expectedText || art.opacity != (ms >= 2500 ? 1 : 0) ||
                        title.opacity != (ms >= titleTime ? 1 : 0)) return fail("art/title/voice timing");
                    if (ch == 1 && ms == titleTime && !player.saveFramePng(dir / "ch01_yokoku_title.png"))
                        return fail("preview frame");
                }
                vm.update(1);
                if (!vm.currentYokokuSubtitle().empty()) return fail("caption at end card");
                ++previews;
                previewPc = 0;
            } else if (ch == 13 && vm.pc() == 316) {
                // [pg][r] text, backlay/trans/wt, then a timed 5 s hold
                // before [ending nopg=1]. The credits are four still fades.
                const auto& m = vm.msgFore()[0];
                if (!m.visible || m.x != 102 || m.segments.empty() || m.textOffsetY ||
                    m.segments.front().y != m.marginT + 2 * m.nowStyle.lineSpacing + m.lineHeight() ||
                    !player.saveFramePng(dir / "ch13_last_narration.png")) return fail("ED baseline");
                vm.update(4999);
                if (vm.pc() != 316) return fail("short ED hold");
                vm.update(1);
                if (!vm.trans().active || vm.trans().canSkip || vm.trans().durationMs != 800) return fail("ED transition");
                vm.forceSkipWait();
                if (!vm.trans().active || vm.trans().elapsedMs != 0) return fail("skipped ED transition");
                vm.update(800);
                vm.update(2000);
                for (int i = 0; i < 4; ++i) {
                    const auto& layer = vm.imgFore()[3 + i];
                    const auto name = std::string("credit-13_0") + (i < 2 ? "1" : "2") + (i % 2 ? "" : "bg");
                    if (!layer.visible || layer.storage != heroine12::md5Hex(name) || layer.opacity != 0)
                        return fail("credit layer");
                    vm.update(400, false, true);
                    if (std::abs(layer.opacity - 0.5) > 0.001) return fail("credit fade accelerated");
                    vm.update(400, false, true);
                    if (layer.opacity != 1 || layer.move.active) return fail("credit fade");
                    if (i == 3 && !player.saveFramePng(dir / "ch13_credits.png")) return fail("credit frame");
                    ++fades;
                    vm.update(i % 2 ? 4700 : 700);
                }
                sawED = true;
            } else vm.update(35000);
        }
        vm.onArgs = {};
        vm.onDispatch = {};
        if (!vm.finished() || vm.evalErrorCount() || hash != expected[ch - 1] || turn != path.size()) {
            std::cerr << "stop signature " << std::hex << hash << std::dec << "\n";
            return fail("unexpected execution or confirmation order");
        }
    }
    std::cout << "[AUDIT] 13 chapters appends=" << appends << " existing glyph shifts=" << jumps
              << " backlog bottoms=" << bottoms << " Ch06/09 cursors=" << cursors.size() << " Ch03 title 5500ms="
              << ch3Title << " Ch02/06 macros=" << ch2Face << "/" << ch6Beat << "\n";
    if (!concurrent || !layerFive || !faceTop || !hfPage || !hfLine) {
        std::cerr << "[FAIL] concurrent moves/layer 5/top/HF page/line " << concurrent << layerFive
                  << faceTop << hfPage << hfLine << "\n";
        return false;
    }
    if (!appends || jumps || bottoms != 1323 || cursors.size() != 2 || !equationRuby || !nameRuby ||
        !ch3Title || !ch3Bgm || !ch3Scene ||
        !ch2Face || !ch6Beat || pages != 1067 || lines != 252 || repaired != 4 || previews != 12 || !sawED || fades != 4)
        return false;
    std::cout << "[PASS] Manual playback [p]=" << pages << " [l]=" << lines << " orphan [lr]=" << repaired
              << ", 30 s idle per stop, previews=" << previews << " ED fades=" << fades << "\n";
    return true;
}

static bool fixture(ScriptVM& vm, const char* src) {
    std::istringstream stream(src);
    if (!vm.loadChapter(stream, 1)) return false;
    vm.update(0);
    return true;
}

bool heroine12::PlayerAudit::testScreens(Player& p, const fs::path& dir) {
    using Input = vn_ingame::PadInput;
    auto click = [&](double x, double y) { p.tick(0,Input::None,false,true,x,y,true); };
    auto fail = [](const char* reason) { std::cerr << "[FAIL] screens: " << reason << "\n"; return false; };
    auto pixels = [](Gdiplus::Bitmap& bitmap, int top, int height) {
        std::vector<unsigned> out;
        Gdiplus::Rect area(0,top,800,height);
        Gdiplus::BitmapData data{};
        if (bitmap.LockBits(&area,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)!=Gdiplus::Ok) return out;
        for (int y=0;y<height;++y) {
            auto row = reinterpret_cast<const unsigned*>(static_cast<const BYTE*>(data.Scan0) + data.Stride*y);
            out.insert(out.end(),row,row+800);
        }
        if (bitmap.UnlockBits(&data)!=Gdiplus::Ok) throw std::runtime_error("screen pixel unlock");
        return out;
    };
    p.enterScreen(Screen::Clock);
    for (int i=0; i<2; ++i) {
        p.clockSel_ = i;
        p.tick(300,Input::None);
        if (!p.saveFramePng(dir / (i ? "clock02.png" : "clock01.png")))
            return fail("clock frame");
    }
    // Independent samples from the original PNG alpha masks. These formerly
    // selected 2, 11, 8 and background respectively, not the visible palace.
    struct Sample { int id, x, y; };
    for (auto s : {Sample{3,521,185}, Sample{12,294,173}, Sample{9,275,403}, Sample{5,536,419}}) {
        p.enterScreen(Screen::Clock);
        p.tick(0,Input::None,false,true,s.x+0.5,s.y+0.5);
        if (p.clockSel_+1 != s.id) return fail("wrong hover");
        click(s.x+0.5,s.y+0.5);
        if (p.screen()!=Screen::Chapter || p.vm().chapterId()!=s.id) return fail("wrong palace");
    }
    p.enterScreen(Screen::Clock);
    click(347,102);
    if (p.screen()!=Screen::Clock) return fail("transparent PNG accepted");
    p.enterScreen(Screen::Story);
    if (!p.renderToFrameBuffer()) return false;
    const float limit = p.storyMaxScroll_;
    p.onMouseWheel(-WHEEL_DELTA);
    if (p.storyScroll_!=90 || limit < 459) return fail("story scrolling");
    click(754,569);
    if (p.storyScroll_!=limit || !p.saveFramePng(dir/"story_roadmap.png")) return fail("story end");
    // Sample ink in each of the 12 buildings plus GOAL and START at the two
    // extremes of the crop. A blank panel or clipped row must fail.
    const auto road = pixels(*p.frameBuf_,0,600);
    if (road.empty()) return fail("roadmap readback");
    for (const auto& pt : std::array<POINT,14>{{{230,1315},{372,1350},{516,1356},{655,1385},
            {681,1469},{534,1486},{389,1498},{239,1505},{203,1600},{353,1631},{505,1640},
            {664,1647},{229,1355},{660,1550}}}) {
        const int x = 86 + (pt.x-128)*628/636, y = 556 - (1682-pt.y)*628/636;
        int ink = 0;
        for (int dy=-12;dy<=12;++dy) for (int dx=-25;dx<=25;++dx) {
            const unsigned rgb = road[static_cast<size_t>((y+dy)*800+x+dx)];
            if (((rgb>>16)&255) + ((rgb>>8)&255) + (rgb&255) < 420) ++ink;
        }
        if (ink<30) return fail("missing roadmap milestone");
    }
    click(713,42);
    if (p.screen()!=Screen::Title) return fail("story back");
    p.enterScreen(Screen::Characters);
    if (!p.saveFramePng(dir/"characters.png")) return false;
    p.onMouseWheel(-WHEEL_DELTA);
    click(400,450);
    if (p.charaScroll_!=320) return fail("character scroll");
    click(714,40);
    if (p.screen()!=Screen::Title || !p.startPalace(0)) return fail("characters back");
    auto& vm = p.vm();
    // Exercise the actual renderer with a CG, a scene image, a portrait and an emotion icon.
    if (!fixture(vm,R"({"imagelist":{"cg":"aa888ab793d1daef70a7734167085654.jpg",
        "scene":"0728785540fbd4bc04e733eccefaf8d5.jpg","portrait":"f00ad4ffa1750b0bb046757abaab1094.png",
        "3679bd80f0ec7700dd7896dfaa2b70c3":"3679bd80f0ec7700dd7896dfaa2b70c3.png"},"script":[{"name":"l"}]})"))
        return fail("hide UI images");
    auto layerPixels = [&](bool hide, bool scene, bool portrait, bool emotion) {
        Gdiplus::Bitmap frame(800,600,PixelFormat32bppARGB);
        ImageLayerState cg;
        cg.visible = true;
        cg.storage = "cg";
        std::array<ImageLayerState,ScriptVM::NumImages> layers{};
        layers[0].visible = scene;
        layers[0].storage = "scene";
        layers[0].x = 400;
        layers[1].visible = portrait;
        layers[1].storage = "portrait";
        layers[2].visible = emotion;
        layers[2].storage = "3679bd80f0ec7700dd7896dfaa2b70c3";
        layers[2].x = 200;
        {
            Gdiplus::Graphics g(&frame);
            p.hideUi_ = hide;
            p.renderLayerSet(g,cg,layers,{},false);
            p.hideUi_ = false;
            if (g.GetLastStatus()!=Gdiplus::Ok) throw std::runtime_error("hide UI render");
        }
        return pixels(frame,0,600);
    };
    const auto cg = layerPixels(false,false,false,false);
    const auto scene = layerPixels(false,true,false,false);
    if (cg.empty() || std::none_of(cg.begin(),cg.end(),[](unsigned px) { return px >> 24; }) ||
        cg==scene || cg!=layerPixels(true,false,false,false) ||
        scene!=layerPixels(true,true,true,true) || scene==layerPixels(false,true,true,false) ||
        scene==layerPixels(false,true,false,true)) return fail("portrait/emotion visibility or CG/scene loss");
    if (!fixture(vm,R"({"imagelist":{"retry":"missing.gif"},"script":[{"name":"l"}]})") ||
        p.getChapterImage("retry") || p.chapterBitmaps_.count("retry") ||
        p.getHubImage(L"missing.gif") || p.hubBitmaps_.count(L"missing.gif"))
        return fail("cached transient image failure");
    if (!fixture(vm,R"({"imagelist":{"retry":"linebreak.gif"},"script":[{"name":"nowait"},
        {"name":"position","vars":{"top":"20","height":"4"}},{"name":"text","vars":{"text":"A"}},
        {"name":"l"}]})") || !p.getChapterImage("retry")) return fail("GIF retry");
    CachedBitmap cursor;
    cursor.height = cursor.inkBottom = 20;
    cursor.inkTop = 2;
    if (p.waitGlyphDrawPos(cursor).Y!=18) return fail("oversized cursor in short message box");
    if (!fixture(vm,R"({"script":[{"name":"nowait"},{"name":"text","vars":{"text":"前一幕"}},
        {"name":"position","vars":{"visible":"1"}},{"name":"endnowait"},
        {"name":"text","vars":{"text":"{五月|さつき}登场"}},{"name":"l"},{"name":"er"},
        {"name":"nowait"},{"name":"text","vars":{"text":"战斗"}},{"name":"lr"},{"name":"s"}]})"))
        return fail("snapshot fixture");
    p.tick(10,Input::None);
    p.onMouseWheel(WHEEL_DELTA);
    if (p.backlogItems_.size()!=2 || p.backlogItems_[0].text!=L"前一幕" ||
        p.backlogItems_[1].text!=L"五" || vm.history().size()!=1) return fail("premature reveal");
    p.tick(3000,Input::None);
    click(714,40);
    if (p.backlogOpen_ || messageText(vm.msgFore()[0])!=L"五") return fail("backlog did not freeze");
    p.tick(10,Input::None);
    if (vm.historySnapshot().back()!=L"五月（さつき）") return fail("live ruby");
    p.tick(30,Input::None);
    p.tick(0,Input::Confirm);
    if (vm.history()!=std::vector<std::wstring>{L"前一幕",L"五月（さつき）登场",L"战斗"})
        return fail("history page separation");

    std::string longLog = R"({"script":[{"name":"nowait"},)";
    for (int i=0;i<12;++i) longLog += R"({"name":"text","vars":{"text":"一行\n二行\n三行\n四行\n五行\n六行\n七行"}},{"name":"er"},)";
    longLog += R"({"name":"text","vars":{"text":"末行\n{我|尤瑞艾莉}"}},{"name":"l"}]})";
    if (!fixture(vm,longLog.c_str())) return false;
    p.onMouseWheel(WHEEL_DELTA);
    if (p.backlogItems_.size()!=13 || p.backlogItems_.front().height<=120 ||
        p.backlogScrollY_<=0 || !p.saveFramePng(dir/"backlog_bottom.png")) return fail("tall backlog");
    p.onMouseWheel(WHEEL_DELTA);
    if (p.backlogScrollY_!=p.backlogMaxScrollY_-72) return fail("backlog wheel");
    click(762,73);
    if (p.backlogScrollY_!=0) return fail("backlog scrollbar");
    click(400,450);
    if (p.backlogScrollY_!=72) return fail("backlog click");
    click(714,40);

    if (!fixture(vm,R"({"script":[{"name":"position","vars":{"color":"0xff0000","opacity":"255"}},
        {"name":"backlay"},{"name":"position","vars":{"page":"back","color":"0x00ff00","opacity":"255"}},
        {"name":"trans","vars":{"time":"1000"}},{"name":"wt","vars":{"canskip":"0"}},{"name":"l"}]})"))
        return fail("transition fixture");
    p.tick(500,Input::None);
    if (!p.renderToFrameBuffer()) return false;
    const auto from = pixels(*p.transFromBuf_,100,1), to = pixels(*p.transToBuf_,100,1);
    p.tick(0,Input::Back);
    p.tick(0,Input::None,false,true,400,342);
    if (p.pauseSel_!=4) return fail("pause hover");
    click(400,342);
    if (!p.pauseOpen_ || !vm.trans().active || vm.trans().elapsedMs!=500) return fail("pause bypassed wt");
    click(400,300);
    if (!p.hideUi_ || p.pauseOpen_ || !p.renderToFrameBuffer()) return fail("hide UI");
    const auto hidden = pixels(*p.transFromBuf_,100,1);
    if (hidden.empty() || hidden!=pixels(*p.transToBuf_,100,1) || hidden==from || hidden==to ||
        hidden[100]!=hidden[1]) return fail("transition message ink");
    click(400,300);
    p.tick(0,Input::Back);
    click(400,384);
    if (!p.pauseConfirm_ || !p.saveFramePng(dir/"pause_confirm.png")) return fail("pause confirmation");
    // Verify both modal buttons ("确定" / "取消") have pixel-centered text horizontally and vertically.
    for (int bi = 0; bi < 2; ++bi) {
        const int bx = 250 + 160 * bi, by = 306, bw = 140, bh = 42;
        Gdiplus::Color bgC;
        p.frameBuf_->GetPixel(bx + 2, by + 2, &bgC);
        int minX = bw, maxX = -1, minY = bh, maxY = -1;
        for (int yy = 0; yy < bh; ++yy) {
            for (int xx = 0; xx < bw; ++xx) {
                Gdiplus::Color c;
                p.frameBuf_->GetPixel(bx + xx, by + yy, &c);
                const int diff = std::abs(int(c.GetR()) - int(bgC.GetR())) +
                                 std::abs(int(c.GetG()) - int(bgC.GetG())) +
                                 std::abs(int(c.GetB()) - int(bgC.GetB()));
                if (diff > 140) {
                    if (xx < minX) minX = xx;
                    if (xx > maxX) maxX = xx;
                    if (yy < minY) minY = yy;
                    if (yy > maxY) maxY = yy;
                }
            }
        }
        const int leftGap = minX, rightGap = bw - 1 - maxX;
        const int topGap = minY, bottomGap = bh - 1 - maxY;
        if (maxX < minX || maxY < minY ||
            std::abs(leftGap - rightGap) > 1 || std::abs(topGap - bottomGap) > 1)
            return fail("modal button text centering off");
    }
    click(465,326);
    if (p.pauseConfirm_ || !p.pauseOpen_) return fail("cancel confirmation");
    click(400,384);
    click(320,326);
    if (p.screen()!=Screen::Clock) return fail("confirm leave");

    // Regression: enterScreen() must reset hideUi_ and pauseConfirm_ so wheel
    // scrolling on Story/Characters is never silently broken after leaving Chapter.
    if (!p.startPalace(0)) return fail("re-enter chapter for enterScreen regression");
    p.hideUi_ = true;
    p.pauseConfirm_ = true;
    p.enterScreen(Screen::Story);
    if (p.hideUi_ || p.pauseConfirm_ || p.pauseOpen_ || !p.renderToFrameBuffer())
        return fail("enterScreen(Story) did not reset hideUi_/pauseConfirm_");
    p.onMouseWheel(-WHEEL_DELTA);
    if (p.storyScroll_ != 90.0f) return fail("Story wheel scroll blocked after hideUi_");
    // Regression: storyScroll_ past storyMaxScroll_ must clamp the scrollbar thumb inside [86, 570].
    p.storyScroll_ = 9999.0f;
    if (!p.renderToFrameBuffer()) return fail("render clamped Story");
    if (p.storyScroll_ != p.storyMaxScroll_) return fail("storyScroll_ not clamped to storyMaxScroll_");
    {
        Gdiplus::Color belowTrack;
        p.frameBuf_->GetPixel(754, 574, &belowTrack);
        if (belowTrack.GetR() < 235 || belowTrack.GetG() < 230 || belowTrack.GetB() < 215)
            return fail("Story scrollbar thumb drew past track bottom");
    }
    if (!p.startPalace(0)) return fail("re-enter chapter for Characters wheel regression");
    p.hideUi_ = true;
    p.enterScreen(Screen::Characters);
    if (p.hideUi_ || !p.renderToFrameBuffer()) return fail("enterScreen(Characters) did not reset hideUi_");
    p.onMouseWheel(-WHEEL_DELTA);
    if (p.charaScroll_ != 160.0f) return fail("Characters wheel scroll blocked after hideUi_");
    // Regression: open() resets storyMaxScroll_ and charaMaxScroll_ cleanly.
    {
        Player freshPlayer;
        freshPlayer.setHeadless(true);
        freshPlayer.storyMaxScroll_ = 1234.0f;
        freshPlayer.charaMaxScroll_ = 2345.0f;
        if (!openPackage(freshPlayer, p.root_, dir / "test_saves") ||
            freshPlayer.storyMaxScroll_ != 800.0f || freshPlayer.charaMaxScroll_ != 800.0f)
            return fail("open() did not reset storyMaxScroll_/charaMaxScroll_");
        freshPlayer.close();
    }

    p.enterScreen(Screen::Title);
    std::cout << "[PASS] Both confirmation labels centered to one pixel.\n";
    std::cout << "[PASS] enterScreen() hideUi_/pauseConfirm_ reset, Story scrollbar clamp, open() scroll limits reset\n";
    std::cout << "[PASS] Clock alpha 3/12/9/5, 14 roadmap landmarks, mouse/wheel, live history, hidden transition, pause confirmation\n";
    return true;
}

static bool testClickAndText() {
    ScriptVM vm;
    const auto& m = vm.msgFore()[0];
    if (!fixture(vm, R"json({"script":[
        {"name":"delay","vars":{"speed":"20"}},{"name":"text","vars":{"text":"甲\n乙丙"}},
        {"name":"l"},{"name":"p"},{"name":"waitclick"},{"name":"lr"},
        {"name":"ch","vars":{"text":"丁"}},{"name":"p"},{"name":"s"}]})json")) return false;
    vm.update(19);
    if (!m.segments.empty()) return false;
    vm.update(1);
    if (messageText(m) != L"甲" || m.curY != 38) return false;
    vm.onConfirm();
    vm.update(2000, true, true);
    if (messageText(m) != L"甲乙丙" || !vm.showWaitGlyph() || vm.isPageWait() || vm.pc() != 3 ||
        vm.waitGlyphMs() != 0 || vm.waitGlyphPosition(24) != std::make_pair(72.0,60.0)) return false;
    vm.update(600);
    if (vm.waitGlyphMs() != 600) return false;
    vm.forceSkipWait();
    if (vm.pc() != 3 || !vm.onMouseClick(1,1)) return false;
    vm.update(2500,true,true);
    if (!vm.isPageWait() || vm.pc() != 4 || !vm.showWaitGlyph()) return false;
    vm.update(2399,true);
    if (vm.pc() != 4) return false;
    vm.update(1,true);
    if (!vm.isWaitingClick() || vm.showWaitGlyph() || vm.pc() != 5) return false;
    // Dynamic auto-play dwell: short text (~1.88s) < long 3-line text (>5s), capped at 7s.
    {
        ScriptVM autoVm;
        if (!fixture(autoVm, R"json({"script":[
            {"name":"nowait"},{"name":"text","vars":{"text":"绝无可能。"}},{"name":"p"},
            {"name":"er"},{"name":"text","vars":{"text":"既然是黄金女主角，她那身闪耀礼服理应亮得叫人睁不开眼才对，怎么看都像大银幕主角的压迫感啊！"}},{"name":"p"},
            {"name":"er"},{"name":"s"}]})json")) return false;
        const double shortMs = autoVm.autoPlayDelayMs();
        if (shortMs < 1800.0 || shortMs > 2200.0) return false;
        autoVm.update(shortMs - 1.0, true);
        if (autoVm.pc() != 3) return false;
        autoVm.update(1.0, true);
        const double longMs = autoVm.autoPlayDelayMs();
        if (longMs < 5000.0 || longMs > 7000.0 || longMs <= shortMs + 2500.0) return false;
        autoVm.update(longMs - 1.0, true);
        if (autoVm.pc() != 6) return false;
        autoVm.update(1.0, true);
        if (!autoVm.isStoppedAtButtons() && autoVm.pc() < 7) return false;
    }
    // Auto-switching dialogue ([face nopg=1] after unread dialogue) converts to a manual page wait
    // (stays stopped indefinitely until clicked; AUTO mode advances cleanly via autoPlayDelayMs()).
    {
        ScriptVM manVm;
        if (!fixture(manVm, R"json({"script":[
            {"name":"macro","vars":{"name":"face"}},
            {"name":"p","vars":{"o2_cond":"!mp.nopg"}},
            {"name":"er"},
            {"name":"endmacro"},
            {"name":"position","vars":{"layer":"message0","left":"190","top":"408","width":"590","height":"160","opacity":"255","visible":"true"}},
            {"name":"text","vars":{"text":"就说那边的希耶尔小姐和Sa……X小姐，\n凭她们的本事，早该当上黄金女主角了吧？\n我实在想不通，为什么偏偏是青铜……"}},
            {"name":"face","vars":{"nopg":"1"}},
            {"name":"text","vars":{"text":"啊，那你可就误会了。"}},
            {"name":"p"}]})json")) return false;
        for (int i = 0; i < 70; ++i) manVm.update(10);
        if (!manVm.isPageWait() || !manVm.showWaitGlyph() || manVm.pc() != 6) return false;
        manVm.update(30000);
        if (!manVm.isPageWait() || manVm.pc() != 6) return false;
        manVm.onConfirm();
        if (manVm.pc() < 7) return false;
        // Also verify pre-switch skippable [wait] before [face nopg=1] converts directly to manual click.
        ScriptVM waitVm;
        if (!fixture(waitVm, R"json({"script":[
            {"name":"macro","vars":{"name":"face"}},
            {"name":"p","vars":{"o2_cond":"!mp.nopg"}},
            {"name":"er"},
            {"name":"endmacro"},
            {"name":"position","vars":{"layer":"message0","left":"190","top":"408","width":"590","height":"160","opacity":"255","visible":"true"}},
            {"name":"nowait"},
            {"name":"text","vars":{"text":"好喝，的确好喝。"}},
            {"name":"wait","vars":{"time":"3000"}},
            {"name":"face","vars":{"nopg":"1"}},
            {"name":"text","vars":{"text":"……奇怪？"}},
            {"name":"p"}]})json")) return false;
        if (!waitVm.isPageWait() || waitVm.pc() != 8) return false;
        waitVm.onConfirm();
        if (waitVm.pc() < 9 || !waitVm.isPageWait()) return false;
    }
    // Back-page [image] must clear an inherited active move from [backlay].
    {
        ScriptVM moveVm;
        if (!fixture(moveVm, R"json({"script":[
            {"name":"image","vars":{"layer":"0","page":"fore","storage":"a","left":"7","top":"397","visible":"1","opacity":"255"}},
            {"name":"move","vars":{"layer":"0","page":"fore","time":"500","affine":"(822,504,255,100,-720)"}},
            {"name":"backlay"},
            {"name":"image","vars":{"layer":"0","page":"back","storage":"b","left":"7","top":"397","visible":"1","opacity":"255"}},
            {"name":"trans","vars":{"time":"100"}},{"name":"wt"},{"name":"p"}]})json")) return false;
        moveVm.update(200);
        const auto& l0 = moveVm.imgFore()[0];
        if (!moveVm.isPageWait() || l0.storage != "b" || l0.move.active ||
            l0.x != 7.0 || l0.y != 397.0 || l0.rotate != 0.0 || l0.zoom != 1.0) return false;
    }
    // Untouched layers must keep active non-blocking [move] animations (e.g. emotion icons)
    // alive across [backlay]+[trans], never freeze mid-flight or resurrect on a later [trans].
    {
        ScriptVM emoVm;
        if (!fixture(emoVm, R"json({"script":[
            {"name":"image","vars":{"layer":"2","page":"fore","storage":"angry","left":"107","top":"390","visible":"1","opacity":"255"}},
            {"name":"move","vars":{"layer":"2","page":"fore","time":"300","o2_path":"(103,390,255,75)(103,390,255,100)(103,390,255,75)(103,390,255,100)(103,390,0,75)"}},
            {"name":"p"},
            {"name":"backlay"},
            {"name":"image","vars":{"layer":"1","page":"back","storage":"u1","left":"7","top":"27","visible":"1","opacity":"255"}},
            {"name":"trans","vars":{"time":"300"}},{"name":"wt"},
            {"name":"p"},
            {"name":"backlay"},
            {"name":"image","vars":{"layer":"0","page":"back","storage":"f1","left":"7","top":"397","visible":"1","opacity":"255"}},
            {"name":"trans","vars":{"time":"300"}},{"name":"wt"},
            {"name":"p"},
            {"name":"trans","vars":{"time":"100"}},{"name":"wt"},
            {"name":"p"},
            {"name":"backlay"},
            {"name":"layopt","vars":{"layer":"2","page":"back","visible":"0"}},
            {"name":"trans","vars":{"time":"100"}},{"name":"wt"},
            {"name":"p"}]})json")) return false;
        const auto& l2 = emoVm.imgFore()[2];
        // Click early (200 ms into 1500 ms angry fade-out): transition on layer 1 must keep layer 2 moving.
        emoVm.update(200);
        if (!emoVm.isPageWait() || !l2.move.active || l2.opacity != 1.0) return false;
        if (!emoVm.onConfirm()) return false;
        emoVm.update(0);
        if (!emoVm.trans().active || !l2.move.active) return false;
        // Skip wt early and click through a second transition on layer 0 at 400 ms.
        emoVm.update(200);
        if (!emoVm.onConfirm()) return false; // skip wt
        emoVm.update(0);
        if (!emoVm.isPageWait() || !l2.move.active) return false;
        if (!emoVm.onConfirm()) return false;
        emoVm.update(0);
        emoVm.update(300); // wt finishes at t=700ms; angry still running until 1500ms
        if (!emoVm.isPageWait() || !l2.move.active) return false;
        emoVm.update(900); // t=1600ms: angry must finish cleanly at opacity 0
        if (l2.move.active || l2.opacity != 0.0) return false;
        // A later [trans] without [backlay] must not resurrect stale mid-move opacity=1 from imgBack_[2].
        if (!emoVm.onConfirm()) return false;
        emoVm.update(0);
        emoVm.update(100);
        if (!emoVm.isPageWait() || l2.move.active || l2.opacity != 0.0) return false;
        // Explicit back-page [layopt visible=0] still hides layer 2 on [trans].
        if (!emoVm.onConfirm()) return false;
        emoVm.update(0);
        emoVm.update(100);
        if (!emoVm.isPageWait() || l2.visible || l2.move.active) return false;
    }
    vm.onConfirm();
    if (!vm.showWaitGlyph() || vm.isPageWait() || m.curY != 38) return false;
    vm.onConfirm();
    vm.update(0);
    if (m.curY != 68 || vm.isWaitingClick()) return false;
    vm.update(20);
    if (messageText(m) != L"甲乙丙丁" || !vm.isPageWait()) return false;

    for (const auto command : {
        R"json({"name":"wait","vars":{"time":"300"}})json",
        R"json({"name":"backlay"},{"name":"trans","vars":{"time":"300"}},{"name":"wt"})json",
        R"json({"name":"move","vars":{"layer":"0","path":"(10,20,255)","time":"300"}},{"name":"wm"})json",
        R"json({"name":"quake","vars":{"time":"300"}},{"name":"wq"})json"}) {
        const std::string data = std::string("{\"script\":[") + command + ",{\"name\":\"l\"},{\"name\":\"p\"}]}";
        if (!fixture(vm, data.c_str()) || vm.isWaitingClick() || !vm.onConfirm()) return false;
        vm.update(3000,true,true);
        if (!vm.isWaitingClick() || vm.isPageWait()) return false;
    }
    if (!fixture(vm,R"json({"script":[
        {"name":"clickskip","vars":{"enabled":"false"}},{"name":"text","vars":{"text":"甲乙"}},
        {"name":"move","vars":{"layer":"0","path":"(1,1,255)","time":"100"}},{"name":"wm"},
        {"name":"quake","vars":{"time":"100"}},{"name":"wq"},{"name":"p"},
        {"name":"clickskip","vars":{"enabled":"true"}},{"name":"delay","vars":{"speed":"nowait"}},
        {"name":"text","vars":{"text":"丙丁"}},{"name":"delay","vars":{"speed":"user"}},
        {"name":"nowait"},{"name":"text","vars":{"text":"戊己"}},{"name":"endnowait"},
        {"name":"text","vars":{"text":"庚"}},{"name":"l"}]})json")) return false;
    vm.onConfirm(); vm.update(10,false,true);
    if (messageText(m) != L"甲") return false;
    vm.update(10);
    vm.onConfirm(); vm.update(99,false,true);
    if (!vm.imgFore()[0].move.active) return false;
    vm.update(1); vm.onConfirm(); vm.update(99,false,true);
    if (!vm.quake().active) return false;
    vm.update(1); vm.update(9999,false,true);
    if (!vm.isPageWait()) return false;
    vm.onConfirm(); vm.update(0);
    if (messageText(m) != L"甲乙丙丁戊己") return false;
    vm.update(10);
    if (messageText(m) != L"甲乙丙丁戊己庚" || !vm.isWaitingClick()) return false;

    // Synthetic builder output: never show the text after a command before
    // that command, even when the split is inside a called macro.
    if (!fixture(vm,R"json({"text_cues":[{"pc":1,"cuts":[[3,3],[4,6]],"append_r":true}],
        "script":[{"name":"macro","vars":{"name":"story"}},
        {"name":"text","vars":{"text":"甲乙丙"}},{"name":"wait","vars":{"time":"100"}},
        {"name":"wait","vars":{"time":"200"}},{"name":"endmacro"},
        {"name":"nowait"},{"name":"story"},{"name":"p"},{"name":"story"},{"name":"p"}]})json")) return false;
    if (messageText(m) != L"甲") return false;
    vm.update(100);
    if (messageText(m) != L"甲乙") return false;
    vm.update(200);
    if (messageText(m) != L"甲乙丙" || m.curY != 38 || !vm.isPageWait()) return false;
    vm.onConfirm();
    if (messageText(m) != L"甲乙丙甲") return false;
    std::cout << "[PASS] Typewriter, instant/HUD, deferred macro cues, auto timer, single-action confirm and skip\n";
    return true;
}

static bool testLayout(heroine12::Player& player, const Json& subtitles) {
    ScriptVM vm;
    const auto& m = vm.msgFore()[0];
    if (!fixture(vm,R"json({"script":[
        {"name":"nowait"},{"name":"position","vars":{"width":"101","marginl":"0","marginr":"0","margint":"0"}},
        {"name":"deffont","vars":{"size":"20","bold":"1","color":"0xabcdef","rubyoffset":"-2","rubysize":"12"}},
        {"name":"defstyle","vars":{"linespacing":"8","linesize":"22"}},{"name":"er"},
        {"name":"text","vars":{"text":"甲乙丙丁「戊」\n甲乙丙丁？！」"}},{"name":"p"},
        {"name":"er"},{"name":"text","vars":{"text":"甲乙丙{丁|甲乙丙丁}戊"}},{"name":"p"},
        {"name":"er"},{"name":"style","vars":{"align":"center","pitch":"1"}},
        {"name":"font","vars":{"italic":"true","edge":"1","o2_shadow":"0","face":"Arial"}},
        {"name":"text","vars":{"text":"甲乙"}},{"name":"l"},{"name":"resetfont"},{"name":"resetstyle"},
        {"name":"er"},{"name":"style","vars":{"align":"right"}},{"name":"text","vars":{"text":"乙"}},{"name":"l"},
        {"name":"position","vars":{"opacity":"0","frame":"","color":"0x112233"}},
        {"name":"locate","vars":{"x":"10","y":"40"}},{"name":"style","vars":{"autoreturn":"0"}},
        {"name":"text","vars":{"text":"甲乙丙丁戊己"}},{"name":"glyph","vars":{"fix":"1","left":"700","top":"520"}},
        {"name":"l"},{"name":"current","vars":{"layer":"message2","page":"back"}},{"name":"l"},
        {"name":"ct"},{"name":"l"}]})json")) return false;
    if (m.segments.size() != 14 || m.segments[4].x != 0 || m.segments[4].y != 38 ||
        m.segments[10].x != 0 || m.segments[10].y != 98 || m.curX != 80) return false;
    vm.onConfirm();
    if (m.segments.size() != 5 || m.segments[3].x || m.segments[3].width != 48 ||
        m.segments[3].baseWidth != 20 || m.segments[4].x != 48 || m.segments[3].font.rubyOffset != -2)
        return false;
    vm.onConfirm();
    if (m.segments.size() != 2 || m.segments[0].x != 30 || m.segments[1].x != 51 ||
        m.nowFont.color != 0xffabcdef || !m.nowFont.bold || !m.nowFont.italic || !m.nowFont.edge ||
        m.nowFont.shadow || m.nowFont.face != L"Arial") return false;
    vm.onConfirm();
    if (m.segments.front().x != 81 || m.nowFont.italic || m.nowFont.edge || !m.nowFont.shadow) return false;
    vm.onConfirm();
    if (m.segments.size()!=6 || m.segments.front().x != 10 || m.curY != 40 || m.textOffsetY ||
        m.opacity || m.textOpacity != 1 || !m.anchored || vm.waitGlyphPosition(26) != std::make_pair(700.0,520.0))
        return false;
    vm.onConfirm();
    if (!vm.currentMsgBack() || vm.currentMsgLayer() != 2 || vm.showWaitGlyph()) return false;
    vm.onConfirm();
    if (!m.segments.empty() || vm.currentMsgLayer() || vm.currentMsgBack()) return false;
    if (!fixture(vm, R"json({"script":[{"name":"text","vars":{"text":"{五月|さつき}😀"}},{"name":"p"}]})json"))
        return false;
    vm.update(10);
    if (messageText(m) != L"五" || !m.segments.front().ruby.empty()) return false;
    vm.update(10);
    if (messageText(m) != L"五月" || m.segments.front().ruby != L"さつき") return false;
    vm.update(10);
    if (messageText(m) != L"五月😀" || !vm.isPageWait()) return false;
    for (auto mark : std::wstring(L"「『（【《“")) if (heroine12::legalBreak(mark,L'甲')) return false;
    for (auto mark : std::wstring(L"。，、！？…」』）】》：；")) if (heroine12::legalBreak(L'乙',mark)) return false;
    if (!fixture(vm,R"({"script":[{"name":"nowait"},{"name":"position","vars":{"width":"113"}},
         {"name":"text","vars":{"text":"甲乙丙丁"}},{"name":"wait","vars":{"time":"10"}},
         {"name":"text","vars":{"text":"！」"}},{"name":"p"}]})")) return false;
    vm.update(10);
    if (m.segments.size()!=6 || m.segments[3].x!=8 || m.segments[3].y!=44 || m.segments.back().x!=56)
        return false;

    // Six automatic rows still overflow at 15 px and 9 px spacing.
    vm.setLocale("eng");
    Json compact = Json::parse(R"({"script":[{"name":"nowait"},
        {"name":"position","vars":{"frame":"test","width":"596","height":"154","left":"0",
         "marginl":"0","marginr":"0","margint":"8"}},{"name":"style","vars":{"linespacing":"12"}},
        {"name":"text"},{"name":"p"}]})");
    compact["script"][3]["vars"]["text"] = fs::path(std::wstring(210,L'甲')).u8string();
    if (!fixture(vm,compact.dump().c_str()) || m.segments.size()!=210 || m.segments.back().font.size!=15 ||
        m.activeLineSpacing()!=8 || m.segments.back().y!=131) return false;

    // Deliberately overflow a word, a contraction and a hyphenated name
    // using deterministic cell advances independent of the installed font.
    for (const auto& sample : std::vector<std::pair<std::wstring,size_t>>{
            {L"say don't",4},{L"Back-Alley",5},{L"Go 3D!",3},{L"Go café",3},{L"Go I’m",3}}) {
        std::vector<heroine12::TextCell> cells;
        for (wchar_t ch:sample.first) {
            cells.emplace_back().ch=ch;
            cells.back().width=10;
        }
        const auto lines=heroine12::wrapRows(cells,55,0,0,true);
        if (lines.size()!=2 || lines.front().end!=sample.second || lines.back().begin!=sample.second)
            return false;
    }

    size_t captions = 0;
    for (const auto& track : subtitles) {
        for (const auto& cue : track) {
            auto text = heroine12::utf8ToWide(cue.at("zh").get<std::string>());
            if (text.empty()) continue;
            const auto& rows = player.auditSubtitle(text);
            if (rows.empty() || rows.size() > 2) return false;
            std::wstring joined;
            for (const auto& row : rows) {
                if (row.empty() || player.auditSubtitleWidth(row) > 732 ||
                    (!joined.empty() && text.find(L'\n') == std::wstring::npos &&
                     !heroine12::legalBreak(joined.back(), row.front()))) return false;
                joined += row;
            }
            text.erase(std::remove(text.begin(), text.end(), L'\n'), text.end());
            if (joined != text) return false;
            ++captions;
        }
    }
    if (player.auditSubtitle(L"上行\n下行") != std::vector<std::wstring>{L"上行",L"下行"}) return false;
    std::cout << "[PASS] CJK kinsoku, explicit breaks, styles, ruby, cursor, locate, CT, " << captions
              << " measured Yokoku captions\n";
    return captions >= 12;
}

static bool testInput(heroine12::Player& player) {
    using Input = vn_ingame::PadInput;
    heroine12::InputEdges gate;
    constexpr auto left = vn_ingame::menuInputBit(Input::Left);
    constexpr auto confirm = vn_ingame::menuInputBit(Input::Confirm);
    if (gate.filter(Input::Confirm, confirm, false, true) != Input::None ||
        gate.filter(Input::Confirm, confirm, true, true) != Input::None) return false;
    gate.filter(Input::None,0,true,true);
    if (gate.filter(Input::Confirm,confirm,true,true) != Input::Confirm ||
        gate.filter(Input::Confirm,confirm,true,true) != Input::None ||
        gate.filter(Input::Left,left,true,true) != Input::Left ||
        gate.filter(Input::Left,left,true,true) != Input::None ||
        gate.filter(Input::Left,left,true,false) != Input::None) return false;
    for (const auto dir : {Input::Left,Input::Right,Input::Up,Input::Down}) {
        const auto bit = vn_ingame::menuInputBit(dir);
        gate.filter(Input::None,bit,true,true);
        if (gate.filter(dir,bit,true,false)!=Input::None || gate.filter(Input::None,bit,true,false)!=Input::None ||
            gate.filter(dir,bit,true,false)!=Input::None) return false;
        gate.filter(Input::None,0,true,false);
        if (gate.filter(dir,bit,true,false)!=dir) return false;
        // Repeated direction while still held must never double-fire.
        if (gate.filter(dir,bit,true,false)!=Input::None) return false;
        // Focus loss -> zeroed -> first focused frame (accept=false, dir held) -> repeat must stay latched until release.
        gate.filter(Input::None,0,false,false);
        gate.filter(Input::None,bit,false,false);
        if (gate.filter(dir,bit,true,false)!=Input::None) return false;
        gate.filter(Input::None,0,true,false);
        if (gate.filter(dir,bit,true,false)!=dir) return false;
    }
    // Verify MenuPadController coalescing for Heroine12: a single keyboard tap
    // whose DirectInput port edge arrives 1 frame later (or vice versa, or pulse-only)
    // must advance exactly 1 menu option, never 2, and ignore MBAACC's 15Hz 0x22 repeat.
    {
        using ScreenId = heroine12::Player::InputScreen;
        constexpr unsigned kDown = vn_ingame::menuInputBit(Input::Down);
        constexpr unsigned kRight = vn_ingame::menuInputBit(Input::Right);
        vn_ingame::MenuPadController ctrl;
        vn_ingame::MenuPadRepeat noRep{};
        vn_ingame::MenuPadRepeat clockRep{};
        clockRep.allowedDirs = vn_ingame::menuInputBit(Input::Up) | kDown |
                               vn_ingame::menuInputBit(Input::Left) | kRight;
        clockRep.initialDelayMs = 420;
        clockRep.repeatIntervalMs = 180;
        clockRep.horizIntervalMs = 180;

        // Title: keyboard first, DirectInput 1 frame later -> strictly 1 step, no hold repeat.
        if (ctrl.update(100, kRight, 0, true, static_cast<unsigned>(ScreenId::Title), noRep) != Input::Right)
            return false;
        if (ctrl.update(116, kRight, kRight, true, static_cast<unsigned>(ScreenId::Title), noRep) != Input::None)
            return false;
        if (ctrl.update(700, kRight, 0, true, static_cast<unsigned>(ScreenId::Title), noRep) != Input::None)
            return false;
        ctrl.update(716, 0, 0, true, static_cast<unsigned>(ScreenId::Title), noRep);

        // Clock: DirectInput first, keyboard 1 frame later -> 1 step; calm repeat at 420/180ms.
        if (ctrl.update(1000, kDown, kDown, true, static_cast<unsigned>(ScreenId::Clock), clockRep) != Input::Down)
            return false;
        if (ctrl.update(1016, kDown, 0, true, static_cast<unsigned>(ScreenId::Clock), clockRep) != Input::None)
            return false;
        if (ctrl.update(1400, kDown, 0, true, static_cast<unsigned>(ScreenId::Clock), clockRep) != Input::None)
            return false;
        if (ctrl.update(1420, kDown, 0, true, static_cast<unsigned>(ScreenId::Clock), clockRep) != Input::Down)
            return false;
        ctrl.update(1440, 0, 0, true, static_cast<unsigned>(ScreenId::Clock), clockRep);

        // Pulse-only DirectInput edge followed 16ms later by lagging keyboard -> strictly 1 step.
        if (ctrl.update(2000, 0, kDown, true, static_cast<unsigned>(ScreenId::Pause), clockRep) != Input::Down)
            return false;
        if (ctrl.update(2016, kDown, 0, true, static_cast<unsigned>(ScreenId::Pause), clockRep) != Input::None)
            return false;
        ctrl.update(2032, 0, 0, true, static_cast<unsigned>(ScreenId::Pause), clockRep);

        // Holding Right for fast-forward into ChapterChoices must stay latched until released.
        ctrl.update(3000, kRight, kRight, true, static_cast<unsigned>(ScreenId::ChapterReading), noRep);
        if (ctrl.update(3016, kRight, kRight, true, static_cast<unsigned>(ScreenId::ChapterChoices), noRep) != Input::None)
            return false;
        ctrl.update(3032, 0, 0, true, static_cast<unsigned>(ScreenId::ChapterChoices), noRep);
        if (ctrl.update(3120, kRight, kRight, true, static_cast<unsigned>(ScreenId::ChapterChoices), noRep) != Input::Right)
            return false;

        // Screen enum sanity across hub & chapter states.
        player.enterScreen(heroine12::Screen::Title);
        if (player.inputScreen() != ScreenId::Title) return false;
        player.enterScreen(heroine12::Screen::Story);
        if (player.inputScreen() != ScreenId::Story) return false;
        player.enterScreen(heroine12::Screen::Characters);
        if (player.inputScreen() != ScreenId::Characters) return false;
        player.enterScreen(heroine12::Screen::Clock);
        if (player.inputScreen() != ScreenId::Clock) return false;
    }
    {
        unsigned char rec[4]{};
        rec[0] = 8;
        if (vn_ingame::menuDirectionsHeld(rec) != vn_ingame::menuInputBit(Input::Up)) return false;
        rec[0] = 2;
        if (vn_ingame::menuDirectionsHeld(rec) != vn_ingame::menuInputBit(Input::Down)) return false;
        rec[0] = 3;
        if (vn_ingame::menuDirectionsHeld(rec) != (vn_ingame::menuInputBit(Input::Down) | vn_ingame::menuInputBit(Input::Right))) return false;
    }
    if (gate.fastForward(true,false,false,1) || gate.fastForward(true,false,true,10) ||
        gate.fastForward(false,false,true,20) || !gate.fastForward(true,false,true,30) ||
        gate.fastForward(false,true,false,50) || gate.fastForward(false,true,true,600) ||
        gate.fastForward(false,false,true,700) || gate.fastForward(false,true,true,750) ||
        gate.fastForward(false,true,true,1099) || !gate.fastForward(false,true,true,1100)) return false;

    const char* data = R"({"script":[{"name":"text","vars":{"text":"甲乙丙丁"}},
        {"name":"l"},{"name":"p"},{"name":"l"},{"name":"p"},{"name":"s"}]})";
    auto& vm = player.vm();
    if (!player.startPalace(0) || !fixture(vm,data)) return false;
    player.tick(16,Input::Confirm,true,true,100,100,true);
    if (vm.pc()!=2 || !vm.isWaitingClick()) return false;
    player.tick(16,Input::Back);
    player.tick(5000,Input::Confirm,true);
    if (vm.pc()!=2 || !player.reading()) return false;
    player.tick(20,Input::Up,true);
    player.tick(5000,Input::Confirm,true);
    if (vm.pc()!=2 || !player.reading()) return false;
    player.tick(0,Input::Left);
    player.setFocused(false);
    player.tick(2500,Input::Confirm,true);
    player.setFocused(true);
    if (vm.pc()!=2) return false;
    player.tick(0,Input::Confirm);
    player.tick(3000,Input::None);
    if (vm.pc()!=3 || !vm.isPageWait()) return false; // manual input stopped auto
    player.tick(0,Input::Left);
    player.tick(2400,Input::None);
    if (vm.pc()!=4) return false;
    if (!player.startPalace(1) || !fixture(vm,data)) return false;
    player.tick(50,Input::None);
    player.tick(3000,Input::None);
    if (vm.pc()!=2 || !vm.isWaitingClick()) return false;
    player.enterScreen(heroine12::Screen::Title);
    std::cout << "[PASS] Key/pad edges, focus and held skip, combined mouse/confirm, modal input, reset AUTO\n";
    return true;
}

// Expose only the headless channel gain in this test TU. Explicit instantiation
// permits naming the private member without changing the production mixer.
struct SeGain {
    friend float readGain(SeGain, const heroine12::AudioMixer&, int);
};
template<auto Channels> struct GainProbe {
    friend float readGain(SeGain, const heroine12::AudioMixer& mixer, int buf) {
        return (mixer.*Channels)[buf].gain;
    }
};
template struct GainProbe<&heroine12::AudioMixer::se_>;

static bool testAudioStops(const fs::path& pkg) {
    heroine12::AudioMixer audio;
    audio.setHeadless(true);
    ScriptVM vm;
    vm.setAudio(&audio,pkg / "sound");
    const auto key = heroine12::md5Hex("YOKOKU01");
    const auto path = pkg / "sound" / (key + ".ogg");
    Json se = Json::parse(R"({"script":[
        {"name":"playse","vars":{"buf":"0","storage":"test","volume":"50"}},
        {"name":"playse","vars":{"buf":"1","storage":"test","volume":"-5"}},
        {"name":"playse","vars":{"buf":"2","storage":"test","volume":"150"}},{"name":"l"}]})");
    se["soundlist"]["test"]=key;
    if (!fixture(vm,se.dump().c_str()) || vm.evalErrorCount() || !vm.isWaitingClick()) return false;
    constexpr float gains[]={0.5f,0.f,1.f};
    for (int i=0;i<3;++i) {
        if (!audio.sePlaying(i) || readGain(SeGain{},audio,i)!=gains[i]) return false;
        audio.stopSe(i);
    }
    std::cout << "[PASS] playse volume 50/-5/150 -> 0.5/0/1\n";
    if (!audio.playBgm(path,key,true) || !audio.xchgBgm(path,key,true,1,400,400) ||
        audio.playBgm(path,key,false,1,0,UINT_MAX) || audio.xchgBgm(path,key,false,1,100,0,UINT_MAX) ||
        audio.activeBgmKey()!=key) return false;
    audio.pauseBgm();
    if (audio.waitingForSound(true,true,0)) return false;
    audio.tickHeadless(500);
    audio.resumeBgm();
    audio.setBgmVolume(1); // only the old track should still be fading
    if (audio.bgmPositionMs() || !audio.waitingForSound(true,true,0)) return false;
    audio.tickHeadless(400);
    if (audio.waitingForSound(true,true,0)) return false;
    if (!audio.playBgm(path,key,false,1,400) ||
        !fixture(vm,R"({"script":[{"name":"wb"},{"name":"l"},{"name":"wl","vars":{"canskip":"1"}},{"name":"p"}]})"))
        return false;
    audio.suspend(true); audio.tickHeadless(1000); vm.update(1000);
    if (audio.bgmPositionMs() || vm.isWaitingClick()) return false;
    audio.suspend(false); audio.tickHeadless(399); vm.onConfirm(); vm.update(1000,false,true);
    if (vm.isWaitingClick()) return false;
    audio.tickHeadless(1); vm.update(1);
    if (!vm.isWaitingClick() || !vm.onConfirm() || vm.isWaitingClick()) return false;
    vm.onConfirm(); vm.update(1000,false,true);
    if (!vm.isPageWait() || !audio.activeBgmKey().empty()) return false;
    if (!audio.playSe(1,path,key,false,1,400) ||
        !fixture(vm,R"({"script":[{"name":"wf","vars":{"buf":"1","canskip":"1"}},
                     {"name":"l"},{"name":"ws","vars":{"buf":"1"}},{"name":"p"}]})")) return false;
    if (vm.isWaitingClick() || !vm.onConfirm() || !vm.isWaitingClick() || !audio.sePlaying(1)) return false;
    vm.onConfirm(); vm.update(0);
    if (vm.isWaitingClick()) return false;
    vm.onConfirm(); vm.update(5000);
    if (vm.isWaitingClick()) return false;
    audio.tickHeadless(60000); vm.update(1);
    if (!vm.isPageWait()) return false;
    if (!audio.playSe(0,path,key,true) || !fixture(vm,R"({"script":[{"name":"ws"},{"name":"l"}]})") ||
        !vm.isWaitingClick()) return false;
    // Regression: xchgBgm() while bgm_[0] is paused must clear/stop the old paused slot
    // instead of moving paused=true into bgm_[1] forever.
    audio.stopAll();
    if (!audio.playBgm(path, key, true)) return false;
    audio.pauseBgm();
    if (!audio.xchgBgm(path, key, true, 1.0f, 400, 400) ||
        audio.activeBgmKey() != key || audio.waitingForSound(true, true, 0)) return false;
    audio.resumeBgm();
    audio.setBgmVolume(1.0f);
    if (audio.waitingForSound(true, true, 0)) return false;
    audio.stopBgm();
    std::cout << "[PASS] BGM/SE end and fade waits, paused xchgBgm cleanup, loop guard, paused clock and separate click stops\n";
    return true;
}

static bool testSilentPreview(const fs::path& pkg, const fs::path& dir) {
    using Input = vn_ingame::PadInput;
    heroine12::Player p;
    p.setHeadless(true);
    if (!openPackage(p, pkg,dir) || !p.startPalace(0)) return false;
    auto& vm = p.vm();
    vm.setYokokuSubtitles({{"missing",{{0,L"first"},{500,L"second"}}}});
    if (!fixture(vm,R"({"soundlist":{"missing":"sound/missing"},"script":[
        {"name":"playbgm","vars":{"storage":"missing"}},
        {"name":"wait","vars":{"time":"1000","canskip":"0"}},
        {"name":"playbgm","vars":{"storage":"other"}},{"name":"l"}]})")) return false;
    p.tick(499,Input::None);
    p.tick(0,Input::Back);
    p.tick(10000,Input::None,false,true,400,342,true);
    p.tick(10000,Input::None);
    if (p.reading() || vm.currentYokokuSubtitle()!=L"first") return false;
    p.tick(0,Input::Back);
    p.onMouseWheel(WHEEL_DELTA);
    p.tick(10000,Input::None);
    if (p.reading() || vm.currentYokokuSubtitle()!=L"first") return false;
    p.tick(0,Input::Back);
    p.tick(1,Input::None);
    if (vm.currentYokokuSubtitle()!=L"second") return false;
    p.tick(500,Input::None);
    return vm.isWaitingClick() && vm.currentYokokuSubtitle().empty();
}

static bool testYokokuCueOrder() {
    // A later authored cue wins even if its timestamp duplicates or precedes an earlier one.
    const std::vector<ScriptVM::YokokuCue> cues{
        {20, L"first"}, {100, L"superseded"}, {55, L"old"}, {55, L"replacement"}, {140, L"last"}
    };
    ScriptVM vm;
    vm.setYokokuSubtitles({{"preview", cues}});
    if (!fixture(vm, R"({"script":[{"name":"playbgm","vars":{"storage":"preview"}},
        {"name":"wait","vars":{"time":"1000","canskip":"0"}}]})")) return false;
    for (unsigned ms = 0; ms <= 150; ++ms) {
        const auto last = std::find_if(cues.rbegin(), cues.rend(),
            [ms](const auto& cue) { return cue.tMs <= ms; });
        const auto expected = last == cues.rend() ? std::wstring{} : last->text;
        if (vm.currentYokokuSubtitle() != expected) return false;
        vm.update(1);
    }
    std::cout << "[PASS] Preview subtitles match reverse lookup at 151 ticks, including duplicate and unordered cues.\n";
    return true;
}

static bool testClocks(const fs::path& pkg, const fs::path& dir) {
    const auto fixture = dir / L"clock-test.json";
    std::ofstream(fixture) << R"({"script":[
        {"name":"wait","vars":{"time":"100","canskip":"0"}},
        {"name":"backlay"},{"name":"trans","vars":{"time":"100"}},
        {"name":"wt","vars":{"canskip":"0"}},
        {"name":"quake","vars":{"time":"125"}},{"name":"quake","vars":{"time":"800"}},
        {"name":"wq","vars":{"canskip":"0"}},{"name":"l"}
    ]})";
    heroine12::AudioMixer audio;
    audio.setHeadless(true);
    ScriptVM vm;
    if (!vm.loadChapter(fixture, 1)) return false;
    vm.update(0);
    vm.update(99, false, true);
    if (vm.trans().active || vm.quake().active) return false;
    vm.update(1, false, true);
    if (!vm.trans().active || vm.trans().canSkip) return false;
    vm.update(99, false, true);
    if (!vm.trans().active || vm.trans().elapsedMs != 99) return false;
    vm.update(1, false, true);
    if (vm.trans().active || !vm.quake().active || vm.quake().durationMs != 125) return false;
    vm.update(124);
    if (!vm.quake().active) return false;
    vm.update(1);
    if (vm.quake().active || !vm.isWaitingClick()) return false;

    const auto key = heroine12::md5Hex("YOKOKU01");
    Json script = Json::parse(R"({"script":[{"name":"playbgm","vars":{}},
        {"name":"wait","vars":{"time":"30000","canskip":"0"}}]})");
    script["soundlist"][key] = "./sound/" + key;
    script["script"][0]["vars"]["storage"] = key;
    std::ofstream(fixture) << script;
    vm.setYokokuSubtitles({{key, {{0, L"first"}, {500, L"second"}}}});
    if (!vm.loadChapter(fixture, 1)) return false;
    vm.update(0);
    vm.update(19999);
    if (vm.currentYokokuSubtitle() != L"second") return false;
    vm.update(1);
    if (!vm.currentYokokuSubtitle().empty()) return false;

    // Non-null mixer and a real failed open, distinct from the no-mixer path.
    vm.setAudio(&audio, dir / "absent-audio");
    if (!vm.loadChapter(fixture, 1)) return false;
    vm.update(0);
    if (!audio.activeBgmKey().empty() || vm.currentYokokuSubtitle() != L"first" || vm.canSkipWait()) return false;
    vm.forceSkipWait();
    vm.update(500);
    if (vm.currentYokokuSubtitle() != L"second") return false;
    vm.update(19500);
    if (!vm.currentYokokuSubtitle().empty()) return false;

    vm.setAudio(&audio, pkg / "sound");
    if (!vm.loadChapter(fixture, 1)) return false;
    vm.update(0);
    vm.update(1000);
    if (vm.currentYokokuSubtitle() != L"first") return false;
    audio.tickHeadless(600);
    if (vm.currentYokokuSubtitle() != L"second") return false;
    audio.fadeOutBgm(2000);
    if (audio.activeBgmKey() != key) return false;
    audio.fadeOutBgm(2000);
    if (!audio.activeBgmKey().empty() || !vm.currentYokokuSubtitle().empty()) return false;
    if (!audio.playBgm(pkg / "sound" / (key + ".ogg"), "other", false) ||
        !vm.currentYokokuSubtitle().empty()) return false;
    std::ofstream(fixture) << R"({"script":[]})";
    if (vm.loadChapter(fixture, 1) || !vm.currentYokokuSubtitle().empty()) return false;
    std::cout << "[PASS] Real-time wait/transition, quake, subtitle clock, failed audio, mismatched track and repeated fade.\n";
    return true;
}

static bool testCompiledText(const fs::path& pkg) try {
    // Verify the actual UTF-8 byte spans following each gesture, not just
    // the presence of the words somewhere in the unsplit translation.
    using Gestures = std::map<std::pair<int,size_t>,std::vector<std::string>>;
    const Gestures expected = localeCode == "jpn" ? Gestures{
        {{3,82},{"　れ","　は","　ひ","　ど","　い！！"}},
        {{3,154},{"　げ","　ら","　れ","　な","　い","　のだ！！"}},
        {{4,208},{"・全","・勝","・利","ですよ","！"}},
        {{8,285},{"アリです！"}}
    } : localeCode == "eng" ? Gestures{
        {{3,82},{" is"," so"," un","bear","able!!"}},
        {{3,154},{" S"," C"," A"," P"," E","!!"}},
        {{4,208},{"-PLETE"," VIC","-TO","-RY","!"}},
        {{8,285},{"That works too!"}}
    } : Gestures{
        {{3,82},{"　也","　太","　惨","　了","　吧！！"}},
        {{3,154},{"　们","　是","　逃","　不","　掉","　的！！"}},
        {{4,208},{"·获","·全","·胜","啦","！"}},
        {{8,285},{"也行！"}}
    };
    size_t beats = 0, texts = 0;
    for (int ch=1; ch<=13; ++ch) {
        const auto id = (ch<10 ? "0" : "") + std::to_string(ch);
        Json data;
        std::ifstream(pkg / "chapters" / (id + ".json")) >> data;
        const auto& nodes = data.at("script");
        if (data.at("speech_breaks").empty()) return false;
        for (const auto& node : nodes) {
            const auto& name = node.at("name");
            if (name == "ruby" || name == "chface" || name == "dokku") return false;
            if (name != "text") continue;
            const auto s = heroine12::utf8ToWide(node.at("vars").at("text").at("val").get<std::string>());
            if (s.find_first_not_of(L" \r\n\t　")==std::wstring::npos) return false;
            ++texts;
        }
        for (const auto& cue : data.at("text_cues")) {
            const auto pc = cue.at("pc").get<size_t>();
            const auto match = expected.find({ch,pc});
            if (match == expected.end()) continue;
            const auto s = nodes.at(pc).at("vars").at("text").at("val").get<std::string>();
            const auto& cuts = cue.at("cuts");
            if (localeCode=="eng" && ch==4 && pc==208 &&
                (s!="We're the ones still left standing, so it's a\nCOM-PLETE VIC-TO-RY!" ||
                 cuts!=Json::parse("[[211,49],[213,55],[215,59],[217,62],[219,65]]"))) return false;
            if (cuts.size()!=match->second.size()) return false;
            for (size_t k=0;k<cuts.size();++k) {
                const auto start = cuts.at(k).at(1).get<size_t>();
                const auto end = k+1<cuts.size() ? cuts.at(k+1).at(1).get<size_t>() : s.size();
                if (end<=start || end>s.size() || s.substr(start,end-start)!=match->second[k]) return false;
            }
            ++beats;
        }
    }
    std::cout << "[PASS] Nonempty translations=" << texts << ", revised gesture sequences=" << beats << "\n";
    return texts==2209 && beats==expected.size();
} catch (const Json::exception&) { return false; }

static int runPackage(const fs::path& pkgDir, const fs::path& previewDir, const fs::path& web,
                      bool fromStdin) {
    std::cout << "\n[LOCALE] " << localeCode << "\n";
    const fs::path tmpSaves = previewDir / L"test_saves";
    fs::create_directories(tmpSaves);
    std::error_code ec;
    fs::remove(tmpSaves / L"heroine12.json", ec);

    // 1. Verify MD5 _hexhash matches known vectors
    if (heroine12::md5Hex("title-1") != "f532334cf955b5e4bdab0ed692f33af3" ||
        heroine12::md5Hex("YOKOKU01") != "706d96b135aef74668d69a43b3a05947" ||
        heroine12::md5Hex("battle_stage01.ks") != "982fa923565cfed908350d1b47cb109f") {
        std::cerr << "[ERROR] md5Hex mismatch!\n";
        return 1;
    }
    std::cout << "[PASS] MD5 _hexhash vectors verified.\n";

    // 2. Verify ALL Ogg Vorbis files decode cleanly via stb_vorbis
    int oggCount = 0;
    for (const auto& entry : fs::directory_iterator(commonRoot / L"sound")) {
        if (!entry.is_regular_file() || entry.path().extension() != L".ogg") continue;
        auto pcm = heroine12::AudioMixer::decodeOgg(entry.path());
        if (!pcm || pcm->samples.empty()) {
            std::cerr << "[ERROR] Failed to decode Ogg: " << entry.path().string() << "\n";
            return 1;
        }
        ++oggCount;
    }
    if (oggCount != 69) {
        std::cerr << "[ERROR] Expected 69 Ogg files, found " << oggCount << "\n";
        return 1;
    }
    std::cout << "[PASS] All 69 Ogg Vorbis audio files decoded cleanly via stb_vorbis.\n";

    // 3. Open Player in headless mode and simulate ALL 13 chapters from start to returnsite!
    heroine12::Player player;
    player.setHeadless(true);
    if (!openPackage(player, pkgDir, tmpSaves)) {
        std::cerr << "[ERROR] Failed to open heroine12 package at " << pkgDir.string() << "\n";
        return 1;
    }

    int failures = 0;
    if (!heroine12::PlayerAudit::checkLocale(player)) ++failures;
    if (!heroine12::PlayerAudit::checkLabels(player)) ++failures;

    Json ui;
    if (fromStdin) {
        // First line is ui_and_hub.json, followed by 13 compact chapter lines.
        std::string line;
        if (!std::getline(std::cin, line)) return 2;
        ui = Json::parse(line);
    } else std::ifstream(pkgDir / "manifest.json") >> ui;
    const auto& subtitles = ui.at("yokoku_subtitles");
    if (!fromStdin && !testCompiledText(pkgDir)) { std::cerr << "[FAIL] compiled translations or gesture beats\n"; ++failures; }
    std::string firstChapter;
    LayoutAudit audit(previewDir);
    if (!LayoutAudit::portraitFixture(player)) {
        std::cerr<<"[FAIL] battle portrait wrapping fixture\n";
        ++failures;
    }
    if (!testManualPlayback(audit,pkgDir, previewDir, fromStdin, subtitles, firstChapter))
        ++failures;
    if (!testClickAndText()) { std::cerr << "[FAIL] click-wait and typewriter\n"; ++failures; }
    if (!testLayout(player, subtitles)) { std::cerr << "[FAIL] typography/layout\n"; ++failures; }
    if (!testInput(player)) { std::cerr << "[FAIL] input handling\n"; ++failures; }
    if (!heroine12::PlayerAudit::testScreens(player,previewDir)) { std::cerr << "[FAIL] player UI\n"; ++failures; }
    if (!testAudioStops(commonRoot)) { std::cerr << "[FAIL] audio wait handling\n"; ++failures; }
    if (!testYokokuCueOrder()) { std::cerr << "[FAIL] preview subtitle order\n"; ++failures; }
    if (!testClocks(commonRoot, tmpSaves)) { std::cerr << "[FAIL] timing/audio\n"; ++failures; }
    if (!testSilentPreview(pkgDir, tmpSaves)) { std::cerr << "[FAIL] silent preview pause/backlog\n"; ++failures; }

    if (!testExpressionsAndLayers(tmpSaves)) { std::cerr << "[FAIL] expressions/layers\n"; ++failures; }
    if (!testBattleRoutes(audit,pkgDir, web, previewDir)) ++failures;
    std::cout<<"[LAYOUT] "<<audit.stops<<" waits, "<<audit.seen.size()<<" layouts, "<<audit.errors<<" errors\n";
    failures+=audit.errors;
    if (!testBattleMacroFixture(pkgDir,tmpSaves)) { std::cerr << "[FAIL] battle macro fixture\n"; ++failures; }
    if (!testBattleEdges(pkgDir)) { std::cerr << "[FAIL] retry/replay/low HP\n"; ++failures; }
    for (int chIdx = 0; chIdx < 13; ++chIdx) {
        if (!player.startPalace(chIdx)) {
            std::cerr << "[ERROR] Failed to start palace " << (chIdx + 1) << "\n";
            ++failures;
            continue;
        }
        int ticks = 0;
        int buttonClicks = 0;
        bool savedPreview = false;
        bool savedYokoku = false;
        bool testedCh07Lose = false;
        bool sawCh07Retry = false;
        while (player.screen() == heroine12::Screen::Chapter && ticks < 25000) {
            ++ticks;
            auto& vm = player.vm();
            if (!savedYokoku && !vm.currentYokokuSubtitle().empty()) {
                wchar_t fn[64];
                swprintf_s(fn, L"ch%02d_yokoku.png", chIdx + 1);
                if (!player.saveFramePng(previewDir / fn)) { std::cerr << "[FAIL] PNG write\n"; ++failures; }
                savedYokoku = true;
            }
            if (!savedPreview && vm.isWaitingClick() && vm.executedSteps() > 120) {
                wchar_t fn[64];
                swprintf_s(fn, L"ch%02d_scene.png", chIdx + 1);
                if (!player.saveFramePng(previewDir / fn)) { std::cerr << "[FAIL] PNG write\n"; ++failures; }
                savedPreview = true;
            }
            if (vm.isStoppedAtButtons()) {
                auto* btns = vm.activeButtons();
                size_t pick = 0;
                auto findGraphic = [&](const char* g) -> int {
                    for (size_t k = 0; k < btns->size(); ++k) {
                        if ((*btns)[k].graphic == g) return static_cast<int>(k);
                    }
                    return -1;
                };
                bool handled = false;
                // 1. Victory: always prefer "继续前进" (*battle_game_win_next)
                for (size_t k = 0; k < btns->size(); ++k) {
                    if ((*btns)[k].target.find("battle_game_win_next") != std::string::npos) {
                        pick = k; handled = true; break;
                    }
                    if ((*btns)[k].target.find("battle_game_lose_retry") != std::string::npos) {
                        pick = k; handled = true;
                        if (chIdx == 6) sawCh07Retry = true;
                        break;
                    }
                }
                if (!handled && btns->size() >= 2) {
                    if (chIdx == 2) {
                        // Ch 03 tactical win order: シオン -> リーズ -> さつき -> シエル
                        const char* order[4] = {
                            "ec4214596279839df50e9563998ffbf2", // Sion
                            "5b41da62da6bd04fd4b664810d0fdb83", // Ries
                            "8550bf42f1facf086a1d9878a0fe95b2", // Satsuki
                            "94244bd77ff702300d32974ea1055a26", // Ciel
                        };
                        for (const char* g : order) {
                            const int idx = findGraphic(g);
                            if (idx >= 0) { pick = static_cast<size_t>(idx); break; }
                        }
                    } else if (chIdx == 6) {
                        // Ch 07: deliberately test Satsuki wipe -> lose/retry ONCE, then Ries first to win!
                        if (!testedCh07Lose) {
                            testedCh07Lose = true;
                            const int idx = findGraphic("8550bf42f1facf086a1d9878a0fe95b2");
                            if (idx >= 0) pick = static_cast<size_t>(idx);
                        } else {
                            const int ries = findGraphic("5b41da62da6bd04fd4b664810d0fdb83");
                            if (ries >= 0) pick = static_cast<size_t>(ries);
                        }
                    } else if (chIdx == 0) {
                        const int hx = findGraphic("b55c8de70992c5f04f944422ff7a60d1");
                        if (hx >= 0) pick = static_cast<size_t>(hx);
                    }
                }
                vm.clickButton(pick);
                ++buttonClicks;
                player.tick(100.0, vn_ingame::PadInput::None, true);
                continue;
            }
            // Repeated pause-menu skips must still respect protected waits.
            player.tick(250.0, vn_ingame::PadInput::Confirm, true);
            if (ticks % 40 == 0 && player.screen() == heroine12::Screen::Chapter && !vm.isStoppedAtButtons()) {
                vm.forceSkipWait();
            }
        }
        const bool cleared = player.clearedPalaces().count(chIdx + 1) > 0;
        const size_t evalErrs = player.vm().evalErrorCount();
        if (!cleared || !savedPreview || (chIdx < 12 && !savedYokoku) ||
            player.vm().executedSteps()==0 || evalErrs > 0 || (chIdx == 6 && !sawCh07Retry)) {
            std::cerr << "[FAIL] Ch " << (chIdx + 1) << ": cleared=" << cleared
                      << " ticks=" << ticks << " btnClicks=" << buttonClicks
                      << " pc=" << player.vm().pc()
                      << " evalErrs=" << evalErrs << " lastErr=" << player.vm().lastEvalError()
                      << " sawCh07Retry=" << sawCh07Retry << "\n";
            ++failures;
        } else {
            std::cout << "[PASS] Ch " << (chIdx + 1) << " completed cleanly (ticks=" << ticks
                      << ", buttonClicks=" << buttonClicks << ", yokokuSub=" << (savedYokoku ? "yes" : "n/a")
                      << (chIdx == 6 ? ", lose+retry=yes" : "")
                      << ", evalErrs=0)\n";
        }
    }

    // Verify fast clicking across Ch01 PC 191 [angry] -> PC 194 [uface] -> PC 225 never freezes layer 2.
    {
        heroine12::Player fastPlayer;
        fastPlayer.setHeadless(true);
        bool sawAngry = false, reachedPc225 = false, angryAliveAfterUface = false;
        if (openPackage(fastPlayer, pkgDir, tmpSaves) && fastPlayer.startPalace(0)) {
            auto& fvm = fastPlayer.vm();
            for (int step = 0; step < 4000 && !reachedPc225; ++step) {
                fastPlayer.tick(80.0, vn_ingame::PadInput::None);
                const auto& l0 = fvm.imgFore()[0];
                const auto& l1 = fvm.imgFore()[1];
                const auto& l2 = fvm.imgFore()[2];
                if (l2.storage == "3679bd80f0ec7700dd7896dfaa2b70c3" && l2.move.active) {
                    sawAngry = true;
                    if (l1.storage == "6544f98566ff6cda985838c2d5c18fc0")
                        angryAliveAfterUface = true;
                }
                if (sawAngry && l0.storage == "09b22c4182e5672368aac09d09ce0e41" && fvm.isWaitingClick()) {
                    // Wait 1.6s at PC 225; any lingering angry animation must have faded out cleanly.
                    fastPlayer.tick(1600.0, vn_ingame::PadInput::None);
                    reachedPc225 = (l2.opacity == 0.0 && !l2.move.active);
                    break;
                }
                fastPlayer.tick(80.0, vn_ingame::PadInput::Confirm);
            }
            fastPlayer.close();
        }
        if (!sawAngry || !angryAliveAfterUface || !reachedPc225) {
            std::cerr << "[FAIL] Ch01 fast-click angry fade-out regression: sawAngry=" << sawAngry
                      << " aliveAfterUface=" << angryAliveAfterUface << " cleanAtPc225=" << reachedPc225 << "\n";
            ++failures;
        } else {
            std::cout << "[PASS] Ch01 fast-click PC 191 angry -> PC 194 uface -> PC 225 faded out cleanly.\n";
        }
    }

    // Verify save file persisted all 13 cleared chapters & reloads cleanly!
    heroine12::Player reloadCheck;
    reloadCheck.setHeadless(true);
    if (!openPackage(reloadCheck, pkgDir, tmpSaves) || reloadCheck.clearedPalaces().size() != 13) {
        std::cerr << "[ERROR] Save reload verification failed! cleared=" << reloadCheck.clearedPalaces().size() << "\n";
        ++failures;
    } else {
        std::cout << "[PASS] Persistent save verified (13/13 palaces saved & reloaded).\n";
    }

    // 4. Real D3D9 offscreen render verification (1280x720 + 16:9 side-panel preservation)
    if (!testD3d9Offscreen(player, previewDir, firstChapter)) {
        ++failures;
    }

    player.close();
    reloadCheck.close();
    std::cout << localeCode << " failures=" << failures << "\n";
    return failures;
}

static bool reviewFrames(const fs::path& sheetDir, const fs::path& preview) {
    Gdiplus::Bitmap sheet(1440, 2880, PixelFormat32bppRGB);
    {
        Gdiplus::Graphics g(&sheet);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        int col = 0;
        for (const auto* code : {"jpn","eng","zh"}) {
            int row = 0;
            for (const auto* tag : {"01_title","02_story","03_characters","04_clock","05b_ch01_dual",
                                    "06_ch01_battle_select","07_ch01_battle_action","08_pause_menu"}) {
                const auto file = preview / code / (std::string("d3d9_")+tag+".png");
                Gdiplus::Bitmap frame(file.c_str());
                if (frame.GetWidth()!=1280 || frame.GetHeight()!=720 ||
                    g.DrawImage(&frame, Gdiplus::Rect(col*480,row*360,480,360),
                                160,0,960,720,Gdiplus::UnitPixel)!=Gdiplus::Ok) return false;
                ++row;
            }
            ++col;
        }
    }
    return sheet.Save((sheetDir/"review_trilang_d3d9.png").c_str(), &heroine12::PngEncoder)==Gdiplus::Ok;
}

int wmain(int argc, wchar_t** argv) try {
    if (argc < 2) return 2;
    const fs::path root = fs::absolute(argv[1]);
    const bool layered = fs::exists(root / "common/heroine12");
    if (!layered && argc < 3) return 2;
    const fs::path preview = argc > 2 ? fs::path(argv[2]) : root / "native";
    const auto web = (layered ? root : fs::absolute(argv[0]).parent_path()) / "battle-audit/web-routes.json";
    commonRoot = layered ? root / "common/heroine12" : root;
    int failures = 0;
    if (layered) {
        heroine12::Player player;
        player.setHeadless(true);
        for (const char* code : {"jpn", "eng", "zh"}) {
            localeCode = code;
            const auto pkg = root / code / "heroine12";
            failures += runPackage(pkg, preview / code, web, false);
            if (!openPackage(player, pkg, preview / "jpn/test_saves") ||
                player.clearedPalaces().size() != 13 || !player.startPalace(0) ||
                !player.saveFramePng(preview / code / "reopen.png")) ++failures;
        }
        if (!failures && !reviewFrames(argc > 2 ? preview : root, preview)) ++failures;
    } else {
        localeCode = "zh";
        failures = runPackage(root, preview, web, argc > 3 && std::wstring(argv[3]) == L"--chapters-stdin");
    }
    std::cout << "\nTOTAL FAILURES: " << failures << "\n";
    return failures == 0 ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << "[ERROR] " << e.what() << "\n";
    return 2;
}
