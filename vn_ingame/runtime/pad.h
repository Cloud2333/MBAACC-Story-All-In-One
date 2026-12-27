#pragma once

namespace vn_ingame {

enum class PadInput { None, Confirm, Back, Up, Down, Left, Right };

constexpr unsigned menuInputBit(PadInput input) {
    return input == PadInput::None ? 0 : 1u << (static_cast<unsigned>(input) - 1);
}

// Cardinal pad state that preserves an already-held cardinal direction across
// adjacent diagonals without introducing perpendicular misfires (e.g. Down ->
// Down-Right in Pause must keep Down held and never trigger Right to close).
inline unsigned padMenuHeld(const unsigned char* record, unsigned previousDirHeld,
                            bool horizontalOnly = false) {
    unsigned held = 0;
    if (record[1] & 1) held |= menuInputBit(PadInput::Confirm);
    if (record[2] & 1) held |= menuInputBit(PadInput::Back);
    const auto direction = record[0] & 0x0F;
    constexpr unsigned kUp = menuInputBit(PadInput::Up);
    constexpr unsigned kDown = menuInputBit(PadInput::Down);
    constexpr unsigned kLeft = menuInputBit(PadInput::Left);
    constexpr unsigned kRight = menuInputBit(PadInput::Right);
    switch (direction) {
    case 8: if (!horizontalOnly) held |= kUp; break;
    case 2: if (!horizontalOnly) held |= kDown; break;
    case 4: held |= kLeft; break;
    case 6: held |= kRight; break;
    case 7: held |= horizontalOnly ? kLeft : (previousDirHeld & (kUp | kLeft)); break;
    case 9: held |= horizontalOnly ? kRight : (previousDirHeld & (kUp | kRight)); break;
    case 1: held |= horizontalOnly ? kLeft : (previousDirHeld & (kDown | kLeft)); break;
    case 3: held |= horizontalOnly ? kRight : (previousDirHeld & (kDown | kRight)); break;
    default: break;
    }
    return held;
}

// Capture only non-repeating hardware press edges (byte 0 bit 7 and button bit 1),
// ignoring MBAACC's fast 4-frame (15 Hz) menu repeat flag on byte 0x22.
inline unsigned menuFreshEdges(const unsigned char* record, bool horizontalOnly = false) {
    unsigned edges = 0;
    if (record[1] & 2) edges |= menuInputBit(PadInput::Confirm);
    if (record[2] & 2) edges |= menuInputBit(PadInput::Back);
    if (record[0] & 0x80) {
        const auto direction = record[0] & 0x0F;
        switch (direction) {
        case 8: if (!horizontalOnly) edges |= menuInputBit(PadInput::Up); break;
        case 2: if (!horizontalOnly) edges |= menuInputBit(PadInput::Down); break;
        case 4: edges |= menuInputBit(PadInput::Left); break;
        case 6: edges |= menuInputBit(PadInput::Right); break;
        case 1:
        case 7: if (horizontalOnly) edges |= menuInputBit(PadInput::Left); break;
        case 3:
        case 9: if (horizontalOnly) edges |= menuInputBit(PadInput::Right); break;
        default: break;
        }
    }
    return edges;
}

inline bool menuPadHeld(const unsigned char* record) {
    const auto direction = record[0] & 0x0F;
    return ((record[1] | record[2]) & 1) || (direction >= 1 && direction <= 9 && direction != 5);
}

struct MenuPadRepeat {
    unsigned allowedDirs = 0;
    unsigned initialDelayMs = 420;
    unsigned repeatIntervalMs = 180;
    unsigned horizIntervalMs = 240;
    unsigned retriggerCooldownMs = 70;
    unsigned snapbackCooldownMs = 90;
    unsigned buttonCooldownMs = 45;
};

// Coalesces mapped gamepad/keyboard ports with PC navigation keys into a single
// debounced event stream with calm per-screen auto-repeat, anti-bounce/snapback
// filtering, and cross-screen held-input latching.
class MenuPadController {
public:
    void reset() { *this = MenuPadController{}; }

    PadInput update(unsigned long long now, unsigned held, unsigned freshPadEdges,
                    bool accept, unsigned screenId, MenuPadRepeat repeat = {}) {
        constexpr unsigned kVert = menuInputBit(PadInput::Up) | menuInputBit(PadInput::Down);
        constexpr unsigned kHoriz = menuInputBit(PadInput::Left) | menuInputBit(PadInput::Right);
        constexpr unsigned kDirs = kVert | kHoriz;

        const auto markReleased = [&](unsigned idx) {
            hasReleased_[idx] = true;
            releasedAt_[idx] = now;
        };
        const auto inCooldown = [&](unsigned idx, unsigned cooldownMs) {
            return hasReleased_[idx] && now >= releasedAt_[idx] && now - releasedAt_[idx] < cooldownMs;
        };

        const unsigned released = previousHeld_ & ~held;
        if (released) {
            for (unsigned i = 0; i < 6; ++i)
                if (released & (1u << i)) markReleased(i);
        }

        latched_ &= held;

        if (!accept) {
            latched_ |= held | freshPadEdges;
            initialized_ = true;
            wasAccepted_ = false;
            screenId_ = screenId;
            previousHeld_ = held;
            repeatDir_ = PadInput::None;
            return PadInput::None;
        }
        if (initialized_) {
            if (!wasAccepted_) {
                latched_ |= held;
                repeatDir_ = PadInput::None;
            } else if (screenId != screenId_) {
                latched_ |= previousHeld_ & held;
                repeatDir_ = PadInput::None;
            }
        }
        initialized_ = true;
        wasAccepted_ = true;
        screenId_ = screenId;

        const unsigned effective = held | (freshPadEdges & ~previousHeld_ & ~latched_);
        const unsigned pressed = (effective & ~previousHeld_) & ~latched_;
        previousHeld_ = held;

        constexpr PadInput kButtons[2] = {PadInput::Back, PadInput::Confirm};
        for (PadInput button : kButtons) {
            const unsigned bit = menuInputBit(button);
            if (!(pressed & bit)) continue;
            const unsigned idx = static_cast<unsigned>(button) - 1;
            if (inCooldown(idx, repeat.buttonCooldownMs)) {
                latched_ |= bit;
                continue;
            }
            if (held & bit) latched_ |= bit;
            else markReleased(idx);
            repeatDir_ = PadInput::None;
            return button;
        }

        unsigned dirPressed = pressed & kDirs;
        if ((effective & kHoriz) == kHoriz) dirPressed &= ~kHoriz;
        if ((effective & kVert) == kVert) dirPressed &= ~kVert;

        constexpr PadInput kOrder[4] = {PadInput::Up, PadInput::Down, PadInput::Left, PadInput::Right};
        for (PadInput dir : kOrder) {
            const unsigned bit = menuInputBit(dir);
            if (!(dirPressed & bit)) continue;
            const unsigned idx = static_cast<unsigned>(dir) - 1;
            if (inCooldown(idx, repeat.retriggerCooldownMs) ||
                inCooldown(idx ^ 1u, repeat.snapbackCooldownMs)) {
                latched_ |= bit;
                continue;
            }
            if (!(held & bit)) markReleased(idx);
            repeatDir_ = ((held & bit) && (repeat.allowedDirs & bit)) ? dir : PadInput::None;
            repeatNextAt_ = now + repeat.initialDelayMs;
            return dir;
        }

        if (repeatDir_ != PadInput::None) {
            const unsigned bit = menuInputBit(repeatDir_);
            const bool opposed = ((bit & kHoriz) && ((held & kHoriz) == kHoriz)) ||
                                 ((bit & kVert) && ((held & kVert) == kVert));
            if (!(repeat.allowedDirs & bit) || !(held & bit) || (latched_ & bit) || opposed) {
                repeatDir_ = PadInput::None;
            } else if (now >= repeatNextAt_) {
                repeatNextAt_ = now + ((bit & kHoriz) ? repeat.horizIntervalMs : repeat.repeatIntervalMs);
                return repeatDir_;
            }
        }
        return PadInput::None;
    }

private:
    unsigned previousHeld_ = 0;
    unsigned latched_ = 0;
    unsigned screenId_ = 0;
    bool initialized_ = false;
    bool wasAccepted_ = false;
    PadInput repeatDir_ = PadInput::None;
    unsigned long long repeatNextAt_ = 0;
    bool hasReleased_[6] = {};
    unsigned long long releasedAt_[6] = {};
};

}
