#pragma once
// Heroine12 AdSphere / SphereScript virtual machine (800x600 canvas, 8 image layers, 3 message layers).

#include <charconv>
#include <deque>
#include <filesystem>
#include <fstream>
#include <random>
#include <type_traits>
#include <unordered_set>

#include "../../../../vn_ingame/third_party/json.hpp"
#include "audio.h"
#include "script_types.h"

namespace heroine12 {

class ScriptVM {
    enum class TagId : uint8_t {
        Other = 0,
        Label,
        Macro,
        EndMacro,
        If,
        Elsif,
        Else,
        EndIf,
        EndIgnore,
        EndIndent,
        Eval,
        Text,
        Ch,
        Emb,
        R,
        L,
        P,
        Lr,
        WaitClick,
        S,
        Er,
        Cm,
        Ct,
        Current,
        Locate,
        Position,
        DefFont,
        Font,
        ResetFont,
        DefStyle,
        Style,
        ResetStyle,
        Delay,
        Nowait,
        EndNowait,
        ClickSkip,
        History,
        Glyph,
        Button,
        Image,
        Layopt,
        Backlay,
        Copylay,
        Trans,
        Wt,
        StopTrans,
        Move,
        Wm,
        StopMove,
        Quake,
        Wq,
        StopQuake,
        Wait,
        Wc,
        Jump,
        Call,
        Return,
        PlayBgm,
        FadeInBgm,
        XchgBgm,
        FadeOutBgm,
        StopBgm,
        PauseBgm,
        ResumeBgm,
        BgmOpt,
        FadeBgm,
        PlaySe,
        FadeInSe,
        StopSe,
        FadeOutSe,
        SeOpt,
        Ws,
        Wf,
        Wb,
        Wl,
        HideMsg,
        ResetFg,
        White,
        Black,
        Bg,
        CallBattle,
        Face,
        Uface,
        Ending,
        Pg,
    };

    static TagId classifyTag(std::string_view name) {
        static const std::unordered_map<std::string_view, TagId> kTable = {
            {"label", TagId::Label},         {"macro", TagId::Macro},
            {"endmacro", TagId::EndMacro},   {"if", TagId::If},
            {"elsif", TagId::Elsif},         {"else", TagId::Else},
            {"endif", TagId::EndIf},         {"endignore", TagId::EndIgnore},
            {"endindent", TagId::EndIndent}, {"eval", TagId::Eval},
            {"text", TagId::Text},           {"ch", TagId::Ch},
            {"emb", TagId::Emb},             {"r", TagId::R},
            {"l", TagId::L},                 {"p", TagId::P},
            {"lr", TagId::Lr},               {"waitclick", TagId::WaitClick},
            {"s", TagId::S},                 {"er", TagId::Er},
            {"cm", TagId::Cm},               {"ct", TagId::Ct},
            {"current", TagId::Current},     {"locate", TagId::Locate},
            {"position", TagId::Position},   {"deffont", TagId::DefFont},
            {"font", TagId::Font},           {"resetfont", TagId::ResetFont},
            {"defstyle", TagId::DefStyle},   {"style", TagId::Style},
            {"resetstyle", TagId::ResetStyle},
            {"delay", TagId::Delay},         {"nowait", TagId::Nowait},
            {"endnowait", TagId::EndNowait}, {"clickskip", TagId::ClickSkip},
            {"history", TagId::History},     {"o2_prov_glyph", TagId::Glyph},
            {"glyph", TagId::Glyph},         {"button", TagId::Button},
            {"image", TagId::Image},         {"layopt", TagId::Layopt},
            {"backlay", TagId::Backlay},     {"copylay", TagId::Copylay},
            {"trans", TagId::Trans},         {"wt", TagId::Wt},
            {"stoptrans", TagId::StopTrans}, {"move", TagId::Move},
            {"wm", TagId::Wm},               {"stopmove", TagId::StopMove},
            {"quake", TagId::Quake},         {"wq", TagId::Wq},
            {"stopquake", TagId::StopQuake}, {"wait", TagId::Wait},
            {"wc", TagId::Wc},               {"jump", TagId::Jump},
            {"call", TagId::Call},           {"return", TagId::Return},
            {"playbgm", TagId::PlayBgm},     {"fadeinbgm", TagId::FadeInBgm},
            {"xchgbgm", TagId::XchgBgm},     {"fadeoutbgm", TagId::FadeOutBgm},
            {"stopbgm", TagId::StopBgm},     {"pausebgm", TagId::PauseBgm},
            {"resumebgm", TagId::ResumeBgm}, {"bgmopt", TagId::BgmOpt},
            {"fadebgm", TagId::FadeBgm},     {"playse", TagId::PlaySe},
            {"fadeinse", TagId::FadeInSe},   {"stopse", TagId::StopSe},
            {"fadeoutse", TagId::FadeOutSe}, {"seopt", TagId::SeOpt},
            {"ws", TagId::Ws},               {"wf", TagId::Wf},
            {"wb", TagId::Wb},               {"wl", TagId::Wl},
            {"hidemsg", TagId::HideMsg},     {"resetfg", TagId::ResetFg},
            {"white", TagId::White},         {"black", TagId::Black},
            {"bg", TagId::Bg},               {"callbattle", TagId::CallBattle},
            {"face", TagId::Face},           {"uface", TagId::Uface},
            {"ending", TagId::Ending},       {"pg", TagId::Pg},
        };
        const auto it = kTable.find(name);
        return it != kTable.end() ? it->second : TagId::Other;
    }

  public:
    static constexpr int VirtualW = 800;
    static constexpr int VirtualH = 600;
    static constexpr int NumImages = 8;
    static constexpr int NumMsgs = 3;
    static constexpr size_t MaxStackDepth = 128;
    static constexpr int MaxQuakeMs = 60000;
    enum class Fault { None, ParserDepth, StackDepth, ExecutionBudget };

    Fault fault() const {
        return fault_;
    }

    struct YokokuCue {
        unsigned tMs = 0;
        std::wstring text;
    };

    // --- Configuration & Asset Providers ---

    void setLocale(const std::string& code) {
        japanese_ = code == "jpn";
        western_ = westernLocale(code);
        korean_ = code == "kor";
        bumpScene();
    }

    void setProviders(ImageDimsProvider prov) {
        prov_ = std::move(prov);
    }

    void setAudio(AudioMixer* audio, std::filesystem::path soundDir) {
        audio_ = audio;
        soundDir_ = std::move(soundDir);
    }

    void setEmbDisplayMap(std::unordered_map<std::string, std::string> map) {
        embDisplayMap_ = std::move(map);
    }

    void setYokokuSubtitles(std::unordered_map<std::string, std::vector<YokokuCue>> map) {
        // A later row supersedes all earlier rows with an equal or later start time.
        for (auto& [key, cues] : map) {
            size_t count = 0;
            for (auto& cue : cues) {
                while (count && cues[count - 1].tMs >= cue.tMs) {
                    --count;
                }
                if (&cues[count] != &cue) {
                    cues[count] = std::move(cue);
                }
                ++count;
            }
            cues.resize(count);
        }
        yokokuSubs_ = std::move(map);
    }

    // --- Chapter Loading & Reset ---

    bool loadChapter(const std::filesystem::path& chapterJsonPath, int chapterId) {
        std::ifstream in(chapterJsonPath, std::ios::binary);
        return loadChapter(in, chapterId);
    }

    bool loadChapter(std::istream& in, int chapterId) try {
        reset();
        if (!in) {
            return false;
        }
        nlohmann::json root = nlohmann::json::parse(in, nullptr, false);
        if (root.is_discarded() || !root.is_object()) {
            return false;
        }

        struct ResetOnFail {
            ScriptVM* vm;

            ~ResetOnFail() {
                if (vm && !vm->loaded_) {
                    vm->reset();
                }
            }
        } resetGuard{this};

        // Preserve diagnostics when the player returns to the clock after a chapter.
        // Start new counters only when loading the next script.
        evalErrors_ = executedSteps_ = 0;
        lastEvalError_.clear();
        chapterId_ = chapterId;

        auto loadLowerMap = [&](const char* key, std::unordered_map<std::string, std::string>& dst) {
            if (auto it = root.find(key); it != root.end() && it->is_object()) {
                for (auto entry = it->begin(); entry != it->end(); ++entry) {
                    if (entry.value().is_string()) {
                        dst[toLowerAscii(entry.key())] = entry.value().get<std::string>();
                    }
                }
            }
        };
        loadLowerMap("imagelist", imagelist_);
        loadLowerMap("soundlist", soundlist_);
        {
            const nlohmann::json defaults = nlohmann::json::object();
            const auto mkfIt = root.find("mkf");
            const auto& m = (mkfIt != root.end() && mkfIt->is_object()) ? *mkfIt : defaults;
            auto numOf = [&](const char* k, int def) {
                const auto it = m.find(k);
                if (it == m.end()) {
                    return def;
                }
                if (it->is_string()) {
                    return static_cast<int>(scriptNumber(it->get_ref<const std::string&>(), def));
                }
                if (it->is_number()) {
                    const double val = it->get<double>();
                    return (std::isfinite(val) && val >= INT_MIN && val <= INT_MAX)
                               ? static_cast<int>(val)
                               : def;
                }
                return def;
            };
            posXLeft_ = numOf("scPositionX_left", 160);
            posXLeftCenter_ = numOf("scPositionX_left_center", 240);
            posXCenter_ = numOf("scPositionX_center", 320);
            posXRightCenter_ = numOf("scPositionX_right_center", 400);
            posXRight_ = numOf("scPositionX_right", 480);
            glyphLine_ =
                toLowerAscii(m.value("messageLayerDefaultGlyphLine", std::string("linebreak")));
            glyphPage_ =
                toLowerAscii(m.value("messageLayerDefaultGlyphPage", std::string("pagebreak")));
            glyphFix_ = m.value("messageLayerDefaultGlyphFixed", std::string("false")) == "true";
            glyphX_ = numOf("messageLayerDefaultGlyphX", 0);
            glyphY_ = numOf("messageLayerDefaultGlyphY", 0);
        }

        const auto scriptIt = root.find("script");
        if (scriptIt == root.end() || !scriptIt->is_array() || scriptIt->empty()) {
            return false;
        }
        const auto& arr = *scriptIt;
        script_.reserve(arr.size());
        tagIds_.reserve(arr.size());
        std::vector<size_t> openIfs;
        for (size_t i = 0; i < arr.size(); ++i) {
            const auto& item = arr[i];
            ScriptNode node;
            node.name = toLowerAscii(item.value("name", std::string()));
            const TagId tag = classifyTag(node.name);
            if (auto vit = item.find("vars"); vit != item.end() && vit->is_object()) {
                for (auto it = vit->begin(); it != vit->end(); ++it) {
                    const std::string key = toLowerAscii(it.key());
                    ScriptArg arg;
                    if (it.value().is_object()) {
                        const auto& vo = it.value();
                        if (auto valIt = vo.find("val"); valIt != vo.end()) {
                            if (valIt->is_string()) {
                                arg.val = valIt->get_ref<const std::string&>();
                            } else if (valIt->is_number()) {
                                arg.val = valIt->dump();
                            } else if (valIt->is_boolean()) {
                                arg.val = valIt->get<bool>() ? "true" : "false";
                            }
                        }
                        if (auto typeIt = vo.find("type");
                            typeIt != vo.end() && typeIt->is_string()) {
                            arg.type = typeIt->get_ref<const std::string&>();
                        }
                        if (auto defIt = vo.find("default");
                            defIt != vo.end() && !defIt->is_boolean()) {
                            arg.hasDefault = true;
                            arg.defaultVal = defIt->is_string()
                                                 ? defIt->get_ref<const std::string&>()
                                                 : defIt->dump();
                        }
                    } else if (it.value().is_string()) {
                        arg.val = it.value().get_ref<const std::string&>();
                    }
                    node.vars[key] = std::move(arg);
                }
            }
            // Index nested branches once. Expressions still run in the current JS environment.
            if (tag == TagId::If) {
                if (openIfs.size() >= MaxStackDepth) {
                    return false;
                }
                openIfs.push_back(i);
                branches_[i].push_back({i, i});
            } else if (!openIfs.empty() &&
                       (tag == TagId::Elsif || tag == TagId::Else || tag == TagId::EndIf)) {
                auto& group = branches_.at(openIfs.back());
                group.back().end = i;
                if (tag == TagId::EndIf) {
                    openIfs.pop_back();
                } else {
                    group.push_back({i, i});
                }
            } else if (tag == TagId::Label) {
                auto it = node.vars.find("name");
                if (it != node.vars.end()) {
                    // adSphere's jumpLabel and jumpButtonLabel both scan from the start.
                    labels_.emplace(toLowerAscii(it->second.val), i);
                }
            }
            script_.push_back(std::move(node));
            tagIds_.push_back(tag);
        }
        if (!openIfs.empty()) {
            return false;
        }
        if (auto it = root.find("speech_breaks"); it != root.end()) {
            if (!it->is_array()) {
                return false;
            }
            for (const auto& name : *it) {
                speechBreaks_.insert(name.get<std::string>());
            }
        }
        // Old packages have one whole string per unit. New ones also identify
        // fragments that belong AFTER an intervening wait, move or macro call.
        // Keep all script indices intact, including labels and macro returns.
        if (auto cuesIt = root.find("text_cues"); cuesIt != root.end()) {
            if (!cuesIt->is_array()) {
                return false;
            }
            for (const auto& cue : *cuesIt) {
                const auto validIndex = [](const nlohmann::json& value) {
                    return value.is_number_unsigned() && value.get<uint64_t>() <= SIZE_MAX;
                };
                if (!validIndex(cue.at("pc"))) {
                    return false;
                }
                const size_t pc = cue.at("pc").get<size_t>();
                if (pc >= script_.size() || script_[pc].name != "text") {
                    return false;
                }
                auto textIt = script_[pc].vars.find("text");
                if (textIt == script_[pc].vars.end()) {
                    return false;
                }
                auto& text = textIt->second.val;
                if (cue.at("append_r").get<bool>()) {
                    text += '\n';
                }
                size_t prior = pc;
                const auto& cuts = cue.at("cuts");
                if (!cuts.is_array()) {
                    return false;
                }
                for (const auto& cut : cuts) {
                    if (!cut.is_array() || cut.size() != 2 || !validIndex(cut[0]) ||
                        !validIndex(cut[1])) {
                        return false;
                    }
                    const size_t before = cut.at(0).get<size_t>();
                    if (before <= prior || before >= script_.size()) {
                        return false;
                    }
                    prior = before;
                }
                for (auto it = cuts.rbegin(); it != cuts.rend(); ++it) {
                    const size_t at = it->at(1).get<size_t>();
                    if (at > text.size() || (at < text.size() && (text[at] & 0xC0) == 0x80)) {
                        return false;
                    }
                    if (!textBefore_.emplace(it->at(0).get<size_t>(), text.substr(at)).second) {
                        return false;
                    }
                    text.resize(at);
                }
            }
        }

        // Initialize default layers matching mkf
        baseFore_.visible = baseBack_.visible = true;
        baseFore_.hasFill = baseBack_.hasFill = true;
        baseFore_.fillColor = baseBack_.fillColor = 0xFF333333u;
        for (int i = 0; i < NumMsgs; ++i) {
            msgFore_[i].visible = (i == 0);
            msgBack_[i].visible = false;
        }
        curMsgIdx_ = 0;
        curMsgBack_ = false;
        loaded_ = true;
        bumpScene();
        return true;
    } catch (const nlohmann::json::exception&) {

        return false;
    }

    void reset() {
        loaded_ = false;
        chapterId_ = 0;
        finished_ = false;
        fault_ = Fault::None;
        exhausted_ = 0;
        pc_ = 0;
        sStop_ = false;
        clickWait_ = ClickWait::None;
        waitGlyphMs_ = 0;
        consumedInput_ = false;
        textBefore_.clear();
        speechBreaks_.clear();
        prefixDone_ = false;
        clickSkip_ = true;
        nowait_ = false;
        msgSpeedMs_ = 10;
        waitActive_ = false;
        waitElapsedMs_ = 0.0;
        waitDurationMs_ = 0.0;
        waitCanSkip_ = true;
        audioWait_ = AudioWait::None;
        waitSeBuf_ = 0;
        audioWaitCanSkip_ = false;
        typingActive_ = false;
        typingQueue_.clear();
        autoWaitMs_ = 0.0;
        autoPlayUnits_ = 0.0;
        unpausedDialogue_ = false;
        typingAccumMs_ = 0.0;
        posXLeft_ = 160;
        posXLeftCenter_ = 240;
        posXCenter_ = 320;
        posXRightCenter_ = 400;
        posXRight_ = 480;
        glyphLine_ = "linebreak";
        glyphPage_ = "pagebreak";
        glyphFix_ = false;
        glyphX_ = 0;
        glyphY_ = 0;
        macroReading_.clear();
        macros_.clear();
        macroStack_.clear();
        callStack_.clear();
        ifStack_.clear();
        env_ = JsEnv{};
        script_.clear();
        tagIds_.clear();
        resolvedArgs_.clear();
        resolvedOwned_.clear();
        branches_.clear();
        labels_.clear();
        imagelist_.clear();
        soundlist_.clear();
        baseFore_ = ImageLayerState{};
        baseBack_ = ImageLayerState{};
        imgFore_ = {};
        imgBack_ = {};
        msgFore_ = {};
        msgBack_ = {};
        baseSyncedFromFore_ = false;
        imgSyncedFromFore_.fill(false);
        msgSyncedFromFore_.fill(false);
        hasActiveMove_ = false;
        hasBlockingMove_ = false;
        curMsgIdx_ = 0;
        curMsgBack_ = false;
        trans_ = TransState{};
        quake_ = QuakeState{};
        selectedButton_ = 0;
        historyOutput_ = true;
        history_.clear();
        activeYokokuKey_.clear();
        activeYokokuAudioStarted_ = false;
        activeYokokuElapsedMs_ = 0.0;
        rng_.seed(20130401u);
        bumpScene();
    }

    // --- Frame Simulation & User Input ---

    // Main simulation step (called every frame at dtMs, e.g. 16.67ms)
    void update(double dtMs, bool autoPlay = false, bool fastForward = false) {
        if (!loaded_ || fault_ != Fault::None || finished_ || !std::isfinite(dtMs) || dtMs < 0.0) {
            return;
        }
        // A manual input can run commands immediately up to the next blocker.
        // That blocker did not exist for the preceding frame's elapsed time.
        if (consumedInput_) {
            consumedInput_ = false;
            autoPlay = fastForward = false;
            dtMs = 0.0;
        }
        const bool skip = fastForward && clickSkip_;
        if (isWaitingClick()) {
            waitGlyphMs_ = std::fmod(waitGlyphMs_ + dtMs, 1200.0);
        }
        const double effDt = skip ? dtMs * 6.0 : dtMs;
        if (!activeYokokuKey_.empty()) {
            activeYokokuElapsedMs_ += dtMs;
        }

        // 1. Update animations
        if (hasActiveMove_) {
            const bool waitRealtime = waitActive_ && !(waitCanSkip_ && clickSkip_);
            bool stillActive = false;
            bool stillBlocking = false;
            forEachLayer([&](auto& layer) {
                if (!layer.move.active) {
                    return;
                }
                // In particular the credit fades run alongside unskippable waits.
                const bool realtime =
                    waitRealtime || (layer.move.stopGame && !layer.move.canSkip);
                updateMoveNoRefresh(layer, realtime ? dtMs : effDt);
                if (layer.move.active) {
                    stillActive = true;
                    if (layer.move.stopGame) {
                        stillBlocking = true;
                    }
                }
            });
            hasActiveMove_ = stillActive;
            hasBlockingMove_ = stillBlocking;
        }
        if (trans_.active) {
            const double step = trans_.canSkip ? effDt : dtMs;
            trans_.elapsedMs += step;
            if (step > 0.0) {
                ++visualRev_;
            }
            if (trans_.elapsedMs >= trans_.durationMs) {
                finishTrans();
            }
        }
        if (quake_.active) {
            const double step = quake_.canSkip ? effDt : dtMs;
            quake_.elapsedMs += step;
            if (step > 0.0) {
                ++visualRev_;
            }
            if (quake_.elapsedMs >= quake_.durationMs || quake_.keyframes.size() < 2) {
                quake_.active = false;
                quake_.curX = quake_.curY = 0.0;
                quake_.stopGame = false;
                ++visualRev_;
            } else {
                // Uniform 50 ms keyframes, except for a possibly shorter final interval.
                const size_t seg = (std::min)(static_cast<size_t>(quake_.elapsedMs / 50.0),
                                              quake_.keyframes.size() - 2);
                const double t0 = seg * 50.0;
                const double t1 = (std::min)(t0 + 50.0, quake_.durationMs);
                const double frac = (quake_.elapsedMs - t0) / (t1 - t0);
                const auto& from = quake_.keyframes[seg];
                const auto& to = quake_.keyframes[seg + 1];
                quake_.curX = from.first + (to.first - from.first) * frac;
                quake_.curY = from.second + (to.second - from.second) * frac;
            }
        }

        // 2. Typewriter reveal
        if (typingActive_) {
            if (skip || nowait_ || msgSpeedMs_ < 4) {
                flushTyping();
            } else {
                typingAccumMs_ += effDt;
                while (typingActive_ && typingAccumMs_ >= static_cast<double>(msgSpeedMs_)) {
                    typingAccumMs_ -= static_cast<double>(msgSpeedMs_);
                    emitOneTypedGlyph();
                }
            }
        }

        // 3. Timed waits (respect canskip=0 in real time even when Ctrl fast-forward is held!)
        if (waitActive_) {
            waitElapsedMs_ += ((waitCanSkip_ && clickSkip_) ? effDt : dtMs);
            if (waitElapsedMs_ >= waitDurationMs_) {
                waitActive_ = false;
            }
        }
        if (audioWait_ != AudioWait::None && !audioPending()) {
            audioWait_ = AudioWait::None;
        }

        // 4. Auto-play or fast-forward click handling
        if (skip) {
            autoWaitMs_ = 0.0;
            if (isWaitingClick() && !hasButtons()) {
                releaseClick();
            } else if (waitActive_ && waitCanSkip_ && clickSkip_) {
                waitActive_ = false;
            } else if (trans_.active && trans_.stopGame && trans_.canSkip) {
                finishTrans();
            }
        } else if (autoPlay && isWaitingClick() && !hasButtons()) {
            autoWaitMs_ += dtMs;
            if (autoWaitMs_ >= autoPlayDelayMs()) {
                autoWaitMs_ = 0.0;
                releaseClick();
            }
        } else {
            autoWaitMs_ = 0.0;
        }

        // 5. Run script commands until blocked
        runUntilBlocked();
    }

    // Confirm / Left-click action
    bool onConfirm() {
        if (!loaded_ || fault_ != Fault::None || finished_) {
            return false;
        }
        autoWaitMs_ = 0.0;
        consumedInput_ = true;

        // If buttons are active at [s], trigger currently selected button!
        auto* btns = activeButtons();
        if (btns && !btns->empty()) {
            const size_t idx = (std::min)(selectedButton_, btns->size() - 1);
            if (!activateButton(*btns, idx)) {
                consumedInput_ = false;
                return false;
            }
            return true;
        }

        // If typewriter is still revealing text, finish current line immediately
        if (typingActive_) {
            if (clickSkip_) {
                flushTyping();
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }

        // Skip skippable blocking transition/move/quake/wait
        if (trans_.active && trans_.stopGame) {
            if (trans_.canSkip && clickSkip_) {
                finishTrans();
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }
        if (anyBlockingMove()) {
            if (clickSkip_ && skipBlockingMoves()) {
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }
        if (quake_.active && quake_.stopGame) {
            if (quake_.canSkip && clickSkip_) {
                quake_.active = false;
                quake_.curX = quake_.curY = 0;
                quake_.stopGame = false;
                ++visualRev_;
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }
        if (waitActive_) {
            if (waitCanSkip_ && clickSkip_) {
                waitActive_ = false;
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }
        if (audioWait_ != AudioWait::None) {
            if (audioWaitCanSkip_ && clickSkip_) {
                skipAudioWait();
                runUntilBlocked();
            } else {
                consumedInput_ = false;
            }
            return true;
        }
        if (isWaitingClick()) {
            releaseClick();
            runUntilBlocked();
            return true;
        }
        consumedInput_ = false;
        return false;
    }

    bool canSkipWait() const {
        if (!clickSkip_) {
            return false;
        }
        if (waitActive_) {
            return waitCanSkip_;
        }
        if (trans_.active && trans_.stopGame) {
            return trans_.canSkip;
        }
        if (quake_.active && quake_.stopGame) {
            return quake_.canSkip;
        }
        if (audioWait_ != AudioWait::None) {
            return audioWaitCanSkip_;
        }
        if (!hasBlockingMove_) {
            return typingActive_;
        }
        // A single unskippable layer vetoes the whole group.
        bool hasSkippable = false;
        const bool hasUnskippable = anyLayer([&](const auto& layer) {
            const auto& move = layer.move;
            if (!move.active || !move.stopGame) {
                return false;
            }
            if (!move.canSkip) {
                return true;
            }
            hasSkippable = true;
            return false;
        });
        return !hasUnskippable && (hasSkippable || typingActive_);
    }

    // Only skip the current blocker. Never finish concurrent background effects
    // or let a menu action double as a dialogue click / battle selection.
    void forceSkipWait() {
        if (canSkipWait() && !hasButtons() && !isWaitingClick()) {
            onConfirm();
        }
    }

    bool onMoveSelection(int delta) {
        auto* btns = activeButtons();
        if (!btns || btns->empty()) {
            return false;
        }
        const int n = static_cast<int>(btns->size());
        int next = (static_cast<int>(selectedButton_) + delta) % n;
        if (next < 0) {
            next += n;
        }
        if (selectedButton_ != static_cast<size_t>(next)) {
            selectedButton_ = static_cast<size_t>(next);
            ++visualRev_;
        }
        return true;
    }

    bool onMouseMove(double vx, double vy) {
        const int layer = activeButtonLayer();
        if (layer < 0) {
            return false;
        }
        const auto& m = msgFore_[layer];
        const double lx = vx - m.x;
        const double ly = vy - m.y;
        for (size_t k = 0; k < m.buttons.size(); ++k) {
            const auto& b = m.buttons[k];
            if (lx >= b.x && lx <= b.x + b.w && ly >= b.y && ly <= b.y + b.h) {
                if (selectedButton_ != k) {
                    selectedButton_ = k;
                    ++visualRev_;
                }
                return true;
            }
        }
        return false;
    }

    bool onMouseClick(double vx, double vy) {
        if (!sStop_) {
            return onConfirm();
        }
        // A click on empty space must not select the highlighted command.
        return onMouseMove(vx, vy) && clickButton(selectedButton_);
    }

    bool clickButton(size_t idx) {
        // [trans] copies the next page before [wt] finishes. Only [s] arms its buttons.
        auto* buttons = activeButtons();
        return buttons && activateButton(*buttons, idx);
    }

    // --- Renderer & Audit Accessors ---

    bool finished() const {
        return finished_;
    }

    int chapterId() const {
        return chapterId_;
    }

    size_t pc() const {
        return pc_;
    }

    bool isWaitingClick() const {
        return clickWait_ != ClickWait::None && !typingActive_;
    }

    void resetAutoTimer() {
        autoWaitMs_ = 0;
    }

    double autoPlayDelayMs() const {
        if (autoPlayUnits_ <= 0.0) {
            return 2400.0;
        }
        return (std::clamp)(1500.0 + autoPlayUnits_ * 95.0, 1800.0, 7000.0);
    }

    bool isPageWait() const {
        return clickWait_ == ClickWait::Page;
    }

    bool showWaitGlyph() const {
        return isWaitingClick() && clickWait_ != ClickWait::Silent && !curMsgBack_;
    }

    unsigned waitGlyphMs() const {
        return static_cast<unsigned>(waitGlyphMs_);
    }

    std::pair<double, double> waitGlyphPosition(int height, int width = 0) const {
        if (glyphFix_) {
            return {glyphX_, glyphY_};
        }
        const auto& m = msgFore_[curMsgIdx_];
        double gx = m.x + m.curX;
        double gy = m.y + m.curY + m.activeLineHeight() + m.activeLineSpacing() - height;
        if (!m.anchored && !m.segments.empty() && m.curX == m.marginL &&
            m.segments.back().y < m.curY + m.activeLineSpacing()) {
            const auto& last = m.segments.back();
            gx = m.x + last.x + last.width + m.nowStyle.pitch;
            gy = m.y + last.y + m.activeLineHeight() - height;
        }
        if (width > 0 && m.dialogueFrame && !m.anchored) {
            const double maxX = m.x + m.width - m.marginR - width;
            if (gx > maxX) {
                gx = (std::max)(static_cast<double>(m.x + m.marginL), maxX);
            }
        }
        return {gx, gy};
    }

    bool isStoppedAtButtons() const {
        return hasButtons();
    }

    size_t selectedButton() const {
        return selectedButton_;
    }

    const std::string& glyphLine() const {
        return glyphLine_;
    }

    const std::string& glyphPage() const {
        return glyphPage_;
    }

    bool glyphFixed() const {
        return glyphFix_;
    }

    int currentMsgLayer() const {
        return curMsgIdx_;
    }

    bool currentMsgBack() const {
        return curMsgBack_;
    }

    const ImageLayerState& baseFore() const {
        return baseFore_;
    }

    const std::array<ImageLayerState, NumImages>& imgFore() const {
        return imgFore_;
    }

    const std::array<MsgLayerState, NumMsgs>& msgFore() const {
        return msgFore_;
    }

    const TransState& trans() const {
        return trans_;
    }

    const QuakeState& quake() const {
        return quake_;
    }

    const std::vector<std::wstring>& history() const {
        return history_;
    }

    std::vector<std::wstring> historySnapshot() const {
        auto snapshot = history_;
        for (const auto& m : msgFore_) {
            if (m.visible && m.textOpacity > 0 && !m.pendingHistory.empty()) {
                snapshot.push_back(m.revealedHistory());
            }
        }
        return snapshot;
    }

    const JsEnv& env() const {
        return env_;
    }

    const std::unordered_map<std::string, std::string>& imagelist() const {
        return imagelist_;
    }

    std::vector<ButtonItem>* activeButtons() {
        const int layer = activeButtonLayer();
        return layer < 0 ? nullptr : &msgFore_[layer].buttons;
    }

    bool hasButtons() const {
        return activeButtonLayer() >= 0;
    }

    std::wstring_view currentYokokuSubtitleView() const {
        if (finished_ || activeYokokuKey_.empty()) {
            return {};
        }
        auto it = yokokuSubs_.find(activeYokokuKey_);
        if (it == yokokuSubs_.end()) {
            return {};
        }
        unsigned ms = 0;
        if (audio_ && activeYokokuAudioStarted_) {
            if (!audio_->bgmPositionMsIfKey(activeYokokuKey_, ms)) {
                return {};
            }
        } else {
            if (activeYokokuElapsedMs_ >= 20000.0) {
                return {};
            }
            ms = static_cast<unsigned>(activeYokokuElapsedMs_);
        }
        const auto& cues = it->second;
        const auto next =
            std::upper_bound(cues.begin(), cues.end(), ms, [](unsigned time, const YokokuCue& cue) {
                return time < cue.tMs;
            });
        return next == cues.begin() ? std::wstring_view{} : std::wstring_view((next - 1)->text);
    }

    std::wstring currentYokokuSubtitle() const {
        return std::wstring(currentYokokuSubtitleView());
    }

    std::string resolveImageFile(const std::string& key) const {
        auto it = imagelist_.find(key);
        if (it == imagelist_.end() && hasUpperAscii(key)) {
            it = imagelist_.find(toLowerAscii(key));
        }
        return it != imagelist_.end() ? it->second : std::string();
    }

    // Diagnostic stats for offline tests
    size_t evalErrorCount() const {
        return evalErrors_;
    }

    const std::string& lastEvalError() const {
        return lastEvalError_;
    }

    size_t executedSteps() const {
        return executedSteps_;
    }

    uint64_t visualRevision() const {
        return visualRev_;
    }

    uint64_t sceneRevision() const {
        return sceneRev_;
    }
#ifdef HEROINE12_VM_AUDIT
    // Only the offline verifier observes dispatch after guards and before execution.
    std::function<void(size_t, const ScriptNode&)> onDispatch;
    std::function<void(const MsgLayerState&, bool)> onTextLayout;
    std::function<void(size_t, const ScriptNode&,
                       const std::unordered_map<std::string, std::string>&)>
        onArgs;
#endif

  private:
    // --- Execution Engine & Argument Resolution ---

    void bumpScene() noexcept {
        ++visualRev_;
        ++sceneRev_;
    }

    struct ArgView {
        const std::vector<std::pair<std::string_view, std::string_view>>& items;

        const std::string_view* find(std::string_view k) const noexcept {
            for (const auto& kv : items) {
                if (kv.first == k) {
                    return &kv.second;
                }
            }
            return nullptr;
        }

        std::string_view str(std::string_view k, std::string_view def = {}) const noexcept {
            const auto* v = find(k);
            return v ? *v : def;
        }

        bool has(std::string_view k) const noexcept {
            return find(k) != nullptr;
        }

        double num(std::string_view k, double def = 0.0) const {
            const auto* v = find(k);
            return v ? scriptNumberView(*v, def) : def;
        }
    };

    bool activateButton(std::vector<ButtonItem>& buttons, size_t idx) {
        if (idx >= buttons.size()) {
            return false;
        }
        const ButtonItem chosen = buttons[idx];
        const size_t* targetPc = nullptr;
        if (chosen.exUrl.empty()) {
            targetPc = findLabel(chosen.target);
            if (!targetPc) {
                return false;
            }
        }
        consumedInput_ = true;
        autoWaitMs_ = 0.0;
        autoPlayUnits_ = 0.0;
        buttons.clear();
        selectedButton_ = 0;
        bumpScene();
        if (!chosen.exUrl.empty()) {
            finished_ = true;
            return true;
        }
        const size_t retPc = pc_;
        if (chosen.call && callStack_.size() >= MaxStackDepth) {
            fault_ = Fault::StackDepth;
            return false;
        }
        pc_ = *targetPc;
        sStop_ = false;
        if (chosen.call) {
            callStack_.push_back({retPc > 0 ? retPc - 1 : 0, ifStack_.size()});
        } else {
            unwindIfToCurrentCall();
        }
        clickWait_ = ClickWait::None;
        runUntilBlocked();
        return true;
    }

    int activeButtonLayer() const {
        if (sStop_ && !finished_ && fault_ == Fault::None) {
            for (int i = NumMsgs - 1; i >= 0; --i) {
                if (msgFore_[i].visible && !msgFore_[i].buttons.empty()) {
                    return i;
                }
            }
        }
        return -1;
    }

    enum class ClickWait { None, Line, Page, LineBreak, Silent };
    enum class AudioWait { None, Se, Bgm, SeFade, BgmFade };

    struct MacroDef {
        size_t start = 0;
        size_t end = 0;
    };

    struct MacroFrame {
        std::string name;
        size_t start = 0;
        size_t end = 0;
        size_t returnPc = 0;
        JsVal prevMp;
    };

    struct CallFrame {
        size_t returnPc = 0;
        size_t ifDepth = 0;
    };

    struct IfFrame {
        size_t endLine = 0;
        size_t jumpTo = 0;
    };

    bool isBlocked() const {
        return fault_ != Fault::None || finished_ || typingActive_ || waitActive_ ||
               audioWait_ != AudioWait::None || (trans_.active && trans_.stopGame) ||
               (quake_.active && quake_.stopGame) || sStop_ || isWaitingClick() ||
               anyBlockingMove();
    }

    void runUntilBlocked() try {
        constexpr int MaxOpsPerFrame = 8000;
        int ops = 0;
        while (!isBlocked()) {
            if (pc_ >= script_.size()) {
                finished_ = true;
                bumpScene();
                break;
            }
            if (ops >= MaxOpsPerFrame) {
                if (++exhausted_ >= 4) {
                    fault_ = Fault::ExecutionBudget;
                }
                return;
            }
            ++ops;
            ++executedSteps_;
            bumpScene();
            stepOne();
        }
        exhausted_ = 0; // A real wait or the end of the chapter breaks the streak.
    } catch (Fault reason) {

        fault_ = reason;
    }

    JsVal evalJs(const std::string& expr) {
        if (expr.empty()) {
            return JsVal::undef();
        }
        bool ok = true;
        JsParser p(expr, env_);
        JsVal v = p.evalProgram(&ok);
        if (!ok) {
            ++evalErrors_;
            lastEvalError_ = p.errorMessage();
            if (p.tooDeep()) {
                throw Fault::ParserDepth;
            }
        }
        return v;
    }

    std::optional<std::string> resolveArgValue(const ScriptArg& a) {
        if (a.type == "entity") {
            return evalJs(a.val).toString();
        }
        if (a.type == "var") {
            if (env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
                auto it = env_.mp.obj->find(a.val);
                if (it == env_.mp.obj->end() && hasUpperAscii(a.val)) {
                    it = env_.mp.obj->find(toLowerAscii(a.val));
                }
                if (it != env_.mp.obj->end() && !it->second.isUndef()) {
                    return it->second.toString();
                }
            }
            return a.hasDefault ? std::optional<std::string>(a.defaultVal) : std::nullopt;
        }
        return a.val;
    }

    void resolveArgsInto(const ScriptNode& node) {
        resolvedArgs_.clear();
        if (!resolvedOwned_.empty()) {
            resolvedOwned_.clear();
        }
        if (node.vars.empty()) {
            return;
        }
        auto setArg = [&](std::string_view key, std::string_view val, bool checkDup) {
            if (checkDup) {
                for (auto& entry : resolvedArgs_) {
                    if (entry.first == key) {
                        entry.second = val;
                        return;
                    }
                }
            }
            resolvedArgs_.emplace_back(key, val);
        };
        const bool hasSplat = node.vars.find("*") != node.vars.end();
        if (hasSplat && env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
            for (const auto& kv : *env_.mp.obj) {
                resolvedOwned_.push_back(hasUpperAscii(kv.first) ? toLowerAsciiView(kv.first)
                                                                 : kv.first);
                const std::string_view kView = resolvedOwned_.back();
                resolvedOwned_.push_back(kv.second.toString());
                setArg(kView, resolvedOwned_.back(), true);
            }
        }
        for (const auto& kv : node.vars) {
            if (kv.first == "*") {
                continue;
            }
            const ScriptArg& a = kv.second;
            if (a.type == "entity") {
                resolvedOwned_.push_back(evalJs(a.val).toString());
                setArg(kv.first, resolvedOwned_.back(), hasSplat);
            } else if (a.type == "var") {
                bool found = false;
                if (env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
                    auto it = env_.mp.obj->find(a.val);
                    if (it == env_.mp.obj->end() && hasUpperAscii(a.val)) {
                        it = env_.mp.obj->find(toLowerAscii(a.val));
                    }
                    if (it != env_.mp.obj->end() && !it->second.isUndef()) {
                        resolvedOwned_.push_back(it->second.toString());
                        setArg(kv.first, resolvedOwned_.back(), hasSplat);
                        found = true;
                    }
                }
                if (!found && a.hasDefault) {
                    setArg(kv.first, a.defaultVal, hasSplat);
                }
            } else {
                setArg(kv.first, a.val, hasSplat);
            }
        }
    }

    std::optional<std::string> resolveSingleArg(const ScriptNode& node, const std::string& k) {
        if (auto it = node.vars.find(k); it != node.vars.end()) {
            if (auto val = resolveArgValue(it->second)) {
                return val;
            }
        }
        if (node.vars.count("*") && env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
            if (auto mpIt = env_.mp.obj->find(k); mpIt != env_.mp.obj->end()) {
                return mpIt->second.toString();
            }
            for (const auto& kv : *env_.mp.obj) {
                if (iequalsAscii(kv.first, k)) {
                    return kv.second.toString();
                }
            }
        }
        return std::nullopt;
    }

    void unwindIfStack(size_t depth) {
        if (ifStack_.size() > depth) {
            ifStack_.resize(depth);
        }
    }

    void unwindIfToCurrentCall() {
        unwindIfStack(callStack_.empty() ? 0 : callStack_.back().ifDepth);
    }

    void enterClickWait(ClickWait kind) {
        clickWait_ = kind;
        waitGlyphMs_ = 0;
        autoWaitMs_ = 0.0;
        unpausedDialogue_ = false;
        if (!curMsgBack_) {
            flushHistoryLine(curMsg());
        }
    }

    static bool parseBool(std::string_view s, bool def = false) noexcept {
        if (s.empty()) {
            return def;
        }
        if (s == "0" || iequalsAscii(s, "false")) {
            return false;
        }
        return true;
    }

    static uint32_t parseHexColor(std::string_view s, uint32_t def) noexcept {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
            s.remove_suffix(1);
        }
        size_t offset = 0;
        if (s.size() >= 8 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            offset = 2;
        } else if (s.size() >= 7 && s[0] == '#') {
            offset = 1;
        } else {
            return def;
        }
        const std::string_view digits = s.substr(offset);
        uint32_t val = 0;
        const auto* end = digits.data() + digits.size();
        const auto res = std::from_chars(digits.data(), end, val, 16);
        if (res.ec != std::errc{} || res.ptr != end) {
            return def;
        }
        return 0xFF000000u | (val & 0x00FFFFFFu);
    }

    static int layerIndex(std::string_view name, size_t start) noexcept {
        int index = -1;
        const auto end = name.data() + name.size();
        const auto parsed = std::from_chars(name.data() + start, end, index);
        return parsed.ec == std::errc{} && parsed.ptr == end ? index : -1;
    }

    static int parseMsgLayerIndex(std::string_view s, int currentIdx) noexcept {
        if (iequalsAscii(s, "message")) {
            return currentIdx;
        }
        if (s.size() > 7 && iequalsAscii(s.substr(0, 7), "message")) {
            const int idx = layerIndex(s, 7);
            if (idx >= 0 && idx < NumMsgs) {
                return idx;
            }
        }
        return -1;
    }

    static std::string makeTarget(const ArgView& args) {
        const std::string_view sto = args.str("storage");
        const std::string_view dst = args.str("target");
        if (sto.empty() && dst.empty()) {
            return {};
        }
        const std::string_view file = !sto.empty() ? sto : args.str("_file");
        std::string_view target = dst;
        if (!target.empty() && target.front() == '*') {
            target.remove_prefix(1);
        }
        std::string out;
        out.reserve(4 + file.size() + target.size());
        out += "__";
        out += file;
        out += "__";
        out += target;
        return out;
    }

    const size_t* findLabel(const std::string& target) const {
        if (target.empty()) {
            return nullptr;
        }
        auto it = labels_.find(target);
        if (it == labels_.end() && hasUpperAscii(target)) {
            it = labels_.find(toLowerAscii(target));
        }
        return it != labels_.end() ? &it->second : nullptr;
    }

    bool jumpLabel(const std::string& target) {
        const size_t* dst = findLabel(target);
        if (!dst) {
            return false;
        }
        pc_ = *dst;
        sStop_ = false;
        return true;
    }

    void stepOne() {
        const ScriptNode& node = script_[pc_];
        const std::string& nm = node.name;
        const TagId tag = tagIds_[pc_];

        // Reading macro definition body
        if (!macroReading_.empty() && tag != TagId::EndMacro && tag != TagId::Macro) {
            ++pc_;
            return;
        }

        if (macroReading_.empty() && !prefixDone_) {
            auto prefix = textBefore_.find(pc_);
            if (prefix != textBefore_.end() && !prefix->second.empty()) {
                prefixDone_ = true;
                queueDisplayText(prefix->second);
                return;
            }
        }

        // Convert auto-advancing dialogue transitions ([face nopg=1], [uface nopg=1],
        // [hidemsg], [er], etc.) into normal manual click waits so the player reads
        // every speaker's line at their own pace (AUTO mode still uses autoPlayDelayMs()).
        if (macroReading_.empty() && unpausedDialogue_) {
            const bool inMacroBody = !macroStack_.empty() && pc_ >= macroStack_.back().start &&
                                     pc_ <= macroStack_.back().end;
            if (!inMacroBody) {
                const auto& m = curMsg();
                const bool onScreen = !curMsgBack_ && m.visible && m.dialogueFrame &&
                                      m.opacity > 0.0 && m.textOpacity > 0.0 && m.x < VirtualW &&
                                      m.x + m.width > 0.0 && m.y < VirtualH && m.y + m.height > 0.0;
                auto isAutoSwitchAt = [&](size_t idx) -> bool {
                    if (idx >= script_.size()) {
                        return false;
                    }
                    switch (tagIds_[idx]) {
                    case TagId::HideMsg:
                    case TagId::Er:
                    case TagId::Cm:
                    case TagId::Ct:
                    case TagId::ResetFg:
                    case TagId::White:
                    case TagId::Black:
                    case TagId::Bg:
                    case TagId::CallBattle:
                        return true;
                    case TagId::Face:
                    case TagId::Uface:
                    case TagId::Ending: {
                        static const std::string kNopg = "nopg";
                        const auto nopg = resolveSingleArg(script_[idx], kNopg);
                        return nopg && parseBool(*nopg);
                    }
                    default:
                        return false;
                    }
                };
                auto condPasses = [&](const ScriptNode& nd) -> bool {
                    auto condIt = nd.vars.find("o2_cond");
                    return condIt == nd.vars.end() || evalJs(condIt->second.val).toBool();
                };
                if (!onScreen) {
                    if (isAutoSwitchAt(pc_)) {
                        unpausedDialogue_ = false;
                    }
                } else if (isAutoSwitchAt(pc_) && condPasses(node)) {
                    enterClickWait(ClickWait::Page);
                    return;
                } else if (tag == TagId::Wait && condPasses(node) && !quake_.active &&
                           !trans_.active) {
                    static const std::string kCanSkip = "canskip";
                    const auto cs = resolveSingleArg(node, kCanSkip);
                    const bool canSkip = clickSkip_ && (!cs || parseBool(*cs, true));
                    if (canSkip) {
                        auto hasDeferredText = [&](size_t idx) {
                            if (textBefore_.empty()) {
                                return false;
                            }
                            const auto it = textBefore_.find(idx);
                            return it != textBefore_.end() && !it->second.empty();
                        };
                        size_t probe = pc_ + 1;
                        bool deferredText = hasDeferredText(probe);
                        while (!deferredText && probe < script_.size() &&
                               (tagIds_[probe] == TagId::Label ||
                                tagIds_[probe] == TagId::Backlay)) {
                            ++probe;
                            deferredText = hasDeferredText(probe);
                        }
                        if (!deferredText && isAutoSwitchAt(probe) && condPasses(script_[probe])) {
                            prefixDone_ = false;
                            ++pc_;
                            enterClickWait(ClickWait::Page);
                            return;
                        }
                    }
                }
            }
        }
        prefixDone_ = false;

        // Exiting active if-branch
        if (!ifStack_.empty() && ifStack_.back().endLine == pc_) {
            pc_ = ifStack_.back().jumpTo + 1;
            ifStack_.pop_back();
            return;
        }

        // Macro call dispatch (unless macro calls built-in of same name)
        if (!macros_.empty()) {
            auto mit = macros_.find(nm);
            if (mit != macros_.end() && mit->second.end > mit->second.start &&
                (macroStack_.empty() || macroStack_.back().name != nm)) {
                auto condIt = node.vars.find("o2_cond");
                if (condIt == node.vars.end() || evalJs(condIt->second.val).toBool()) {
#ifdef HEROINE12_VM_AUDIT
                    if (onDispatch) {
                        onDispatch(pc_, node);
                    }
#endif
                    JsVal newMp = JsVal::makeObj();
                    if (node.vars.find("*") != node.vars.end() &&
                        env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
                        for (const auto& kv : *env_.mp.obj) {
                            if (iequalsAscii(kv.first, "o2_cond")) {
                                continue;
                            }
                            const std::string key =
                                hasUpperAscii(kv.first) ? toLowerAsciiView(kv.first) : kv.first;
                            (*newMp.obj)[key] = JsVal::makeStr(kv.second.toString());
                        }
                    }
                    for (const auto& kv : node.vars) {
                        if (kv.first == "*" || kv.first == "o2_cond") {
                            continue;
                        }
                        if (auto val = resolveArgValue(kv.second)) {
                            (*newMp.obj)[kv.first] = JsVal::makeStr(std::move(*val));
                        }
                    }
                    if (macroStack_.size() >= MaxStackDepth) {
                        throw Fault::StackDepth;
                    }
                    macroStack_.push_back(
                        {nm, mit->second.start, mit->second.end, pc_, std::move(env_.mp)});
                    env_.mp = std::move(newMp);
                    pc_ = mit->second.start + 1;
                    return;
                }
                ++pc_;
                return;
            }
        }

        // Check o2_cond on built-in tags (except macro/endmacro/if/else/elsif/endif)
        if (tag != TagId::Macro && tag != TagId::EndMacro && tag != TagId::If &&
            tag != TagId::Else && tag != TagId::Elsif && tag != TagId::EndIf) {
            auto condIt = node.vars.find("o2_cond");
            if (condIt != node.vars.end() && !evalJs(condIt->second.val).toBool()) {
                ++pc_;
                return;
            }
        }

        const size_t curPc = pc_;
#ifdef HEROINE12_VM_AUDIT
        if (onDispatch) {
            onDispatch(pc_, node);
        }
#endif
        execBuiltin(node, tag);
        // Only auto-increment if command didn't jump/return/macro-return pc_
        if (pc_ == curPc) {
            ++pc_;
        }
    }

    // --- Script Tag Handlers ---

    static void clearHistoryBuffer(MsgLayerState& m) {
        m.pendingHistory.clear();
        m.numericRuby.clear();
    }

    void execBuiltin(const ScriptNode& node, TagId tag) {
        switch (tag) {
        case TagId::Label:
        case TagId::Else:
        case TagId::Elsif:
        case TagId::EndIf:
        case TagId::EndIgnore:
        case TagId::EndIndent:
            return;
        case TagId::Macro: {
            auto it = node.vars.find("name");
            if (it != node.vars.end()) {
                macroReading_ = toLowerAscii(it->second.val);
                macros_[macroReading_] = {pc_, pc_};
            }
            return;
        }
        case TagId::EndMacro:
            if (!macroReading_.empty()) {
                macros_[macroReading_].end = pc_;
                macroReading_.clear();
            } else if (!macroStack_.empty()) {
                auto& frame = macroStack_.back();
                env_.mp = std::move(frame.prevMp);
                pc_ = frame.returnPc + 1;
                macroStack_.pop_back();
            }
            return;
        case TagId::If: {
            const auto& branches = branches_.at(pc_);
            const size_t endifLine = branches.back().end;
            for (const auto& br : branches) {
                const auto& condition = script_[br.start];
                const auto exp = condition.vars.find("o2_exp");
                if (tagIds_[br.start] == TagId::Else ||
                    (exp != condition.vars.end() && evalJs(exp->second.val).toBool())) {
                    if (ifStack_.size() >= MaxStackDepth) {
                        throw Fault::StackDepth;
                    }
                    ifStack_.push_back({br.end, endifLine});
                    pc_ = br.start + 1;
                    return;
                }
            }
            pc_ = endifLine + 1;
            return;
        }
        case TagId::Eval: {
            auto it = node.vars.find("o2_exp");
            if (it != node.vars.end()) {
                evalJs(it->second.val);
            }
            return;
        }
        default:
            break;
        }

        resolveArgsInto(node);
#ifdef HEROINE12_VM_AUDIT
        if (onArgs) {
            std::unordered_map<std::string, std::string> auditArgs;
            auditArgs.reserve(resolvedArgs_.size());
            for (const auto& kv : resolvedArgs_) {
                auditArgs.emplace(std::string(kv.first), std::string(kv.second));
            }
            onArgs(pc_, node, auditArgs);
        }
#endif
        const ArgView args{resolvedArgs_};
        if (execTextOrMessageTag(tag, node, args) || execLayerOrEffectTag(tag, args) ||
            execFlowTag(tag, args) || execAudioTag(tag, args)) {
            return;
        }
    }

    bool execTextOrMessageTag(TagId tag, const ScriptNode& node, const ArgView& args) {
        switch (tag) {
        case TagId::Text:
        case TagId::Ch: {
            const std::string_view raw = args.str("text");
            if (!raw.empty()) {
                queueDisplayText(raw, tag == TagId::Ch);
            }
            return true;
        }
        case TagId::Emb: {
            auto it = node.vars.find("o2_exp");
            if (it != node.vars.end()) {
                std::string s = evalJs(it->second.val).toString();
                // Map internal Japanese entity names to localized display names!
                if (!embDisplayMap_.empty()) {
                    auto mapIt = embDisplayMap_.find(s);
                    if (mapIt != embDisplayMap_.end()) {
                        s = mapIt->second;
                    } else if (s.rfind("HP:", 0) == 0) {
                        auto sub = embDisplayMap_.find(s.substr(3));
                        if (sub != embDisplayMap_.end()) {
                            s = "HP:" + sub->second;
                        }
                    }
                }
                if (!s.empty()) {
                    queueDisplayText(s);
                }
            }
            return true;
        }
        case TagId::R:
            explicitBreak();
            return true;
        case TagId::L:
        case TagId::P:
        case TagId::Lr:
        case TagId::WaitClick:
            // Macro dispatch takes precedence. Ch06 and Ch08 call [lr] twice
            // each without including the battle library's [l][r] definition.
            enterClickWait(tag == TagId::P           ? ClickWait::Page
                           : tag == TagId::Lr        ? ClickWait::LineBreak
                           : tag == TagId::WaitClick ? ClickWait::Silent
                                                     : ClickWait::Line);
            return true;
        case TagId::S:
            sStop_ = true;
            unpausedDialogue_ = false;
            return true;
        case TagId::Er: {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& m = curMsg();
            if (!curMsgBack_) {
                flushHistoryLine(m);
                autoPlayUnits_ = 0.0;
            }
            m.clearTextAndButtons();
            m.nowFont = m.defaultFont;
            m.nowStyle = m.defaultStyle;
            return true;
        }
        case TagId::Cm:
        case TagId::Ct:
            autoPlayUnits_ = 0.0;
            msgSyncedFromFore_.fill(false);
            for (int i = 0; i < NumMsgs; ++i) {
                flushHistoryLine(msgFore_[i]);
                msgFore_[i].clearTextAndButtons();
                msgFore_[i].nowFont = msgFore_[i].defaultFont;
                msgFore_[i].nowStyle = msgFore_[i].defaultStyle;
                msgBack_[i].clearTextAndButtons();
                msgBack_[i].nowFont = msgBack_[i].defaultFont;
                msgBack_[i].nowStyle = msgBack_[i].defaultStyle;
            }
            if (tag == TagId::Ct) {
                curMsgIdx_ = 0;
                curMsgBack_ = false;
            }
            return true;
        case TagId::Current: {
            int nextIdx = curMsgIdx_;
            if (const auto* layer = args.find("layer")) {
                const int idx = parseMsgLayerIndex(*layer, curMsgIdx_);
                if (idx >= 0) {
                    nextIdx = idx;
                }
            }
            const bool nextBack = iequalsAscii(args.str("page"), "back");
            if (!curMsgBack_ && nextIdx != curMsgIdx_) {
                flushHistoryLine(msgFore_[curMsgIdx_]);
            }
            curMsgIdx_ = nextIdx;
            curMsgBack_ = nextBack;
            return true;
        }
        case TagId::Locate: {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& m = curMsg();
            m.anchored = true;
            m.curX = m.marginL + args.num("x", 0.0);
            m.curY = m.marginT + args.num("y", 0.0);
            return true;
        }
        case TagId::Position: {
            int idx = curMsgIdx_;
            if (const auto* layer = args.find("layer")) {
                const int p = parseMsgLayerIndex(*layer, curMsgIdx_);
                if (p >= 0) {
                    idx = p;
                }
            }
            const auto* pageArg = args.find("page");
            const bool back = pageArg ? iequalsAscii(*pageArg, "back") : curMsgBack_;
            msgSyncedFromFore_[idx] = false;
            auto& m = back ? msgBack_[idx] : msgFore_[idx];
            if (!back) {
                flushHistoryLine(m);
            }
            m.marginL = static_cast<int>(args.num("marginl", m.marginL));
            m.marginT = static_cast<int>(args.num("margint", m.marginT));
            m.marginR = static_cast<int>(args.num("marginr", m.marginR));
            m.marginB = static_cast<int>(args.num("marginb", m.marginB));
            if (args.has("left")) {
                m.x = args.num("left", m.x);
            }
            if (args.has("top")) {
                m.y = args.num("top", m.y);
            }
            m.width = static_cast<int>(args.num("width", m.width));
            m.height = static_cast<int>(args.num("height", m.height));
            m.bgColor = parseHexColor(args.str("color"), m.bgColor);
            // [position] starts new content. Its opacity controls the frame only,
            // including frameless narration, battle HUD and choice layers.
            if (args.has("opacity")) {
                m.opacity = (std::clamp)(args.num("opacity", 255.0) / 255.0, 0.0, 1.0);
                m.textOpacity = 1.0;
            }
            if (args.has("frame") || args.has("color")) {
                const std::string_view frView = args.str("frame");
                if (!frView.empty()) {
                    m.frameImage = true;
                    m.frameStorage = toLowerAsciiView(frView);
                    if (prov_.getImageSize) {
                        const auto sz = prov_.getImageSize(m.frameStorage);
                        if (sz.first > 0 && sz.second > 0) {
                            m.width = sz.first;
                            m.height = sz.second;
                        }
                    }
                    if (!back && m.visible && !args.has("opacity")) {
                        m.opacity = 1.0;
                    }
                } else {
                    m.frameImage = false;
                    m.frameStorage.clear();
                }
            }
            if (args.has("visible")) {
                m.visible = parseBool(args.str("visible"), m.visible);
                if (m.visible) {
                    m.textOpacity = 1.0;
                }
            }
            // avnwin uses the same artwork at x=102 for scripted narration.
            const bool narration =
                m.x == 102 && m.frameStorage == "f1b82dad18cd21384abd3419d6965099";
            m.dialogueFrame =
                !narration && m.opacity > 0 && m.height < VirtualH &&
                (m.frameImage || args.has("color") || args.has("opacity") || m.dialogueFrame);
            m.clearTextAndButtons();
            return true;
        }
        case TagId::DefFont:
        case TagId::Font: {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& f = (tag == TagId::DefFont) ? curMsg().defaultFont : curMsg().nowFont;
            f.size = fontPixels(args.num("size", f.size));
            if (const auto* v = args.find("face")) {
                f.face = utf8ToWide(*v);
            }
            f.color = parseHexColor(args.str("color"), f.color);
            f.bold = parseBool(args.str("bold"), f.bold);
            f.italic = parseBool(args.str("italic"), f.italic);
            f.rubySize = fontPixels(args.num("rubysize", f.rubySize));
            f.rubyOffset = static_cast<int>(args.num("rubyoffset", f.rubyOffset));
            if (const auto* v = args.find("o2_shadow")) {
                f.shadow = parseBool(*v);
            } else if (const auto* sv = args.find("shadow")) {
                f.shadow = parseBool(*sv);
            }
            const auto* sc = args.find("o2_shadowcolor");
            if (!sc) {
                sc = args.find("shadowcolor");
            }
            if (sc) {
                f.shadowColor = parseHexColor(*sc, f.shadowColor);
            }
            f.shadowBlur = static_cast<int>(args.num("o2_shadowblur", f.shadowBlur));
            f.shadowX = static_cast<int>(args.num("o2_shadowoffsetx", f.shadowX));
            f.shadowY = static_cast<int>(args.num("o2_shadowoffsety", f.shadowY));
            if (const auto* v = args.find("edge")) {
                f.edge = parseBool(*v);
            }
            f.edgeColor = parseHexColor(args.str("edgecolor"), f.edgeColor);
            return true;
        }
        case TagId::ResetFont:
            msgSyncedFromFore_[curMsgIdx_] = false;
            curMsg().nowFont = curMsg().defaultFont;
            return true;
        case TagId::DefStyle:
        case TagId::Style: {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& st = (tag == TagId::DefStyle) ? curMsg().defaultStyle : curMsg().nowStyle;
            st.lineSpacing = static_cast<int>(args.num("linespacing", st.lineSpacing));
            st.pitch = static_cast<int>(args.num("pitch", st.pitch));
            st.lineSize = static_cast<int>(args.num("linesize", st.lineSize));
            st.autoReturn = parseBool(args.str("autoreturn"), st.autoReturn);
            if (const auto* v = args.find("align")) {
                st.align = iequalsAscii(*v, "center")  ? StyleState::Align::Center
                           : iequalsAscii(*v, "right") ? StyleState::Align::Right
                                                       : StyleState::Align::Left;
            }
            return true;
        }
        case TagId::ResetStyle:
            msgSyncedFromFore_[curMsgIdx_] = false;
            curMsg().nowStyle = curMsg().defaultStyle;
            return true;
        case TagId::Delay: {
            const std::string_view sp = args.str("speed");
            if (iequalsAscii(sp, "nowait")) {
                msgSpeedMs_ = 0;
            } else if (iequalsAscii(sp, "user")) {
                msgSpeedMs_ = 10;
            } else {
                msgSpeedMs_ = (std::max)(0, static_cast<int>(scriptNumberView(sp, 10)));
            }
            return true;
        }
        case TagId::Nowait:
            nowait_ = true;
            return true;
        case TagId::EndNowait:
            nowait_ = false;
            return true;
        case TagId::ClickSkip:
            clickSkip_ = parseBool(args.str("enabled"));
            return true;
        case TagId::History:
            historyOutput_ = parseBool(args.str("output"), historyOutput_);
            return true;
        case TagId::Glyph:
            if (const auto* v = args.find("line")) {
                glyphLine_ = toLowerAsciiView(*v);
            }
            if (const auto* v = args.find("page")) {
                glyphPage_ = toLowerAsciiView(*v);
            }
            glyphFix_ = parseBool(args.str("fix"), glyphFix_);
            glyphX_ = static_cast<int>(args.num("left", glyphX_));
            glyphY_ = static_cast<int>(args.num("top", glyphY_));
            return true;
        case TagId::Button: {
            msgSyncedFromFore_[curMsgIdx_] = false;
            ButtonItem btn;
            btn.graphic = toLowerAsciiView(args.str("graphic"));
            btn.target = makeTarget(args);
            btn.exUrl = std::string(args.str("ex_url"));
            btn.call = parseBool(args.str("o2_call"), false);
            auto& m = curMsg();
            btn.x = m.curX;
            btn.y = m.curY;
            if (prov_.getImageSize) {
                const auto sz = prov_.getImageSize(btn.graphic);
                if (sz.first >= 3 && sz.second > 0) {
                    btn.w = sz.first / 3.0;
                    btn.h = static_cast<double>(sz.second);
                }
            }
            m.buttons.push_back(std::move(btn));
            // Default to "继续前进" (*battle_game_win_next) when victory menu appears so Confirm advances naturally
            if (m.buttons.back().target.find("battle_game_win_next") != std::string::npos) {
                selectedButton_ = m.buttons.size() - 1;
            } else if (m.buttons.size() == 1) {
                selectedButton_ = 0;
            }
            return true;
        }
        default:
            return false;
        }
    }

    bool execLayerOrEffectTag(TagId tag, const ArgView& args) {
        switch (tag) {
        case TagId::Image: {
            const std::string_view layer = args.str("layer");
            const bool back = iequalsAscii(args.str("page"), "back");
            ImageLayerState* st = findImageLayer(layer, back);
            if (!st) {
                return true;
            }
            setImageSync(st, false);
            // Ch04 PC 40-42 swaps the foreground face during a 960 ms tremble.
            // Only a replacement on the back page discards the current move.
            if (back) {
                const bool hadMove = st->move.active;
                st->move = MoveAnim{};
                if (hadMove) {
                    refreshMoveFlags();
                }
            }
            st->storage = toLowerAsciiView(args.str("storage"));
            st->hasFill = false;
            if (args.has("opacity")) {
                st->opacity = (std::clamp)(args.num("opacity", 255.0) / 255.0, 0.0, 1.0);
            }
            st->zoom = args.has("o2_zoom") ? args.num("o2_zoom", 100.0) / 100.0 : 1.0;
            st->rotate = args.has("o2_rotate") ? args.num("o2_rotate", 0.0) : 0.0;
            if (args.has("visible")) {
                st->visible = parseBool(args.str("visible"), st->visible);
            }

            int iw = 0, ih = 0;
            if (prov_.getImageSize) {
                const auto sz = prov_.getImageSize(st->storage);
                iw = sz.first;
                ih = sz.second;
            }
            if (const auto* posArg = args.find("pos")) {
                int px = posXCenter_;
                if (iequalsAscii(*posArg, "left")) {
                    px = posXLeft_;
                } else if (iequalsAscii(*posArg, "left_center")) {
                    px = posXLeftCenter_;
                } else if (iequalsAscii(*posArg, "right_center")) {
                    px = posXRightCenter_;
                } else if (iequalsAscii(*posArg, "right")) {
                    px = posXRight_;
                }
                st->x = px - iw * 0.5;
                st->y = VirtualH - ih;
            } else {
                if (args.has("left")) {
                    st->x = args.num("left", st->x);
                }
                if (args.has("top")) {
                    st->y = args.num("top", st->y);
                }
            }
            const int cw = (std::max)(VirtualW, iw);
            const int ch = (std::max)(VirtualH, ih);
            st->afx = args.has("afx") ? args.num("afx", 0.0) : (cw - iw) * 0.5;
            st->afy = args.has("afy") ? args.num("afy", 0.0) : (ch - ih) * 0.5;
            return true;
        }
        case TagId::Layopt: {
            const std::string_view layer = args.str("layer");
            const bool back = iequalsAscii(args.str("page"), "back");
            const bool hasAnimProp = args.has("left") || args.has("top") || args.has("opacity") ||
                                     args.has("o2_zoom") || args.has("o2_rotate");
            if (ImageLayerState* st = findImageLayer(layer, back)) {
                setImageSync(st, false);
                if (hasAnimProp && st->move.active) {
                    finishMove(*st);
                }
                st->x = args.num("left", st->x);
                st->y = args.num("top", st->y);
                if (args.has("opacity")) {
                    st->opacity = (std::clamp)(args.num("opacity", 255.0) / 255.0, 0.0, 1.0);
                }
                st->visible = parseBool(args.str("visible"), st->visible);
                if (args.has("o2_zoom")) {
                    st->zoom = args.num("o2_zoom", 100.0) / 100.0;
                }
                st->rotate = args.num("o2_rotate", st->rotate);
                if (args.has("afx")) {
                    st->afx = args.num("afx", 0.0);
                }
                if (args.has("afy")) {
                    st->afy = args.num("afy", 0.0);
                }
            } else {
                const int midx = parseMsgLayerIndex(layer, curMsgIdx_);
                if (midx >= 0) {
                    msgSyncedFromFore_[midx] = false;
                    auto& m = back ? msgBack_[midx] : msgFore_[midx];
                    if (hasAnimProp && m.move.active) {
                        finishMove(m);
                    }
                    if (args.has("left")) {
                        m.x = args.num("left", m.x);
                        m.curX = m.marginL;
                    }
                    if (args.has("top")) {
                        m.y = args.num("top", m.y);
                        m.curY = m.marginT;
                    }
                    m.visible = parseBool(args.str("visible"), m.visible);
                    // [layopt] fades existing content. A visibility toggle must preserve that fade.
                    if (args.has("opacity")) {
                        m.opacity = (std::clamp)(args.num("opacity", 255.0) / 255.0, 0.0, 1.0);
                        m.textOpacity = m.opacity;
                    }
                    if (args.has("o2_zoom")) {
                        m.zoom = args.num("o2_zoom", 100.0) / 100.0;
                    }
                    m.rotate = args.num("o2_rotate", m.rotate);
                    m.afx = args.num("afx", m.afx);
                    m.afy = args.num("afy", m.afy);
                }
            }
            return true;
        }
        case TagId::Backlay: {
            auto syncMsgBack = [&](int idx) {
                copyStaticLayer(msgBack_[idx], msgFore_[idx]);
                clearHistoryBuffer(msgBack_[idx]); // Visual copy, not another utterance.
                msgSyncedFromFore_[idx] = true;
            };
            const std::string_view layer = args.str("layer");
            if (layer.empty()) {
                copyStaticLayer(baseBack_, baseFore_);
                baseSyncedFromFore_ = true;
                for (int i = 0; i < NumImages; ++i) {
                    copyStaticLayer(imgBack_[i], imgFore_[i]);
                    imgSyncedFromFore_[i] = true;
                }
                for (int i = 0; i < NumMsgs; ++i) {
                    syncMsgBack(i);
                }
            } else if (iequalsAscii(layer, "base")) {
                copyStaticLayer(baseBack_, baseFore_);
                baseSyncedFromFore_ = true;
            } else if (const int imgIdx = parseExactImageIndex(layer); imgIdx >= 0) {
                copyStaticLayer(imgBack_[imgIdx], imgFore_[imgIdx]);
                imgSyncedFromFore_[imgIdx] = true;
            } else if (const int midx = parseMsgLayerIndex(layer, curMsgIdx_); midx >= 0) {
                syncMsgBack(midx);
            }
            if (hasActiveMove_) {
                refreshMoveFlags();
            }
            return true;
        }
        case TagId::Copylay: {
            const std::string_view srcL = args.str("srclayer");
            const std::string_view dstL = args.str("destlayer");
            const bool srcBack = iequalsAscii(args.str("srcpage"), "back");
            const bool dstBack = iequalsAscii(args.str("destpage"), "back");
            if (ImageLayerState* srcImg = findImageLayer(srcL, srcBack)) {
                if (ImageLayerState* dstImg = findImageLayer(dstL, dstBack)) {
                    if (dstImg != srcImg) {
                        copyStaticLayer(*dstImg, *srcImg);
                        setImageSync(dstImg, false);
                        if (hasActiveMove_) {
                            refreshMoveFlags();
                        }
                    }
                }
            } else {
                const int si = parseMsgLayerIndex(srcL, curMsgIdx_);
                const int di = parseMsgLayerIndex(dstL, curMsgIdx_);
                if (si >= 0 && di >= 0) {
                    auto& srcMsg = srcBack ? msgBack_[si] : msgFore_[si];
                    auto& dstMsg = dstBack ? msgBack_[di] : msgFore_[di];
                    if (&srcMsg == &dstMsg) {
                        return true;
                    }
                    if (!dstBack) {
                        flushHistoryLine(dstMsg);
                    }
                    copyStaticLayer(dstMsg, srcMsg);
                    msgSyncedFromFore_[di] = false;
                    clearHistoryBuffer(srcBack && !dstBack ? srcMsg : dstMsg);
                    if (hasActiveMove_) {
                        refreshMoveFlags();
                    }
                }
            }
            return true;
        }
        case TagId::Trans: {
            if (trans_.active) {
                finishTrans();
            }
            trans_ = TransState{};
            trans_.active = true;
            trans_.generation = ++nextTransGen_;
            trans_.canSkip = parseBool(args.str("canskip", "true"), true);
            trans_.durationMs = (std::max)(1.0, args.num("time", 500.0));
            const std::string_view method = args.str("method");
            if (method.empty() || iequalsAscii(method, "universal") ||
                iequalsAscii(method, "crossfade")) {
                trans_.method = "crossfade";
            } else {
                trans_.method = toLowerAsciiView(method);
            }
            trans_.layerName = toLowerAsciiView(args.str("layer"));
            trans_.singleLayer = !trans_.layerName.empty();
            // Snapshot "from" state before copying back -> fore
            trans_.fromBase = baseFore_;
            trans_.fromImages = imgFore_;
            trans_.fromMsgs = msgFore_;
            // Apply back -> fore immediately (trans renders blend from snapshot to new fore).
            // Layers untouched since [backlay] stay intact so active non-blocking [move]
            // animations (emotion icons on layer 2, flashes on layer 7, etc.) finish cleanly.
            auto applyImageTrans = [](ImageLayerState& fore, const ImageLayerState& back,
                                      bool& synced) {
                if (synced) {
                    synced = false;
                    return;
                }
                fore = back;
            };
            auto applyMsgTrans = [this](MsgLayerState& fore, MsgLayerState& back, bool& synced) {
                if (synced) {
                    synced = false;
                    return;
                }
                flushHistoryLine(fore);
                fore = back;
                clearHistoryBuffer(back);
            };
            if (!trans_.singleLayer) {
                applyImageTrans(baseFore_, baseBack_, baseSyncedFromFore_);
                for (int i = 0; i < NumImages; ++i) {
                    applyImageTrans(imgFore_[i], imgBack_[i], imgSyncedFromFore_[i]);
                }
                for (int i = 0; i < NumMsgs; ++i) {
                    applyMsgTrans(msgFore_[i], msgBack_[i], msgSyncedFromFore_[i]);
                }
            } else if (trans_.layerName == "base") {
                applyImageTrans(baseFore_, baseBack_, baseSyncedFromFore_);
            } else if (const int imgIdx = parseExactImageIndex(trans_.layerName); imgIdx >= 0) {
                applyImageTrans(imgFore_[imgIdx], imgBack_[imgIdx], imgSyncedFromFore_[imgIdx]);
            } else if (const int midx = parseMsgLayerIndex(trans_.layerName, curMsgIdx_);
                       midx >= 0) {
                applyMsgTrans(msgFore_[midx], msgBack_[midx], msgSyncedFromFore_[midx]);
            }
            if (hasActiveMove_) {
                refreshMoveFlags();
            }
            return true;
        }
        case TagId::Wt:
            if (trans_.active) {
                trans_.stopGame = true;
                trans_.canSkip =
                    trans_.canSkip && clickSkip_ && parseBool(args.str("canskip", "true"), true);
            }
            return true;
        case TagId::StopTrans:
            if (trans_.active) {
                finishTrans();
            }
            return true;
        case TagId::Move: {
            std::vector<MoveWaypoint> pts;
            if (const auto* affine = args.find("affine")) {
                pts = parsePath(*affine, 5);
            } else if (const auto* o2p = args.find("o2_path")) {
                pts = parsePath(*o2p, 4);
            } else if (const auto* path = args.find("path")) {
                pts = parsePath(*path, 3);
            }
            if (pts.empty()) {
                return true;
            }

            const double segTime = (std::max)(0.0, args.num("time", 0.0));
            const double delay = (std::max)(0.0, args.num("delay", 0.0));
            const double accel = args.num("accel", 0.0);
            const bool spline = parseBool(args.str("spline", "false"), false);
            const std::string_view layer = args.str("layer");
            const bool back = iequalsAscii(args.str("page"), "back");
            auto launchMove = [&](auto& target) {
                if (args.has("afx")) {
                    target.afx = args.num("afx", 0.0);
                }
                if (args.has("afy")) {
                    target.afy = args.num("afy", 0.0);
                }
                startMove(target, pts, segTime, delay, accel, spline);
            };

            if (ImageLayerState* st = findImageLayer(layer, back)) {
                if (back) {
                    setImageSync(st, false);
                }
                launchMove(*st);
            } else {
                const int midx = parseMsgLayerIndex(layer, curMsgIdx_);
                if (midx >= 0) {
                    if (back) {
                        msgSyncedFromFore_[midx] = false;
                    }
                    launchMove(back ? msgBack_[midx] : msgFore_[midx]);
                }
            }
            return true;
        }
        case TagId::Wm:
            if (hasActiveMove_) {
                const bool canSkip = clickSkip_ && parseBool(args.str("canskip", "true"), true);
                forEachLayer([&](auto& layer) {
                    if (layer.move.active) {
                        layer.move.stopGame = true;
                        layer.move.canSkip = canSkip;
                        hasBlockingMove_ = true;
                    }
                });
            }
            return true;
        case TagId::StopMove: {
            const auto* layerArg = args.find("layer");
            if (!layerArg) {
                stopAllMoves();
                return true;
            }
            const bool back = iequalsAscii(args.str("page"), "back");
            if (ImageLayerState* st = findImageLayer(*layerArg, back)) {
                if (back && st->move.active) {
                    setImageSync(st, false);
                }
                finishMove(*st);
            } else {
                const int idx = parseMsgLayerIndex(*layerArg, curMsgIdx_);
                if (idx >= 0) {
                    auto& m = back ? msgBack_[idx] : msgFore_[idx];
                    if (back && m.move.active) {
                        msgSyncedFromFore_[idx] = false;
                    }
                    finishMove(m);
                }
            }
            return true;
        }
        case TagId::Quake: {
            if (quake_.active) {
                return true; // Match adSphere.js:183 (do not clobber an active quake)
            }
            quake_ = QuakeState{};
            quake_.active = true;
            quake_.elapsedMs = 0.0;
            quake_.durationMs = (std::clamp)(args.num("time", 300.0), 1.0, double(MaxQuakeMs));
            quake_.hmax = static_cast<int>(args.num("hmax", 10.0));
            quake_.vmax = static_cast<int>(args.num("vmax", 10.0));
            quake_.stopGame = false;
            // Exact adSphere.js shakeAllLayers keyframe generation (50ms intervals, start & end at 0,0)
            const int g = (std::max)(0, static_cast<int>(std::ceil(quake_.durationMs / 50.0)) - 1);
            quake_.keyframes.reserve(static_cast<size_t>(g + 2));
            quake_.keyframes.emplace_back(0.0, 0.0);
            std::uniform_real_distribution<double> u01(0.0, 1.0);
            for (int i = 0; i < g; ++i) {
                const double lx = quake_.hmax > 0
                                      ? (std::floor(2.0 * u01(rng_) * quake_.hmax) - quake_.hmax)
                                      : 0.0;
                const double ly = quake_.vmax > 0
                                      ? (std::floor(2.0 * u01(rng_) * quake_.vmax) - quake_.vmax)
                                      : 0.0;
                quake_.keyframes.emplace_back(lx, ly);
            }
            quake_.keyframes.emplace_back(0.0, 0.0);
            return true;
        }
        case TagId::Wq:
            if (quake_.active) {
                quake_.stopGame = true;
                quake_.canSkip = clickSkip_ && parseBool(args.str("canskip", "true"), true);
            }
            return true;
        case TagId::StopQuake:
            quake_.active = false;
            quake_.curX = quake_.curY = 0;
            quake_.stopGame = false;
            return true;
        default:
            return false;
        }
    }

    bool execFlowTag(TagId tag, const ArgView& args) {
        switch (tag) {
        case TagId::Wait:
        case TagId::Wc: {
            const double t = args.num("time", 0.0) * (tag == TagId::Wc ? msgSpeedMs_ : 1);
            if (t > 0.0) {
                waitActive_ = true;
                waitElapsedMs_ = 0.0;
                waitDurationMs_ = t;
                waitCanSkip_ = tag == TagId::Wait && clickSkip_ &&
                               parseBool(args.str("canskip", "true"), true);
            }
            return true;
        }
        case TagId::Jump: {
            if (!args.str("ex_url").empty()) {
                finished_ = true;
                return true;
            }
            const std::string tgt = makeTarget(args);
            if (!tgt.empty() && jumpLabel(tgt)) {
                unwindIfToCurrentCall();
            }
            return true;
        }
        case TagId::Call: {
            const std::string tgt = makeTarget(args);
            if (const size_t* dst = findLabel(tgt)) {
                if (callStack_.size() >= MaxStackDepth) {
                    throw Fault::StackDepth;
                }
                callStack_.push_back({pc_, ifStack_.size()});
                pc_ = *dst;
                sStop_ = false;
            }
            return true;
        }
        case TagId::Return: {
            const std::string tgt = makeTarget(args);
            if (!callStack_.empty()) {
                const CallFrame frame = callStack_.back();
                callStack_.pop_back();
                if (!tgt.empty()) {
                    if (jumpLabel(tgt)) {
                        unwindIfToCurrentCall();
                    } else {
                        unwindIfStack(frame.ifDepth);
                    }
                } else {
                    unwindIfStack(frame.ifDepth);
                    pc_ = frame.returnPc + 1;
                }
            }
            return true;
        }
        default:
            return false;
        }
    }

    bool execAudioTag(TagId tag, const ArgView& args) {
        switch (tag) {
        case TagId::PlayBgm:
        case TagId::FadeInBgm:
        case TagId::XchgBgm: {
            const std::string sto = toLowerAsciiView(args.str("storage"));
            const bool loop = parseBool(args.str("loop", "true"), true);
            const float vol = static_cast<float>(args.num("volume", 100.0) / 100.0);
            const unsigned timeMs = static_cast<unsigned>((std::max)(0.0, args.num("time", 0.0)));
            const unsigned overlapMs =
                static_cast<unsigned>((std::max)(0.0, args.num("overlap", 0.0)));
            const auto path = resolveSoundFile(sto);
            activeYokokuKey_ = yokokuSubs_.count(sto) ? sto : "";
            activeYokokuElapsedMs_ = 0.0;
            activeYokokuAudioStarted_ = false;
            if (audio_ && !path.empty()) {
                const bool started =
                    tag == TagId::XchgBgm
                        ? audio_->xchgBgm(path, sto, loop, vol, timeMs, overlapMs)
                        : audio_->playBgm(path, sto, loop, vol,
                                          tag == TagId::FadeInBgm ? timeMs : 0);
                activeYokokuAudioStarted_ = started && !activeYokokuKey_.empty();
            }
            return true;
        }
        case TagId::FadeOutBgm:
            activeYokokuKey_.clear();
            if (audio_) {
                audio_->fadeOutBgm(static_cast<unsigned>((std::max)(0.0, args.num("time", 500.0))));
            }
            return true;
        case TagId::StopBgm:
            activeYokokuKey_.clear();
            if (audio_) {
                audio_->stopBgm();
            }
            return true;
        case TagId::PauseBgm:
            if (audio_) {
                audio_->pauseBgm();
            }
            return true;
        case TagId::ResumeBgm:
            if (audio_) {
                audio_->resumeBgm();
            }
            return true;
        case TagId::BgmOpt:
            if (audio_ && args.has("volume")) {
                audio_->setBgmVolume(static_cast<float>(args.num("volume", 100.0) / 100.0));
            }
            return true;
        case TagId::FadeBgm:
            if (audio_) {
                audio_->fadeBgm(static_cast<float>(args.num("volume", 100.0) / 100.0),
                                static_cast<unsigned>((std::max)(0.0, args.num("time", 500.0))));
            }
            return true;
        case TagId::PlaySe:
        case TagId::FadeInSe: {
            const int buf = static_cast<int>(args.num("buf", 0.0));
            const std::string sto = toLowerAsciiView(args.str("storage"));
            const bool loop = parseBool(args.str("loop", "false"), false);
            const unsigned timeMs =
                (tag == TagId::FadeInSe)
                    ? static_cast<unsigned>((std::max)(0.0, args.num("time", 0.0)))
                    : 0;
            const auto path = resolveSoundFile(sto);
            const float volume =
                static_cast<float>((std::clamp)(args.num("volume", 100.0) / 100.0, 0.0, 1.0));
            if (audio_ && !path.empty()) {
                audio_->playSe(buf, path, sto, loop, volume, timeMs);
            }
            return true;
        }
        case TagId::StopSe:
            if (audio_) {
                audio_->stopSe(static_cast<int>(args.num("buf", 0.0)));
            }
            return true;
        case TagId::FadeOutSe:
            if (audio_) {
                audio_->fadeOutSe(static_cast<int>(args.num("buf", 0.0)),
                                  static_cast<unsigned>((std::max)(0.0, args.num("time", 300.0))));
            }
            return true;
        case TagId::SeOpt:
            if (audio_ && args.has("volume")) {
                audio_->setSeVolume(static_cast<int>(args.num("buf", 0.0)),
                                    static_cast<float>(args.num("volume", 100.0) / 100.0));
            }
            return true;
        case TagId::Ws:
        case TagId::Wf:
        case TagId::Wb:
        case TagId::Wl:
            waitSeBuf_ = static_cast<int>(args.num("buf", 0.0));
            audioWaitCanSkip_ = clickSkip_ && parseBool(args.str("canskip"));
            audioWait_ = tag == TagId::Ws   ? AudioWait::Se
                         : tag == TagId::Wl ? AudioWait::Bgm
                         : tag == TagId::Wf ? AudioWait::SeFade
                                            : AudioWait::BgmFade;
            if (!audioPending()) {
                audioWait_ = AudioWait::None;
            }
            return true;
        default:
            return false;
        }
    }

    std::filesystem::path resolveSoundFile(const std::string& key) const {
        auto it = soundlist_.find(key);
        if (it == soundlist_.end()) {
            return {};
        }
        const std::string& rel = it->second;
        // rel is e.g. "sound/<hash>" -> file is soundDir_ / "<hash>.ogg"
        const auto pos = rel.find_last_of("/\\");
        const std::string_view leaf =
            (pos != std::string::npos) ? std::string_view(rel).substr(pos + 1)
                                       : std::string_view(rel);
        return soundDir_ / (utf8ToWide(leaf) + L".ogg");
    }

    ImageLayerState* findImageLayer(std::string_view name, bool back) {
        if (iequalsAscii(name, "base")) {
            return back ? &baseBack_ : &baseFore_;
        }
        if (!name.empty() && std::isdigit(static_cast<unsigned char>(name[0]))) {
            const int idx = layerIndex(name, 0);
            if (idx >= 0 && idx < NumImages) {
                return back ? &imgBack_[idx] : &imgFore_[idx];
            }
        }
        return nullptr;
    }

    void setImageSync(const ImageLayerState* st, bool val) {
        if (st == &baseFore_ || st == &baseBack_) {
            baseSyncedFromFore_ = val;
            return;
        }
        constexpr std::less<const ImageLayerState*> lt{};
        if (!lt(st, imgFore_.data()) && lt(st, imgFore_.data() + NumImages)) {
            imgSyncedFromFore_[static_cast<size_t>(st - imgFore_.data())] = val;
            return;
        }
        if (!lt(st, imgBack_.data()) && lt(st, imgBack_.data() + NumImages)) {
            imgSyncedFromFore_[static_cast<size_t>(st - imgBack_.data())] = val;
        }
    }

    MsgLayerState& curMsg() {
        return curMsgBack_ ? msgBack_[curMsgIdx_] : msgFore_[curMsgIdx_];
    }

    void explicitBreak() {
        msgSyncedFromFore_[curMsgIdx_] = false;
        curMsg().breakLine();
        curMsg().finishNumericRuby();
        auto& line = curMsg().pendingHistory;
        if (historyOutput_ && !line.empty()) {
            line.push_back(L'\n');
        }
    }

    void releaseClick() {
        if (clickWait_ == ClickWait::LineBreak) {
            explicitBreak();
        }
        clickWait_ = ClickWait::None;
        autoWaitMs_ = 0;
        autoPlayUnits_ = 0.0;
        unpausedDialogue_ = false;
        bumpScene();
    }

    bool audioPending() const {
        if (!audio_) {
            return false;
        }
        switch (audioWait_) {
        case AudioWait::Se:
            return audio_->waitingForSound(false, false, waitSeBuf_);
        case AudioWait::Bgm:
            return audio_->waitingForSound(true, false, 0);
        case AudioWait::SeFade:
            return audio_->waitingForSound(false, true, waitSeBuf_);
        case AudioWait::BgmFade:
            return audio_->waitingForSound(true, true, 0);
        default:
            return false;
        }
    }

    void skipAudioWait() {
        if (audio_) {
            if (audioWait_ == AudioWait::Se) {
                audio_->stopSe(waitSeBuf_);
            } else if (audioWait_ == AudioWait::Bgm) {
                audio_->stopBgm();
            } else {
                audio_->finishFade(audioWait_ == AudioWait::BgmFade, waitSeBuf_);
            }
        }
        audioWait_ = AudioWait::None;
    }

    // --- Text Wrapping, Fitting & Typewriter ---

    void flushHistoryLine(MsgLayerState& m) {
        m.finishNumericRuby();
        auto& line = m.pendingHistory;
        while (!line.empty() && line.back() == L'\n') {
            line.pop_back();
        }
        if (line.empty()) {
            return;
        }
        history_.push_back(std::move(line));
        line.clear();
        if (history_.size() > 256) {
            history_.erase(history_.begin());
        }
    }

    double measureW(const std::wstring& s, const FontState& f) const {
        if (prov_.measureText) {
            return prov_.measureText(s, f);
        }
        double w = 0;
        for (size_t i = 0; i < s.size(); i = nextCharacter(s, i)) {
            w += (s[i] < 128) ? f.size * 0.55 : f.size;
        }
        return w;
    }

    void appendTextCells(const std::wstring& w, const FontState& font,
                         std::deque<TextCell>& cells) const {
        FontState rubyFont;
        bool hasRubyFont = false;
        auto addCell = [&](std::wstring ch, std::wstring ruby) {
            if (ch.empty()) {
                return;
            }
            TextCell cell;
            cell.ch = std::move(ch);
            cell.ruby = std::move(ruby);
            if (!isSingleChar(cell.ch, L'\n')) {
                cell.baseWidth = measureW(cell.ch, font);
                if (!cell.ruby.empty()) {
                    if (!hasRubyFont) {
                        rubyFont = font;
                        rubyFont.size = rubyFont.rubySize;
                        hasRubyFont = true;
                    }
                    cell.rubyWidth = measureW(cell.ruby, rubyFont);
                }
                cell.width = (std::max)(cell.baseWidth, cell.rubyWidth);
            }
            cells.push_back(std::move(cell));
        };
        for (size_t i = 0; i < w.size();) {
            if (w[i] == L'{') {
                const size_t bar = w.find(L'|', i + 1);
                const size_t close = w.find(L'}', i + 1);
                if (bar != std::wstring::npos && close != std::wstring::npos && bar > i + 1 &&
                    bar < close) {
                    addCell(w.substr(i + 1, bar - i - 1), w.substr(bar + 1, close - bar - 1));
                    i = close + 1;
                    continue;
                }
            }
            const size_t end = nextCharacter(w, i);
            if (w[i] == L'\n') {
                addCell(L"\n", {});
            } else if (w[i] != L'\r') {
                addCell(w.substr(i, end - i), {});
            }
            i = end;
        }
    }

    // Include every deferred cut before the next page/box or control-flow
    // boundary. The builder follows nested macros to identify those boundaries.
    std::string speechContinuation() const {
        std::string rest;
        for (size_t i = pc_ + (prefixDone_ ? 0 : 1); i < script_.size(); ++i) {
            if (i != pc_) {
                auto it = textBefore_.find(i);
                if (it != textBefore_.end()) {
                    rest += it->second;
                }
            }
            const auto& n = script_[i];
            const TagId tag = tagIds_[i];
            // Ch07/09 use a bare [p][r] to pause before appending a cry
            // in the same balloon. Unlike [pg], this does not clear the page.
            if (tag == TagId::P && i + 2 < script_.size() && tagIds_[i + 1] == TagId::R &&
                tagIds_[i + 2] == TagId::Text) {
                continue;
            }
            if (!speechBreaks_.empty() && speechBreaks_.count(n.name)) {
                break;
            }
            switch (tag) {
            case TagId::P:
            case TagId::Cm:
            case TagId::Er:
            case TagId::Ct:
            case TagId::Position:
            case TagId::Locate:
            case TagId::Current:
            case TagId::Call:
            case TagId::Jump:
            case TagId::S:
            case TagId::Return:
            case TagId::Label:
            case TagId::Macro:
            case TagId::EndMacro:
            case TagId::If:
            case TagId::Else:
            case TagId::Elsif:
            case TagId::EndIf:
                return rest;
            case TagId::Pg:
            case TagId::Face:
            case TagId::Uface:
                if (speechBreaks_.empty()) {
                    return rest;
                }
                break;
            case TagId::Text:
                if (auto textIt = n.vars.find("text"); textIt != n.vars.end()) {
                    if (n.vars.find("o2_cond") != n.vars.end()) {
                        return rest;
                    }
                    rest += textIt->second.val;
                }
                break;
            case TagId::R:
            case TagId::Lr:
                rest += '\n';
                break;
            default:
                break;
            }
        }
        return rest;
    }

    void queueDisplayText(std::string_view utf8Text, bool single = false) {
        msgSyncedFromFore_[curMsgIdx_] = false;
        auto& m = curMsg();
        appendTextCells(utf8ToWide(utf8Text), m.nowFont, typingQueue_);
        if (typingQueue_.empty()) {
            return;
        }
#ifdef HEROINE12_VM_AUDIT
        if (onTextLayout) {
            onTextLayout(m, false);
        }
#endif

        // Wrap the entire utterance before revealing its first cell. This also
        // resolves kinsoku across fragments without moving already painted text.
        const size_t revealCount = typingQueue_.size();
        if (!single && !m.anchored && m.nowStyle.autoReturn) {
            appendTextCells(utf8ToWide(speechContinuation()), m.nowFont, typingQueue_);
        }
        const double width = (std::min)(double(m.width), VirtualW - m.x) - m.marginL - m.marginR;
        const double used = m.curX - m.marginL;
        // Fit the whole utterance, including later gesture cuts,
        // before revealing it. Preserve script line advances and existing ink.
        // The same 596 px art is also used for narration without dialogueFrame.
        // Battle messages use a transparent layer over a separate 800x184
        // window. The layer can inherit either a 154 or a 600 px height.
        const bool battle = (western_ || korean_) && !m.frameImage && m.y == 416 && m.width == 800;
        const bool fit = (battle || ((japanese_ || korean_) && m.dialogueFrame) ||
                          ((western_ || korean_) && m.frameImage)) &&
                         !single && !m.anchored && m.nowStyle.autoReturn;
        // The HF wait GIF is 26 px wide. Malgun Gothic's proportional runs can
        // fill the last few pixels that a fullwidth Japanese row leaves unused.
        const double inset = battle ? 16.0 : korean_ ? 26.0 : western_ ? 20.0 : 16.0;
        const double available = width - (fit ? inset : 0.0);
        std::vector<TextRow> rows;
        wrapRowsInto(typingQueue_, available, used, m.nowStyle.pitch,
                     !single && m.nowStyle.autoReturn, rows);
        if (fit) {
            auto f = m.nowFont;
            auto visibleRows = [&] {
                return !rows.empty() && rows.back().begin == rows.back().end ? rows.size() - 1
                                                                             : rows.size();
            };
            auto applySize = [&](int sz) {
                f.size = fontPixels(sz);
                for (auto& cell : typingQueue_) {
                    if (isSingleChar(cell.ch, L'\n')) {
                        continue;
                    }
                    cell.fittedSize = f.size;
                    cell.baseWidth = measureW(cell.ch, f);
                    cell.width = (std::max)(cell.baseWidth, cell.rubyWidth);
                }
                wrapRowsInto(typingQueue_, available, used, m.nowStyle.pitch, true, rows);
            };
            auto countExplicitRows = [&] {
                size_t count = 1;
                for (const auto& cell : typingQueue_) {
                    if (isSingleChar(cell.ch, L'\n')) {
                        ++count;
                    }
                }
                return count;
            };
            if (western_ || korean_) {
                if (!m.segments.empty() && f.size > m.segments.back().font.size) {
                    applySize(m.segments.back().font.size);
                }
                auto fitsFrame = [&](int sz, int lh, int ls) {
                    // A long indivisible word can exceed a row without adding a line.
                    for (const auto& row : rows) {
                        if (row.width > available && row.end > row.begin &&
                            !isSingleChar(typingQueue_[row.end - 1].ch, L' ')) {
                            return false;
                        }
                    }
                    const size_t visRows = visibleRows();
                    const int step = (std::max)(lh, m.nowStyle.lineSize) + ls;
                    if (battle) {
                        return m.curY + static_cast<double>(visRows) * step <=
                               VirtualH - m.y - m.marginB;
                    }
                    const double lastBaseline =
                        m.curY + (visRows == 0 ? 0.0 : static_cast<double>(visRows - 1) * step) +
                        ls + sz;
                    return m.curY + static_cast<double>(visRows) * step <= m.height + 0.01 &&
                           lastBaseline <= m.height - 5.0;
                };
                // A battle macro can append two more rows beyond the lookahead
                // boundary. Preserve each authored line on the full-width panel
                // whenever it fits at 15 px or larger. Longer paragraphs use
                // the normal three-row budget at the largest fitting size.
                if (battle && m.x == 0) {
                    const size_t authored = countExplicitRows();
                    const int initial = f.size;
                    while (f.size > 15 && rows.size() > authored) {
                        applySize(f.size - 1);
                    }
                    if (rows.size() > authored && f.size < initial) {
                        applySize(initial);
                    }
                }
                int lh = m.activeLineHeight();
                int ls = m.activeLineSpacing();
                // First shrink font size so 1..3-line boxes avoid wrapping onto a 4th line.
                while (f.size > 20 && !fitsFrame(f.size, lh, ls)) {
                    applySize(f.size - 1);
                }
                // If 4+ rows are still needed on a fresh frame, smoothly compact font size
                // and line spacing so every translated word fits inside the 596x154 frame.
                if (!battle && m.segments.empty() && !fitsFrame(f.size, lh, ls)) {
                    const size_t explicitRows = countExplicitRows();
                    applySize((std::min)(m.nowFont.size, 22));
                    lh = (std::max)(f.size, m.nowStyle.lineSize);
                    ls = (std::min)(m.nowStyle.lineSpacing, 12);
                    while ((f.size > 15 || ls > 8) && !fitsFrame(f.size, lh, ls)) {
                        if (f.size > 15 && (rows.size() > explicitRows || ls <= 8)) {
                            applySize(f.size - 1);
                            lh = (std::max)(f.size, m.nowStyle.lineSize);
                        } else {
                            --ls;
                        }
                    }
                    m.fittedLineHeight = lh;
                    m.fittedLineSpacing = ls;
                } else {
                    while (f.size > 15 && !fitsFrame(f.size, lh, ls)) {
                        applySize(f.size - 1);
                    }
                }
            } else {
                if (!m.segments.empty()) {
                    f.size =
                        fontPixels((std::min)(f.size, fontPixels(m.segments.back().font.size) + 1));
                }
                const auto step = m.lineHeight() + m.nowStyle.lineSpacing;
                while (f.size > 15 &&
                       ((!m.segments.empty() && f.size > m.segments.back().font.size) ||
                        m.curY + static_cast<double>(visibleRows()) * step > m.height + 0.01)) {
                    applySize(f.size - 1);
                }
            }
        }
        for (size_t r = 0; r < rows.size(); ++r) {
            const auto& row = rows[r];
            double x = r == 0 ? m.curX : m.marginL;
            if (!m.anchored && x == m.marginL) {
                const double extra = (std::max)(0.0, width - row.width);
                if (m.nowStyle.align == StyleState::Align::Center) {
                    x += extra * 0.5;
                }
                if (m.nowStyle.align == StyleState::Align::Right) {
                    x += extra;
                }
            }
            for (size_t i = row.begin; i < row.end; ++i) {
                auto& cell = typingQueue_[i];
                cell.wrap = r > 0 && i == row.begin && rows[r - 1].end == i;
                cell.x = x;
                x += cell.width + m.nowStyle.pitch;
            }
        }
        typingQueue_.resize(revealCount);
        typingAccumMs_ = 0;
        drainBreaks();
        if (nowait_ || msgSpeedMs_ < 4) {
            flushTyping();
        }
#ifdef HEROINE12_VM_AUDIT
        if (onTextLayout) {
            onTextLayout(m, true);
        }
#endif
    }

    void flushTyping() {
        while (!typingQueue_.empty()) {
            emitOneTypedGlyph();
        }
        typingActive_ = false;
    }

    // [r] is an immediate cursor change, not a character with its own delay.
    void drainBreaks() {
        while (!typingQueue_.empty() && isSingleChar(typingQueue_.front().ch, L'\n')) {
            explicitBreak();
            typingQueue_.pop_front();
        }
        typingActive_ = !typingQueue_.empty();
    }

    void emitOneTypedGlyph() {
        if (typingQueue_.empty()) {
            typingActive_ = false;
            return;
        }
        bumpScene();
        auto& cell = typingQueue_.front();
        auto& m = curMsg();
        if (!cell.revealed) {
            if (cell.wrap) {
                m.breakLine();
            }
            DrawnSegment seg;
#ifdef HEROINE12_VM_AUDIT
            seg.autoWrapped = cell.wrap;
#endif
            seg.x = cell.x;
            seg.y = m.curY + m.activeLineSpacing();
            seg.font = m.nowFont;
            if (cell.fittedSize) {
                seg.font.size = cell.fittedSize;
            }
            seg.width = cell.width;
            seg.baseWidth = cell.baseWidth;
            seg.rubyWidth = cell.rubyWidth;
            m.segments.push_back(std::move(seg));
        }
        auto& seg = m.segments.back();
        const size_t end = nextCharacter(cell.ch, cell.revealed);
        if (!curMsgBack_) {
            const wchar_t wc = cell.ch[cell.revealed];
            if (wc != L' ' && wc != L'\t' && wc != L'\n' && wc != L'\r' && wc != L'\u3000') {
                const bool punct =
                    (wc == L'…' || wc == L'—' || wc == L'，' || wc == L'。' || wc == L'、' ||
                     wc == L'！' || wc == L'？' || wc == L'「' || wc == L'」' || wc == L'『' ||
                     wc == L'』' || wc == L'（' || wc == L'）' || wc == L'·' || wc == L'：' ||
                     wc == L'；' || wc == L'!' || wc == L'?' || wc == L',' || wc == L'.');
                const double weight = punct ? 0.5 : 1.0;
                autoPlayUnits_ += weight;
                if (m.visible && m.dialogueFrame && m.opacity > 0.0 && m.textOpacity > 0.0) {
                    unpausedDialogue_ = true;
                }
            }
        }
        seg.text.append(cell.ch, cell.revealed, end - cell.revealed);
        // Ch01 spells a single equation with one ruby cell per digit. Preserve
        // the equation and its reading together without peeking at future cells.
        const bool digitRuby = !cell.ruby.empty() && cell.ch.size() == 1 &&
                               ((cell.ch[0] >= L'0' && cell.ch[0] <= L'9') ||
                                (cell.ch[0] >= L'０' && cell.ch[0] <= L'９'));
        if (historyOutput_) {
            if (!digitRuby && !isSingleChar(cell.ch, L'＋') && !isSingleChar(cell.ch, L'＝')) {
                m.finishNumericRuby();
            }
            m.pendingHistory.append(cell.ch, cell.revealed, end - cell.revealed);
        }
        cell.revealed = end;
        if (end == cell.ch.size()) {
            seg.ruby = std::move(cell.ruby);
            if (!curMsgBack_ && !seg.ruby.empty()) {
                autoPlayUnits_ += seg.ruby.size() * 0.5;
            }
            if (historyOutput_ && digitRuby) {
                m.numericRuby += seg.ruby;
            } else if (historyOutput_ && !seg.ruby.empty()) {
                m.pendingHistory.push_back(L'（');
                m.pendingHistory += seg.ruby;
                m.pendingHistory.push_back(L'）');
            }
            m.curX = seg.x + seg.width + m.nowStyle.pitch;
            typingQueue_.pop_front();
            drainBreaks();
        }
    }

    // --- Layer Motion, Splines & Sync Tracking ---

    static std::vector<MoveWaypoint> parsePath(std::string_view raw, int expectedFields) {
        std::vector<MoveWaypoint> out;
        size_t i = 0;
        while (i < raw.size()) {
            const size_t open = raw.find('(', i);
            if (open == std::string_view::npos) {
                break;
            }
            const size_t close = raw.find(')', open + 1);
            if (close == std::string_view::npos) {
                break;
            }
            const std::string_view body = raw.substr(open + 1, close - open - 1);
            double vals[5]{};
            size_t count = 0;
            size_t p = 0;
            while (p <= body.size()) {
                size_t comma = body.find(',', p);
                if (comma == std::string_view::npos) {
                    comma = body.size();
                }
                if (count < 5) {
                    vals[count] = scriptNumberView(body.substr(p, comma - p), 0.0);
                }
                ++count;
                p = comma + 1;
            }
            if (count >= 3) {
                MoveWaypoint wp;
                wp.left = vals[0];
                wp.top = vals[1];
                wp.opacity = (std::clamp)(vals[2] / 255.0, 0.0, 1.0);
                // Exact sphereScript.js line 58: path always sets e.zoom = 1, o2_path/affine set d[3]/100
                wp.hasZoom = true;
                wp.zoom = (expectedFields >= 4 && count >= 4) ? (vals[3] / 100.0) : 1.0;
                if (expectedFields >= 5 && count >= 5) {
                    wp.hasRotate = true;
                    wp.rotate = vals[4];
                }
                out.push_back(wp);
            }
            i = close + 1;
        }
        return out;
    }

    static std::pair<double, double> evalBSpline(const MoveAnim& move, double t01) {
        const int b = static_cast<int>(move.points.size()) + 1;
        const int c = b - 1;
        const double g = (b + 1.0) / 100.0;
        const double u = g * (std::clamp)(t01 * 100.0, 0.0, 100.0) - 1.0;
        double rx = 0.0, ry = 0.0;
        // Each cubic basis function is zero outside a radius of two.
        const int cell = static_cast<int>(std::floor(u));
        for (int h = cell - 1; h <= cell + 2; ++h) {
            const double q = std::fabs(u - h);
            double n = 0.0;
            if (q < 1.0) {
                const double l = 3.0 * q * q;
                n = (q * l - 2.0 * l + 4.0) / 6.0;
            } else if (q < 2.0) {
                const double l = q - 2.0;
                n = -(l * l * l) / 6.0;
            }
            const int idx = (std::clamp)(h, 0, c);
            const auto& point = idx == 0 ? move.start : move.points[static_cast<size_t>(idx - 1)];
            rx += point.left * n;
            ry += point.top * n;
        }
        return {rx, ry};
    }

    static void sampleMove(const MoveAnim& m, double& outX, double& outY, double& outOp,
                           double& outZoom, double& outRot) {
        if (m.points.empty()) {
            return;
        }
        double t = m.durationMs > 0.0 ? (std::clamp)(m.elapsedMs / m.durationMs, 0.0, 1.0) : 1.0;
        KeySpline ks = m.accel < -1.0 ? KeySpline{0.08, 0.44, 0.42, 0.93}
                                      : (m.accel > 1.0 ? KeySpline{0.45, 0.0, 0.97, 0.65}
                                                       : KeySpline{0.0, 0.0, 1.0, 1.0});
        const double c = (std::clamp)(ks.get(t), 0.0, 1.0);
        const double segSize = 1.0 / static_cast<double>(m.points.size());
        int seg = static_cast<int>(std::floor(c / segSize));
        if (seg >= static_cast<int>(m.points.size())) {
            seg = static_cast<int>(m.points.size()) - 1;
        }
        const MoveWaypoint& from = (seg <= 0) ? m.start : m.points[static_cast<size_t>(seg - 1)];
        const MoveWaypoint& to = m.points[static_cast<size_t>(seg)];
        const double localT = (std::clamp)(c / segSize - seg, 0.0, 1.0);

        if (m.spline && m.points.size() >= 2) {
            const auto xy = evalBSpline(m, c);
            outX = xy.first;
            outY = xy.second;
        } else {
            outX = from.left + (to.left - from.left) * localT;
            outY = from.top + (to.top - from.top) * localT;
        }
        outOp = from.opacity + (to.opacity - from.opacity) * localT;
        outZoom = to.hasZoom ? (from.zoom + (to.zoom - from.zoom) * localT) : m.start.zoom;
        outRot = to.hasRotate ? (from.rotate + (to.rotate - from.rotate) * localT) : from.rotate;
    }

    template <class Layer> static void applyMoveEndpoint(Layer& st, const MoveAnim& move) {
        if (move.points.empty()) {
            return;
        }
        const auto& last = move.points.back();
        st.x = last.left;
        st.y = last.top;
        st.opacity = last.opacity;
        if constexpr (std::is_same_v<Layer, MsgLayerState>) {
            st.textOpacity = last.opacity;
        }
        if (last.hasZoom) {
            st.zoom = last.zoom;
        }
        if (last.hasRotate) {
            st.rotate = last.rotate;
        }
    }

    template <class Layer> static void copyStaticLayer(Layer& dst, const Layer& src) {
        if (&dst == &src) {
            return;
        }
        dst = src;
        // Match adSphere.js CSS3 animation semantics: a layer's static target
        // properties already reflect the move endpoint while the animation plays.
        if (src.move.active) {
            applyMoveEndpoint(dst, src.move);
        }
        dst.move = {};
    }

    template <class Layer>
    void startMove(Layer& st, const std::vector<MoveWaypoint>& pts, double segTime, double delay,
                   double accel, bool spline) {
        if (st.move.active) {
            finishMoveNoRefresh(st);
        }
        st.move = MoveAnim{};
        st.move.active = true;
        st.move.delayMs = delay;
        st.move.durationMs = segTime * static_cast<double>(pts.size());
        st.move.accel = accel;
        st.move.spline = spline;
        st.move.start = {st.x, st.y, st.opacity, true, st.zoom, true, st.rotate};
        if constexpr (std::is_same_v<Layer, MsgLayerState>) {
            st.move.start.opacity = st.textOpacity;
        }
        st.move.points = pts;
        double prevRot = st.rotate;
        for (auto& wp : st.move.points) {
            if (!wp.hasRotate) {
                wp.rotate = prevRot;
            } else {
                prevRot = wp.rotate;
            }
        }
        if (st.move.durationMs <= 0.0 && delay <= 0.0) {
            finishMoveNoRefresh(st);
            refreshMoveFlags();
        } else {
            hasActiveMove_ = true;
            if (hasBlockingMove_) {
                refreshMoveFlags();
            }
        }
    }

    void refreshMoveFlags() {
        bool active = false;
        bool blocking = false;
        forEachLayer([&](const auto& layer) {
            if (layer.move.active) {
                active = true;
                if (layer.move.stopGame) {
                    blocking = true;
                }
            }
        });
        hasActiveMove_ = active;
        hasBlockingMove_ = blocking;
    }

    template <class Layer> void finishMoveNoRefresh(Layer& st) {
        if (!st.move.active) {
            return;
        }
        applyMoveEndpoint(st, st.move);
        st.move.active = false;
        st.move.stopGame = false;
        bumpScene();
    }

    template <class Layer> void finishMove(Layer& st) {
        if (!st.move.active) {
            return;
        }
        finishMoveNoRefresh(st);
        refreshMoveFlags();
    }

    template <class Layer> void updateMoveNoRefresh(Layer& st, double dtMs) {
        if (!st.move.active) {
            return;
        }
        if (st.move.delayMs > 0.0) {
            if (dtMs <= st.move.delayMs) {
                st.move.delayMs -= dtMs;
                return;
            }
            dtMs -= st.move.delayMs;
            st.move.delayMs = 0.0;
        }
        st.move.elapsedMs += dtMs;
        if (st.move.elapsedMs >= st.move.durationMs) {
            finishMoveNoRefresh(st);
            return;
        }
        sampleMove(st.move, st.x, st.y, st.opacity, st.zoom, st.rotate);
        if constexpr (std::is_same_v<Layer, MsgLayerState>) {
            st.textOpacity = st.opacity;
        }
        if (dtMs > 0.0) {
            bumpScene();
        }
    }

    static int parseExactImageIndex(std::string_view name) noexcept {
        if (name.size() == 1 && name[0] >= '0' && name[0] < '0' + NumImages) {
            return name[0] - '0';
        }
        return -1;
    }

    template <typename Fn> void forEachLayer(Fn&& fn) {
        fn(baseFore_);
        fn(baseBack_);
        for (int i = 0; i < NumImages; ++i) {
            fn(imgFore_[i]);
            fn(imgBack_[i]);
        }
        for (int i = 0; i < NumMsgs; ++i) {
            fn(msgFore_[i]);
            fn(msgBack_[i]);
        }
    }

    template <typename Fn> bool anyLayer(Fn&& pred) const {
        if (pred(baseFore_) || pred(baseBack_)) {
            return true;
        }
        for (int i = 0; i < NumImages; ++i) {
            if (pred(imgFore_[i]) || pred(imgBack_[i])) {
                return true;
            }
        }
        for (int i = 0; i < NumMsgs; ++i) {
            if (pred(msgFore_[i]) || pred(msgBack_[i])) {
                return true;
            }
        }
        return false;
    }

    bool anyBlockingMove() const {
        return hasBlockingMove_;
    }

    bool skipBlockingMoves() {
        if (!hasBlockingMove_) {
            return false;
        }
        bool anySkipped = false;
        bool stillActive = false;
        bool stillBlocking = false;
        forEachLayer([&](auto& s) {
            if (s.move.active && s.move.stopGame && s.move.canSkip) {
                finishMoveNoRefresh(s);
                anySkipped = true;
            }
            if (s.move.active) {
                stillActive = true;
                if (s.move.stopGame) {
                    stillBlocking = true;
                }
            }
        });
        hasActiveMove_ = stillActive;
        hasBlockingMove_ = stillBlocking;
        return anySkipped;
    }

    void stopAllMoves() {
        if (!hasActiveMove_) {
            return;
        }
        forEachLayer([this](auto& s) {
            finishMoveNoRefresh(s);
        });
        hasActiveMove_ = false;
        hasBlockingMove_ = false;
    }

    void finishTrans() {
        trans_.active = false;
        trans_.stopGame = false;
        ++visualRev_;
    }

    // --- VM State ---

    bool loaded_ = false;
    int chapterId_ = 0;
    bool finished_ = false;
    Fault fault_ = Fault::None;
    unsigned exhausted_ = 0;
    size_t pc_ = 0;
    bool sStop_ = false;
    ClickWait clickWait_ = ClickWait::None;
    double waitGlyphMs_ = 0;
    bool consumedInput_ = false;
    bool prefixDone_ = false;
    std::unordered_map<size_t, std::string> textBefore_;
    std::unordered_set<std::string> speechBreaks_;
    bool clickSkip_ = true;
    bool nowait_ = false;
    int msgSpeedMs_ = 10;

    bool waitActive_ = false;
    double waitElapsedMs_ = 0.0;
    double waitDurationMs_ = 0.0;
    bool waitCanSkip_ = true;
    AudioWait audioWait_ = AudioWait::None;
    int waitSeBuf_ = 0;
    bool audioWaitCanSkip_ = false;

    bool typingActive_ = false;
    std::deque<TextCell> typingQueue_;
    double typingAccumMs_ = 0.0;
    double autoWaitMs_ = 0.0;
    double autoPlayUnits_ = 0.0;
    bool unpausedDialogue_ = false;

    int posXLeft_ = 160, posXLeftCenter_ = 240, posXCenter_ = 320, posXRightCenter_ = 400,
        posXRight_ = 480;
    std::string glyphLine_ = "linebreak";
    std::string glyphPage_ = "pagebreak";
    bool glyphFix_ = false;
    int glyphX_ = 0, glyphY_ = 0;

    std::string macroReading_;
    std::unordered_map<std::string, MacroDef> macros_;
    std::vector<MacroFrame> macroStack_;
    std::vector<CallFrame> callStack_;
    std::vector<IfFrame> ifStack_;
    JsEnv env_;

    struct Branch {
        size_t start, end;
    };

    std::unordered_map<size_t, std::vector<Branch>> branches_;
    std::vector<ScriptNode> script_;
    std::vector<TagId> tagIds_;
    std::vector<std::pair<std::string_view, std::string_view>> resolvedArgs_;
    std::deque<std::string> resolvedOwned_;
    std::unordered_map<std::string, size_t> labels_;
    std::unordered_map<std::string, std::string> imagelist_;
    std::unordered_map<std::string, std::string> soundlist_;

    ImageLayerState baseFore_{}, baseBack_{};
    std::array<ImageLayerState, NumImages> imgFore_{}, imgBack_{};
    std::array<MsgLayerState, NumMsgs> msgFore_{}, msgBack_{};
    bool baseSyncedFromFore_ = false;
    std::array<bool, NumImages> imgSyncedFromFore_{};
    std::array<bool, NumMsgs> msgSyncedFromFore_{};
    bool hasActiveMove_ = false;
    bool hasBlockingMove_ = false;
    int curMsgIdx_ = 0;
    bool curMsgBack_ = false;

    TransState trans_{};
    QuakeState quake_{};
    size_t selectedButton_ = 0;

    bool historyOutput_ = true;
    std::vector<std::wstring> history_;

    std::unordered_map<std::string, std::string> embDisplayMap_;
    std::unordered_map<std::string, std::vector<YokokuCue>> yokokuSubs_;
    std::string activeYokokuKey_;
    bool activeYokokuAudioStarted_ = false;
    double activeYokokuElapsedMs_ = 0.0;

    bool japanese_ = false;
    bool western_ = false;
    bool korean_ = false;
    ImageDimsProvider prov_{};
    AudioMixer* audio_ = nullptr;
    std::filesystem::path soundDir_;

    size_t evalErrors_ = 0;
    std::string lastEvalError_;
    size_t executedSteps_ = 0;
    uint64_t visualRev_ = 0;
    uint64_t sceneRev_ = 0;
    uint64_t nextTransGen_ = 0;
    std::mt19937 rng_{20130401u};
};

} // namespace heroine12
