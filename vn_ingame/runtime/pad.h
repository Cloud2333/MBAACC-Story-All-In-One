#pragma once

namespace vn_ingame {

enum class PadInput { None, Confirm, Back, Up, Down, Left, Right };

constexpr unsigned menuInputBit(PadInput input) {
    return input == PadInput::None ? 0 : 1u << (static_cast<unsigned>(input) - 1);
}

inline unsigned titleMenuHeld(const unsigned char* record) {
    unsigned held = 0;
    if (record[1] & 1) held |= menuInputBit(PadInput::Confirm);
    if (record[2] & 1) held |= menuInputBit(PadInput::Back);
    const auto direction = record[0] & 0x0F;
    if (direction == 1 || direction == 4 || direction == 7) held |= menuInputBit(PadInput::Left);
    if (direction == 3 || direction == 6 || direction == 9) held |= menuInputBit(PadInput::Right);
    return held;
}

inline unsigned menuDirectionsHeld(const unsigned char* record) {
    unsigned held = titleMenuHeld(record);
    const auto direction = record[0] & 0x0F;
    if (direction == 7 || direction == 8 || direction == 9) held |= menuInputBit(PadInput::Up);
    if (direction == 1 || direction == 2 || direction == 3) held |= menuInputBit(PadInput::Down);
    return held;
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

inline PadInput titleMenuPress(unsigned held, unsigned previous) {
    const unsigned pressed = held & ~previous;
    if (pressed & menuInputBit(PadInput::Back)) return PadInput::Back;
    if (pressed & menuInputBit(PadInput::Confirm)) return PadInput::Confirm;
    constexpr unsigned horizontal = menuInputBit(PadInput::Left) | menuInputBit(PadInput::Right);
    if ((held & horizontal) == horizontal) return PadInput::None;
    if (pressed & menuInputBit(PadInput::Left)) return PadInput::Left;
    if (pressed & menuInputBit(PadInput::Right)) return PadInput::Right;
    return PadInput::None;
}

// MBAACC's menu input record uses bit 1 for a new mapped button press and
// bit 7 on the direction byte for a new direction or the stock menu repeat.
inline PadInput decodeMenuPad(const unsigned char* record) {
    if (record[2] & 2) return PadInput::Back;
    if (record[1] & 2) return PadInput::Confirm;
    const auto direction = record[0x22];
    if (direction & 0x80) {
        switch (direction & 0x0F) {
        case 8: return PadInput::Up;
        case 2: return PadInput::Down;
        case 4: return PadInput::Left;
        case 6: return PadInput::Right;
        }
    }
    return PadInput::None;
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
        constexpr unsigned kConfirmBit = menuInputBit(PadInput::Confirm);
        constexpr unsigned kBackBit = menuInputBit(PadInput::Back);
        constexpr unsigned kUpBit = menuInputBit(PadInput::Up);
        constexpr unsigned kDownBit = menuInputBit(PadInput::Down);
        constexpr unsigned kLeftBit = menuInputBit(PadInput::Left);
        constexpr unsigned kRightBit = menuInputBit(PadInput::Right);
        constexpr unsigned kVert = kUpBit | kDownBit;
        constexpr unsigned kHoriz = kLeftBit | kRightBit;
        constexpr unsigned kDirs = kVert | kHoriz;

        const unsigned released = previousHeld_ & ~held;
        if (released) {
            for (unsigned i = 0; i < 6; ++i) {
                const unsigned bit = 1u << i;
                if (released & bit) {
                    hasReleased_[i] = true;
                    releasedAt_[i] = now;
                }
            }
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
        if (!initialized_) {
            initialized_ = true;
            wasAccepted_ = true;
            screenId_ = screenId;
        } else if (!wasAccepted_) {
            latched_ |= held;
            wasAccepted_ = true;
            screenId_ = screenId;
            repeatDir_ = PadInput::None;
        } else if (screenId != screenId_) {
            latched_ |= previousHeld_ & held;
            screenId_ = screenId;
            repeatDir_ = PadInput::None;
        }

        const unsigned effective = held | (freshPadEdges & ~previousHeld_ & ~latched_);
        const unsigned pressed = (effective & ~previousHeld_) & ~latched_;
        previousHeld_ = held;

        auto buttonBlocked = [&](PadInput button) -> bool {
            const unsigned idx = static_cast<unsigned>(button) - 1;
            return idx < 2 && hasReleased_[idx] && now >= releasedAt_[idx] &&
                   now - releasedAt_[idx] < repeat.buttonCooldownMs;
        };

        if (pressed & kBackBit) {
            if (!buttonBlocked(PadInput::Back)) {
                if (held & kBackBit) {
                    latched_ |= kBackBit;
                } else {
                    hasReleased_[1] = true;
                    releasedAt_[1] = now;
                }
                repeatDir_ = PadInput::None;
                return PadInput::Back;
            }
            latched_ |= kBackBit;
        }
        if (pressed & kConfirmBit) {
            if (!buttonBlocked(PadInput::Confirm)) {
                if (held & kConfirmBit) {
                    latched_ |= kConfirmBit;
                } else {
                    hasReleased_[0] = true;
                    releasedAt_[0] = now;
                }
                repeatDir_ = PadInput::None;
                return PadInput::Confirm;
            }
            latched_ |= kConfirmBit;
        }

        auto dirBlocked = [&](PadInput dir) -> bool {
            const unsigned idx = static_cast<unsigned>(dir) - 1;
            if (idx < 2 || idx >= 6) return false;
            if (hasReleased_[idx] && now >= releasedAt_[idx] &&
                now - releasedAt_[idx] < repeat.retriggerCooldownMs)
                return true;
            const unsigned axisIdx = idx - 2; // 0:Up 1:Down 2:Left 3:Right
            const unsigned oppIdx = 2 + (axisIdx ^ 1u);
            if (hasReleased_[oppIdx] && now >= releasedAt_[oppIdx] &&
                now - releasedAt_[oppIdx] < repeat.snapbackCooldownMs)
                return true;
            return false;
        };

        unsigned dirPressed = pressed & kDirs;
        if ((effective & kHoriz) == kHoriz) dirPressed &= ~kHoriz;
        if ((effective & kVert) == kVert) dirPressed &= ~kVert;

        constexpr PadInput kOrder[4] = {PadInput::Up, PadInput::Down, PadInput::Left, PadInput::Right};
        for (PadInput dir : kOrder) {
            const unsigned bit = menuInputBit(dir);
            if (!(dirPressed & bit)) continue;
            if (dirBlocked(dir)) {
                latched_ |= bit;
                continue;
            }
            if (!(held & bit)) {
                const unsigned idx = static_cast<unsigned>(dir) - 1;
                hasReleased_[idx] = true;
                releasedAt_[idx] = now;
            }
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
                const unsigned interval = (bit & kHoriz) ? repeat.horizIntervalMs : repeat.repeatIntervalMs;
                repeatNextAt_ = now + interval;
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
