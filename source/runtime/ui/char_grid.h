#pragma once
#include "gallery_input.h"
#include "../contracts/fighters.h"

// Model for the host's CCharaSelect. Never instantiate a second screen or
// own a controller, a layout file, an animation clock or Direct3D resources.
namespace expui {
namespace grid {

// --- Host Validation & Character Tables ---

inline constexpr int columns = 9, rows = 7, slots = columns * rows;
inline constexpr DWORD layoutRva = 0x1895f0, tileRva = 0x1897e8, nameRva = 0x189980;
inline constexpr DWORD cursorRva = 0x3b4420, cursorStride = 0x24;
inline constexpr DWORD confirmCall = 0x0816e9, confirmTarget = 0x0817f0;
inline constexpr DWORD updateCall = 0x07ec73, updateTarget = 0x08a560;
inline constexpr DWORD menuTarget = 0x08b760, vsCpuTarget = 0x083fc0;

// Validate the pristine StockImage before any existing TAG/VS hook is installed.
// The live addresses of shared hooks must be chained, never patched twice.
inline bool validate(const BYTE* image) noexcept {
    if (!image) {
        return false;
    }
    const auto call = [&](DWORD from, DWORD to) {
        return image[from] == 0xe8 && from + 5 + i18n::readUnaligned<DWORD>(image + from + 1) == to;
    };
    return call(0x08b486, 0x07ec60) && call(0x07ec03, 0x0e57a0) && call(0x0e5857, 0x0e5590) &&
           call(confirmCall, confirmTarget) && call(updateCall, updateTarget) &&
           call(0x08051d, 0x080ff0) && call(0x07ec0a, 0x0e6800) && call(0x0853ac, vsCpuTarget) &&
           call(0x07eff7, menuTarget) && image[0x07ec7b] == 0xe9 &&
           0x07ec80 + i18n::readUnaligned<DWORD>(image + 0x07ec7c) == 0x082440 &&
           !memcmp(image + 0x0e5649, "\x5f\x5e\x5b\x8b\xe5\x5d\xc2\x0c\x00", 9);
}

inline int baseId(int cid) noexcept {
    switch (cid) {
    case 53:
    case 58:
    case 59:
    case 72:
    case 73:
    case 85:
        return cid - 50;
    default:
        return cid;
    }
}

struct Tables {
    const int* order{};
    const int* tiles{};
    const int* names{};

    int tile(int cid) const noexcept {
        const int id = baseId(cid);
        if (id == 26) {
            return 35; // only reachable with a verified extra atlas bank
        }
        if (id == 27) {
            return 36; // eboss extension
        }
        return tiles && unsigned(id) <= 100 ? tiles[id] : -1;
    }

    int name(int cid) const noexcept {
        const int id = baseId(cid);
        if (id == 16 || id == 27) {
            return id == 16 ? 32 : 33;
        }
        return names && unsigned(id) <= 100 ? names[id] : -1;
    }
};

inline Tables tables(const BYTE* base) noexcept {
    if (!base) {
        return {fighters::kVsBossGrid, nullptr, nullptr};
    }
    return {reinterpret_cast<const int*>(base + layoutRva),
            reinterpret_cast<const int*>(base + tileRva),
            reinterpret_cast<const int*>(base + nameRva)};
}

inline Tables current() noexcept {
#if defined(SPECIAL_RUNTIME_TEST) || defined(MBAACC_TEST_HOST)
    // Test hosts can be tiny mock images. Supply a real mapped StockImage
    // explicitly when checking the host tables.
    return tables(nullptr);
#else
    return tables(i18n::image);
#endif
}

// --- Grid Layout & Connectivity ---

struct Slot {
    int cid = -1;       // physical CSS id, always valid for native preview
    int index = -1;     // logical row, independent of the visual order
    int alternate = -1; // type-3 submenu for a second form
};

struct Layout {
    std::array<Slot, slots> cell{};
    int used{};

    int find(size_t row) const noexcept {
        for (int i = 0; i < slots; ++i) {
            if (cell[i].index >= 0 &&
                (size_t(cell[i].index) == row ||
                 (cell[i].alternate >= 0 && size_t(cell[i].alternate) == row))) {
                return i;
            }
        }
        return -1;
    }

    int step(int at, unsigned edge) const noexcept {
        if (unsigned(at) >= slots || cell[at].cid < 0) {
            return -1;
        }
        // Same row/column wrap and skip as 081780 / 081740. Bound both
        // scans even for malformed or empty input, unlike the host loops.
        const bool horizontal = (edge & (Left | Right)) != 0;
        const int extent = horizontal ? columns : rows;
        const int delta = (edge & (Left | Up | Prev)) ? extent - 1 : 1;
        for (int j = 0; j < extent; ++j) {
            at = horizontal ? at / columns * columns + (at % columns + delta) % columns
                            : (at + columns * delta) % slots;
            if (cell[at].cid >= 0) {
                return at;
            }
        }
        return -1;
    }

    bool connected() const noexcept {
        if (used <= 0 || used > slots) {
            return false;
        }
        int queue[slots]{}, n = 0;
        bool seen[slots]{};
        for (int i = 0; i < slots; ++i) {
            if (cell[i].cid >= 0) {
                queue[n++] = i;
                seen[i] = true;
                break;
            }
        }
        for (int j = 0; j < n; ++j) {
            for (unsigned d : {Up, Right}) {
                const int next = step(queue[j], d);
                if (next >= 0 && !seen[next]) {
                    seen[next] = true;
                    queue[n++] = next;
                }
            }
        }
        return n == used;
    }

    // Called only at 0E5649, after the host allocated all 63 records.
    // Keep x, y, delay, index and the per-cell animation phase untouched.
    template <class Cell> bool apply(Cell* dst) const noexcept {
        static_assert(sizeof(Cell) == 24 && offsetof(Cell, charId) == 8);
        if (!dst || !connected()) {
            return false;
        }
        for (int i = 0; i < slots; ++i) {
            dst[i].charId = cell[i].cid;
        }
        return true;
    }

    bool restore(DWORD* cursor, size_t row) const noexcept {
        const int at = find(row);
        if (!cursor || at < 0) {
            return false;
        }
        cursor[1] = 0;
        cursor[3] = DWORD(-1);
        cursor[4] = DWORD(at);
        cursor[5] = DWORD(cell[at].cid);
        cursor[6] = cursor[7] = cursor[8] = 0; // +20 would auto-confirm at 081653
        return true;
    }
};
} // namespace grid

// --- Actor Mapping & Cursor Fitting ---

// Rows require just .cid. Pass the original edition table if available.
// Without a complete Damien CSS bank keep it on a native branch under Neco
// Chaos. Never submit the blank blue tile, -1, or an unknown id to the host.
template <class Range>
inline grid::Layout char_grid(const Range& actors, grid::Tables source = grid::current(),
                              bool damienReady = false) noexcept {
    using namespace grid;
    Layout result;
    if (!source.order || actors.empty() || actors.size() > slots) {
        return result;
    }
    fighters::GridIndex customIndex;
    const fighters::GridIndex* orderIndex = &fighters::kVsIndex;
    if (source.order != fighters::kVsBossGrid) {
        for (int k = 0; k < slots; ++k) {
            customIndex.add(source.order[k], k);
        }
        orderIndex = &customIndex;
    }
    bool needsNecoChaos = false;
    bool hasNecoChaos = false;
    for (size_t j = 0; j < actors.size(); ++j) {
        const int rawCid = actors[j].cid;
        if (rawCid == 25) {
            hasNecoChaos = true;
        }
        int id = baseId(rawCid);
        if (id == 26 && !damienReady) {
            id = 25;
            if (rawCid == 26) {
                needsNecoChaos = true;
            }
        }
        if (id < 0 || id >= 99) {
            return {};
        }
        int at = orderIndex->find(unsigned(id));
        if (at < 0 && (id == 16 || id == 27 || id == 32 || id == 26)) {
            const int target = id == 26 ? 99 : id; // reuse the expanded grid's Random position
            at = fighters::kVsIndex.find(unsigned(target));
        }
        if (at < 0 || at >= slots) {
            return {};
        }
        auto& s = result.cell[at];
        if (s.cid < 0) {
            s = {id, int(j), -1};
            ++result.used;
        } else if (s.cid != id || s.alternate >= 0) {
            return {};
        } else if (rawCid == id) {
            s.alternate = s.index;
            s.index = int(j);
        } else {
            s.alternate = int(j);
        }
    }
    if (needsNecoChaos && !hasNecoChaos) {
        return {};
    }
    // A sparse selection (e.g. four Boss Rush stories) can leave an isolated
    // island. Pack only such subsets onto occupied native slots, in CSS order.
    if (!result.connected()) {
        Layout packed;
        int k = 0;
        for (auto s : result.cell) {
            if (s.cid >= 0) {
                while (k < slots && (source.order[k] < 0 || source.order[k] == 99)) {
                    ++k;
                }
                if (k == slots) {
                    return {};
                }
                packed.cell[k++] = s;
                ++packed.used;
            }
        }
        return packed.connected() ? packed : Layout{};
    }
    return result;
}

inline void fitGridCursor(Cursor& c, const grid::Layout& layout) noexcept {
    c.first = 0;
    if (layout.find(c.index) >= 0) {
        return;
    }
    c.index = 0;
    for (const auto& slot : layout.cell) {
        if (slot.cid >= 0 && slot.index >= 0) {
            c.index = size_t(slot.index);
            break;
        }
    }
}

namespace grid {

// --- Host Snapshot & Visit State Machine ---

// Stage the local, one-player values of 083FC0 without its battle reset
// (09F280 clears two large buffers). No screen, pulse, loader or sound pointers
// are in this snapshot. Capture before enter(20), restore AFTER 08B486 returns.
struct Saved {
    static constexpr DWORD words[] = {mbaa::rva::battle::kMode, 0x1bf844,
                                      mbaa::rva::battle::kRecording, 0x3e9c54, 0x3b40a4};
    static constexpr DWORD cleared[] = {0x1c9c78, 0x3e9c48, 0x3e9c4c, 0x3e9c50, 0x3e9ea0,
                                        0x3e9ea4};
    static constexpr DWORD bytes[] = {0x1c9c97, 0x1c444e, 0x1bb6a3, 0x1bb7f1};
    DWORD values[std::size(words)]{}, oldFlags[std::size(cleared)]{};
    BYTE flags[std::size(bytes)]{};
    BYTE players[4 * 0x2c]{}, cursors[4 * cursorStride + 16]{}, prior[2 * 0x1c]{},
        ready[2 * 0x1c]{};
    bool owned{};

    bool prepare(BYTE* base, unsigned side) noexcept {
        if (!base || owned || side >= 2 ||
            i18n::readUnaligned<DWORD>(base + mbaa::rva::menu::kScreen) != 25) {
            return false;
        }
        for (size_t i = 0; i < std::size(words); ++i) {
            values[i] = i18n::readUnaligned<DWORD>(base + words[i]);
        }
        memcpy(players, base + 0x3b4370, sizeof(players));
        memcpy(cursors, base + cursorRva, sizeof(cursors));
        memcpy(prior, base + 0x3b44c0, sizeof(prior));
        memcpy(ready, base + 0x3b4500, sizeof(ready));
        owned = true;
        const auto set = [base](DWORD at, DWORD v) {
            memcpy(base + at, &v, sizeof(v));
        };
        for (size_t i = 0; i < std::size(bytes); ++i) {
            flags[i] = base[bytes[i]];
            base[bytes[i]] = 0;
        }
        for (size_t i = 0; i < std::size(cleared); ++i) {
            oldFlags[i] = i18n::readUnaligned<DWORD>(base + cleared[i]);
            set(cleared[i], 0);
        }
        base[0x1c9c97] = BYTE(side);
        set(mbaa::rva::battle::kMode, 0x11);
        set(0x1bf844, 0);
        set(mbaa::rva::battle::kRecording, 1);
        set(0x3e9c54, side);
        set(0x3b4508, 1);
        set(0x3b4524, 1);
        return true;
    }

    void restore(BYTE* base) noexcept {
        if (!base || !owned) {
            return;
        }
        memcpy(base + 0x3b4370, players, sizeof(players));
        memcpy(base + cursorRva, cursors, sizeof(cursors));
        memcpy(base + 0x3b44c0, prior, sizeof(prior));
        memcpy(base + 0x3b4500, ready, sizeof(ready));
        for (size_t i = 0; i < std::size(words); ++i) {
            memcpy(base + words[i], &values[i], sizeof(DWORD));
        }
        for (size_t i = 0; i < std::size(bytes); ++i) {
            base[bytes[i]] = flags[i];
        }
        for (size_t i = 0; i < std::size(cleared); ++i) {
            memcpy(base + cleared[i], &oldFlags[i], sizeof(DWORD));
        }
        owned = false;
    }
};
enum class Outcome { None, Chosen, Back };

struct Visit {
    Layout layout;
    unsigned port{};
    Outcome pending{};
    Slot selected;

    // Returning true consumes the call to 0817F0. It must not run (even
    // transiently) once a Special pick has been accepted.
    bool confirm(unsigned side, unsigned cid) noexcept {
        if (!layout.used || side >= 2 || side != port) {
            return false;
        }
        if (pending == Outcome::None) {
            for (auto s : layout.cell) {
                if (s.cid >= 0 && unsigned(s.cid) == cid) {
                    selected = s;
                    pending = Outcome::Chosen;
                    break;
                }
            }
        }
        return true;
    }

    // Called after 080FF0, before 080522. A zero return would otherwise
    // set css+40 and start the stock exit confirmation page.
    int afterGrid(unsigned side, int result, DWORD* confirmed) noexcept {
        if (!layout.used || side >= 2 || side != port) {
            return result;
        }
        if (!result && pending == Outcome::None) {
            pending = Outcome::Back;
        }
        if (pending != Outcome::None && confirmed) {
            *confirmed = 0;
        }
        return 1;
    }

    // After 08A560 has unwound at 07EC78, before 07EC7B -> 082440.
    // Caller commits the saved row and requests 08B760 only on success.
    Outcome take(unsigned screen, Slot& out) noexcept {
        if (screen != 20 || !layout.used || pending == Outcome::None) {
            return Outcome::None;
        }
        const auto result = pending;
        out = selected;
        *this = {};
        return result;
    }
};
} // namespace grid
} // namespace expui
