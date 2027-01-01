#pragma once
// Drama CD & Radio timeline parser, ED-style caption layout, GDI+ compositor, and D3D9 presenter.

#include <d3d9.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../../../../vn_ingame/runtime/player_common.h"
#include "../../../../vn_ingame/third_party/json.hpp"
#include "../../contracts/locale.h"
#include "video.h"

#pragma comment(lib, "gdiplus.lib")

namespace drama {

// --- Constants & Data Types ---

constexpr unsigned Width = 640, Height = 480, VideoWidth = 854;
constexpr int NoStage = -1;
constexpr unsigned StageCount = 100;
// Ignore the 8 px tinted bleed outside each white rule in stock st_win00.
constexpr int EdWindowTop = 332, EdWindowCrop = 8, EdWindowHeight = 128;
constexpr int EdPortraitBase = 332;
constexpr int EdNameBase = 332;
constexpr int VideoNameGap = 4;
constexpr int EdTextLeft = 64, EdTextTop = 346;

struct Album {
    const char* menuPage;
    size_t first, count;
};

struct Chapter {
    const char* action;
    const wchar_t* file;
    size_t album;
    bool video = false;
};

struct Cue {
    unsigned begin, end, slot, columns;
    std::wstring speaker, portrait, nameplate, text;
    bool video = false, compact = false, english = false;
    unsigned asciiBatch = 2;
    Gdiplus::Bitmap* portraitBitmap = nullptr;
    Gdiplus::Bitmap* nameplateBitmap = nullptr;
};

struct Scene {
    unsigned begin;
    std::wstring picture;
    int stage;
    Gdiplus::Bitmap* backgroundBitmap = nullptr;
};

inline std::wstring decode(const std::string& raw) {
    return player_common::utf8ToWide(raw);
}

inline int localeIndex(std::string_view code) noexcept {
    for (size_t i = 0; i < std::size(i18n::locales); ++i) {
        if (code == i18n::locales[i]) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

inline bool key(const std::wstring& text) {
    return !text.empty() &&
           text.find_first_not_of(
               L"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") ==
               std::wstring::npos;
}

struct PlacedGlyph {
    int tile, x, y, width;
    bool compact = false;
};

// --- Timeline Loading & Span Indexing ---

struct Timeline {
    unsigned duration = 0;
    std::vector<Cue> cues;
    std::vector<Scene> scenes;

    struct Comment {
        unsigned start, end, y;
        bool fixed;
        std::wstring text;
        int width = 0;
        std::vector<PlacedGlyph> glyphs;
    };

    std::vector<Comment> comments;

    struct Span {
        unsigned begin;
        std::vector<size_t> visible, actors;
    };

    std::vector<Span> spans;

    // V2 clocks and actor IDs belong to common. Only text and layout come
    // from the selected locale. Never merge arbitrary fields over the clock.
    bool read(const std::filesystem::path& path, bool video, const std::filesystem::path& clock,
              const nlohmann::json& library, const std::string& trackId) {
        std::ifstream input(path, std::ios::binary);
        std::ifstream source(clock, std::ios::binary);
        if (!input || !source) {
            return false;
        }
        using Json = nlohmann::json;
        const auto number = [](const Json& value, unsigned limit, unsigned& result) {
            if (!value.is_number_unsigned() || value.get<uint64_t>() > limit) {
                return false;
            }
            result = value.get<unsigned>();
            return true;
        };
        const auto text = [](const Json& row, const char* field) {
            return decode(row.at(field).get_ref<const std::string&>());
        };
        Timeline next;
        try {
            const auto& locale = library.at("locale");
            const int langIdx =
                locale.is_string() ? localeIndex(locale.get_ref<const std::string&>()) : -1;
            const bool western =
                langIdx >= 0 && i18n::isWesternLang(static_cast<i18n::AppLang>(langIdx));
            const auto local = Json::parse(input);
            const auto data = Json::parse(source);
            const auto& clockCues = data.at("cues");
            const auto& localCues = local.at("cues");
            if (local.at("locale") != locale || data.at("id") != trackId ||
                local.at("id") != trackId || !localCues.is_array() || !clockCues.is_array() ||
                localCues.size() != clockCues.size() || video != data.contains("comments") ||
                video != local.contains("comments")) {
                return false;
            }
            if (!number(data.at("duration_ms"), 3600000, next.duration) || !next.duration ||
                !data.at("scenes").is_array()) {
                return false;
            }
            const auto& scenesJson = data.at("scenes");
            next.scenes.reserve(scenesJson.size());
            for (const auto& row : scenesJson) {
                unsigned begin = 0, stage = 0;
                auto picture = text(row, "background");
                if (!number(row.at("start_ms"), next.duration - 1, begin) || !key(picture) ||
                    (next.scenes.empty() ? begin != 0 : begin <= next.scenes.back().begin)) {
                    return false;
                }
                int id = NoStage;
                if (auto st = row.find("stage"); st != row.end()) {
                    if (!number(*st, StageCount - 1, stage)) {
                        return false;
                    }
                    id = static_cast<int>(stage);
                }
                next.scenes.push_back({begin, std::move(picture), id});
            }
            if (video) {
                const auto& clockComments = data.at("comments");
                const auto& localComments = local.at("comments");
                if (!localComments.is_array() || !clockComments.is_array() ||
                    localComments.size() != clockComments.size() || clockComments.size() > 32) {
                    return false;
                }
                next.comments.reserve(clockComments.size());
                for (size_t i = 0; i < clockComments.size(); ++i) {
                    const auto& row = clockComments[i];
                    Comment note{};
                    note.text = text(localComments[i], "text");
                    note.fixed = row.value("fixed", false);
                    if (!number(row.at("start_ms"), next.duration, note.start) ||
                        !number(row.at("end_ms"), next.duration, note.end) ||
                        note.start >= note.end || !number(row.at("y"), 270, note.y) ||
                        note.text.empty() || note.text.size() > 100 ||
                        note.text.find(L'\0') != std::wstring::npos) {
                        return false;
                    }
                    next.comments.push_back(std::move(note));
                }
            }
            const auto& speakers = library.at("speakers");
            next.cues.reserve(clockCues.size());
            for (size_t i = 0; i < clockCues.size(); ++i) {
                const auto& row = clockCues[i];
                const auto& caption = localCues[i];
                Cue cue{};
                cue.video = video;
                cue.english = western;
                if (!number(row.at("start_ms"), next.duration, cue.begin) ||
                    !number(row.at("end_ms"), next.duration, cue.end) || cue.begin >= cue.end ||
                    (!next.cues.empty() && cue.begin < next.cues.back().begin)) {
                    return false;
                }
                const auto& role = row.at("nameplate").get_ref<const std::string&>();
                cue.speaker = text(speakers.at(role), "name");
                cue.portrait = text(row, "portrait");
                cue.nameplate = decode(role);
                cue.text = text(caption, "text");
                cue.compact = caption.value("compact", false);
                if (const auto batch = caption.find("ascii_batch"); batch != caption.end()) {
                    if (!number(*batch, 3, cue.asciiBatch) || cue.asciiBatch < 2) {
                        return false;
                    }
                }
                if (!number(caption.at("columns"), video ? 2 : 3, cue.columns) || !cue.columns ||
                    !number(caption.at("slot"), cue.columns - 1, cue.slot) || cue.speaker.empty() ||
                    cue.speaker.find(L'\0') != std::wstring::npos ||
                    (!cue.portrait.empty() && !key(cue.portrait)) || !key(cue.nameplate) ||
                    cue.text.find(L'\0') != std::wstring::npos || cue.text.size() > 100 ||
                    (cue.text.empty() && cue.portrait.empty())) {
                    return false;
                }
                next.cues.push_back(std::move(cue));
            }
        } catch (const Json::exception&) {
            return false;
        }
        if (next.cues.empty() || next.scenes.empty() || !next.index()) {
            return false;
        }
        *this = std::move(next);
        return true;
    }

    const Scene& sceneAt(unsigned ms) const {
        static const Scene empty{0, {}, NoStage};
        if (scenes.empty()) {
            return empty;
        }
        const auto next = std::upper_bound(scenes.begin(), scenes.end(), ms,
                                           [](unsigned time, const auto& scene) {
                                               return time < scene.begin;
                                           });
        return next == scenes.begin() ? scenes.front() : *std::prev(next);
    }

    const Span& spanAt(unsigned ms) const {
        static const Span empty{};
        if (spans.empty()) {
            return empty;
        }
        const auto next =
            std::upper_bound(spans.begin(), spans.end(), ms, [](unsigned time, const Span& span) {
                return time < span.begin;
            });
        return next == spans.begin() ? spans.front() : *std::prev(next);
    }

    bool sameCast(const std::vector<size_t>& a, const std::vector<size_t>& b) const {
        if (a.size() != b.size()) {
            return false;
        }
        for (size_t i = 0; i < a.size(); ++i) {
            const auto& x = cues[a[i]];
            const auto& y = cues[b[i]];
            if (x.nameplate != y.nameplate || x.portrait != y.portrait || x.slot != y.slot ||
                (x.slot && x.columns != y.columns)) {
                return false;
            }
        }
        return true;
    }

  private:
    // Compile the visual transitions once. A short breath need not blank the
    // screen, but never advance dialogue, cross a scene, or hold a silent reaction.
    bool index() {
        constexpr unsigned breath = 250;
        std::vector<unsigned> changes{0};
        changes.reserve(1 + cues.size() * 2);
        for (const auto& cue : cues) {
            changes.push_back(cue.begin);
            changes.push_back(cue.end);
        }
        std::sort(changes.begin(), changes.end());
        changes.erase(std::unique(changes.begin(), changes.end()), changes.end());
        spans.reserve(changes.size());
        size_t next = 0;
        for (unsigned ms : changes) {
            std::vector<size_t> visible;
            if (!spans.empty()) {
                for (size_t id : spans.back().visible) {
                    if (ms < cues[id].end) {
                        visible.push_back(id);
                    }
                }
            }
            while (next < cues.size() && cues[next].begin == ms) {
                const auto& cue = cues[next];
                for (size_t id : visible) {
                    const auto& other = cues[id];
                    if (cue.columns != other.columns || cue.slot == other.slot ||
                        cue.speaker == other.speaker) {
                        return false;
                    }
                }
                visible.push_back(next++);
            }
            if (visible.empty() && !spans.empty() && next < cues.size() &&
                cues[next].begin - ms <= breath && !cues[next].text.empty()) {
                const auto start = sceneAt(cues[next].begin).begin;
                const auto& previous = spans.back().visible;
                if (!previous.empty() &&
                    std::all_of(previous.begin(), previous.end(), [&](size_t id) {
                        return !cues[id].text.empty() && cues[id].begin >= start;
                    })) {
                    continue;
                }
            }
            // An actor holds the last expression between consecutive lines.
            // Only the words expire. Never carry a portrait into a new scene,
            // a different speaking turn, or a lane taken by a second actor.
            auto actors = visible;
            if (!spans.empty() && next < cues.size() && cues[next].begin > ms &&
                !cues[next].text.empty()) {
                const auto scene = sceneAt(cues[next].begin).begin;
                for (auto id : spans.back().actors) {
                    const auto& last = cues[id];
                    if (last.end > ms || last.begin < scene || last.portrait.empty() ||
                        last.nameplate != cues[next].nameplate) {
                        continue;
                    }
                    if (std::none_of(actors.begin(), actors.end(), [&](size_t other) {
                            return cues[other].slot == last.slot ||
                                   cues[other].columns != last.columns;
                        })) {
                        actors.push_back(id);
                    }
                }
            }
            spans.push_back({ms, std::move(visible), std::move(actors)});
        }
        return true;
    }
};

// --- ED Layout & Reveal Helpers ---

inline unsigned edAlpha(unsigned tick) {
    return (std::min)(tick, 30u) * 255 / 30;
}

inline unsigned edMarker(unsigned tick) {
    return (tick >> 3) % 3;
}

inline unsigned edSteps(unsigned tick, bool fast = false) {
    return fast ? static_cast<unsigned>(static_cast<uint64_t>(tick) * 2u / 3u) : tick / 3u;
}

inline int edWidth(wchar_t ch) {
    if (ch < 128) {
        return 10;
    }
    constexpr std::wstring_view compact = L"。，、！？）》」”（《「“";
    return compact.find(ch) == std::wstring_view::npos ? 20 : 12;
}

inline int portraitX(const Cue& cue) {
    return cue.columns == 1 ? 120 : 120 + 448 * int(cue.slot) / int(cue.columns - 1);
}

inline int plateX(const Cue& cue) {
    return cue.columns == 1 ? 184 : 184 + 320 * int(cue.slot) / int(cue.columns - 1);
}

inline int captionX(const Cue& cue) {
    // The English and Russian layouts reserve 24 px after the last glyph for the
    // cursor. Keep the same left edge for solo and paired speech.
    if (cue.english) {
        if (cue.video) {
            return 40 + 400 * int(cue.slot);
        }
        if (cue.columns != 3) {
            return 24 + 312 * int(cue.slot);
        }
    }
    if (cue.video) {
        return 144 + int(VideoWidth / 2) * int(cue.slot);
    }
    return cue.columns == 3 ? 10 + 210 * int(cue.slot) : EdTextLeft + 280 * int(cue.slot);
}

struct EdPen {
    int x, y;
    bool finished;
};

// Layout the entire utterance once at build time. During playback keep a
// speaker in the same lane even if another speaker enters or leaves mid-word.
template <typename WidthFn, typename Paint>
EdPen edText(const Cue& cue, unsigned cells, WidthFn widthOf, bool singleStep, Paint paint) {
    const int left = captionX(cue);
    int x = left, y = EdTextTop;
    size_t i = 0;
    while (i < cue.text.size() && cells) {
        --cells;
        const wchar_t ch = cue.text[i++];
        if (ch == L'\n') {
            x = left;
            y += 36;
            continue;
        }
        const auto put = [&](wchar_t c) {
            const int base = widthOf(c);
            const int width = cue.compact ? (std::min)(18, base) : base;
            if (c != L' ') {
                paint(c, x, y, width, cue.compact && base > 18);
            }
            x += width;
        };
        put(ch);
        if (!singleStep && ch < 128) {
            for (unsigned j = 1; j < cue.asciiBatch && i < cue.text.size() && cue.text[i] < 128 &&
                                 cue.text[i] != L'\n';
                 ++j) {
                put(cue.text[i++]);
            }
        }
    }
    return {x, y, i == cue.text.size()};
}

// --- Presentation: Lifecycle & Asset Loading ---

class Presentation {
    enum class Refresh { None, Cursor, Text, Full };

  public:
    // Both roots point at their respective drama directories.
    bool open(const std::filesystem::path& commonRoot, const std::filesystem::path& localeRoot,
              std::string_view localeCode, const Chapter& chapter) {
        if (localeIndex(localeCode) < 0) {
            close();
            return false;
        }
        if (graphics_ && commonRoot == commonRoot_ && localeRoot == localeRoot_ &&
            localeCode == locale_) {
            closeChapter();
        } else {
            close();
        }
        if (load(commonRoot, localeRoot, localeCode, chapter)) {
            return true;
        }
        close();
        return false;
    }

    int glyphWidth(wchar_t ch) const {
        if (ch == L' ') {
            return spaceWidth_;
        }
        if (!widths_.empty()) {
            if (auto it = widths_.find(ch); it != widths_.end()) {
                return it->second;
            }
        }
        return edWidth(ch);
    }

  private:
    bool loadLibrary(const std::filesystem::path& root) {
        std::ifstream catalog(root / L"library.json", std::ios::binary);
        if (!catalog) {
            return false;
        }
        library_ = nlohmann::json::parse(catalog, nullptr, false);
        if (library_.is_discarded()) {
            return false;
        }
        try {
            if (library_.at("version") != 3 || library_.at("locale") != locale_) {
                return false;
            }
            for (auto id : {"pause", "resume", "return_title", "confirm_return", "yes", "no",
                            "chapter", "radio", "menu", "select", "playback"}) {
                const auto value = decode(library_.at("ui").at(id).get_ref<const std::string&>());
                if (value.empty() || value.find(L'\0') != std::wstring::npos) {
                    return false;
                }
            }
        } catch (const nlohmann::json::exception&) {
            return false;
        }
        return true;
    }

    bool loadFont(const std::filesystem::path& root) {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&graphics_, &input, nullptr) != Gdiplus::Ok) {
            return false;
        }
        std::ifstream fontMap(root / L"ui/ed_font.json", std::ios::binary);
        if (!fontMap) {
            return false;
        }
        const auto keys = nlohmann::json::parse(fontMap, nullptr, false);
        const auto glyphPx = [](const nlohmann::json& value, int& result) {
            if (!value.is_number_unsigned()) {
                return false;
            }
            const auto px = value.get<uint64_t>();
            if (px < 1 || px > 20) {
                return false;
            }
            result = static_cast<int>(px);
            return true;
        };
        std::wstring letters;
        const nlohmann::json* widthArray = nullptr;
        if (keys.is_string()) {
            letters = decode(keys.get_ref<const std::string&>());
        } else if (keys.is_object()) {
            try {
                letters = decode(keys.at("glyphs").get_ref<const std::string&>());
                widthArray = &keys.at("widths");
                int space = 0;
                if (!widthArray->is_array() || widthArray->size() != letters.size() ||
                    !glyphPx(keys.at("space"), space)) {
                    return false;
                }
                const auto& pace = keys.at("pace").get_ref<const std::string&>();
                if (pace != "normal" && pace != "fast") {
                    return false;
                }
                spaceWidth_ = space;
                fastReveal_ = pace == "fast";
                singleStep_ = true;
            } catch (const nlohmann::json::exception&) {
                return false;
            }
        } else {
            return false;
        }
        auto* sheet = picture(L"ui", L"ed_font");
        cursorBitmap_ = picture(L"ui", L"ed_cursor");
        windowBitmap_ = picture(L"ui", L"st_win00");
        if (!sheet || sheet->GetWidth() != 32 * 20 || letters.empty() ||
            sheet->GetHeight() != (letters.size() + 31) / 32 * 24 || !cursorBitmap_ ||
            !windowBitmap_) {
            return false;
        }
        if (!cacheInk(sheet)) {
            return false;
        }
        glyphs_.reserve(letters.size());
        if (widthArray) {
            widths_.reserve(letters.size());
        }
        try {
            for (size_t i = 0; i < letters.size(); ++i) {
                if (!glyphs_.emplace(letters[i], static_cast<int>(i)).second) {
                    return false;
                }
                if (widthArray) {
                    int w = 0;
                    if (!glyphPx(widthArray->at(i), w)) {
                        return false;
                    }
                    widths_[letters[i]] = w;
                }
            }
        } catch (const nlohmann::json::exception&) {
            return false;
        }
        return true;
    }

    bool load(const std::filesystem::path& common, const std::filesystem::path& root,
              std::string_view code, const Chapter& chapter) {
        Timeline timeline;
        const auto relative = std::filesystem::path(L"chapters") / chapter.file;
        auto file = root / relative;
        file += L".json";
        auto audio = common / relative;
        audio += L".ogg";
        commonRoot_ = common;
        localeRoot_ = root;
        locale_ = code;
        std::ifstream sound(audio, std::ios::binary);
        if (!sound || (!graphics_ && !loadLibrary(root))) {
            return false;
        }
        auto clock = common / relative;
        clock += L".json";
        if (!timeline.read(file, chapter.video, clock, library_,
                           std::filesystem::path(chapter.file).generic_u8string())) {
            return false;
        }
        if (!graphics_ && !loadFont(root)) {
            return false;
        }
        if (!chapter.video) {
            for (auto& scene : timeline.scenes) {
                scene.backgroundBitmap = picture(L"backgrounds", scene.picture);
                if (!scene.backgroundBitmap) {
                    return false;
                }
            }
        }
        size_t maxGlyphs = 0;
        for (auto& cue : timeline.cues) {
            maxGlyphs = (std::max)(maxGlyphs, cue.text.size());
            cue.nameplateBitmap = picture(L"nameplates", cue.nameplate);
            if (!cue.nameplateBitmap) {
                return false;
            }
            if (!cue.portrait.empty()) {
                cue.portraitBitmap = picture(L"portraits", cue.portrait);
                if (!cue.portraitBitmap) {
                    return false;
                }
            }
            for (auto c : cue.text) {
                if (c != L'\n' && c != L' ' && !glyphs_.count(c)) {
                    return false;
                }
            }
        }
        // Reserve before locking D3D textures. Each reveal reuses the same scratch space.
        layout_.reserve(maxGlyphs);
        for (auto& note : timeline.comments) {
            note.glyphs.reserve(note.text.size());
            for (auto c : note.text) {
                const int width = glyphWidth(c);
                if (c != L' ') {
                    const auto tile = glyphs_.find(c);
                    if (tile == glyphs_.end()) {
                        return false;
                    }
                    note.glyphs.push_back({tile->second, 3 + note.width, 4, width});
                }
                note.width += width;
            }
            note.width += 6;
            if (note.width > 1024) {
                return false;
            }
        }
        if (chapter.video && !video_.openChapter(common, chapter.file)) {
            return false;
        }
        timeline_ = std::move(timeline);
        display(0, 0);
        return true;
    }

  public:
    void releaseTexture() {
        video_.releaseTexture();
        comments_.Reset();
        texture_.Reset();
        device_ = nullptr;
        refresh_ = Refresh::Full;
    }

  private:
    void closeChapter() {
        releaseTexture();
        video_.close();
        window_.clear();
        cursorCount_ = frame_ = videoMs_ = 0;
        cells_ = {};
        laneIds_ = {};
        cursors_ = {};
        pictures_.clear();
        plateLeft_.clear();
        timeline_ = {};
        actors_ = active_ = nullptr;
        scene_ = nullptr;
        nativeBackdrop_ = false;
    }

  public:
    void close() {
        closeChapter();
        glyphs_.clear();
        widths_.clear();
        spaceWidth_ = 10;
        fastReveal_ = false;
        singleStep_ = false;
        library_ = nullptr;
        locale_.clear();
        commonRoot_.clear();
        localeRoot_.clear();
        uiPictures_.clear();
        cursorBitmap_ = windowBitmap_ = nullptr;
        ink_.clear();
        if (graphics_) {
            Gdiplus::GdiplusShutdown(graphics_);
        }
        graphics_ = 0;
    }

    ~Presentation() {
        close();
    }

    // --- Presentation: Playback Clock & D3D9 Draw ---

    unsigned duration() const {
        return timeline_.duration;
    }

    int stage() const {
        return scene_ ? scene_->stage : NoStage;
    }

    // Only the menu logic tick advances the live ED clock. Repeated Presents,
    // DirectSound cursor jitter and resuming after a long pause add no cells.
    void advance(unsigned ms) {
        display(ms, frame_ + 1);
    }

    // 0x515A66 steps once per story update. 0x517440 advances all active
    // slots together every third step, including a newly activated slot.
  private:
    void display(unsigned ms, unsigned frame) {
        if (!duration()) {
            return;
        }
        ms = (std::min)(ms, duration());
        videoMs_ = ms;
        const auto& span = timeline_.spanAt(ms);
        const auto& scene = timeline_.sceneAt(ms);
        const bool emptyVideo = video_ && span.actors.empty() && actors_ && actors_->empty();
        if (&scene != scene_ || (!emptyVideo && edAlpha(frame) != edAlpha(frame_)) ||
            (!actors_ || (&span.actors != actors_ && !timeline_.sameCast(*actors_, span.actors)))) {
            refresh_ = Refresh::Full;
        } else if (&span.visible != active_ && refresh_ < Refresh::Text) {
            refresh_ = Refresh::Text;
        } else if (cursorCount_ && edMarker(frame) != edMarker(frame_) &&
                   refresh_ < Refresh::Cursor) {
            refresh_ = Refresh::Cursor;
        }
        std::array<unsigned, 3> cells{};
        std::array<size_t, 3> laneIds{};
        const unsigned step =
            frame ? edSteps(frame, fastReveal_) - edSteps(frame - 1, fastReveal_) : 0u;
        for (auto id : span.visible) {
            const auto& cue = timeline_.cues[id];
            const auto lane = cue.slot;
            laneIds[lane] = id + 1; // zero denotes an empty lane
            const bool continuing = active_ && laneIds_[lane] == laneIds[lane];
            cells[lane] = (continuing ? cells_[lane] : 0u) + step;
            if (cells_[lane] != cells[lane] && refresh_ < Refresh::Text &&
                (std::min)(cells_[lane], cells[lane]) < cue.text.size()) {
                refresh_ = Refresh::Text;
            }
        }
        cells_ = cells;
        laneIds_ = laneIds;
        frame_ = frame;
        scene_ = &scene;
        active_ = &span.visible;
        actors_ = &span.actors;
    }

    bool prepareTexture(IDirect3DDevice9* device, int submittedStage = NoStage) {
        if (!device || !scene_) {
            return false;
        }
        const bool nativeBackdrop = video_ || (stage() != NoStage && submittedStage == stage());
        if (nativeBackdrop_ != nativeBackdrop) {
            nativeBackdrop_ = nativeBackdrop;
            refresh_ = Refresh::Full;
        }
        if (device != device_) {
            releaseTexture();
            device_ = device;
        }
        return refresh_ == Refresh::None || upload(device);
    }

  public:
    IDirect3DTexture9* pausedTexture(IDirect3DDevice9* device, int submittedStage = NoStage) {
        if (!prepareTexture(device, submittedStage)) {
            return nullptr;
        }
        if (video_ && !video_.prepare(device, videoMs_)) {
            return nullptr;
        }
        return texture_.Get();
    }

    const Video& video() const {
        return video_;
    }

    int canvasWidth() const {
        return video_ ? VideoWidth : Width;
    }

    bool draw(IDirect3DDevice9* device, int submittedStage = NoStage, bool paused = false) {
        if (!prepareTexture(device, submittedStage)) {
            return false;
        }

        if (video_ &&
            (!video_.prepare(device, videoMs_) || (!paused && !prepareComments(device)))) {
            return false;
        }
        D3DVIEWPORT9 view{};
        if (video_) {
            Microsoft::WRL::ComPtr<IDirect3DSurface9> target;
            D3DSURFACE_DESC desc{};
            if (FAILED(device->GetRenderTarget(0, &target)) || !target ||
                FAILED(target->GetDesc(&desc)) || !desc.Width || !desc.Height) {
                return false;
            }
            view = {0, 0, desc.Width, desc.Height, 0.f, 1.f};
        } else if (FAILED(device->GetViewport(&view)) || !view.Width || !view.Height) {
            return false;
        }
        player_common::D3D9StateBlockGuard backup(device);
        if (!backup) {
            return false;
        }
        bool drawn = false;
        if (SUCCEEDED(device->BeginScene())) {
            if (video_) {
                device->SetViewport(&view);
            }
            const float filmWidth = video_ ? Height * (16.f / 9.f) : float(Width);
            const float scale =
                (paused && video_)
                    ? (std::min)(view.Width / float(Width), view.Height / float(Height))
                    : (std::min)(view.Width / filmWidth, view.Height / float(Height));
            const float x = view.X + (view.Width - Width * scale) / 2 - 0.5f;
            const float y = view.Y + (view.Height - Height * scale) / 2 - 0.5f;
            const float right = x + Width * scale, bottom = y + Height * scale;
            const float filmLeft = view.X + (view.Width - filmWidth * scale) / 2 - 0.5f;
            auto panel = [&](float left, float edge, float u, float v) {
                return player_common::drawTexturedQuad(device, left, y, edge, bottom, u, 0.0f, v,
                                                       1.0f);
            };
            player_common::begin2DPass(device, nativeBackdrop_, D3DTEXF_POINT);
            // CDs keep both host APM panels. The videos cover them with the
            // actual outer eighths of the recording, even under native pause.
            drawn = true;
            if (video_) {
                const float edge = filmLeft + filmWidth * scale;
                const LONG margin = (std::max)(LONG{0}, LONG(filmLeft + 1.f));
                const LONG bars = (std::max)(LONG{0}, LONG(y + 1.f));
                const LONG w = LONG(view.Width), h = LONG(view.Height);
                if (!paused) {
                    if (margin > 0 || bars > 0) {
                        device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff000000, 1, 0);
                    }
                } else if (margin > 0 || bars > 0) {
                    D3DRECT masks[4];
                    DWORD count = 0;
                    if (margin > 0) {
                        masks[count++] = {0, 0, margin, h};
                        masks[count++] = {w - margin, 0, w, h};
                    }
                    if (bars > 0) {
                        masks[count++] = {0, 0, w, bars};
                        masks[count++] = {0, h - bars, w, h};
                    }
                    device->Clear(count, masks, D3DCLEAR_TARGET, 0xff000000, 1, 0);
                }
                const float screenLeft = view.X - 0.5f;
                const float screenRight = view.X + float(view.Width) - 0.5f;
                const float l0 = (std::max)(filmLeft, screenLeft);
                const float r1 = (std::min)(edge, screenRight);
                const bool drawSides = !paused || (l0 < x && right < r1);
                if (drawSides) {
                    const float sideSpan = (std::max)(1.f, x - filmLeft);
                    const float leftFrac = (l0 - filmLeft) / sideSpan;
                    const float rightFrac = (edge - r1) / sideSpan;
                    device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                    device->SetTexture(0, video_.texture());
                    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                    drawn = paused ? panel(l0, x, 0.125f * leftFrac, .125f) &&
                                         panel(right, r1, .875f, 1.f - 0.125f * rightFrac)
                                   : panel(filmLeft, edge, 0, 1);
                    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
                    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
                    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                    device->SetTexture(0, texture_.Get());
                    // The native menu owns the centre while paused; the strips
                    // outside it still contain the edges of the wide subtitle band.
                    constexpr float inset = float((VideoWidth - Width) / 2) / VideoWidth;
                    drawn = drawn &&
                            (paused ? panel(l0, x, inset * leftFrac, inset) &&
                                          panel(right, r1, 1.f - inset, 1.f - inset * rightFrac)
                                    : panel(filmLeft, edge, 0, 1));
                }
            }
            if (!paused && !video_) {
                device->SetTexture(0, texture_.Get());
                drawn = drawn && panel(x, right, 0, 1);
            }
            if (comments_ && !paused) {
                // A separate row for the translation keeps the original pixels
                // intact. Slow the centre of the pass to leave time to read it.
                device->SetTexture(0, comments_.Get());
                device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                for (size_t i = 0; i < timeline_.comments.size(); ++i) {
                    const auto& note = timeline_.comments[i];
                    if (videoMs_ < note.start || videoMs_ >= note.end) {
                        continue;
                    }
                    const float phase =
                        2.f * (videoMs_ - note.start) / (note.end - note.start) - 1.f;
                    const float travel = .24f * phase + .76f * phase * phase * phase;
                    const float offset =
                        note.fixed
                            ? 12.f
                            : .5f * (filmWidth - note.width - (filmWidth + note.width) * travel);
                    const float a = (std::max)(0.f, offset);
                    const float b = (std::min)(filmWidth, offset + note.width);
                    if (a >= b) {
                        continue;
                    }
                    const float u = (a - offset) / 1024, v = (b - offset) / 1024;
                    const float t = float(i) / 32, f = t + 1.f / 32;
                    const float x1 = filmLeft + a * scale, x2 = filmLeft + b * scale;
                    const float y1 = y + note.y * scale, y2 = y1 + 32 * scale;
                    if (!player_common::drawTexturedQuad(device, x1, y1, x2, y2, u, t, v, f)) {
                        drawn = false;
                    }
                }
            }
            device->EndScene();
        }
        return drawn;
    }

  private:
    // --- Presentation: GDI+ Rasterization & Glyph Blitting ---

    Gdiplus::Bitmap* picture(const wchar_t* dir, const std::wstring& id) {
        if (id.empty()) {
            return nullptr;
        }
        const std::wstring_view dirView(dir);
        const bool isUi = dirView == L"ui";
        const bool localized = dirView == L"nameplates" || (isUi && id == L"ed_font");
        auto path = (localized ? localeRoot_ : commonRoot_) / dir / (id + L".png");
        auto& cache = isUi ? uiPictures_ : pictures_;
        auto [entry, fresh] = cache.try_emplace(std::move(path));
        if (fresh) {
            auto bitmap = std::make_unique<Gdiplus::Bitmap>(entry->first.c_str());
            if (bitmap->GetLastStatus() == Gdiplus::Ok) {
                entry->second = std::move(bitmap);
            }
        }
        return entry->second.get();
    }

    static void paintPortrait(Gdiplus::Graphics& canvas, Gdiplus::Bitmap& sprite, int center,
                              bool right) {
        using namespace Gdiplus;
        const auto width = static_cast<INT>(sprite.GetWidth());
        const auto height = static_cast<INT>(sprite.GetHeight());
        const auto x = center - width / 2;
        const auto y = EdPortraitBase - height;
        if (!right) {
            canvas.DrawImage(&sprite, x, y, width, height);
            return;
        }
        const Point flipped[] = {{x + width, y}, {x, y}, {x + width, y + height}};
        canvas.DrawImage(&sprite, flipped, 3, 0, 0, width, height, UnitPixel);
    }

    bool paintBase(Gdiplus::Graphics& canvas) {
        using namespace Gdiplus;
        if (canvas.Clear(Color(nativeBackdrop_ ? 0 : 255, 0, 0, 0)) != Ok) {
            return false;
        }
        if (video_ && actors_->empty()) {
            return true;
        }
        if (!nativeBackdrop_) {
            auto* backdrop = scene_->backgroundBitmap;
            if (!backdrop || canvas.DrawImage(backdrop, Rect(0, 0, Width, Height)) != Ok) {
                return false;
            }
        }

        // 0x514AC8 and 0x514D31: ED faces and nameplates are submitted
        // before the translucent mask, and share its y=332 upper rule.
        for (auto id : *actors_) {
            const auto& cue = timeline_.cues[id];
            if (auto* sprite = cue.portraitBitmap) {
                paintPortrait(canvas, *sprite, portraitX(cue), cue.slot * 2 >= cue.columns);
            }
        }
        const auto drawNameplates = [&](bool alignToCaption) {
            for (auto id : *actors_) {
                const auto& cue = timeline_.cues[id];
                auto* plate = cue.nameplateBitmap;
                if (!plate) {
                    return false;
                }
                const int w = static_cast<int>(plate->GetWidth()),
                          h = static_cast<int>(plate->GetHeight());
                int x = 0;
                int y = EdNameBase - h;
                if (alignToCaption) {
                    const int inset = plateInkLeft(*plate);
                    if (inset < 0) {
                        return false;
                    }
                    x = captionX(cue) - inset;
                    y -= VideoNameGap;
                } else {
                    x = plateX(cue) - w / 2;
                }
                canvas.DrawImage(plate, x, y, w, h);
            }
            return true;
        };
        if (!video_ && !drawNameplates(false)) {
            return false;
        }

        const unsigned alpha = edAlpha(frame_);
        const Rect windowRect(0, EdWindowTop, canvasWidth(), EdWindowHeight);
        if (alpha < 255) {
            ImageAttributes mask;
            if (!player_common::setAlphaAttributes(mask, alpha / 255.f) ||
                canvas.DrawImage(windowBitmap_, windowRect, 0, EdWindowCrop, 32, EdWindowHeight,
                                 UnitPixel, &mask) != Ok) {
                return false;
            }
        } else if (canvas.DrawImage(windowBitmap_, windowRect, 0, EdWindowCrop, 32, EdWindowHeight,
                                    UnitPixel) != Ok) {
            return false;
        }
        // A recording already contains its actors. Place each nameplate cleanly
        // above the dialogue box, ink-aligned to its caption lane so it stays
        // clear of the top rule, screen edges, simultaneous speaker, and pause crop.
        if (video_ && !drawNameplates(true)) {
            return false;
        }
        return canvas.GetLastStatus() == Ok;
    }

    int plateInkLeft(Gdiplus::Bitmap& plate) {
        if (auto it = plateLeft_.find(&plate); it != plateLeft_.end()) {
            return it->second;
        }
        const int w = static_cast<int>(plate.GetWidth());
        const int h = static_cast<int>(plate.GetHeight());
        int left = w;
        Gdiplus::BitmapData data{};
        const Gdiplus::Rect rect(0, 0, w, h);
        if (plate.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) !=
            Gdiplus::Ok) {
            return -1;
        }
        for (int y = 0; y < h; ++y) {
            const auto* row = static_cast<const BYTE*>(data.Scan0) + y * data.Stride;
            for (int x = 0; x < left; ++x) {
                if (row[x * 4 + 3] >= 32) {
                    left = x;
                    break;
                }
            }
        }
        if (plate.UnlockBits(&data) != Gdiplus::Ok) {
            return -1;
        }
        if (left >= w) {
            left = 0;
        }
        plateLeft_.emplace(&plate, left);
        return left;
    }

    // ed_font.png contains white glyphs with coverage in alpha. Reading
    // this large atlas through DrawImage for every layer of every visible
    // character stalls the game tick. Decode it only once per library.
    bool cacheInk(Gdiplus::Bitmap* sheet) {
        using namespace Gdiplus;
        const auto w = sheet->GetWidth(), h = sheet->GetHeight();
        std::vector<BYTE> ink(size_t(w) * h);
        BitmapData data{};
        const Rect rect(0, 0, w, h);
        if (sheet->LockBits(&rect, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok) {
            return false;
        }
        for (unsigned y = 0; y < h; ++y) {
            const auto* row = static_cast<const BYTE*>(data.Scan0) + ptrdiff_t(y) * data.Stride;
            for (unsigned x = 0; x < w; ++x) {
                ink[size_t(y) * w + x] = row[x * 4 + 3];
            }
        }
        if (sheet->UnlockBits(&data) != Ok) {
            return false;
        }
        ink_.swap(ink);
        return true;
    }

    // Source-over into straight ARGB. The backing window may be translucent
    // over a running native stage; treating it as opaque darkens thin strokes.
    void blitGlyph(BYTE* pixels, int pitch, int tile, int x, int y, int width, unsigned shade,
                   bool compact, int limit = Width, int height = EdWindowHeight) const {
        if (tile < 0 || x < 0 || y < 0 || x + width > limit || y + 24 > height) {
            return;
        }
        const auto* src =
            ink_.data() + (size_t(tile / 32) * 24 * 640 + size_t(tile % 32) * 20);
        auto* out = pixels + ptrdiff_t(y) * pitch + ptrdiff_t(4) * x;
        const BYTE shadeByte = static_cast<BYTE>(shade);
        for (int row = 0; row < 24; ++row) {
            const auto* srcRow = src + row * 640;
            auto* dst = out + row * pitch;
            for (int col = 0; col < width; ++col, dst += 4) {
                // Three simultaneous Japanese lines can require 18 px full cells.
                const int sample = compact ? (col * 19 + 8) / 17 : col;
                const unsigned a = srcRow[sample];
                if (!a) {
                    continue;
                }
                if (a == 255 || dst[3] == 0) {
                    dst[0] = shadeByte;
                    dst[1] = shadeByte;
                    dst[2] = shadeByte;
                    dst[3] = static_cast<BYTE>(a);
                    continue;
                }
                const unsigned back = (255 - a) * dst[3];
                const unsigned total = 255 * a + back;
                const unsigned front = shade * a * 255 + total / 2;
                for (int c = 0; c < 3; ++c) {
                    dst[c] = static_cast<BYTE>((front + dst[c] * back) / total);
                }
                dst[3] = static_cast<BYTE>((total + 127) / 255);
            }
        }
    }

    // One cached texture per episode. Position is sampled from the same
    // audio cursor as the frame; scrolling never calls GDI or rerasterizes.
    // The original HD Japanese video already burns in Japanese Nico comments
    // and Sion's cardboard sign, so skip duplicate overlay comments in jpn.
    bool prepareComments(IDirect3DDevice9* device) {
        if (comments_ || timeline_.comments.empty() || locale_ == "jpn") {
            return true;
        }
        if (FAILED(device->CreateTexture(1024, 1024, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                         &comments_, nullptr))) {
            return false;
        }
        const auto result = mbaa::writeTexture(comments_.Get(), nullptr, [&](const auto& dst) {
            if (!mbaa::writable(dst, 4096, 1024)) {
                return false;
            }
            auto* pixels = static_cast<BYTE*>(dst.pBits);
            std::memset(pixels, 0, size_t(dst.Pitch) * 1024);
            for (const auto& note : timeline_.comments) {
                const auto paint = [&](int dx, int dy, unsigned shade) {
                    for (const auto& g : note.glyphs) {
                        blitGlyph(pixels, dst.Pitch, g.tile, g.x + dx, g.y + dy, g.width, shade,
                                  false, 1024, 32);
                    }
                };
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx || dy) {
                            paint(dx, dy, 0);
                        }
                    }
                }
                paint(0, 0, 255);
                pixels += 32 * dst.Pitch;
            }
            return true;
        });
        if (result == mbaa::TextureWrite::Written) {
            return true;
        }
        comments_.Reset();
        return false;
    }

    void paintText(BYTE* pixels, int pitch) {
        cursorCount_ = 0;
        const int limit = canvasWidth();
        for (auto id : *active_) {
            const auto& cue = timeline_.cues[id];
            if (cue.text.empty()) {
                continue;
            }
            const unsigned cells = cells_[cue.slot];
            layout_.clear();
            const auto pen = edText(
                cue, cells,
                [&](wchar_t c) {
                    return glyphWidth(c);
                },
                singleStep_,
                [&](wchar_t c, int x, int y, int width, bool compressed) {
                    layout_.push_back({glyphs_.at(c), x, y - EdWindowTop, width, compressed});
                });
            // Complete the shadow pass before any foreground glyph overlaps it.
            for (int offset = 1; offset >= 0; --offset) {
                for (const auto& g : layout_) {
                    blitGlyph(pixels, pitch, g.tile, g.x + offset, g.y + offset, g.width,
                              offset ? 64 : 255, g.compact, limit);
                }
            }
            if (pen.finished && cursorCount_ < cursors_.size() && pen.x >= 0 &&
                pen.x + 24 <= limit && pen.y >= EdWindowTop &&
                pen.y + 24 <= EdWindowTop + EdWindowHeight) {
                cursors_[cursorCount_++].rect = {pen.x, pen.y, pen.x + 24, pen.y + 24};
            }
        }
    }

    // --- Presentation: Texture Upload & Member State ---

    // Each partial lock starts at its own origin. Drop the GDI+ view before
    // reading its pixels or unlocking. Never blend a cursor over its old frame.
    template <typename Paint> bool updateRect(const RECT& rect, Paint paint) {
        const auto result = mbaa::writeTexture(texture_.Get(), &rect, [&](const auto& lock) {
            return mbaa::writable(lock, (rect.right - rect.left) * 4, rect.bottom - rect.top) &&
                   paint(static_cast<BYTE*>(lock.pBits), lock.Pitch);
        });
        if (result == mbaa::TextureWrite::UnlockFailed) {
            releaseTexture();
        }
        return result == mbaa::TextureWrite::Written;
    }

    template <typename Paint>
    static bool raster(BYTE* pixels, int pitch, int width, int height, Paint paint) {
        using namespace Gdiplus;
        Bitmap bitmap(width, height, pitch, PixelFormat32bppARGB, pixels);
        if (bitmap.GetLastStatus() != Ok) {
            return false;
        }
        Graphics canvas(&bitmap);
        return canvas.GetLastStatus() == Ok &&
               canvas.SetInterpolationMode(InterpolationModeNearestNeighbor) == Ok &&
               canvas.SetPixelOffsetMode(PixelOffsetModeHalf) == Ok && paint(canvas);
    }

    bool upload(IDirect3DDevice9* device) {
        const int width = canvasWidth();
        if (!texture_) {
            if (FAILED(device->CreateTexture(width, Height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                             &texture_, nullptr)) ||
                !texture_) {
                return false;
            }
            refresh_ = Refresh::Full;
        }
        const size_t windowPixels = size_t(width) * EdWindowHeight;
        if (window_.size() != windowPixels) {
            refresh_ = Refresh::Full;
        }
        if (refresh_ >= Refresh::Text) {
            const bool full = refresh_ == Refresh::Full;
            const RECT area{0, full ? 0 : EdWindowTop, width,
                            full ? int(Height) : EdWindowTop + EdWindowHeight};
            window_.resize(windowPixels);
            if (!updateRect(area, [&](BYTE* pixels, int pitch) {
                    if (full) {
                        if (!raster(pixels, pitch, width, Height, [&](auto& canvas) {
                                return paintBase(canvas);
                            })) {
                            return false;
                        }
                        pixels += EdWindowTop * pitch;
                    }
                    for (int row = 0; row < EdWindowHeight; ++row) {
                        auto* dst = pixels + row * pitch;
                        auto* background = window_.data() + row * width;
                        if (full) {
                            std::memcpy(background, dst, width * sizeof(DWORD));
                        } else {
                            std::memcpy(dst, background, width * sizeof(DWORD));
                        }
                    }
                    paintText(pixels, pitch);
                    for (size_t i = 0; i < cursorCount_; ++i) {
                        auto& cursor = cursors_[i];
                        const auto* src =
                            pixels + (cursor.rect.top - EdWindowTop) * pitch + cursor.rect.left * 4;
                        for (auto& row : cursor.background) {
                            std::memcpy(row, src, sizeof(row));
                            src += pitch;
                        }
                    }
                    return true;
                })) {
                return false;
            }
        }
        for (size_t i = 0; i < cursorCount_; ++i) {
            const auto& cursor = cursors_[i];
            if (!updateRect(cursor.rect, [&](BYTE* pixels, int pitch) {
                    for (int row = 0; row < 24; ++row) {
                        std::memcpy(pixels + row * pitch, cursor.background[row],
                                    sizeof(cursor.background[row]));
                    }
                    return raster(pixels, pitch, 24, 24, [&](auto& canvas) {
                        return canvas.DrawImage(cursorBitmap_, Gdiplus::Rect(0, 0, 24, 24),
                                                int(edMarker(frame_)) * 24, 0, 24, 24,
                                                Gdiplus::UnitPixel) == Gdiplus::Ok;
                    });
                })) {
                return false;
            }
        }
        refresh_ = Refresh::None;
        return true;
    }

    Microsoft::WRL::ComPtr<IDirect3DTexture9> comments_;
    Video video_;
    unsigned videoMs_ = 0;
    Timeline timeline_;
    unsigned frame_ = 0;
    std::array<unsigned, 3> cells_{};
    std::array<size_t, 3> laneIds_{};
    std::unordered_map<wchar_t, int> glyphs_;
    std::unordered_map<wchar_t, int> widths_;
    int spaceWidth_ = 10;
    bool fastReveal_ = false;
    bool singleStep_ = false;
    std::vector<BYTE> ink_;
    std::vector<PlacedGlyph> layout_;
    std::filesystem::path commonRoot_, localeRoot_;
    std::string locale_;
    const Scene* scene_ = nullptr;
    const std::vector<size_t>* active_ = nullptr;
    const std::vector<size_t>* actors_ = nullptr;
    std::unordered_map<std::filesystem::path, std::unique_ptr<Gdiplus::Bitmap>> pictures_,
        uiPictures_;
    Gdiplus::Bitmap* cursorBitmap_ = nullptr;
    Gdiplus::Bitmap* windowBitmap_ = nullptr;
    nlohmann::json library_;
    std::unordered_map<const Gdiplus::Bitmap*, int> plateLeft_;
    IDirect3DDevice9* device_ = nullptr;
    Microsoft::WRL::ComPtr<IDirect3DTexture9> texture_;
    ULONG_PTR graphics_ = 0;
    Refresh refresh_ = Refresh::Full;
    std::vector<DWORD> window_;

    struct Cursor {
        RECT rect;
        DWORD background[24][24];
    };

    std::array<Cursor, 3> cursors_{};
    size_t cursorCount_ = 0;
    bool nativeBackdrop_ = false;
};

} // namespace drama
