#pragma once
#include "../contracts/input_types.h"
#include "../core/input.h"
#include "../i18n/api.h"
#include "../../../vn_ingame/runtime/pad.h"
#include <algorithm>
#include <cmath>

// Menu/gallery input sampling, cursor clamping, analog stick normalization,
// passive pad/keyboard reading, and repeat latching for Special and netplay UI.
namespace expui {
// Screen 25 owns movement. Clamp a restored or rebuilt list to its rows.
inline void fitCursor(Cursor& c, size_t count, size_t visible) noexcept {
    if (!count || !visible) {
        c = {};
        return;
    }
    c.index = (std::min)(c.index, count - 1);
    c.first = (std::min)({c.first, c.index, count - (std::min)(count, visible)});
    if (c.index - c.first >= visible) {
        c.first = c.index - visible + 1;
    }
}

inline bool focused() noexcept {
    return mbaa::input::Focus::current().local;
}

namespace galleryInput {
// 067A90 sets DI axes to [-1000,1000]. 06828F multiplies by .1275f.
// XInput uses signed /256 with inverted Y (068057..0680A7). Both paths
// store LONGs in the same right/down-positive device slot before 0EFA30
// quantizes the directions. The mapped +28/+29 bytes are NOT raw axes.
inline Stick normalize(int x, int y) noexcept {
    const float dx = float((std::clamp)(x, -127, 127)) / 127.f;
    const float dy = float((std::clamp)(y, -127, 127)) / 127.f;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= .20f) {
        return {};
    }
    const float scale = ((std::min)(len, 1.f) - .20f) / (.80f * len);
    return {dx * scale, dy * scale};
}

inline unsigned directions(unsigned d) noexcept {
    constexpr unsigned dirs[] = {0, Down | Left, Down,      Down | Right, Left,
                                 0, Right,       Up | Left, Up,           Up | Right};
    return d < std::size(dirs) ? dirs[d] : 0;
}

inline unsigned pad(Input& in, const BYTE* input, const BYTE* provider) noexcept {
    if (!input || !provider || !i18n::image || in.port >= 2) {
        return 0;
    }
    // 0EFFB0 -> 0F0140. Resolve the selected port's profile, then its
    // one-based device number (0EFB30/0EFB80). Never assume pad 0.
    const auto port = provider + 4 + in.port * 0x30;
    const auto profile = i18n::readUnaligned<unsigned>(port);
    if (profile >= 4) {
        return 0;
    }
    const auto config = i18n::image + mbaa::rva::input::kProfiles + profile * 0x164;
    const auto number = i18n::readUnaligned<unsigned>(config);
    if (!number || number > 16) {
        return 0;
    }
    const auto slot = i18n::image + mbaa::rva::input::kDevices + (number - 1) * 0x38;
    if (!slot[0x34]) {
        return 0;
    }
    in.stick = normalize(i18n::readUnaligned<int>(slot), i18n::readUnaligned<int>(slot + 4));
    const auto pov = i18n::readUnaligned<unsigned>(slot + 0x18);
    constexpr unsigned hat[] = {Up,   Up | Right,  Right, Down | Right,
                                Down, Down | Left, Left,  Up | Left};
    unsigned held = pov < 36000 ? hat[((pov + 2250) / 4500) % 8] : 0;
    if (!held && !in.stick.active()) {
        held = directions(i18n::readUnaligned<unsigned>(port + 4));
    }

    // Use the provider's buttons BEFORE it ORs in the keyboard at 0F01DE.
    // Honor live menu OK/Back/Start masks (0F0304). 0681D4 packs XInput
    // LB/RB into bits 4/5, 06821A packs LT/RT into 6/7. DI uses buttons
    // 5..8. 068087 gives button 9 the XInput Back mask (0x20).
    // Keep any remapped menu or direction buttons exclusive.
    const auto buttons = i18n::readUnaligned<unsigned>(port + 0x24);
    const auto masks = input + 0x268 + 0x80 * in.port;
    constexpr unsigned actions[] = {Ok, Cancel, Aux};
    unsigned reserved{};
    for (unsigned i = 0; i < std::size(actions); ++i) {
        const auto mask = i18n::readUnaligned<unsigned>(masks + i * 4);
        if (buttons & mask) {
            held |= actions[i];
        }
        reserved |= mask;
    }
    constexpr unsigned kFreeButtonMask = 0x08u | 0x10u | 0x20u | 0x40u | 0x80u | 0x100u | 0x200u;
    if (unsigned freeButtons = i18n::readUnaligned<unsigned>(slot + 0x24) & kFreeButtonMask) {
        for (unsigned i = 0; i < 16 && freeButtons; ++i) {
            if (i < 4 || (reserved & (1u << (i - 4)))) {
                const auto id = i18n::readUnaligned<unsigned>(config + 0x104 + i * 4);
                if (id >= 1 && id <= 16) {
                    freeButtons &= ~(1u << (id - 1));
                }
            }
        }
        if (freeButtons & 0x10u) {
            held |= ZoomOut;
        }
        if (freeButtons & 0x20u) {
            held |= ZoomIn;
        }
        if (freeButtons & 0x40u) {
            held |= Prev;
        }
        if (freeButtons & 0x80u) {
            held |= Next;
        }
        if (freeButtons & (0x08u | 0x100u)) {
            held |= ToggleHud;
        }
        if (freeButtons & 0x200u) {
            held |= Aux;
        }
    }
    return held;
}

template <class DownKey> inline unsigned keyboard(unsigned port, DownKey down) noexcept {
    // Fixed keys belong to the viewer only. A custom fighter binding on
    // one of these physical keys must never cause a second action.
    struct Key {
        int vk;
        unsigned action;
    };

    constexpr Key keys[] = {{VK_LEFT, Left},     {VK_RIGHT, Right},       {VK_UP, Up},
                            {VK_DOWN, Down},     {VK_OEM_PLUS, ZoomIn},   {VK_ADD, ZoomIn},
                            {VK_PRIOR, ZoomIn},  {VK_OEM_MINUS, ZoomOut}, {VK_SUBTRACT, ZoomOut},
                            {VK_NEXT, ZoomOut},  {VK_OEM_4, Prev},        {VK_OEM_6, Next},
                            {'0', Ok},           {VK_HOME, Ok},           {VK_RETURN, Ok},
                            {VK_ESCAPE, Cancel}, {VK_TAB, Aux},           {'H', ToggleHud}};
    unsigned held{};
    bool pressed[256]{};
    for (const auto& key : keys) {
        if (down(key.vk)) {
            pressed[key.vk] = true;
            held |= key.action;
        }
    }
    // 037FD2 loads the two live 10-byte DIK tables. 06853B records
    // held=80, pressed=40, released=20. Keep both configured diagonals.
    if (port < 2 && i18n::image && !i18n::global<DWORD>(0x3D5484)) {
        constexpr unsigned actions[] = {Down, Up, Left, Right, Ok, Cancel, 0, 0, 0, Aux};
        for (unsigned i = 0; i < std::size(actions); ++i) {
            const unsigned action = actions[i];
            if (!action || (held & action)) {
                continue;
            }
            const auto dik = i18n::image[0x1B4D40 + port * 10 + i];
            if (!dik || !(i18n::image[mbaa::rva::input::kKeys + dik] & 0x80)) {
                continue;
            }
            const auto vk =
                MapVirtualKeyW((dik & 0x80) ? 0xe000u | (dik & 127u) : dik, MAPVK_VSC_TO_VK_EX);
            if (vk >= std::size(pressed) || !pressed[vk]) {
                held |= action;
            }
        }
    }
    return held;
}

template <class DownKey>
inline Input read(unsigned port, const BYTE* input, const BYTE* provider, HWND foreground,
                  DownKey down, unsigned& previous) noexcept {
    const auto window = i18n::image ? i18n::global<HWND>(mbaa::rva::input::kWindow)
                                    : nullptr; // 11948E, also DirectInput's 0EFEEF
    Input in{0, 0, port, window && window == foreground};
    // Let Alt+Tab and Alt+Enter pass without changing the viewer. Wait
    // for neutral on return, just as we do on a window focus change.
    if (in.focused && down(VK_MENU)) {
        in.focused = false;
    }
    if (in.focused && port < 2 && input && provider) {
        in.held = pad(in, input, provider) | keyboard(port, down);
        // A DI pad can expose the D-pad as X/Y alone. Allow a firm,
        // horizontal flick at fit without adding any digital pan velocity.
        unsigned pressed = in.held;
        if (std::abs(in.stick.y) < .45f && std::abs(in.stick.x) > .65f) {
            pressed |= in.stick.x < 0 ? Left : Right;
        }
        in.edge = pressed & ~previous;
        previous = pressed;
    } else {
        previous = 0;
    }
    return in;
}
} // namespace galleryInput

// Passive reads can share a single foreground sample across ports and keyboard editing.
inline Input passive(unsigned port, bool focus) noexcept {
    Input in{0, 0, port, focus};
    if (port > 1 || !focus || !i18n::image) {
        return in;
    }
    const auto input = i18n::global<BYTE*>(mbaa::rva::input::kManager);
    if (!input) {
        return in;
    }
    const BYTE* r = mbaa::input::record(input, port);
    const auto convert = [r](unsigned v, BYTE flag) noexcept {
        unsigned b = ((v >> 2) & 15) | ((v & 3) << 4);
        if (r[3] & flag) {
            b |= Aux;
        }
        if (r[4] & flag) {
            b |= Prev;
        }
        if (r[5] & flag) {
            b |= Next;
        }
        return b;
    };
    in.held = convert(vn_ingame::padMenuHeld(r, 0), 1);
    in.edge = convert(vn_ingame::menuFreshEdges(r), 2);
    return in;
}

inline Input sample(unsigned port, bool poll) noexcept {
    if (!poll) {
        return passive(port, focused());
    }
    if (port > 1 || !i18n::image) {
        return {0, 0, port, focused()};
    }
    static unsigned previous[2]{};
    mbaa::input::MenuDevices devices(i18n::image);
    if (!devices.poll(i18n::hostAddress)) {
        previous[port] = 0;
        return {0, 0, port, focused()};
    }
    return galleryInput::read(
        port, devices.manager, devices.provider, GetForegroundWindow(),
        [](int vk) noexcept {
            return GetAsyncKeyState(vk) < 0;
        },
        previous[port]);
}

struct Latch {
    bool blocked = true;
    unsigned direction{};
    ULONGLONG due{};

    Input accept(Input in, ULONGLONG now) noexcept {
        if (!in.focused || blocked) {
            blocked = !in.focused || in.held != 0 || in.stick.active();
            in.stick = {};
            in.edge = in.held = direction = 0;
            return in;
        }
        const auto bits = in.held & (Up | Down | Left | Right);
        if (bits != direction || (in.edge & bits)) {
            direction = bits;
            due = now + 360;
        } else if (bits && now >= due) {
            in.edge |= bits;
            due = now + 95;
        }
        return in;
    }
};
} // namespace expui
