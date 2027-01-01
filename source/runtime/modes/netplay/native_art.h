#pragma once
// Stock PAC atlas decoding, synthesized team header trims, and GPU texture cache
// for Custom Online lobby and native CSS overlays.
#include "../../ui/menu_skin.h"
#include "steam_avatar.h"

namespace netplay::art {
using Bitmap = special::gallery::Bitmap;
using Image = steam::Image;
enum Sheet : unsigned {
    Room,
    Menu,
    Window,
    Glow,
    Pointer,
    Rule,
    Net,
    Ranking,
    Cursor,
    Info,
    Buttons,
    Streak,
    Line,
    Crimson,
    Cobalt
};
struct UV {
    int u, v, w, h;
};
inline constexpr UV ok{44, 168, 44, 26}, wait{0, 168, 44, 26}, antenna{88, 168, 44, 26};
inline constexpr UV crest{452, 70, 22, 26}, arrow{224, 0, 32, 32}, body{0, 10, 512, 108};
inline constexpr UV cardTop{0, 354, 264, 42}, cardMid{0, 396, 264, 14}, cardEnd{0, 410, 264, 6};
inline constexpr UV cpu[2] = {{384, 160, 48, 32}, {464, 128, 48, 32}};
inline constexpr unsigned sideBar(unsigned side) noexcept {
    return Crimson + (side & 1u);
}
inline std::string path(unsigned key) {
    static constexpr const char* paths[] = {
        "grp/net_vs_select/net_vs_BG.dds", "grp/MainMenu/Menu_BG.dds",
        "grp/system/menu_window00.png",    "grp/system/menu_sel.png",
        "grp/BgSelect/stsel_cursor00.dds", "grp/vsdemo_AA/vs_ber00.png",
        "grp/net_vs_select/net_vs_UI.png", "grp/net_vs_select/net_ranking01.png",
        "grp/c_sel_AA/csel_Cursor00.png",  "grp/replay/rep_info00.png",
        "grp/system/monitor.png",          "grp/win_AA/win_win01.dds",
        "grp/win_AA/win_win02.dds"};
    static_assert(std::size(paths) == Crimson);
    return key < Crimson ? std::string(paths[key]) : std::string{};
}
inline bool source(unsigned key, special::gallery::Bytes& bytes) {
    const auto logical = path(key);
    return !logical.empty() && stockpac::read(3, logical, bytes);
}
inline bool decode(unsigned key, Bitmap& out) {
    special::gallery::Bytes bytes;
    if (!source(key, bytes) || !special::gallery::decode(bytes, out)) {
        return false;
    }
    if (out.premultiplied) {
        mbaa::image::unpremultiply(out.pixels.data(), out.size() / 4,
                                   mbaa::image::ZeroAlpha::Clear);
        out.premultiplied = false;
    }
    return true;
}
// Recolour the stock stsel red fade and ranking blue band on the CPU once.
inline bool trim(unsigned key, const Bitmap& rank, const Bitmap& red, Bitmap& out) {
    if (key != Crimson && key != Cobalt) {
        return false;
    }
    const bool blue = key == Cobalt;
    constexpr int width = 320, height = 30;
    if (rank.width != 512 || rank.height != 512 || rank.size() < 512u * 512u * 4u ||
        red.width != 256 || red.height != 64 || red.size() < 256u * 64u * 4u ||
        !out.allocate(width, height)) {
        return false;
    }
    const auto read = [](const Bitmap& src, int x, int y) {
        return i18n::readUnaligned<DWORD>(src.pixels.data() + 4 * (y * src.width + x));
    };
    constexpr int last = width - 1;
    static constexpr size_t rowBytes = size_t(width) * 4u;
    const DWORD border = blue ? 0xffb4daff : 0xffffc5be;
    auto* dst = out.pixels.data();
    auto put = [dst](int row, int x, DWORD color) noexcept {
        std::memcpy(dst + size_t(row) * rowBytes + size_t(x) * 4u, &color, 4);
    };
    // Rows 0 & 29 are solid borders, row 1 has specular highlight (+33),
    // rows 2..9 share reflected highlight (+10), and rows 10..28 share base (+0).
    for (int x = 0; x <= last; ++x) {
        put(0, x, border);
        if (!x || x == last) {
            put(1, x, border);
            put(2, x, border);
            put(10, x, border);
            continue;
        }
        const int t = x * 255 / last;
        const unsigned hi = (read(rank, 8 + t * 241 / 255, 388) >> 8) & 255;
        const unsigned fade = read(red, t * 215 / 255, 16) >> 24;
        const unsigned power = (fade + 255 - t + hi) / 3;
        const unsigned r = blue ? 13 + power / 12 : 65 + power * 3 / 4;
        const unsigned g = blue ? 19 + power / 3 : 5 + power / 17;
        const unsigned b = blue ? 75 + power * 3 / 4 : 27 + power / 16;
        // Saturate before packing. The brightest red and blue highlights exceed 255.
        const auto pack = [r, g, b](unsigned light) noexcept -> DWORD {
            return 0xff000000 | ((std::min)(255u, r + light) << 16) |
                   ((std::min)(255u, g + light) << 8) | (std::min)(255u, b + light);
        };
        put(1, x, pack(33u));
        put(2, x, pack(10u));
        put(10, x, pack(0u));
    }
    for (int y = 3; y < height / 3; ++y) {
        std::memcpy(dst + size_t(y) * rowBytes, dst + 2u * rowBytes, rowBytes);
    }
    for (int y = height / 3 + 1; y < height - 1; ++y) {
        std::memcpy(dst + size_t(y) * rowBytes, dst + size_t(height / 3) * rowBytes, rowBytes);
    }
    std::memcpy(dst + size_t(height - 1) * rowBytes, dst, rowBytes);
    return true;
}
inline bool buildTrim(unsigned key, Bitmap& out) {
    Bitmap rank, red;
    return decode(Ranking, rank) && decode(Pointer, red) && trim(key, rank, red, out);
}
struct ArtImage : Image {
    uint64_t expires{};
    void clear() noexcept {
        pixels.Reset();
        native = {};
        handle = nullptr;
        expires = 0;
    }
};
class Bank {
    static constexpr unsigned kSheetCount = Cobalt + 1;
    ArtImage live_[kSheetCount]{};
    uint8_t state_[kSheetCount]{}; // 0 unloaded, 1 loaded, 2 decode failed
    unsigned activeCount_{};
    mbaa::DeviceView device_{};
    uint64_t serial_{};
    std::vector<expui::detail::Texture> retired_{};

    void clearCache(bool defer) noexcept {
        if (activeCount_) {
            unsigned remaining = 0;
            for (unsigned i = 0; i < kSheetCount; ++i) {
                if (state_[i]) {
                    if (defer && live_[i].pixels) {
                        try {
                            retired_.push_back(std::move(live_[i].pixels));
                        } catch (...) {
                            // Keep the queued texture alive in live_ until presented() or lost().
                            live_[i].expires = 0;
                            ++remaining;
                            continue;
                        }
                    }
                    live_[i].clear();
                    state_[i] = 0;
                }
            }
            activeCount_ = remaining;
        }
        if (!defer) {
            device_ = {};
        }
        serial_ = 0;
    }

public:
    steam::Avatars avatars;
    void begin(const steam::Api* api) noexcept {
        const mbaa::DeviceView& frame = expui::detail::frame;
        if (!device_.matches(frame)) {
            lost();
            device_ = frame;
        }
        avatars.bind(api);
    }
    ArtImage* find(unsigned key) {
        if (!expui::detail::frame.dev || key >= kSheetCount) {
            return nullptr;
        }
        auto& image = live_[key];
        const uint8_t st = state_[key];
        if (st == 1) {
            // Retain the shared atlases across wheel/colour transitions.
            image.expires = serial_ + 120u;
            return &image;
        }
        if (st == 2) {
            return nullptr;
        }
        image.expires = serial_ + 120u;
        Bitmap bmp;
        if ((key == Crimson || key == Cobalt) ? buildTrim(key, bmp) : decode(key, bmp)) {
            if (!image.upload(bmp.pixels.data(), bmp.width, bmp.height)) {
                image.clear();
                return nullptr;
            }
            state_[key] = 1;
            ++activeCount_;
            return &image;
        }
        state_[key] = 2;
        ++activeCount_;
        return nullptr;
    }
    void presented() noexcept {
        avatars.presented();
        retired_.clear();
        if (activeCount_) {
            for (unsigned i = 0; i < kSheetCount; ++i) {
                if (state_[i] && live_[i].expires <= serial_) {
                    live_[i].clear();
                    state_[i] = 0;
                    --activeCount_;
                }
            }
        }
        ++serial_;
    }
    void lost() noexcept {
        avatars.lost();
        retired_.clear();
        clearCache(false);
    }
    void leave() noexcept {
        avatars.leave();
        clearCache(true);
    }
};
} // namespace netplay::art
