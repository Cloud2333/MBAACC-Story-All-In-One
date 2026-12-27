#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <io.h>
#include <memory>
#include <share.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstdint>
#include "battle.h"
#include "player_common.h"
#include "../third_party/json.hpp"

namespace vn_ingame {

constexpr unsigned SaveSlots = 20;
enum class Checkpoint { Battle, Choice };
constexpr int ThumbnailWidth = 192, ThumbnailHeight = 144;
constexpr size_t ThumbnailBytes = ThumbnailWidth * ThumbnailHeight * 4;

struct SaveSlot {
    std::wstring text, time, route;
    std::vector<char> thumbnail;
};

inline bool validKey(const std::string& key) {
    return !key.empty() &&
        key.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-") == std::string::npos;
}

inline std::wstring decode(const std::string& raw) {
    return player_common::utf8ToWide(raw);
}

struct Choice { std::string next; std::wstring label; };
struct BattleUnlock { std::vector<std::string> endings; std::string victory; };
struct EndingTitle { std::string node; std::wstring title, subtitle; };
struct CreditsArt {
    unsigned actor, appear, y;
    std::filesystem::path image, music;
};
struct Credits {
    unsigned frames, speedHundredths, endAt;
    std::filesystem::path staff, endMark, glow;
    std::vector<CreditsArt> actors;
};
enum class Window { Upper, Lower, Narration, Main };
enum class Reveal { Default, Instant, Fast, Slow };

inline Window dialogueWindow(const std::string& name) {
    if (name == "upper") return Window::Upper;
    if (name == "lower") return Window::Lower;
    if (name == "narration") return Window::Narration;
    return Window::Main;
}

struct Page {
    std::string next;
    std::wstring speaker, text;
    std::filesystem::path portrait, background, music, voice;
    std::vector<Choice> choices;
    std::vector<std::string> battleResults;
    std::optional<BattleUnlock> battleUnlock;
    std::optional<BattlePreset> battlePreset;
    std::optional<unsigned> playerActor;
    std::optional<Credits> credits;
    Window window = Window::Main;
    Reveal reveal = Reveal::Default;
    std::array<std::optional<bool>, 3> windowVisible, portraitVisible;
    std::array<std::filesystem::path, 3> panelPortraits;
    std::filesystem::path layer, sound;
    std::optional<std::uint32_t> screenTint;
    std::optional<unsigned> shakeMode;
    unsigned clearWindows = 0;
    unsigned clearText = 0;
    unsigned backgroundFadeFrames = 0;
    unsigned backgroundFadeMode = 0;
    unsigned sceneFrames = 0;
    bool append = false;
    bool authoredQuotes = false;
    bool stopMusicWithFade = false;
    bool gameOver = false;
};

constexpr unsigned MaxSceneFrames = 3600;
struct ShakeOffset { int x = 0, y = 0; };

inline ShakeOffset storyShake(unsigned mode, unsigned frames, unsigned frame) {
    if (!frames || frame >= frames - 1) return {};
    const int offset = (frames - frame - 1) % 2 ? -8 : 8;
    if (mode == 0) return {0, offset};
    if (mode == 1) return {offset, 0};

    // Mode 2 always starts at seed 1. A frame lookup is independent of any
    // earlier page, seek or save restore, even when the clock skips frames.
    static const auto sequence = [] {
        std::array<ShakeOffset, MaxSceneFrames> offsets{};
        ShakeOffset axes;
        std::uint32_t random = 1;
        for (auto& sample : offsets) {
            random = random * 0x343fdu + 0x269ec3u;
            switch ((random >> 16) & 3) {
            case 0: axes.x = 8; break;
            case 1: axes.x = -8; break;
            case 2: axes.y = 8; break;
            case 3: axes.y = -8; break;
            }
            sample = axes;
        }
        return offsets;
    }();
    return frame < sequence.size() ? sequence[frame] : ShakeOffset{};
}

struct Story {
    std::unordered_map<std::string, Page> pages;
    std::unordered_map<std::string, std::wstring> chapterTitles;
    std::vector<EndingTitle> endingTitles;
    std::string start;
    std::unordered_map<std::string, std::wstring> ui, speakers, creditsText;
    bool stackedLayout = false;
    bool reactLayout = false;
    unsigned long long revision = 14695981039346656037ULL;
    unsigned long long saveNamespace = 0;

    unsigned long long saveIdentity() const { return saveNamespace ? saveNamespace : revision; }
};

inline constexpr std::wstring_view speechOpen = L"「“«\"„『";
inline constexpr std::wstring_view speechClose = L"」”»\"”』";
static_assert(speechOpen.size() == speechClose.size());

// Russian punctuation can follow the closing guillemet. Stage directions
// after a closing quote belong outside the speech, including on its last page.
inline bool closingQuoteEdge(std::wstring_view text, size_t pos) {
    const auto tail = text.find_first_not_of(L".!?… \t\r\n\u2028", pos + 1);
    return tail == text.npos || (text[tail] == L'(' && text.back() == L')') ||
           (text[tail] == L'（' && text.back() == L'）');
}

// Only the outer pair changes depth. Other quote styles are ordinary text
// inside it, e.g. «... “...” ...». Carry depth across page boundaries.
inline size_t speechEnd(std::wstring_view text, size_t pair, size_t& depth) {
    const auto open = speechOpen[pair], close = speechClose[pair];
    if (open == close) {
        depth ^= std::count(text.begin(), text.end(), open) % 2;
        return depth ? text.npos : text.rfind(close);
    }
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == open) ++depth;
        else if (text[i] == close && depth && --depth == 0) return i;
    }
    return text.npos;
}

// Match authored speech on the corrected story graph, never by file order.
// An utterance may span several replace/append pages and intervening timed cues.
inline void markEnglishQuotes(Story& story) {
    std::vector<Page*> speech;
    for (auto& entry : story.pages) {
        auto& first = entry.second;
        if ((first.window != Window::Upper && first.window != Window::Lower) ||
            first.speaker.empty() || first.text.empty()) continue;
        const auto pair = speechOpen.find(first.text.front());
        if (pair == speechOpen.npos) continue;
        size_t depth = 0;
        const auto end = speechEnd(first.text, pair, depth);
        if (end != first.text.npos) {
            first.authoredQuotes = true;
            if (closingQuoteEdge(first.text, end) || first.text.back() == speechClose[pair]) continue;
        }
        speech.clear();
        speech.push_back(&first);
        auto* page = &first;
        for (size_t hops = 0; hops < story.pages.size(); ++hops) {
            const auto next = story.pages.find(page->next);
            if (next == story.pages.end()) break;
            page = &next->second;
            if (page->sceneFrames) continue;
            if (page->window != first.window || page->speaker != first.speaker || page->text.empty()) break;
            if (end != first.text.npos) {
                // Unquoted prose after a closed line (e.g. a translation of
                // a gesture) can continue onto the same speaker's next page.
                if (page->text.find_first_of(speechOpen) == page->text.npos &&
                    page->text.find_first_of(speechClose) == page->text.npos) page->authoredQuotes = true;
                break;
            }
            speech.push_back(page);
            const auto quote = speechEnd(page->text, pair, depth);
            if (quote == page->text.npos) continue;
            if (closingQuoteEdge(page->text, quote))
                for (auto* part : speech) part->authoredQuotes = true;
            break;
        }
    }
}

// Only a missing asset may fall back to a different path.
inline bool probeStoryAsset(const std::filesystem::path& path, bool& probeError) {
    std::error_code ec;
    const bool found = std::filesystem::is_regular_file(path, ec);
    if (!found && ec != std::errc::no_such_file_or_directory) probeError = true;
    return found;
}

inline std::filesystem::path audioAssetPath(const std::filesystem::path& folder, const wchar_t* dir,
                                           const std::string& cue, bool& probeError) {
    if (cue.empty()) return {};
    auto path = folder / dir / (cue + ".ogg");
    if (cue == "-" || probeStoryAsset(path, probeError)) return path;
    if (probeError) return {};
    path.replace_extension(L".wav");
    probeStoryAsset(path, probeError);
    if (probeError) return {};
    return path;
}

inline std::filesystem::path musicPath(const std::filesystem::path& folder, const std::string& cue,
                                      bool& probeError) {
    return audioAssetPath(folder, L"bgm", cue, probeError);
}

inline Story loadStory(const std::filesystem::path& folder, const std::filesystem::path& locale,
                       const std::string& code, bool prologue = false) {
    const bool localized = !code.empty();
    std::unordered_map<std::string, std::filesystem::path> backgrounds, music, voices, sounds;
    const std::filesystem::path emptyPath;
    bool probeError = false;
    const auto backgroundPath = [&](const std::string& key) -> const std::filesystem::path& {
        if (key.empty()) return emptyPath;
        auto [it, inserted] = backgrounds.try_emplace(key);
        if (inserted) {
            const auto relative = std::filesystem::path(L"backgrounds") / (key + ".png");
            const bool overridden = localized && key != "-" && probeStoryAsset(locale / relative, probeError);
            it->second = (overridden ? locale : folder) / relative;
        }
        return it->second;
    };
    const auto cachedAudio = [&](auto& cache, const wchar_t* dir, const std::string& cue) -> const std::filesystem::path& {
        if (cue.empty()) return emptyPath;
        auto [it, inserted] = cache.try_emplace(cue);
        if (inserted) it->second = audioAssetPath(folder, dir, cue, probeError);
        return it->second;
    };
    const auto cachedMusic = [&](const std::string& cue) -> const std::filesystem::path& {
        return cachedAudio(music, L"bgm", cue);
    };
    const auto cachedVoice = [&](const std::string& cue) -> const std::filesystem::path& {
        return cachedAudio(voices, L"voices", cue);
    };
    const auto cachedSound = [&](const std::string& cue) -> const std::filesystem::path& {
        return cachedAudio(sounds, L"sounds", cue);
    };
    if (!localized && locale != folder) return {};
    if (localized && code != "jpn" && code != "eng" && code != "zh" && code != "kor" && code != "rus") return {};
    Story story;
    if (localized && !prologue) {
        std::ifstream labels(locale / L"ui.json", std::ios::binary);
        if (!labels) return {};
        try {
            const auto data = nlohmann::json::parse(labels);
            if (data.at("meta").at("language") != code) return {};
            const auto readLabels = [&](const char* key, auto& entries) {
                const auto& section = data.at(key);
                if (!section.is_object() || section.empty()) return false;
                for (auto it = section.begin(); it != section.end(); ++it) {
                    if (!it.value().is_string()) return false;
                    auto value = decode(it.value().get<std::string>());
                    if (value.empty()) return false;
                    entries.emplace(it.key(), std::move(value));
                }
                return true;
            };
            if (!readLabels("ui", story.ui) || !readLabels("speakers", story.speakers) ||
                !readLabels("credits", story.creditsText) || !story.ui.count("enter")) return {};
        } catch (const nlohmann::json::exception&) { return {}; }
    }
    std::string line;
    struct PendingChoice { std::string page; Choice choice; };
    std::vector<PendingChoice> choices;
    std::vector<std::vector<std::string>> windowRows;
    struct Fade { std::string node; unsigned frames, mode; };
    std::vector<Fade> fades;
    std::vector<std::vector<std::string>> cueRows;
    std::ifstream document(locale / L"story.json", std::ios::binary);
    std::vector<std::vector<std::string>> instructions;
    if (document) {
        try {
            auto data = nlohmann::json::parse(document);
            if (localized && data.at("language") != code) return {};
            data.at("instructions").get_to(instructions);
        } catch (const nlohmann::json::exception&) { return {}; }
    }
    std::ifstream file;
    if (!localized && !document.is_open()) file.open(folder / L"story.tsv", std::ios::binary);
    size_t instruction = 0;
    bool first = true;
    while (document.is_open() ? instruction < instructions.size() : static_cast<bool>(std::getline(file, line))) {
        std::vector<std::string> fields;
        if (document.is_open()) {
            fields = std::move(instructions[instruction++]);
            for (const auto& field : fields) {
                for (unsigned char byte : field) story.revision = (story.revision ^ byte) * 1099511628211ULL;
                story.revision = (story.revision ^ 0xff) * 1099511628211ULL;
            }
        } else {
            for (unsigned char byte : line) story.revision = (story.revision ^ byte) * 1099511628211ULL;
            story.revision = (story.revision ^ '\n') * 1099511628211ULL;
            if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            first = false;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line.front() == '#') continue;
            size_t offset = 0;
            for (size_t tab = line.find('\t'); tab != std::string::npos; tab = line.find('\t', offset)) {
                fields.push_back(line.substr(offset, tab - offset));
                offset = tab + 1;
            }
            fields.push_back(line.substr(offset));
        }
        if (fields.size() < 2 || !validKey(fields[1])) return {};
        if (fields[0] == "start" && fields.size() == 2 && story.start.empty()) {
            story.start = fields[1];
        } else if (fields[0] == "gameover" && fields.size() == 2 && story.reactLayout) {
            Page page;
            page.next = "-";
            page.gameOver = true;
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if (fields[0] == "story-credits" && fields.size() == 5 && story.reactLayout && validKey(fields[4])) {
            Page page;
            page.next = "-";
            Credits roll{};
            unsigned* timing[] = {&roll.frames, &roll.speedHundredths};
            for (size_t index = 0; index < std::size(timing); ++index) {
                const auto& field = fields[index + 2];
                const auto end = field.data() + field.size();
                const auto value = std::from_chars(field.data(), end, *timing[index]);
                if (value.ec != std::errc{} || value.ptr != end) return {};
            }
            if (roll.frames <= 60 || roll.frames > 36000 || !roll.speedHundredths || roll.speedHundredths > 1000)
                return {};
            roll.staff = locale / L"credits/staff.png";
            roll.glow = folder / L"credits/glow.png";
            page.credits = std::move(roll);
            page.music = cachedMusic(fields[4]);
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if (fields[0] == "credits" && fields.size() == 6 && story.reactLayout && validKey(fields[5])) {
            Page page;
            page.next = "-";
            Credits credits{};
            unsigned* timing[] = {&credits.frames, &credits.speedHundredths, &credits.endAt};
            for (size_t index = 0; index < std::size(timing); ++index) {
                const auto& field = fields[index + 2];
                const auto end = field.data() + field.size();
                const auto value = std::from_chars(field.data(), end, *timing[index]);
                if (value.ec != std::errc{} || value.ptr != end || !*timing[index]) return {};
            }
            if (credits.frames <= 60 || credits.frames > 36000 || credits.endAt >= credits.frames ||
                credits.speedHundredths > 1000) return {};
            credits.staff = locale / L"credits/staff.png";
            credits.endMark = folder / L"credits/end.png";
            page.credits = std::move(credits);
            page.music = cachedMusic(fields[5]);
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if (fields[0] == "credits-actor" && fields.size() == 7 && story.reactLayout) {
            auto found = story.pages.find(fields[1]);
            if (found == story.pages.end() || !found->second.credits || !validKey(fields[5]) || !validKey(fields[6]))
                return {};
            auto& credits = *found->second.credits;
            CreditsArt art{};
            unsigned* values[] = {&art.actor, &art.appear, &art.y};
            for (size_t index = 0; index < std::size(values); ++index) {
                const auto& field = fields[index + 2];
                const auto end = field.data() + field.size();
                const auto value = std::from_chars(field.data(), end, *values[index]);
                if (value.ec != std::errc{} || value.ptr != end) return {};
            }
            if (art.actor > 254 || art.appear >= credits.frames || art.y > 96 ||
                std::any_of(credits.actors.begin(), credits.actors.end(), [&](const auto& variant) { return variant.actor == art.actor; }))
                return {};
            art.image = folder / L"credits" / (fields[5] + ".png");
            art.music = cachedMusic(fields[6]);
            credits.actors.push_back(std::move(art));
        } else if (fields[0] == "chapter-title" && fields.size() == 3) {
            auto title = decode(fields[2]);
            if (!story.pages.count(fields[1]) || title.empty() ||
                !story.chapterTitles.emplace(fields[1], std::move(title)).second) return {};
        } else if (fields[0] == "ending-title" && fields.size() == 4 && story.reactLayout) {
            const auto found = story.pages.find(fields[1]);
            auto title = decode(fields[2]);
            auto subtitle = decode(fields[3]);
            if (found == story.pages.end() || !found->second.credits || title.empty() || subtitle.empty() ||
                std::any_of(story.endingTitles.begin(), story.endingTitles.end(),
                            [&](const auto& ending) { return ending.node == fields[1]; }))
                return {};
            story.endingTitles.push_back({fields[1], std::move(title), std::move(subtitle)});
        } else if (fields[0] == "save-namespace" && fields.size() == 2 && !story.saveNamespace &&
                   (story.reactLayout || (localized && story.stackedLayout))) {
            const auto& value = fields[1];
            const auto end = value.data() + value.size();
            const auto read = std::from_chars(value.data(), end, story.saveNamespace);
            if (read.ec != std::errc{} || read.ptr != end || !story.saveNamespace) return {};
        } else if (fields[0] == "layout" && fields.size() == 2 && !story.stackedLayout &&
                   (fields[1] == "stacked" || fields[1] == "react")) {
            story.stackedLayout = true;
            story.reactLayout = fields[1] == "react";
        } else if (fields[0] == "fade" && (fields.size() == 3 || fields.size() == 4)) {
            unsigned frames = 0;
            const auto& field = fields[2];
            const auto end = field.data() + field.size();
            const auto value = std::from_chars(field.data(), end, frames);
            if (value.ec != std::errc{} || value.ptr != end || !frames || frames > 3600) return {};
            const auto mode = fields.size() == 4 ? fields[3] : "0";
            if (mode.size() != 1 || mode.front() < '0' || mode.front() > '2') return {};
            fades.push_back({fields[1], frames, static_cast<unsigned>(mode.front() - '0')});
        } else if (fields[0] == "scene" && fields.size() == 6) {
            Page page;
            page.next = fields[2];
            const auto& frames = fields[3];
            const char* end = frames.data() + frames.size();
            const auto read = std::from_chars(frames.data(), end, page.sceneFrames);
            if (read.ec != std::errc{} || read.ptr != end || !page.sceneFrames ||
                page.sceneFrames > MaxSceneFrames || !validKey(page.next)) return {};
            if (!fields[4].empty()) {
                if (!validKey(fields[4])) return {};
                page.background = backgroundPath(fields[4]);
            }
            if (!fields[5].empty()) {
                if (!validKey(fields[5])) return {};
                page.music = cachedMusic(fields[5]);
            }
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if (fields[0] == "page" && fields.size() == 9) {
            Page page;
            page.next = fields[2];
            page.speaker = decode(fields[3]);
            page.text = decode(fields[4]);
            if ((!fields[3].empty() && page.speaker.empty()) || page.text.empty()) return {};
            std::replace(page.text.begin(), page.text.end(), L'\u2028', L'\n');
            for (size_t index = 5; index < fields.size(); ++index)
                if (!fields[index].empty() && !validKey(fields[index])) return {};
            if (!fields[5].empty()) page.portrait = folder / L"portraits" / (fields[5] + ".png");
            page.background = backgroundPath(fields[6]);
            page.music = cachedMusic(fields[7]);
            page.voice = cachedVoice(fields[8]);
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if (fields[0] == "choice" && fields.size() == 4) {
            auto label = decode(fields[3]);
            if (label.empty() || !validKey(fields[2])) return {};
            choices.push_back({fields[1], {fields[2], std::move(label)}});
        } else if (fields[0] == "battle-unlock" && fields.size() >= 4 && story.reactLayout) {
            auto found = story.pages.find(fields[1]);
            if (found == story.pages.end() || found->second.battleResults.empty() || found->second.battleUnlock ||
                !validKey(fields[2]) || !validKey(fields[3])) return {};
            BattleUnlock unlock{{fields[2]}, fields[3]};
            for (size_t index = 4; index < fields.size(); ++index) {
                if (!validKey(fields[index])) return {};
                unlock.endings.push_back(fields[index]);
            }
            found->second.battleUnlock = std::move(unlock);
        } else if (fields[0] == "battle" && (fields.size() == 5 || fields.size() == 9 || fields.size() == 12)) {
            Page page;
            page.text = localized && !prologue ? story.ui.at("enter") : L"\u5373\u5c06\u8fdb\u5165\u5bf9\u5c40\u3002";
            page.battleResults = {fields[2], fields[3], fields[4]};
            if (fields.size() >= 9) {
                BattlePreset preset{};
                unsigned* const parameters[] = {&preset.player, &preset.opponent, &preset.stage, &preset.music,
                    &preset.roundsToWin, &preset.permanentMax[0], &preset.permanentMax[1]};
                for (size_t index = 5; index < fields.size(); ++index) {
                    const auto& field = fields[index];
                    const auto end = field.data() + field.size();
                    const auto value = std::from_chars(field.data(), end, *parameters[index - 5]);
                    if (value.ec != std::errc{} || value.ptr != end) return {};
                }
                if (preset.player > 255 || preset.opponent > 255 || !preset.stage ||
                    preset.stage > 99 || preset.music > 127 || preset.roundsToWin > 9 ||
                    preset.permanentMax[0] > 1 || preset.permanentMax[1] > 1) return {};
                page.battlePreset = preset;
            }
            if (!story.pages.emplace(fields[1], std::move(page)).second) return {};
        } else if ((fields[0] == "portrait" && fields.size() == 4) ||
                   ((fields[0] == "layer" || fields[0] == "sound" || fields[0] == "screen" || fields[0] == "shake" || fields[0] == "actor" ||
                     fields[0] == "musicfade") &&
                    fields.size() == 3)) {
            cueRows.push_back(std::move(fields));
        } else if ((fields[0] == "window" && fields.size() == 5) ||
                   ((fields[0] == "clear" || fields[0] == "cleartext") && fields.size() == 3) ||
                   (fields[0] == "visibility" && fields.size() == 5)) {
            windowRows.push_back(std::move(fields));
        } else return {};
    }
    if (probeError || file.bad() || !story.pages.count(story.start)) return {};
    for (auto& item : choices) {
        auto page = story.pages.find(item.page);
        if (page == story.pages.end() || !story.pages.count(item.choice.next) ||
            page->second.choices.size() >= 4) return {};
        page->second.choices.push_back(std::move(item.choice));
    }
    for (const auto& fields : windowRows) {
        auto page = story.pages.find(fields[1]);
        const auto slot = dialogueWindow(fields[2]);
        if (page == story.pages.end() || slot == Window::Main) return {};
        if (fields[0] == "clear" || fields[0] == "cleartext") {
            const unsigned bit = 1u << static_cast<unsigned>(slot);
            auto& mask = fields[0] == "clear" ? page->second.clearWindows : page->second.clearText;
            if (mask & bit) return {};
            mask |= bit;
        } else if (fields[0] == "visibility") {
            if (!page->second.battleResults.empty() ||
                (fields[3] != "window" && fields[3] != "portrait") ||
                (fields[4] != "show" && fields[4] != "hide")) return {};
            auto& states = fields[3] == "window" ? page->second.windowVisible : page->second.portraitVisible;
            auto& state = states[static_cast<size_t>(slot)];
            if (state.has_value()) return {};
            state = fields[4] == "show";
        } else {
            if (page->second.window != Window::Main || !page->second.battleResults.empty() ||
                page->second.sceneFrames) return {};
            if (fields[3] != "replace" && fields[3] != "append") return {};
            page->second.window = slot;
            page->second.append = fields[3] == "append";
            if (fields[4] == "instant") page->second.reveal = Reveal::Instant;
            else if (fields[4] == "fast") page->second.reveal = Reveal::Fast;
            else if (fields[4] == "slow") page->second.reveal = Reveal::Slow;
            else if (fields[4] != "default") return {};
        }
    }
    for (const auto& [id, frames, mode] : fades) {
        auto page = story.pages.find(id);
        if (page == story.pages.end() || page->second.backgroundFadeFrames ||
            page->second.background.empty() || page->second.background.stem() == L"-") return {};
        page->second.backgroundFadeFrames = frames;
        page->second.backgroundFadeMode = mode;
    }
    for (const auto& fields : cueRows) {
        const auto found = story.pages.find(fields[1]);
        if (found == story.pages.end()) return {};
        auto& page = found->second;
        const auto& value = fields.back();
        if (fields[0] == "actor") {
            unsigned actor = 0;
            const auto end = value.data() + value.size();
            const auto read = std::from_chars(value.data(), end, actor);
            if (read.ec != std::errc{} || read.ptr != end || actor >= 255 || page.playerActor ||
                !page.battleResults.empty()) return {};
            page.playerActor = actor;
            continue;
        }
        if (page.window == Window::Main && !page.sceneFrames) return {};
        if (fields[0] == "shake") {
            if (!page.sceneFrames || page.shakeMode || value.size() != 1 || value[0] < '0' || value[0] > '2') return {};
            page.shakeMode = static_cast<unsigned>(value[0] - '0');
        } else if (fields[0] == "screen") {
            std::uint32_t color = 0;
            const auto end = value.data() + value.size();
            const auto read = std::from_chars(value.data(), end, color, 16);
            if (value.size() != 8 || read.ec != std::errc{} || read.ptr != end || page.screenTint) return {};
            page.screenTint = color;
        } else if (fields[0] == "musicfade") {
            if (value != "stop" || page.stopMusicWithFade || !page.sceneFrames ||
                page.music.stem() != L"-") return {};
            page.stopMusicWithFade = true;
        } else if (fields[0] == "sound") {
            if (!validKey(value) || !page.sound.empty()) return {};
            page.sound = cachedSound(value);
            if (probeError) return {};
        } else {
            if (!validKey(value)) return {};
            std::filesystem::path* target;
            const wchar_t* directory;
            if (fields[0] == "portrait") {
                const auto slot = dialogueWindow(fields[2]);
                if (slot == Window::Main) return {};
                target = &page.panelPortraits[static_cast<size_t>(slot)];
                directory = L"portraits";
            } else {
                target = &page.layer;
                directory = L"layers";
            }
            if (!target->empty()) return {};
            *target = folder / directory / (value + ".png");
        }
    }
    for (auto& [id, page] : story.pages) {
        if (page.window == Window::Main && !page.sceneFrames) {
            if (page.clearWindows || page.clearText) return {};
            for (size_t index = 0; index < page.windowVisible.size(); ++index)
                if (page.windowVisible[index] || page.portraitVisible[index]) return {};
        }
        if (!page.battleResults.empty()) {
            if (!page.choices.empty()) return {};
            for (const auto& target : page.battleResults)
                if (!story.pages.count(target)) return {};
            if (page.battleUnlock && !story.pages.count(page.battleUnlock->victory)) return {};
        } else if (page.choices.empty()) {
            if (page.next != "-" && !story.pages.count(page.next)) return {};
        } else if (!page.next.empty()) return {};
        if (story.reactLayout && page.sceneFrames == 1) {
            const auto target = story.pages.find(page.next);
            if (target == story.pages.end() || target->second.window == Window::Main ||
                target->second.append || target->second.text.empty()) continue;
            const auto window = static_cast<size_t>(target->second.window);
            // A one-frame cue prepares the window for the next message. Discard its old caption
            // before showing it, so the previous scene's text does not flash during the cue.
            if (page.windowVisible[window].value_or(false)) page.clearText |= 1u << window;
        }
    }
    // Audio-only bindings are kept separate so replacing a soundtrack keeps saves valid.
    std::ifstream cues;
    if (!localized) cues.open(folder / L"bgm.tsv", std::ios::binary);
    std::unordered_set<std::string> assigned;
    bool firstCue = true;
    while (std::getline(cues, line)) {
        if (firstCue && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        firstCue = false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        const auto tab = line.find('\t');
        if (tab == std::string::npos) return {};
        const auto id = line.substr(0, tab);
        const auto key = line.substr(tab + 1);
        auto page = story.pages.find(id);
        if (page == story.pages.end() || !page->second.battleResults.empty() ||
            !validKey(key) || !assigned.insert(id).second) return {};
        page->second.music = cachedMusic(key);
    }
    if (probeError || cues.bad()) return {};
    // Text corrections are independent of the saved route and its revision.
    std::ifstream corrections(locale / L"text.json", std::ios::binary);
    if (localized && !prologue && (!corrections || !story.saveNamespace)) return {};
    std::unordered_map<std::string, std::string> replacements;
    if (corrections) {
        try { nlohmann::json::parse(corrections).get_to(replacements); }
        catch (const nlohmann::json::exception&) { return {}; }
    }
    if (localized && !prologue && replacements.empty()) return {};
    for (const auto& [id, replacement] : replacements) {
        auto page = story.pages.find(id);
        auto text = decode(replacement);
        if (page == story.pages.end() || page->second.text.empty() || !page->second.battleResults.empty() ||
            text.empty()) return {};
        std::replace(text.begin(), text.end(), L'\u2028', L'\n');
        page->second.text = std::move(text);
    }
    if (corrections.bad()) return {};
    if (code == "eng" || code == "rus" || code == "kor") markEnglishQuotes(story);
    return story;
}

inline Story loadStory(const std::filesystem::path& folder) {
    return loadStory(folder, folder, {});
}

inline bool hasStoryAssets(const Story& story, std::unordered_set<std::filesystem::path>& seen) {
    // Repeated portraits, voices and backgrounds only need one stat per load.
    const auto exists = [&](const std::filesystem::path& path) {
        auto [it, inserted] = seen.insert(path);
        if (!inserted) return true;
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) return true;
        seen.erase(it);
        return false;
    };
    for (const auto& [id, page] : story.pages) {
        for (const auto* asset : {&page.portrait, &page.background, &page.music, &page.voice,
             &page.panelPortraits[0], &page.panelPortraits[1], &page.panelPortraits[2], &page.layer, &page.sound}) {
            if (!asset->empty() && asset->stem() != L"-" && !exists(*asset)) return false;
        }
        if (page.credits) {
            const auto& credits = *page.credits;
            if (!exists(credits.staff) || !exists(credits.glow.empty() ? credits.endMark : credits.glow)) return false;
            for (const auto& art : credits.actors)
                if (!exists(art.image) || !exists(art.music)) return false;
        }
    }
    return true;
}

inline bool hasStoryAssets(const Story& story) {
    std::unordered_set<std::filesystem::path> seen;
    return hasStoryAssets(story, seen);
}

inline bool attachPrologue(Story& story, const std::filesystem::path& folder,
                           const std::string& battleId, const std::filesystem::path& locale,
                           const std::string& code) {
    const auto prologueFolder = folder / L"prologue";
    std::error_code error;
    if (code.empty() && !std::filesystem::exists(prologueFolder / L"story.json", error) &&
        !std::filesystem::exists(prologueFolder / L"story.tsv", error)) return !error;
    const auto battle = story.pages.find(battleId);
    if (battle == story.pages.end() || !battle->second.battlePreset) return false;
    auto prologue = loadStory(prologueFolder, locale / L"prologue", code, true);
    std::unordered_set<std::filesystem::path> seen;
    if (prologue.start.empty() || !hasStoryAssets(prologue, seen) || !hasStoryAssets(story, seen)) return false;

    // Keep the opening a single sequence that ends at the existing scripted battle.
    std::unordered_set<std::string> visited;
    std::string node = prologue.start;
    for (;;) {
        if (story.pages.count(node) || !visited.insert(node).second) return false;
        auto& page = prologue.pages.at(node);
        if (page.battlePreset || !page.battleResults.empty() || !page.choices.empty()) return false;
        if (page.next == "-") {
            page.next = battleId;
            break;
        }
        node = page.next;
    }
    if (visited.size() != prologue.pages.size()) return false;
    story.pages.merge(prologue.pages);
    story.chapterTitles.merge(prologue.chapterTitles);
    story.start = std::move(prologue.start);
    story.stackedLayout = story.stackedLayout || prologue.stackedLayout;
    story.reactLayout = story.reactLayout || prologue.reactLayout;
    for (unsigned shift = 0; shift < 64; shift += 8) {
        story.revision = (story.revision ^ ((prologue.revision >> shift) & 0xff)) * 1099511628211ULL;
    }
    for (unsigned char byte : battleId) story.revision = (story.revision ^ byte) * 1099511628211ULL;
    return true;
}

inline bool attachPrologue(Story& story, const std::filesystem::path& folder, const std::string& battleId) {
    return attachPrologue(story, folder, battleId, folder, {});
}

struct DialoguePanel {
    std::wstring speaker, text;
    std::filesystem::path portrait;
    bool windowVisible = true, portraitVisible = true;
    bool authoredQuotes = false;
};

struct Presentation {
    std::array<DialoguePanel, 3> panels;
    std::filesystem::path background, music;
    std::filesystem::path layer;
    std::uint32_t screenTint = 0;
    Window lastMessageWindow = Window::Main;
    bool layered = false;

    void apply(const Page& page) {
        if (page.window == Window::Main && !page.sceneFrames) {
            if (layered && !page.battleResults.empty()) return;
            *this = {};
            background = page.background;
            music = page.music;
            return;
        }
        layered = true;
        for (size_t index = 0; index < panels.size(); ++index) {
            if (page.clearWindows & (1u << index)) panels[index] = {};
            if (page.clearText & (1u << index)) {
                panels[index].speaker.clear();
                panels[index].text.clear();
                panels[index].authoredQuotes = false;
            }
            if (page.windowVisible[index]) panels[index].windowVisible = *page.windowVisible[index];
            if (page.portraitVisible[index]) panels[index].portraitVisible = *page.portraitVisible[index];
            setAsset(panels[index].portrait, page.panelPortraits[index]);
        }
        if (!page.sceneFrames) {
            lastMessageWindow = page.window;
            auto& panel = panels[static_cast<size_t>(page.window)];
            if (!page.append) panel.text.clear();
            if (!panel.text.empty()) panel.text += L'\n';
            panel.text += page.text;
            panel.authoredQuotes = page.authoredQuotes;
            if (!page.speaker.empty() || !page.append) panel.speaker = page.speaker;
            setAsset(panel.portrait, page.portrait);
        }
        setAsset(background, page.background);
        setAsset(music, page.music);
        setAsset(layer, page.layer);
        if (page.screenTint) screenTint = *page.screenTint;
    }

private:
    static void setAsset(std::filesystem::path& current, const std::filesystem::path& next) {
        if (!next.empty()) current = next.stem() == L"-" ? std::filesystem::path{} : next;
    }
};

class Session {
public:
    bool open(const std::filesystem::path& folder, const std::filesystem::path& saves,
              const char* prologueBattle = nullptr) {
        return open(folder, folder, {}, saves, prologueBattle);
    }
    bool open(const std::filesystem::path& folder, const std::filesystem::path& locale,
              const std::string& code, const std::filesystem::path& saves,
              const char* prologueBattle = nullptr) {
        std::error_code error;
        const auto absoluteFolder = std::filesystem::absolute(folder, error);
        if (error) return false;
        const auto absoluteLocale = std::filesystem::absolute(locale, error);
        if (error) return false;
        auto story = loadStory(absoluteFolder, absoluteLocale, code);
        if (story.start.empty()) return false;
        if (prologueBattle && !attachPrologue(story, absoluteFolder, prologueBattle, absoluteLocale, code)) return false;
        if (!prologueBattle && !code.empty() && !hasStoryAssets(story)) return false;
        if (!flushHistory()) return false;
        story_ = std::move(story);
        saves_ = saves;
        trail_ = {story_.start};
        read_.clear();
        endings_.clear();
        pendingRead_ = {};
        pendingEndings_ = {};
        if (story_.reactLayout && !saves_.empty()) {
            pendingRead_.load(readHistoryPath(), read_, [this](const auto& node) { return isReadable(node); });
            pendingEndings_.load(endingHistoryPath(), endings_, validKey);
        }
        presentation_ = {};
        presentation_.apply(page());
        return true;
    }
    const auto& labels() const { return story_.ui; }
    const Page& page() const { return story_.pages.at(trail_.back()); }
    const Page& page(const std::string& id) const { return story_.pages.at(id); }
    std::optional<BattlePreset> resolvedBattlePreset() const {
        auto preset = page().battlePreset;
        if (!preset || preset->player != 255) return preset;
        const auto actor = lastPlayerActor();
        if (!actor) return {};
        preset->player = *actor;
        return preset;
    }
    const CreditsArt* creditsArt() const {
        const auto& credits = page().credits;
        if (!credits || credits->actors.empty()) return nullptr;
        const auto actor = lastPlayerActor();
        const auto match = std::find_if(credits->actors.begin(), credits->actors.end(),
                                        [&](const auto& art) { return actor == art.actor; });
        return match == credits->actors.end() ? nullptr : &*match;
    }
    std::optional<unsigned> lastPlayerActor() const {
        for (auto it = trail_.rbegin(); it != trail_.rend(); ++it) {
            const auto& prior = page(*it);
            if (prior.playerActor) return prior.playerActor;
            if (prior.battlePreset && prior.battlePreset->player != 255) return prior.battlePreset->player;
        }
        return {};
    }
    const std::string& id() const { return trail_.back(); }
    const std::vector<std::string>& trail() const { return trail_; }
    const std::vector<EndingTitle>& endingTitles() const { return story_.endingTitles; }
    bool clearedEnding(const std::string& node) const { return endings_.count(node) != 0; }
    const Presentation& presentation() const { return presentation_; }
    bool stackedLayout() const { return story_.stackedLayout; }
    bool reactLayout() const { return story_.reactLayout; }
    void restart() {
        trail_ = {story_.start};
        presentation_ = {};
        presentation_.apply(page());
    }
    bool wasRead() const { return read_.count(id()) != 0; }
    bool markRead() {
        rememberRead(id());
        return flushHistory();
    }
    bool flushHistory() const {
        if (saves_.empty()) return true;
        const auto reads = readHistoryPath(), endings = endingHistoryPath();
        const bool writeReads = pendingRead_.needsFlush(reads);
        const bool writeEndings = pendingEndings_.needsFlush(endings);
        if (!writeReads && !writeEndings) return true;
        std::error_code error;
        std::filesystem::create_directories(saves_, error);
        if (!error) {
            const bool readOk = !writeReads || pendingRead_.append(reads, read_,
                [this](const auto& node) { return isReadable(node); });
            const bool endingsOk = !writeEndings || pendingEndings_.append(endings, endings_, validKey);
            if (readOk && endingsOk) return true;
        }
        OutputDebugStringW(L"VN: history write failed, will retry in ");
        OutputDebugStringW(saves_.c_str());
        OutputDebugStringW(L"\n");
        return false;
    }
    bool linear() const { return !page().next.empty() && page().next != "-"; }
    bool advance() { return linear() && move(page().next); }
    void skipScenesBeforeReadDialogue() {
        if (!page().sceneFrames) return;
        // Only collapse timed cues when the next dialogue has already been read.
        const std::string* target = &page().next;
        for (size_t remaining = story_.pages.size(); remaining > 0; --remaining) {
            if (target->empty() || *target == "-") return;
            const auto& cue = page(*target);
            if (!cue.sceneFrames) {
                if (cue.choices.empty() && !cue.text.empty() && cue.battleResults.empty() && read_.count(*target)) {
                    while (id() != *target && advance()) {}
                }
                return;
            }
            target = &cue.next;
        }
    }
    bool choose(size_t index) {
        return index < page().choices.size() && move(page().choices[index].next);
    }
    bool battleResult(BattleResult result) {
        const auto& current = page();
        if (current.battleResults.empty()) return false;
        if (result == BattleResult::Win && current.battleUnlock) {
            const auto& unlock = *current.battleUnlock;
            if (std::all_of(unlock.endings.begin(), unlock.endings.end(),
                            [this](const std::string& ending) { return endings_.count(ending) != 0; }))
                return move(unlock.victory);
        }
        return move(current.battleResults[static_cast<size_t>(result)]);
    }
    bool save(unsigned slot, const std::vector<char>& thumbnail = {}) const {
        return slot >= 1 && slot <= SaveSlots && saveAt(slotPath(slot), thumbnail);
    }
    bool load(unsigned slot) {
        return slot >= 1 && slot <= SaveSlots && loadAt(slotPath(slot));
    }
    std::optional<SaveSlot> slotInfo(unsigned slot) const {
        return slot >= 1 && slot <= SaveSlots ? slotInfoAt(slotPath(slot)) : std::nullopt;
    }
    bool checkpoint(Checkpoint kind, const std::vector<char>& thumbnail = {}) const {
        return saveAt(checkpointPath(kind), thumbnail);
    }
    bool loadCheckpoint(Checkpoint kind) {
        return loadAt(checkpointPath(kind));
    }
    std::optional<SaveSlot> checkpointInfo(Checkpoint kind) const {
        return slotInfoAt(checkpointPath(kind));
    }
    std::wstring routeLabel() const { return saveRoute(trail_); }
private:
    bool isReadable(const std::string& node) const {
        const auto found = story_.pages.find(node);
        return found != story_.pages.end() && !found->second.text.empty() && found->second.battleResults.empty();
    }

    std::filesystem::path readHistoryPath() const {
        return saves_ / (std::to_wstring(story_.saveIdentity()) + L"-read.log");
    }

    std::filesystem::path endingHistoryPath() const {
        return saves_ / (std::to_wstring(story_.saveIdentity()) + L"-endings.log");
    }

    // Session membership is immediate. Only confirmed writes leave the queue.
    struct PendingHistory {
        using Ids = std::unordered_set<std::string>;
        using File = std::unique_ptr<FILE, decltype(&std::fclose)>;
        std::vector<std::string> ids;
        Ids external;
        __int64 confirmed = 0;

        // Only a newline commits a record. Keep the byte offset before any torn tail.
        template<class Valid>
        static bool readRecords(FILE* file, Ids& records, Valid valid, __int64& offset) {
            if (_fseeki64(file, offset, SEEK_SET)) return false;
            std::string line;
            auto pos = offset;
            for (int ch; (ch = std::fgetc(file)) != EOF;) {
                ++pos;
                if (ch != '\n') {
                    line.push_back(static_cast<char>(ch));
                    continue;
                }
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (valid(line)) records.insert(line);
                line.clear();
                offset = pos;
            }
            return !std::ferror(file);
        }

        template<class Valid>
        void load(const std::filesystem::path& path, Ids& session, Valid valid) {
            File file(_wfsopen(path.c_str(), L"rb", _SH_DENYWR), &std::fclose);
            if (file) readRecords(file.get(), session, valid, confirmed);
        }

        bool needsFlush(const std::filesystem::path& path) const {
            if (!ids.empty()) return true;
            if (!confirmed) return false;
            std::error_code error;
            const auto bytes = std::filesystem::file_size(path, error);
            return error || bytes < static_cast<std::uintmax_t>(confirmed);
        }

        template<class Valid>
        bool append(const std::filesystem::path& path, const Ids& session, Valid valid) {
            // Hold exclusive write access from inspection through repair and append.
            File file(_wfsopen(path.c_str(), L"a+b", _SH_DENYWR), &std::fclose);
            if (!file) return false;
            const auto end = _filelengthi64(_fileno(file.get()));
            if (end < 0) return false;
            const bool shortened = end < confirmed;
            auto offset = shortened ? 0 : confirmed;
            if (shortened) external.clear();
            if (!readRecords(file.get(), external, valid, offset)) return false;
            if (end > offset && _chsize_s(_fileno(file.get()), offset)) return false;
            if (shortened) {
                ids.clear();
                for (const auto& node : session)
                    if (!external.count(node)) ids.push_back(node);
            }
            confirmed = offset;
            if (_fseeki64(file.get(), offset, SEEK_SET)) return false;
            for (const auto& node : ids) {
                if (external.count(node)) continue;
                if (std::fwrite(node.data(), 1, node.size(), file.get()) != node.size() ||
                    std::fputc('\n', file.get()) == EOF) return false;
            }
            if (std::fflush(file.get())) return false;
            const auto written = _ftelli64(file.get());
            if (std::fclose(file.release()) || written < 0) return false;
            confirmed = written;
            ids.clear();
            return true;
        }
    };

    void rememberRead(const std::string& node) {
        if (isReadable(node) && read_.insert(node).second && story_.reactLayout && !saves_.empty())
            pendingRead_.ids.push_back(node);
    }

    void markEnding() {
        if (page().credits && endings_.insert(id()).second && !saves_.empty())
            pendingEndings_.ids.push_back(id());
    }

    bool saveAt(const std::filesystem::path& path, const std::vector<char>& thumbnail) const {
        if (saves_.empty() || (!thumbnail.empty() && thumbnail.size() != ThumbnailBytes) ||
            !flushHistory()) return false;
        return player_common::writeAtomicFile(path, [&](std::ofstream& file) {
            file << "MBAACC-VN2 " << story_.saveIdentity() << ' ' << trail_.size()
                 << ' ' << read_.size() << ' ' << thumbnail.size() << '\n';
            for (const auto& node : trail_) file << node << '\n';
            for (const auto& node : read_) file << node << '\n';
            if (!thumbnail.empty()) file.write(thumbnail.data(), static_cast<std::streamsize>(thumbnail.size()));
        });
    }
    bool loadAt(const std::filesystem::path& path) {
        SaveRecord record;
        if (!readSlot(path, record)) return false;
        trail_ = std::move(record.trail);
        if (story_.reactLayout) {
            for (const auto& node : record.read) rememberRead(node);
        } else read_ = std::move(record.read);
        presentation_ = {};
        for (const auto& node : trail_) presentation_.apply(page(node));
        markEnding();
        flushHistory();
        return true;
    }
    std::optional<SaveSlot> slotInfoAt(const std::filesystem::path& path) const {
        SaveRecord record;
        if (!readSlot(path, record, false)) return {};
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        FILETIME local{};
        SYSTEMTIME time{};
        wchar_t formatted[32]{};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attr) &&
            FileTimeToLocalFileTime(&attr.ftLastWriteTime, &local) && FileTimeToSystemTime(&local, &time))
            swprintf_s(formatted, L"%04d-%02d-%02d %02d:%02d", time.wYear, time.wMonth, time.wDay,
                       time.wHour, time.wMinute);
        return SaveSlot{page(record.trail.back()).text, formatted, saveRoute(record.trail), std::move(record.thumbnail)};
    }
    struct SaveRecord {
        std::vector<std::string> trail;
        std::unordered_set<std::string> read;
        std::vector<char> thumbnail;
    };
    std::wstring saveRoute(const std::vector<std::string>& trail) const {
        if (!story_.reactLayout || trail.empty()) return {};
        // Explicit chapter titles take precedence over either legacy battle outcome.
        const auto battle = story_.pages.find("first_battle");
        const auto* outcomes = battle != story_.pages.end() && battle->second.battleResults.size() == 3
            ? &battle->second.battleResults : nullptr;
        const auto label = [&](const char* key, const wchar_t* legacy) {
            const auto found = story_.ui.find(key);
            return found == story_.ui.end() ? legacy : found->second.c_str();
        };
        const wchar_t* fallback = nullptr;
        for (auto it = trail.rbegin(); it != trail.rend(); ++it) {
            const auto title = story_.chapterTitles.find(*it);
            if (title != story_.chapterTitles.end()) return title->second;
            if (!fallback && outcomes) {
                if (*it == (*outcomes)[0]) fallback = label("chapter.mb02_2", L"B · 阿特拉斯之女");
                else if (*it == (*outcomes)[1]) fallback = label("chapter.mb03_3", L"C · 阿特拉斯的炼金术师");
            }
        }
        if (!outcomes) return {};
        if (fallback) return fallback;
        return trail.back().compare(0, 5, "mb00_") == 0 ? label("chapter.mb00_2", L"共通 · 序章") : label("chapter.mb01_2", L"A · 邂逅与再来");
    }
    bool readSlot(const std::filesystem::path& path, SaveRecord& record, bool collectRead = true) const {
        if (saves_.empty()) return false;
        std::ifstream file(path, std::ios::binary);
        std::string format, node;
        unsigned long long revision = 0;
        size_t count = 0, readCount = 0, bytes = 0;
        if (!(file >> format >> revision >> count) ||
            revision != story_.saveIdentity() || count == 0 || count > 100000) return false;
        const bool legacy = format == "MBAACC-VN1";
        if (!legacy && (format != "MBAACC-VN2" || !(file >> readCount >> bytes) ||
                        readCount > story_.pages.size() || (bytes != 0 && bytes != ThumbnailBytes)))
            return false;
        record.trail.reserve(count);
        const Page* previous = nullptr;
        for (size_t i = 0; i < count; ++i) {
            if (!(file >> node)) return false;
            const auto found = story_.pages.find(node);
            if (found == story_.pages.end()) return false;
            if (i == 0 ? node != story_.start : !hasEdge(*previous, node)) return false;
            previous = &found->second;
            record.trail.push_back(std::move(node));
        }
        if (legacy) {
            while (file >> node) {
                if (!story_.pages.count(node)) return false;
                if (collectRead) record.read.insert(std::move(node));
            }
            return file.eof() && !file.bad();
        }
        if (collectRead) record.read.reserve(readCount);
        for (size_t i = 0; i < readCount; ++i) {
            if (!(file >> node) || !story_.pages.count(node)) return false;
            if (collectRead) record.read.insert(std::move(node));
        }
        if (file.get() != '\n') return false;
        record.thumbnail.resize(bytes);
        if (bytes && !file.read(record.thumbnail.data(), static_cast<std::streamsize>(bytes))) return false;
        return file.peek() == std::char_traits<char>::eof() && !file.bad();
    }
    static bool hasEdge(const Page& page, const std::string& target) {
        if (page.next == target && page.next != "-") return true;
        for (const auto& choice : page.choices) if (choice.next == target) return true;
        for (const auto& result : page.battleResults) if (result == target) return true;
        return page.battleUnlock && page.battleUnlock->victory == target;
    }
    bool move(const std::string& target) {
        rememberRead(id());
        trail_.push_back(target);
        presentation_.apply(page());
        markEnding();
        flushHistory();
        return true;
    }
    std::filesystem::path slotPath(unsigned slot) const {
        return saves_ / (std::to_wstring(story_.saveIdentity()) + L"-slot-" + std::to_wstring(slot) + L".sav");
    }
    std::filesystem::path checkpointPath(Checkpoint kind) const {
        const wchar_t* suffix = kind == Checkpoint::Battle ? L"-auto-battle.sav" : L"-auto-choice.sav";
        return saves_ / (std::to_wstring(story_.saveIdentity()) + suffix);
    }
    Story story_;
    Presentation presentation_;
    std::filesystem::path saves_;
    std::vector<std::string> trail_;
    std::unordered_set<std::string> read_;
    std::unordered_set<std::string> endings_;
    mutable PendingHistory pendingRead_, pendingEndings_;
};
}
