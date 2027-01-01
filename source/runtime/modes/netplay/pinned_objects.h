#pragma once
// Builds an immutable, loader-owned registry of HA6 pattern/frame/command roots
// for rollback snapshot pointer validation and trail pair interning.
#include "rollback_state.h"
#include <algorithm>
#include <vector>

namespace netplay::rollback {
// Created after the native loader joins. A page check only protects the walk.
// Membership is derived from the character table and the populated HA6 arrays,
// never from an address submitted by a snapshot or a late packet.
class PinnedObjects {
    struct Pair {
        Word frame, info;
        bool operator<(const Pair& other) const noexcept {
            return frame < other.frame || (frame == other.frame && info < other.info);
        }
        bool operator==(const Pair& other) const noexcept {
            return frame == other.frame && info == other.info;
        }
    };
    struct Table {
        Word indirect, items, stride, count;
    };
    std::vector<Word> roots_[unsigned(Edge::Pattern) + 1];
    std::vector<Pair> pairs_;
    Hash generation_{};
    const char* fail_{};
    // One synchronous loader walk alternates between frame arrays, info
    // blocks and command lists. Never retain page observations across builds.
    struct Region {
        Word first, last;
    } regions_[8]{};
    unsigned regionCount_{}, nextRegion_{};

    bool readable(Word address, Word length) noexcept {
        if (address < 0x10000 || !length || length > UINT32_MAX - address) {
            return false;
        }
        const Word end = address + length;
        Word cur = address;
        constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                    PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                    PAGE_EXECUTE_WRITECOPY;
        for (unsigned step = 0; cur < end && step < 16; ++step) {
            bool cached = false;
            for (unsigned r = 0; r < regionCount_; ++r) {
                const auto& region = regions_[r];
                if (cur >= region.first && cur < region.last) {
                    if (end <= region.last) {
                        return true;
                    }
                    cur = region.last;
                    cached = true;
                    break;
                }
            }
            if (cached) {
                continue;
            }
            MEMORY_BASIC_INFORMATION m{};
            if (!VirtualQuery(reinterpret_cast<void*>(static_cast<std::uintptr_t>(cur)), &m,
                              sizeof m) ||
                m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) || !(m.Protect & kReadable) ||
                !m.RegionSize) {
                return false;
            }
            const Word first = static_cast<Word>(reinterpret_cast<std::uintptr_t>(m.BaseAddress));
            const Word last = m.RegionSize > UINT32_MAX - first
                                  ? UINT32_MAX
                                  : first + static_cast<Word>(m.RegionSize);
            if (cur < first || last <= cur) {
                return false;
            }
            regions_[nextRegion_++ % unsigned(std::size(regions_))] = {first, last};
            if (regionCount_ < unsigned(std::size(regions_))) {
                ++regionCount_;
            }
            if (end <= last) {
                return true;
            }
            cur = last;
        }
        return cur >= end;
    }
    static Word field(Word p, Word offset = 0) noexcept {
        return mbaa::load<Word>(reinterpret_cast<const Byte*>(p), offset);
    }
    template <class Visit>
    bool walk(Word address, Word width, Word limit, Visit visit) {
        if (!readable(address, sizeof(Table))) {
            return false;
        }
        const auto table = mbaa::load<Table>(reinterpret_cast<void*>(address));
        if (!table.count) {
            return true;
        }
        const Word stride = table.indirect ? 4 : table.stride;
        if (table.count > limit || stride > 0x10000 || (!table.indirect && stride < width) ||
            !readable(table.items, table.count * stride)) {
            return false;
        }
        if (table.indirect) {
            for (Word i = 0; i < table.count; ++i) {
                const Word item = field(table.items, i * 4);
                if (item && (!readable(item, width) || !visit(item, 0u))) {
                    return false;
                }
            }
        } else {
            for (Word i = 0; i < table.count; ++i) {
                if (!visit(table.items + i * stride, stride)) {
                    return false;
                }
            }
        }
        return true;
    }
    bool addFrame(Word frame, Word stride) {
        if (pairs_.size() >= 524288) {
            return false;
        }
        const Word info = field(frame, 0x38);
        const Word cache = field(frame, 0x3c);
        // 0B68D9..0B6943 consumes info[0x12]. A sparse unused frame
        // without info is not eligible as a live frame or a trail root.
        if ((info && !readable(info, 0x13)) || (cache && !readable(cache, 4))) {
            return false;
        }
        // 0B6C4A..0B6C5D indexes the +50 vector only for nonzero +43.
        const auto entries = *reinterpret_cast<const Byte*>(frame + 0x43);
        if (entries && ((stride ? stride < 0x54u : !readable(frame, 0x54)) ||
                        !readable(field(frame, 0x50), entries * 4u))) {
            return false;
        }
        // EF6/253 writes a result pulse before the round hook. Reject the
        // entire bank before speculation if a replacement script contains it.
        const auto count = *reinterpret_cast<const Byte*>(frame + 0x41);
        const auto commands = field(frame, 0x48);
        if (count && !readable(commands, count * 4u)) {
            return false;
        }
        for (Word i = 0; i < count; ++i) {
            const Word command = field(commands, 4 * i);
            if (!command) {
                continue; // MBAA.exe 0C630C skips sparse NULL slots in EF command arrays.
            }
            if (!readable(command, 8) || (field(command) == 6 && field(command, 4) == 253)) {
                return false;
            }
        }
        if (!info) {
            return true;
        }
        roots_[unsigned(Edge::Frame)].push_back(frame);
        if (cache) {
            roots_[unsigned(Edge::FrameCache)].push_back(cache);
        }
        pairs_.push_back({frame, info});
        return true;
    }
    bool addTable(Word ref) {
        auto& known = roots_[unsigned(Edge::PatternTable)];
        if (std::find(known.begin(), known.end(), ref) != known.end()) {
            return true;
        }
        if (!readable(ref, 4) || !readable(field(ref), 8)) {
            return false;
        }
        known.push_back(ref);
        return walk(field(field(ref), 4), 0x38, 8192, [&](Word pattern, Word) {
            const auto frames = field(pattern, 0x34);
            if (!frames) {
                return true; // Sparse pattern, never a live snapshot root.
            }
            if (!walk(frames, 0x4c, 16384,
                      [&](Word frame, Word stride) { return addFrame(frame, stride); })) {
                return false;
            }
            roots_[unsigned(Edge::Pattern)].push_back(pattern);
            return true;
        });
    }

    static void clearBinding(Binding& b) noexcept {
        b.context = nullptr;
        b.owns = nullptr;
        b.trailId = nullptr;
    }
    Word findTrailId(Word frame, Word info) const noexcept {
        const Pair pair{frame, info};
        const auto pos = std::lower_bound(pairs_.begin(), pairs_.end(), pair);
        return pos != pairs_.end() && *pos == pair ? Word(pos - pairs_.begin() + 1) : 0;
    }

public:
    struct FighterRoot {
        Word table, commands;
        Byte cid;
        static FighterRoot read(const Byte* slot) noexcept {
            return {readWord(slot + 4 + 0x32C), readWord(slot + 0x33C), slot[5]};
        }
    };
    const char* lastFail() const noexcept {
        return fail_ ? fail_ : "pinned_object_registry";
    }
    bool build(Binding& b, const FighterRoot (&loaded)[4]) noexcept try {
        auto fail = [&](const char* reason) noexcept {
            generation_ = 0;
            clearBinding(b);
            fail_ = reason;
            return false;
        };
        generation_ = 0;
        fail_ = nullptr;
        clearBinding(b);
        regionCount_ = 0;
        nextRegion_ = 0;
        pairs_.clear();
        for (auto& items : roots_) {
            items.clear();
        }
        if (!b.image.view().valid() || !b.resources) {
            return fail("pinned_object_registry:header");
        }
        const auto* p = b.image.data;
        const auto chars = readWord(p + 0x1C5144);
        const auto stage = readWord(p + 0x3B6228);
        if (!readable(chars, 16) || stage >= 99 || !readWord(p + 0x3B6230 + 4 * stage)) {
            return fail("pinned_object_registry:header");
        }
        for (Word i = 0; i < 4; ++i) {
            const auto* slot = p + bridge::fighters + i * bridge::fighterStride;
            if (!*slot) {
                continue;
            }
            const auto root = FighterRoot::read(slot);
            if (root.cid >= field(chars, 12) || root.cid != loaded[i].cid ||
                root.commands != loaded[i].commands || root.table != loaded[i].table ||
                !readable(root.commands, 0x30)) {
                return fail("pinned_object_registry:fighter_root");
            }
            if (!addTable(root.table)) {
                return fail("pinned_object_registry:fighter_table");
            }
            roots_[unsigned(Edge::Commands)].push_back(root.commands);
        }
        // Stock shared effect bank is a separate loader-owned reference.
        const Word effects = readWord(p + 0x1c9fc8);
        if (effects && !addTable(effects)) {
            return fail("pinned_object_registry:effects_table");
        }
        if (pairs_.empty()) {
            return fail("pinned_object_registry:empty");
        }
        for (auto& list : roots_) {
            std::sort(list.begin(), list.end());
            list.erase(std::unique(list.begin(), list.end()), list.end());
        }
        std::sort(pairs_.begin(), pairs_.end());
        pairs_.erase(std::unique(pairs_.begin(), pairs_.end()), pairs_.end());
        generation_ = b.resources;
        b.context = this;
        b.owns = [](void* owner, Hash gen, Edge edge, Word address) noexcept {
            auto& self = *static_cast<PinnedObjects*>(owner);
            if (!gen || gen != self.generation_ || unsigned(edge) >= std::size(self.roots_)) {
                return false;
            }
            const auto& values = self.roots_[unsigned(edge)];
            return std::binary_search(values.begin(), values.end(), address);
        };
        b.trailId = [](void* owner, Hash gen, Word frame, Word info) noexcept -> Word {
            auto& self = *static_cast<PinnedObjects*>(owner);
            return gen && gen == self.generation_ ? self.findTrailId(frame, info) : 0;
        };
        if (!state_detail::edges(b, p + bridge::fighters, p + kSmall, p + kLarge)) {
            return fail("pinned_object_registry:edges");
        }
        for (Word i = 0; i < 480; ++i) {
            const auto* pair = p + 0x1c0828 + i * 32;
            const auto frame = readWord(pair), info = readWord(pair + 4);
            if ((frame || info) && !findTrailId(frame, info)) {
                return fail("pinned_object_registry:trails");
            }
        }
        return true;
    } catch (...) {
        generation_ = 0;
        clearBinding(b);
        fail_ = "pinned_object_registry:exception";
        return false;
    }
};
} // namespace netplay::rollback
