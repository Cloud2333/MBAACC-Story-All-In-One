#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "runtime/overlay.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>

#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "user32.lib")

struct TempProfile {
    const std::filesystem::path path = std::filesystem::temp_directory_path() /
        (L"MBAACC-VN-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));

    TempProfile() {
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("Temporary VN directory exists");
    }
    TempProfile(const TempProfile&) = delete;
    ~TempProfile() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        if (error) std::fwprintf(stderr, L"Could not remove %ls\n", path.c_str());
    }
};

bool readFrame(IDirect3DDevice9* device, std::vector<DWORD>& pixels) {
    IDirect3DSurface9* back = nullptr;
    IDirect3DSurface9* copy = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
    const HRESULT created = device->CreateOffscreenPlainSurface(
        vn_ingame::Width, vn_ingame::Height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr);
    const HRESULT read = SUCCEEDED(created) ? device->GetRenderTargetData(back, copy) : created;
    back->Release();
    D3DLOCKED_RECT locked{};
    HRESULT result = SUCCEEDED(read) ? copy->LockRect(&locked, nullptr, D3DLOCK_READONLY) : read;
    if (SUCCEEDED(result)) {
        pixels.resize(vn_ingame::Width * vn_ingame::Height);
        for (UINT y = 0; y < vn_ingame::Height; ++y)
            memcpy(pixels.data() + y * vn_ingame::Width,
                   static_cast<BYTE*>(locked.pBits) + y * locked.Pitch, vn_ingame::Width * sizeof(DWORD));
        result = copy->UnlockRect();
    }
    if (copy) copy->Release();
    return SUCCEEDED(result);
}

const char* check(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS& params,
                  const std::filesystem::path& folder, const std::filesystem::path& saves,
                  vn_ingame::Overlay& preview) {
    using vn_ingame::Action;
    using vn_ingame::PadInput;
    std::vector<DWORD> first, revealed, portrait, restored;
    if (!preview.open(folder, saves, 0, true)) return "load story.tsv";
    unsigned selectedSlot = 1;
    const auto selectSlot = [&](unsigned slot, ULONGLONG now) {
        for (; selectedSlot < slot; ++selectedSlot) preview.updatePad(now, PadInput::Down);
        for (; selectedSlot > slot; --selectedSlot) preview.updatePad(now, PadInput::Up);
    };
    const auto save = [&](unsigned slot, ULONGLONG now) {
        preview.update(now, Action::Save);
        selectSlot(slot, now);
        const bool occupied = preview.session().slotInfo(slot).has_value();
        preview.updatePad(now, PadInput::Confirm);
        if (occupied) preview.updatePad(now, PadInput::Confirm);
        preview.updatePad(now, PadInput::Back);
    };
    const auto load = [&](unsigned slot, ULONGLONG now) {
        preview.update(now, Action::Load);
        preview.updatePad(now, PadInput::Right);
        selectedSlot = 1;
        selectSlot(slot, now);
        preview.updatePad(now, PadInput::Confirm);
    };
    device->SetRenderState(D3DRS_FOGENABLE, TRUE);
    if (!preview.draw(device) || !readFrame(device, first)) return "draw initial frame";
    DWORD fog = FALSE;
    device->GetRenderState(D3DRS_FOGENABLE, &fog);
    if (!fog) return "restore D3D9 state";
    preview.update(420);
    if (!preview.draw(device) || !readFrame(device, revealed) || first == revealed) return "reveal text";
    save(1, 420);
    preview.update(420, Action::Next);
    preview.update(430, Action::Next);
    if (!preview.draw(device) || !readFrame(device, portrait)) return "draw portrait page";
    const size_t solid = 200 * vn_ingame::Width + 850;
    const size_t transparent = 200 * vn_ingame::Width + 540;
    if ((portrait[solid] & 0xFFFFFF) != 0xFF4000 ||
        (portrait[transparent] & 0xFFFFFF) != (first[transparent] & 0xFFFFFF)) return "portrait alpha";
    preview.update(440, Action::History);
    preview.update(441, Action::Next);
    if (!preview.history() || preview.session().id() != "keeper" ||
        !preview.draw(device) || !readFrame(device, restored) || restored == portrait) return "backlog";
    preview.update(442, Action::History);
    load(1, 443);
    if (!preview.draw(device) || !readFrame(device, restored) ||
        !std::equal(first.begin(), first.begin() + 680 * vn_ingame::Width, restored.begin()))
        return "restored page";
    preview.releaseTexture();
    if (FAILED(device->Reset(&params))) return "reset D3D9";
    std::vector<DWORD> afterReset;
    if (!preview.draw(device) || !readFrame(device, afterReset) || restored != afterReset) return "draw after reset";
    preview.update(500, Action::Auto);
    preview.update(4000);
    preview.update(8000);
    if (preview.session().id() != "keeper") return "auto advance linear page";
    preview.update(11000);
    preview.update(16000);
    preview.update(19000);
    preview.update(23000);
    if (preview.session().id() != "choice" || preview.letters() == 0) return "auto waits at choice";
    preview.update(23001, Action::Choice1);
    if (preview.session().id() != "letter") return "first branch";
    save(2, 23003);
    load(1, 23006);
    preview.update(23007, Action::Skip);
    if (preview.skipping()) return "unread page cannot be skipped";
    preview.update(26000);
    save(1, 26001); // Save again with intro now marked read.
    load(1, 26002);
    preview.update(26003, Action::Skip);
    if (!preview.skipping()) return "read page enables skipping";
    preview.update(26500);
    if (preview.session().id() != "keeper" || preview.skipping()) return "skip stops at unread page";
    preview.update(26501, Action::Next);
    preview.update(26502, Action::Next);
    preview.update(26503, Action::Next);
    preview.update(26504, Action::Choice2);
    preview.update(26505, Action::Next);
    preview.update(26506, Action::Next);
    if (preview.session().id() != "crossing") return "battle dispatch checkpoint";
    preview.update(26507, Action::Next);
    save(1, 26508);
    const char* expected[] = {"dock", "return", "interrupt"};
    const Action outcomes[] = {Action::Choice1, Action::Choice2, Action::Choice3};
    for (size_t n = 0; n < _countof(outcomes); ++n) {
        load(1, 27000);
        preview.update(27001, Action::Next);
        preview.update(27002, outcomes[n]);
        if (preview.session().id() != expected[n]) return "battle result bridge";
    }
    preview.close();
    if (preview.active() || preview.draw(device)) return "exit lifecycle";
    if (!preview.open(folder, saves, 27003, false)) return "reopen after exit";
    load(1, 27004);
    preview.update(27005, Action::Next);
    preview.update(27006, Action::Choice1);
    if (preview.session().id() != "crossing") return "production ignores simulated results";
    preview.update(27007, Action::Next);
    if (!preview.takeBattleRequest() || preview.takeBattleRequest()) return "production requests actual battle once";
    preview.resumeBattle(vn_ingame::BattleResult::Loss, 27008);
    if (preview.session().id() != "return") return "production result resumes the current session";
    load(2, 27009);
    if (preview.session().id() != "letter") return "slot isolation survives reopen";
    return nullptr;
}

bool checkInheritedActor(const std::filesystem::path& assets) {
    using namespace vn_ingame;
    const auto folder = assets / L"inherited-actor";
    std::filesystem::create_directories(folder);
    std::ofstream script(folder / L"story.tsv", std::ios::binary);
    script << "start\topening\n"
              "battle\topening\tselect\tselect\tselect\t7\t0\t1\t1\n"
              "page\tselect\t\t\tSelect fighter\t\t\t\t\n"
              "choice\tselect\tselected\tChange fighter\n"
              "choice\tselect\tsecond\tKeep fighter\n"
              "scene\tselected\tsecond\t1\t\t\n"
              "actor\tselected\t0\n"
              "battle\tsecond\tend\tend\tend\t255\t2\t8\t10\n"
              "page\tend\t-\t\tFinished\t\t\t\t\n";
    script.close();
    Session reader;
    if (!script || !reader.open(folder, folder) || !reader.battleResult(BattleResult::Win) ||
        !reader.checkpoint(Checkpoint::Choice) || !reader.choose(0) || !reader.advance()) return false;
    auto preset = reader.resolvedBattlePreset();
    if (!preset || preset->player != 0 || !reader.checkpoint(Checkpoint::Battle)) return false;
    if (!reader.loadCheckpoint(Checkpoint::Choice) || !reader.choose(1)) return false;
    preset = reader.resolvedBattlePreset();
    if (!preset || preset->player != 7 || !reader.loadCheckpoint(Checkpoint::Battle)) return false;
    preset = reader.resolvedBattlePreset();
    return preset && preset->player == 0 && preset->opponent == 2 && preset->stage == 8 && preset->music == 10;
}

bool waitForAudio(const vn_ingame::Track& track, bool playing) {
    const ULONGLONG deadline = GetTickCount64() + 2400;
    while (GetTickCount64() < deadline) {
        if (track.busy() == playing) return true;
        Sleep(15);
    }
    return false;
}

bool checkAudio(const std::filesystem::path& folder) {
    vn_ingame::Track music, voice;
    music.set(std::filesystem::absolute(folder / L"audio-test" / L"music.wav"), true);
    voice.set(std::filesystem::absolute(folder / L"audio-test" / L"voice.wav"));
    const bool started = waitForAudio(music, true) && waitForAudio(voice, true);
    const bool voiceEnded = started && waitForAudio(voice, false) && music.busy();
    if (voiceEnded) Sleep(1100); // Greater than the total duration of the test BGM.
    const bool looped = voiceEnded && music.busy() && !voice.busy();
    music.close();
    voice.close();
    return looped;
}

bool checkVoiceGate(const std::filesystem::path& folder) {
    using vn_ingame::Action;
    vn_ingame::Overlay reader;
    if (!reader.open(folder / L"voice-scene", {}, 0)) return false;
    auto voice = reader.session().page().voice;
    const bool alreadyPlaying = reader.voicePlaying();
    reader.update(1, Action::Auto);
    reader.update(2, Action::Next);
    reader.update(8000);
    const bool waited = reader.session().id() == "voice";
    const auto deadline = GetTickCount64() + 2400;
    while (reader.session().id() == "voice" && GetTickCount64() < deadline) {
        Sleep(15);
        reader.update(8015);
    }
    const bool advanced = reader.session().id() == "done";
    if (!waited || !advanced)
        fprintf(stderr, "Voice gate diagnostic: waited=%d advanced=%d started=%d attributes=%lX file=%ls\n",
                waited, advanced, alreadyPlaying, GetFileAttributesW(voice.c_str()), voice.c_str());
    reader.close();
    return waited && advanced;
}

bool checkBattleAudio(const std::filesystem::path& folder) {
    using vn_ingame::Action;
    using vn_ingame::BattleResult;
    for (unsigned side : {0u, 1u}) {
        for (unsigned winner : {0u, 1u, 255u}) {
            vn_ingame::BattleHandoff native;
            native.begin(side);
            if (native.observe(20, 0) || native.observe(1, 0) ||
                native.observe(5, winner) || native.observe(5, 1 - side)) return false;
            const auto expected = winner >= 2 ? BattleResult::Interrupted :
                                  winner == side ? BattleResult::Win : BattleResult::Loss;
            if (native.observe(20, 255) != expected || native.observe(25, 255)) return false;
        }
    }
    vn_ingame::BattleHandoff cancelled;
    cancelled.begin(0);
    if (cancelled.observe(20, 1) || cancelled.observe(25, 1) != BattleResult::Interrupted) return false;
    cancelled.begin(1);
    if (cancelled.observe(1, 0) || cancelled.observe(20, 0) != BattleResult::Interrupted) return false;

    vn_ingame::Overlay reader;
    if (!reader.open(folder / L"battle-audio", {}, 0)) return false;
    const bool opening = reader.musicPlaying();
    reader.update(1, Action::Next);
    reader.update(2, Action::Next);
    const bool confirmation = reader.session().id() == "fight" && reader.musicPlaying();
    reader.update(3, Action::Next);
    reader.update(4, Action::Next);
    const bool handoff = reader.takeBattleRequest() && !reader.musicPlaying() && !reader.voicePlaying();
    reader.resumeBattle(BattleResult::Win, 5);
    const bool returned = reader.session().id() == "end" && reader.musicPlaying();
    reader.close();
    if (!reader.open(folder / L"sample-bgm", {}, 6)) return false;
    const bool sampleTrack = reader.musicPlaying();
    reader.close();
    return opening && confirmation && handoff && returned && sampleTrack;
}

bool checkSaveFormat(const std::filesystem::path& folder, const std::filesystem::path& saves) {
    std::filesystem::create_directories(saves);
    vn_ingame::Session session;
    if (!session.open(folder, saves)) return false;
    const auto revision = vn_ingame::loadStory(folder).revision;
    const auto filename = [&](unsigned slot) {
        return saves / (std::to_wstring(revision) + L"-slot-" + std::to_wstring(slot) + L".sav");
    };
    {
        std::ofstream legacy(filename(3), std::ios::binary);
        legacy << "MBAACC-VN1 " << revision << "\n1\nintro\nintro\n";
    }
    const auto legacy = session.slotInfo(3);
    if (!legacy || !legacy->thumbnail.empty() || !session.load(3) || !session.wasRead()) return false;
    std::vector<char> image(vn_ingame::ThumbnailBytes, 0);
    for (unsigned slot = 1; slot <= vn_ingame::SaveSlots; ++slot) {
        image[0] = static_cast<char>(slot);
        if (!session.save(slot, image) || !session.load(slot)) return false;
        const auto result = session.slotInfo(slot);
        if (!result || result->thumbnail != image || result->time.empty()) return false;
    }
    {
        std::ofstream truncated(filename(2), std::ios::binary);
        truncated << "MBAACC-VN2 " << revision << " 1 0 " << vn_ingame::ThumbnailBytes << "\nintro\nA";
    }
    return !session.load(2) && session.id() == "intro" && !session.save(21, image);
}

bool checkReadHistory(const std::filesystem::path& assets) {
    using namespace vn_ingame;
    const auto folder = assets / L"read-history";
    std::filesystem::create_directories(folder);
    std::ofstream script(folder / L"story.tsv", std::ios::binary);
    script << "layout\treact\nstart\tintro\n"
              "page\tintro\tdecision\t\tOpening\t\t\t\t\n"
              "page\tdecision\t\t\tChoose\t\t\t\t\n"
              "choice\tdecision\tfirst\tFirst\nchoice\tdecision\tsecond\tSecond\n"
              "page\tfirst\t-\t\tFirst route\t\t\t\t\n"
              "page\tsecond\t-\t\tSecond route\t\t\t\t\n";
    script.close();
    const auto saves = folder / L"saves";
    Session first;
    if (!script || !first.open(folder, saves) || first.wasRead() || !first.save(1) || !first.advance() ||
        first.wasRead() || !first.choose(0) || first.wasRead()) return false;
    first.markRead();
    Session reopened;
    if (!reopened.open(folder, saves) || !reopened.wasRead() || !reopened.load(1) || !reopened.wasRead() ||
        !reopened.advance() || !reopened.wasRead() || !reopened.choose(1) || reopened.wasRead()) return false;
    return reopened.load(1) && reopened.advance() && reopened.choose(0) && reopened.wasRead();
}

static const char* checkHistoryRetry(const std::filesystem::path& folder) {
    using namespace vn_ingame;
    std::filesystem::create_directories(folder / "bgm");
    std::ofstream script(folder / "story.tsv", std::ios::binary);
    script << "layout\treact\nsave-namespace\t101\nstart\tintro\n"
              "page\tintro\tending\t\tOpening\t\t\t\t\n"
              "story-credits\tending\t6900\t80\tmb96\n";
    script.close();
    const auto saves = folder / "saves";
    if (!script || !(std::ofstream(saves) << "blocked")) return "prepare blocked save path";
    Session session, parallel;
    if (!parallel.open(folder, saves) || !session.open(folder, saves) || session.markRead() || !session.wasRead() ||
        !session.advance() || !session.clearedEnding("ending") || session.flushHistory())
        return "blocked history must retain in-session read and ending flags";
    if (!std::filesystem::remove(saves) || !session.save(1)) return "retry pending history on save";
    session.restart();
    if (!session.markRead() || !session.advance() || !parallel.advance() || !parallel.flushHistory())
        return "repeat persisted IDs in the same and a second session";
    const auto persisted = [&](const std::filesystem::path& path) {
        Session reopened;
        if (!reopened.open(folder, path) || !reopened.wasRead() || !reopened.clearedEnding("ending")) return false;
        std::ifstream read(path / "101-read.log"), endings(path / "101-endings.log");
        std::string line;
        return std::getline(read, line) && line == "intro" && !std::getline(read, line) &&
               std::getline(endings, line) && line == "ending" && !std::getline(endings, line);
    };
    if (!persisted(saves)) return "reopen after save retry or duplicate history records";

    const auto imported = folder / "imported";
    const auto blocked = imported / "101-read.log";
    std::filesystem::create_directories(blocked);
    std::filesystem::copy_file(saves / "101-slot-1.sav", imported / "101-slot-1.sav");
    Session reader;
    if (!reader.open(folder, imported) || !reader.load(1) || reader.flushHistory())
        return "blocked history during import";
    reader.restart();
    if (!reader.wasRead() || !std::filesystem::remove(blocked) || !reader.checkpoint(Checkpoint::Choice) ||
        !persisted(imported)) return "retry imported history independently of persisted endings";
    const auto reads = saves / "101-read.log", endings = saves / "101-endings.log";
    std::ofstream(reads, std::ios::binary) << "intro";
    std::ofstream(endings, std::ios::binary) << "ending";
    Session torn;
    if (!torn.open(folder,saves) || torn.wasRead() || torn.clearedEnding("ending") ||
        !torn.advance() || !torn.flushHistory() || !persisted(saves))
        return "unterminated valid IDs must be discarded before append";
    std::ofstream(reads, std::ios::binary) << "intro\r\n";
    std::ofstream(endings, std::ios::binary) << "prior\r\nending\r\n";
    Session restored;
    if (!restored.open(folder,saves) || !restored.wasRead() || !restored.clearedEnding("prior") ||
        !restored.clearedEnding("ending")) return "CRLF history records";
    std::filesystem::resize_file(reads, 0);
    std::filesystem::resize_file(endings, 10); // one complete record and "end"
    if (!restored.flushHistory() || !restored.flushHistory()) return "requeue after log truncation";
    const auto bytes = [](const auto& path) {
        std::ifstream file(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file),{});
    };
    if (bytes(reads)!="intro\n" || bytes(endings)!="prior\r\nending\n")
        return "lost or duplicated previously confirmed progress";
    Session writer;
    std::filesystem::resize_file(reads, 0);
    std::filesystem::resize_file(endings, 0);
    if (!writer.open(folder,saves)) return "open external append fixture";
    std::ofstream(reads, std::ios::binary) << "intro\r\npartial";
    std::ofstream(endings, std::ios::binary) << "other\r\nend";
    if (!writer.advance() || !writer.flushHistory() || writer.clearedEnding("other") ||
        bytes(reads)!="intro\r\n" || bytes(endings)!="other\r\nending\n")
        return "external CRLF de-duplication or torn tail recovery";
    std::filesystem::resize_file(reads, 0);
    std::filesystem::resize_file(endings, 0);
    if (!writer.flushHistory() || !persisted(saves)) return "restore records confirmed during this session";
    puts("PASS: CRLF logs, torn records, external truncation and requeue without new progress");
    puts("PASS: blocked read/ending logs, save and import retries, fresh reopen, no duplicate IDs across sessions");

    bool probeError = false;
    std::ofstream(folder / "bgm/s.wav") << "wave";
    if (musicPath(folder, "s", probeError) != folder / "bgm/s.wav" || probeError) return "missing OGG fallback";
    std::filesystem::create_directory(folder / "bgm/s.ogg");
    if (!musicPath(folder, "s", probeError).empty() || !probeError) return "non-regular OGG fallback";
    Track failed;
    if (failed.set(folder / "bgm/s.wav") || failed.busy() || !failed.set({})) return "failed track start or stop";
    puts("PASS: missing OGG falls back to WAV, directory at OGG path rejected");
    return nullptr;
}

static const char* checkPadMapping() {
    using vn_ingame::PadInput;
    unsigned char native[0x2c]{};
    native[0] = 5;
    native[1] = 3;
    if (!vn_ingame::menuPadHeld(native) || vn_ingame::decodeMenuPad(native) != PadInput::Confirm)
        return "native mapped confirm";
    native[1] = 1;
    if (vn_ingame::decodeMenuPad(native) != PadInput::None) return "confirm must not repeat while held";
    native[1] = 4;
    if (vn_ingame::menuPadHeld(native) || vn_ingame::decodeMenuPad(native) != PadInput::None)
        return "confirm release must not fire";
    native[0] = 2;
    native[0x22] = 0x82;
    if (!vn_ingame::menuPadHeld(native) || vn_ingame::decodeMenuPad(native) != PadInput::Down)
        return "native mapped direction";
    native[0x22] = 2;
    if (vn_ingame::decodeMenuPad(native) != PadInput::None) return "respect host direction repeat timing";
    native[2] = 3;
    if (vn_ingame::decodeMenuPad(native) != PadInput::Back) return "native mapped back";

    using vn_ingame::menuInputBit;
    using vn_ingame::titleMenuHeld;
    using vn_ingame::titleMenuPress;
    native[2] = 0;
    if (titleMenuHeld(native)) return "title ignores vertical direction";
    const unsigned keyboardRight = menuInputBit(PadInput::Right);
    if (titleMenuPress(keyboardRight, 0) != PadInput::Right) return "title accepts the keyboard right edge";
    native[0] = 6;
    native[0x22] = 0x86;
    if (titleMenuHeld(native) != keyboardRight ||
        titleMenuPress(titleMenuHeld(native) | keyboardRight, keyboardRight) != PadInput::None)
        return "title coalesces the keyboard and native repeat";
    native[0] = 4;
    if (titleMenuPress(titleMenuHeld(native) | keyboardRight, keyboardRight) != PadInput::None ||
        titleMenuPress(titleMenuHeld(native), 0) != PadInput::Left ||
        titleMenuPress(titleMenuHeld(native), titleMenuHeld(native)) != PadInput::None)
        return "title navigates left on a fresh press and ignores held or opposed directions";

    {
        using vn_ingame::MenuPadController;
        using vn_ingame::MenuPadRepeat;
        using vn_ingame::menuFreshEdges;
        using vn_ingame::padMenuHeld;
        constexpr unsigned kDown = menuInputBit(PadInput::Down);
        constexpr unsigned kLeft = menuInputBit(PadInput::Left);
        constexpr unsigned kRight = menuInputBit(PadInput::Right);
        constexpr unsigned kConfirm = menuInputBit(PadInput::Confirm);
        unsigned char rec[0x2c]{};

        // Diagonal wobble while holding Down keeps Down and never triggers Right.
        rec[0] = 2;
        unsigned prevDir = padMenuHeld(rec, 0, false);
        if (prevDir != kDown) return "padMenuHeld tracks cardinal down";
        rec[0] = 3; // Down-Right diagonal
        prevDir = padMenuHeld(rec, prevDir, false);
        if (prevDir != kDown) return "diagonal drift from down must not fire right or drop down";
        // Native repeat flag on 0x22 without byte-0 bit-7 must never appear as a fresh edge.
        rec[0] = 2;
        rec[0x22] = 0x82;
        if (menuFreshEdges(rec, false) != 0) return "menuFreshEdges must ignore native repeat flag";
        rec[0] = 0x82;
        if (menuFreshEdges(rec, false) != kDown) return "menuFreshEdges captures brand-new cardinal edge";

        // Coalescing keyboard + late native pad edge in Pause menu fires once, not twice.
        MenuPadController ctrl;
        MenuPadRepeat pauseRep{};
        pauseRep.allowedDirs = menuInputBit(PadInput::Up) | kDown;
        pauseRep.initialDelayMs = 420;
        pauseRep.repeatIntervalMs = 180;
        if (ctrl.update(100, kDown, 0, true, 6, pauseRep) != PadInput::Down)
            return "pause menu fires once on keyboard press";
        if (ctrl.update(116, kDown, kDown, true, 6, pauseRep) != PadInput::None)
            return "pause menu coalesces late native pad edge";
        // Must not repeat before initialDelayMs, then repeats calmly every repeatIntervalMs.
        if (ctrl.update(500, kDown, 0, true, 6, pauseRep) != PadInput::None)
            return "pause menu respects initial repeat delay";
        if (ctrl.update(520, kDown, 0, true, 6, pauseRep) != PadInput::Down)
            return "pause menu repeats after initial delay";
        if (ctrl.update(650, kDown, 0, true, 6, pauseRep) != PadInput::None ||
            ctrl.update(700, kDown, 0, true, 6, pauseRep) != PadInput::Down)
            return "pause menu repeats at controlled interval";

        // Micro-bounce on release (<70 ms) and analog snapback (<90 ms) are suppressed.
        if (ctrl.update(720, 0, 0, true, 6, pauseRep) != PadInput::None) return "release clears held";
        if (ctrl.update(750, kDown, kDown, true, 6, pauseRep) != PadInput::None)
            return "same-direction bounce within cooldown is suppressed";
        ctrl.update(760, 0, 0, true, 6, pauseRep);
        if (ctrl.update(850, kDown, kDown, true, 6, pauseRep) != PadInput::Down)
            return "deliberate press after cooldown succeeds";

        // Title menu never auto-repeats and blocks Left->Neutral->Right stick snapback.
        MenuPadRepeat noRep{};
        ctrl.reset();
        if (ctrl.update(1000, kLeft, kLeft, true, 1, noRep) != PadInput::Left)
            return "title fires left once";
        if (ctrl.update(1600, kLeft, 0, true, 1, noRep) != PadInput::None)
            return "title must not auto-repeat while held";
        ctrl.update(1620, 0, 0, true, 1, noRep);
        if (ctrl.update(1660, kRight, kRight, true, 1, noRep) != PadInput::None)
            return "title blocks rapid opposite-axis stick snapback";
        ctrl.update(1680, 0, 0, true, 1, noRep);
        if (ctrl.update(1800, kRight, kRight, true, 1, noRep) != PadInput::Right)
            return "title accepts deliberate opposite press after cooldown";

        // Screen transition latches held buttons until physically released.
        if (ctrl.update(2000, kConfirm, kConfirm, true, 1, noRep) != PadInput::Confirm)
            return "confirm fires on title";
        if (ctrl.update(2016, kConfirm, kConfirm, true, 3, pauseRep) != PadInput::None)
            return "held confirm must not bleed into next screen";

        // Pulse-only freshPadEdges (released before Present sampled held) must
        // arm cooldown so a 1-frame-late keyboard sample cannot double-fire.
        ctrl.reset();
        if (ctrl.update(3000, 0, kDown, true, 6, pauseRep) != PadInput::Down)
            return "pulse-only fresh direction edge fires once";
        if (ctrl.update(3016, kDown, 0, true, 6, pauseRep) != PadInput::None)
            return "late held direction after pulse must not double-fire";
        if (ctrl.update(3500, kDown, 0, true, 6, pauseRep) != PadInput::None)
            return "latched late direction stays suppressed until released";
        ctrl.update(3520, 0, 0, true, 6, pauseRep);
        if (ctrl.update(3600, kDown, kDown, true, 6, pauseRep) != PadInput::Down)
            return "deliberate direction after release and cooldown succeeds";

        ctrl.reset();
        if (ctrl.update(4000, 0, kConfirm, true, 1, noRep) != PadInput::Confirm)
            return "pulse-only fresh confirm edge fires once";
        if (ctrl.update(4016, kConfirm, 0, true, 3, pauseRep) != PadInput::None)
            return "late held confirm after pulse must not double-fire into next screen";
        ctrl.update(4032, 0, 0, true, 3, pauseRep);
        if (ctrl.update(4100, kConfirm, kConfirm, true, 3, pauseRep) != PadInput::Confirm)
            return "deliberate confirm after cooldown succeeds";
    }

    return nullptr;
}

const char* checkPad(IDirect3DDevice9* device, const std::filesystem::path& folder,
                     const std::filesystem::path& saves) {
    using vn_ingame::PadInput;
    if (const char* failure = checkPadMapping()) return failure;
    struct CheckOverlay : vn_ingame::Overlay { ~CheckOverlay() { close(); } } reader;
    if (!reader.open(folder, saves, 0, true)) return "open controller test";
    unsigned long long now = 0;
    const auto pad = [&](PadInput key) { return reader.updatePad(++now, key); };
    pad(PadInput::Confirm);
    pad(PadInput::Confirm);
    if (reader.session().id() != "keeper") return "controller reveal and advance";
    pad(PadInput::Left);
    pad(PadInput::Up);
    pad(PadInput::Down);
    if (!reader.history()) return "controller opens and navigates backlog";
    pad(PadInput::Back);
    if (reader.history()) return "controller closes backlog";
    pad(PadInput::Confirm);
    pad(PadInput::Confirm);
    pad(PadInput::Confirm);
    if (reader.session().id() != "choice") return "controller reaches choices";
    const auto choiceCheckpoint = reader.session().checkpointInfo(vn_ingame::Checkpoint::Choice);
    if (!choiceCheckpoint || choiceCheckpoint->thumbnail.size() != vn_ingame::ThumbnailBytes)
        return "entering a decision writes the dedicated automatic choice checkpoint";

    std::vector<DWORD> first, selected, menu;
    if (!reader.draw(device) || !readFrame(device, first)) return "draw first choice";
    pad(PadInput::Down);
    if (!reader.draw(device) || !readFrame(device, selected)) return "draw second choice";
    const size_t high = 367 * vn_ingame::Width + 875;
    if (selected[high] == first[high]) return "controller choice must have a visible highlight";
    pad(PadInput::Back);
    if (!reader.draw(device) || !readFrame(device, menu) || menu == selected)
        return "controller draws quick menu";
    for (int step = 0; step < 4; ++step) pad(PadInput::Down);
    pad(PadInput::Confirm); // Open the save screen.
    if (!reader.saveScreenOpen()) return "controller opens save selector";
    pad(PadInput::Left); // Automatic page precedes manual page 1.
    pad(PadInput::Up); // Wrap from the battle checkpoint to manual slot 20.
    const bool occupied = reader.session().slotInfo(20).has_value();
    pad(PadInput::Confirm);
    if (occupied) pad(PadInput::Confirm);
    const auto slot = reader.session().slotInfo(20);
    if (!slot || slot->thumbnail.size() != vn_ingame::ThumbnailBytes || slot->time.empty())
        return "slot 20 stores thumbnail and time";
    if (!reader.draw(device) || !readFrame(device, menu)) return "draw save thumbnail";
    const size_t previewPixel = 150 * vn_ingame::Width + 475;
    const DWORD photoPixel = menu[previewPixel];
    pad(PadInput::Right);
    pad(PadInput::Right); // Skip the automatic page and preview an empty manual slot.
    if (!reader.draw(device) || !readFrame(device, menu) || photoPixel == menu[previewPixel])
        return "save preview follows the selected slot across pages";
    pad(PadInput::Left);
    pad(PadInput::Back);
    pad(PadInput::Confirm);
    if (reader.session().id() != "signal") return "controller confirms highlighted branch";
    pad(PadInput::Right);
    pad(PadInput::Up);
    pad(PadInput::Up);
    pad(PadInput::Up);
    pad(PadInput::Confirm); // Load always starts on the automatic page.
    pad(PadInput::Down); // The choice checkpoint is second.
    pad(PadInput::Confirm);
    if (reader.session().id() != "choice") return "controller loads the automatic choice checkpoint";
    pad(PadInput::Back);
    pad(PadInput::Up);
    if (!pad(PadInput::Confirm)) return "controller can request exit to host";
    return nullptr;
}

static const char* checkPanels(IDirect3DDevice9* device, const std::filesystem::path& assets,
                               const std::filesystem::path& saves) {
    using namespace vn_ingame;
    struct CheckOverlay : Overlay { ~CheckOverlay() { close(); } } reader;
    const auto folder = assets / "layered";
    if (!reader.open(folder, saves, 0)) return "open layered fixture";
    reader.update(16);
    if (reader.letters()) return "fast reveal before first 60 Hz step";
    reader.update(17);
    if (reader.letters() != 1) return "fast reveal on first 60 Hz step";
    reader.update(18, Action::Next);
    if (reader.session().id() != "intro" || reader.letters() != 6) return "first press reveals";
    reader.update(20, Action::Next);
    if (reader.session().id() != "reply") return "second press advances";
    reader.update(69);
    if (reader.letters()) return "slow reveal before three steps";
    reader.update(70);
    if (reader.letters() != 1) return "slow reveal at three steps";
    std::vector<DWORD> pixels;
    if (!reader.draw(device) || !readFrame(device, pixels)) return "draw layered frame";
    const auto pixel = [&](unsigned x, unsigned y) { return pixels[Width * y + x] & 0xFFFFFF; };
    if (pixel(110, 66) != 0xDA3725 || pixel(110, 535) != 0x2052E0 || pixel(940, 365) != 0x346344) {
        fprintf(stderr, "Panel pixels: %06lX, %06lX, %06lX\n",
                pixel(110, 66), pixel(110, 535), pixel(940, 365));
        return "both portraits and the inherited background are drawn";
    }
    reader.update(71, Action::Next);
    reader.update(72, Action::Next);
    reader.update(73);
    const auto& panels = reader.session().presentation().panels;
    if (reader.session().id() != "more" || reader.letters() != 11 ||
        panels[0].text != L"First.\nAdditional." || panels[0].speaker != L"Alpha" ||
        panels[1].text != L"Reply.") return "instant append keeps both panels";
    reader.update(74, Action::Next);
    if (!reader.session().presentation().layered || panels[1].text != L"Reply.")
        return "battle inherits dialogue layers";
    reader.update(75, Action::Next);
    reader.update(76, Action::Next);
    if (!reader.takeBattleRequest()) return "layered battle hands off";
    reader.resumeBattle(BattleResult::Win, 77);
    if (!panels[1].text.empty() || panels[2].text != L"After the battle." || panels[0].text.empty())
        return "battle return clears only the specified panel";

    Session session;
    if (!session.open(folder, saves) || !session.advance() || !session.advance() ||
        !session.save(1) || !session.advance() || !session.battleResult(BattleResult::Win) ||
        !session.load(1)) return "restore layered save";
    const auto& restored = session.presentation();
    if (restored.panels[0].text != L"First.\nAdditional." || restored.panels[1].text != L"Reply." ||
        !restored.panels[2].text.empty() || restored.background.filename() != L"sky.png")
        return "save replay restores retained scene state";
    return nullptr;
}

const char* checkFirstFight(IDirect3DDevice9* device, const std::filesystem::path& folder) {
    using namespace vn_ingame;
    constexpr const char* expected[] = {"chapter02", "chapter03", "interrupted"};
    for (unsigned side : {0u, 1u}) {
        for (unsigned index = 0; index < 3; ++index) {
            Session story;
            if (!story.open(folder / L"pilot", {}) || story.id() != "prologue" ||
                !story.advance() || story.id() != "encounter" || !story.advance() ||
                story.id() != "first_battle" || !story.page().battlePreset)
                return "first encounter leads to a configured battle";
            const auto preset = *story.page().battlePreset;
            if (preset.player != 7 || preset.opponent != 0 || preset.stage != 1 || preset.music != 3)
                return "first encounter resolves its own stage and music";
            std::uint32_t fighters[22]{}, route[12]{};
            setArcadeBattleParameters(fighters, route, side, preset, 3);
            if (route[0] != 0 || route[1] != 1 || route[3] != 0 || route[7] != 1 || route[8] != 3 ||
                fighters[side * 11] != 0 || fighters[(side ^ 1) * 11] != 1 ||
                fighters[side * 11 + 2] != 7 || fighters[(side ^ 1) * 11 + 2] != 0 ||
                fighters[(side ^ 1) * 11 + 8] != 3)
                return "one-stage arcade route and roster follow the controlling side";
            BattleHandoff handoff;
            handoff.begin(side);
            if (handoff.observe(8, 0xFF) || handoff.observe(1, 0xFF))
                return "first fight remains active until the native result";
            if (index != 2) handoff.recordResult(side ^ index);
            const auto outcome = handoff.observe(25, 0xFF);
            if (!outcome || !story.battleResult(*outcome) || story.id() != expected[index])
                return "first fight returns without entering the victory scene";
            if (handoff.observe(25, 0xFF)) return "native result consumed twice";
        }
    }
    Overlay reader;
    if (!reader.open(folder / L"pilot", {}, 0)) return "open first fight pilot";
    reader.update(1, Action::Next);
    reader.update(2, Action::Next);
    reader.update(3, Action::Next);
    if (reader.takeBattleRequest()) return "battle begins before the last dialogue is acknowledged";
    reader.update(4, Action::Next);
    if (!reader.takeBattleRequest() || reader.takeBattleRequest()) return "preset battle starts without extra input";
    std::vector<DWORD> pixels;
    reader.resumeBattle(BattleResult::Win, 5);
    if (reader.session().id() != "chapter02" || !reader.draw(device) || !readFrame(device, pixels) ||
        (pixels[100 * Width + 100] & 0xFFFFFF) == 0)
        return "first fight directly renders the story again";
    reader.close();
    return nullptr;
}

const char* checkTransition(IDirect3DDevice9* device, const std::filesystem::path& folder) {
    using namespace vn_ingame;
    Overlay overlay;
    std::vector<DWORD> pixels;
    constexpr size_t sample = 390 * Width + 500;
    constexpr size_t panel = 100 * Width + 200;
    const auto capture = [&] { return overlay.draw(device) && readFrame(device, pixels); };
    if (!overlay.open(folder / L"transition", {}, 0)) return "open stacked layout fixture";
    overlay.update(1);
    if (!capture() || (pixels[panel] & 0xFFFFFF) != 0x6A2D80) return "draw supplied dialogue texture";
    overlay.update(2, Action::Next);
    if (!capture() || (pixels[sample] & 0xFFFFFF) != 0x346344) return "fade starts on the outgoing image";
    overlay.update(502);
    if (!capture() || abs(static_cast<int>((pixels[sample] >> 16) & 0xFF) - 100) > 2)
        return "fade composites both backgrounds halfway through";
    overlay.update(1002);
    if (!capture() || (pixels[sample] & 0xFFFFFF) != 0x948B20) return "fade completes on the incoming image";
    overlay.close();
    return nullptr;
}

const char* checkPrologue(IDirect3DDevice9* device, const std::filesystem::path& folder) {
    using namespace vn_ingame;
    const auto pilot = folder / L"pilot";
    Session invalid;
    if (invalid.open(folder / L"invalid-prologue", {}, "first_battle"))
        return "reject opening with missing portrait";

    Overlay reader;
    std::vector<DWORD> pixels;
    const auto sample = [&](unsigned x, unsigned y, DWORD color) {
        return reader.draw(device) && readFrame(device, pixels) && (pixels[y * Width + x] & 0xFFFFFF) == color;
    };
    if (!reader.open(pilot, {}, 0, false, "first_battle")) return "open prologue before first fight";
    reader.update(1);
    if (reader.session().id() != "opening_a" || reader.session().page().text != L"Opening." ||
        !reader.musicPlaying() || reader.takeBattleRequest() || !sample(60, 90, 0xDA3725) ||
        !sample(500, 390, 0x346344))
        return "opening uses its script, portrait, background and BGM";
    reader.update(2, Action::Next);
    if (reader.session().id() != "opening_cut" || !sample(60, 90, 0xDA3725) ||
        !sample(800, 120, 0x346344))
        return "timed cut hides the dialogue window and retains its portrait";
    reader.update(1001, Action::Next);
    if (reader.session().id() != "opening_cut" || reader.takeBattleRequest())
        return "timed cut does not skip ahead on confirm";
    reader.update(1002);
    if (reader.session().id() != "opening_hide" || !sample(60, 90, 0x948B20) ||
        sample(800, 120, 0x948B20))
        return "timed cut can hide the portrait independently of the dialogue";
    reader.update(1036);
    reader.update(1037);
    if (reader.session().id() != "opening_b" || reader.session().page().text != L"Last line." ||
        !reader.musicPlaying() || reader.takeBattleRequest() || !sample(60, 90, 0x2052E0) ||
        !sample(500, 390, 0x948B20))
        return "opening switches expression and background before advancing";
    reader.update(1038, Action::Next);
    if (reader.session().id() != "first_battle" || !reader.takeBattleRequest() ||
        reader.takeBattleRequest() || reader.musicPlaying())
        return "last opening page enters first battle directly and hands off audio";
    reader.resumeBattle(BattleResult::Win, 1039);
    if (reader.session().id() != "chapter02") return "first battle returns from the attached opening";
    reader.close();
    return nullptr;
}

static const char* checkTatariGameOver(IDirect3DDevice9* device, vn_ingame::Overlay& overlay, ULONGLONG& now,
                                      unsigned side) {
    using namespace vn_ingame;
    const auto& story = overlay.session();
    const auto walk = [&](const char* destination, bool capture) {
        for (unsigned count = 0; count < 180 && story.id() != destination; ++count) {
            const auto& page = story.page();
            if (page.sceneFrames) {
                now += (page.sceneFrames * 1000 + 59) / 60;
                overlay.update(now);
            } else {
                if (page.gameOver || page.text.empty() || !page.battleResults.empty()) return false;
                overlay.update(++now, Action::Next);
                if (capture && !overlay.draw(device)) return false;
                overlay.update(++now, Action::Next);
            }
        }
        return story.id() == destination;
    };
    if (!walk("mb09A_battle_nanaya", true)) return "walk the original Tatari chapter to its fight";
    const auto preset = story.resolvedBattlePreset();
    if (!preset || preset->player != 7 || preset->opponent != 15 || preset->stage != 10 || preset->music != 10 ||
        !overlay.takeBattleRequest()) return "dispatch the source Tatari matchup";
    const auto result = [&](bool loss) {
        BattleHandoff host;
        host.begin(side);
        host.recordResult(side ^ static_cast<unsigned>(loss));
        overlay.resumeBattle(*host.observe(25, 0xFF), ++now);
    };
    result(true);
    if (story.id() != "mb09A_G_2" || overlay.gameOverOpen() || !walk("mb09A_G_90", true) ||
        !overlay.gameOverOpen() || overlay.saveScreenOpen()) return "show the death scene before GAME OVER";
    std::vector<DWORD> titleSelected, loadSelected;
    if (!overlay.draw(device) || !readFrame(device, titleSelected)) return "render GAME OVER";
    overlay.updatePad(++now, PadInput::Right);
    if (!overlay.draw(device) || !readFrame(device, loadSelected) || titleSelected == loadSelected)
        return "render the GAME OVER action selection";
    overlay.updatePad(++now, PadInput::Confirm);
    if (!overlay.saveScreenOpen() || !overlay.draw(device)) return "open load from GAME OVER";
    overlay.updatePad(++now, PadInput::Back);
    if (overlay.saveScreenOpen() || !overlay.gameOverOpen()) return "cancel load back to GAME OVER";
    overlay.updatePad(++now, PadInput::Confirm);
    overlay.updatePad(++now, PadInput::Confirm);
    if (overlay.gameOverOpen() || overlay.saveScreenOpen() || story.id() != "mb09A_battle_nanaya" ||
        overlay.takeBattleRequest()) return "load the automatic pre-fight slot without auto-starting";
    overlay.update(++now, Action::Next);
    if (!overlay.takeBattleRequest()) return "relaunch only after confirming the loaded checkpoint";
    result(true);
    if (!walk("mb09A_G_90", false) || !overlay.gameOverOpen()) return "re-enter GAME OVER after a second loss";
    overlay.updatePad(++now, PadInput::Confirm);
    if (overlay.gameOverOpen() || !overlay.navigationOpen() || story.id() != "mb00_2" ||
        overlay.saveScreenOpen() || !overlay.draw(device)) return "return to the VN title from GAME OVER";
    overlay.updatePad(++now, PadInput::Right);
    overlay.updatePad(++now, PadInput::Confirm);
    overlay.updatePad(++now, PadInput::Confirm);
    if (story.id() != "mb09A_battle_nanaya" || overlay.navigationOpen()) return "keep the save on return to title";
    overlay.update(++now, Action::Next);
    if (!overlay.takeBattleRequest()) return "launch the restored Tatari fight from the title";
    result(false);
    if (story.id() != "mb14A_1_3" || !walk("mb14A_1_143", true)) return "enter the source victory chapter instead";
    printf("PASS: P%u Tatari win and loss, GAME OVER, load/cancel, restore, and return to title\n", side + 1);
    if (!story.linear()) return nullptr; // Allow checking the earlier profile that ends at the opening of 14A.
    if (story.page("mb14A_1_73").speaker != L"远野志贵" || story.page("mb14A_1_81").speaker != L"TATARI" ||
        story.page("mb09A_G_62").speaker != L"TATARI") return "distinguish Tatari from Shiki on shared portraits";
    if (!walk("mb14A_1_224", true)) return "walk to the final battle choice";
    overlay.update(++now, Action::Next);
    overlay.update(++now, side == 0 ? Action::Choice1 : Action::Choice2);
    if (!walk("mb14A_1_battle_nero", false) || !overlay.takeBattleRequest())
        return "launch the final fight";
    const auto finalBattle = story.resolvedBattlePreset();
    if (!finalBattle || finalBattle->player != (side == 0 ? 7u : 0u) || finalBattle->opponent != 10 ||
        finalBattle->stage != 11 || finalBattle->music != 11) return "dispatch the exact 14A matchup";
    result(true);
    if (story.id() != "mb14A_1_G_1" || !walk("mb14A_1_G_80", true) || !overlay.gameOverOpen())
        return "reach GAME OVER after the 14A death route";
    overlay.update(++now, Action::Load);
    overlay.updatePad(++now, PadInput::Confirm);
    if (story.id() != "mb14A_1_battle_nero" || overlay.takeBattleRequest()) return "read the final fight checkpoint";
    overlay.update(++now, Action::Next);
    if (!overlay.takeBattleRequest()) return "confirm replay of the last battle";
    result(false);
    if (story.id() != "mb14A_2_4" || !walk("mb14A_2_297", true) || !story.page().credits)
        return "play the victory epilogue into the Re-ACT credits";
    std::vector<DWORD> firstCredits, scrollingCredits;
    if (!overlay.draw(device) || !readFrame(device, firstCredits)) return "draw the start of the credits";
    now += 5000;
    overlay.update(now);
    if (!overlay.draw(device) || !readFrame(device, scrollingCredits) || firstCredits == scrollingCredits)
        return "draw moving staff credits";
    if (side == 0) {
        overlay.updatePad(++now, PadInput::Confirm);
        now += 1000;
    } else {
        now += 115000;
    }
    overlay.update(now);
    if (!overlay.navigationOpen() || story.id() != "mb00_2" || !overlay.draw(device)) return "return to the title after credits";
    printf("PASS: P%u 14A character choice, victory credits and death route\n", side + 1);
    return nullptr;
}

static const char* checkRouteCBattle(vn_ingame::Session decision, unsigned side) {
    using namespace vn_ingame;
    struct Encounter {
        const char* choice;
        const char* battle;
        unsigned count, actors[3], opponent, stage, wins;
        const char* victory;
        const char* defeat;
        const char* ending;
    };
    constexpr Encounter encounters[] = {
        {"mb08A_2_battle_nero", "mb08A_2_battle_nero", 1, {7, 0, 0}, 10, 11, 0,
         "mb13A_1_2", "mb08A_2_G_2", "mb08A_2_G_91"},
        {"mb08A_3_battle_nero", "mb08A_3_battle_nero", 1, {7, 0, 0}, 10, 11, 0,
         "mb13A_1_2", "mb08A_3_G_2", "mb08A_3_G_91"},
        {"mb08B_738", "mb08B_battle_nero", 3, {7, 0, 3}, 10, 10, 0,
         "mb13B_1_2", "mb08B_G_1", "mb08B_G_77"},
        {"mb09B_680", "mb09B_battle_nanaya", 2, {7, 0, 0}, 15, 4, 0,
         "mb14B_1_4", "mb09B_G_2", "mb09B_G_90"},
        {"mb10_1_819", "mb10_1_battle_ciel", 2, {0, 3, 0}, 2, 9, 3,
         "mb10_2_3", "mb10_1_G_1", "mb10_1_G_110"},
        {"mb10_2_battle_kohaku", "mb10_2_battle_kohaku", 1, {7, 0, 0}, 6, 5, 2,
         "mb10_3_3", "mb10_2_G_3", "mb10_2_G_126"},
        {"mb10_3_353", "mb10_3_battle_mech", 3, {7, 13, 0}, 14, 2, 2,
         "mb15_1_3", "mb10_3_G_2", "mb10_3_G_125"},
        {"mb12_1_2161", "mb12_1_battle_warc", 2, {7, 0, 0}, 12, 13, 0,
         "mb12_2_3", "mb12_1_G_2", "mb12_1_G_97"},
        {"mb13A_1_913", "mb13A_1_battle_warc", 2, {7, 0, 0}, 12, 13, 2,
         "mb13A_2_2", "mb13A_1_G_2", "mb13A_1_G_97"},
        {"mb13A_2_battle_sion", "mb13A_2_battle_sion", 1, {7, 0, 0}, 11, 6, 0,
         "mb13A_3_2", "mb13A_2_G_1", "mb13A_2_G_103"},
        {"mb13B_1_battle_sion", "mb13B_1_battle_sion", 1, {7, 0, 0}, 11, 1, 0,
         "mb13B_2_2", "mb13B_1_G_1", "mb13B_1_G_93"},
        {"mb14B_1_420", "mb14B_1_battle_akiha", 2, {7, 0, 0}, 13, 4, 0,
         "mb14B_2_4", "mb14B_1_G_1", "mb14B_1_G_107"},
        {"mb15_1_battle_gakiha", "mb15_1_battle_gakiha", 1, {7, 0, 0}, 16, 14, 0,
         "mb15_2_3", "mb15_1_G_1", "mb15_1_G_137"},
        {"mb15_3_battle_miyako", "mb15_3_battle_miyako", 1, {7, 0, 0}, 8, 15, 0,
         "mb15_4_3", "mb15_3_G_1", "mb15_3_G_108"},
    };
    const auto known = [&](const auto& encounter) { return decision.id() == encounter.choice; };
    const auto found = std::find_if(std::begin(encounters), std::end(encounters), known);
    if (found == std::end(encounters)) return "reach the original late chapter's battle or choice";
    const auto& request = *found;
    for (unsigned i = 0; i < request.count; ++i) {
        auto route = decision;
        if (request.count > 1 && !route.choose(i)) return "select a late-chapter fighter";
        while (route.id() != request.battle && route.advance()) {}
        const auto preset = route.resolvedBattlePreset();
        if (!preset || route.id() != request.battle || preset->player != request.actors[i] ||
            preset->opponent != request.opponent || preset->stage != request.stage || preset->music != request.stage ||
            preset->roundsToWin != request.wins || preset->permanentMaxPorts(side) != (request.wins ? (1u << (side ^ 1)) : 0))
            return "dispatch the original late-chapter matchup and special rules";
        if (!route.battleResult(BattleResult::Interrupted) ||
            !route.advance() || route.id() != request.battle ||
            !route.resolvedBattlePreset() || route.resolvedBattlePreset()->player != request.actors[i])
            return "preserve the late-chapter fighter on replay";
        auto success = route;
        BattleHandoff native;
        native.begin(side);
        native.recordResult(side);
        if (!success.battleResult(*native.observe(25, 0xFF)) || success.id() != request.victory)
            return "follow the original victory route";
        native.begin(side);
        native.recordResult(side ^ 1);
        if (!route.battleResult(*native.observe(25, 0xFF)) || route.id() != request.defeat)
            return "follow the original defeat route";
        while (route.advance()) {}
        if (route.id() != request.ending || !route.page().gameOver)
            return "play the original late-chapter death scene before GAME OVER";
        if (i == 0 && (success.id() == "mb10_2_3" || success.id() == "mb10_3_3" ||
                       success.id() == "mb13A_1_2" || success.id() == "mb13A_2_2" || success.id() == "mb13B_1_2" ||
                       success.id() == "mb14B_1_4" || success.id() == "mb15_1_3")) {
            while (success.advance()) {}
            if (const char* error = checkRouteCBattle(std::move(success), side)) return error;
            continue;
        }
        const char* credits = success.id() == "mb12_2_3" ? "mb12_2_373" :
                              success.id() == "mb13A_3_2" ? "mb13A_3_619" :
                              success.id() == "mb13B_2_2" ? "mb13B_2_296" :
                              success.id() == "mb14B_2_4" ? "mb14B_2_462" :
                              success.id() == "mb15_2_3" ? "mb15_2_389" :
                              success.id() == "mb15_4_3" ? "mb15_4_396" : nullptr;
        if (credits) {
            while (success.advance()) {}
            if (success.id() != credits || !success.page().credits)
                return "play the original late-chapter victory ending into credits";
        }
    }
    printf("PASS: P%u %s, %u fighter presets, wins, defeat scene and replay\n",
           side + 1, request.battle, request.count);
    return nullptr;
}

static const char* checkNeroRematch(vn_ingame::Session story, unsigned side) {
    using namespace vn_ingame;
    while (story.advance()) {}
    const auto fight = story.resolvedBattlePreset();
    if (story.id() != "mb08A_1_battle_nero" || !fight || fight->player != 0 ||
        fight->opponent != 10 || fight->stage != 11 || fight->music != 91)
        return "reach Sion's original confrontation with Nero";
    auto retried = story;
    if (!retried.battleResult(BattleResult::Interrupted) || !retried.advance() || retried.id() != story.id())
        return "retry the opening Nero fight";
    for (const unsigned loss : {0u, 1u}) {
        auto branch = retried;
        BattleHandoff native;
        native.begin(side);
        native.recordResult(side ^ loss);
        if (!branch.battleResult(*native.observe(25, 0xFF)) || branch.id() != (loss ? "mb08A_3_3" : "mb08A_2_3"))
            return "preserve both original branches before Shiki's rematch";
        while (branch.advance()) {}
        if (const char* error = checkRouteCBattle(std::move(branch), side)) return error;
    }
    printf("PASS: P%u both Nero rematch branches and the 13A ending\n", side + 1);
    return nullptr;
}

static const char* checkMiyakoUnlock(const std::filesystem::path& profile, const std::filesystem::path& saves,
                                    unsigned long long identity) {
    using namespace vn_ingame;
    Session route;
    if (!route.open(profile, saves, "first_battle")) return "open a separate route unlock profile";
    const auto reach = [&](const char* node) {
        while (route.id() != node && route.advance()) {}
        return route.id() == node;
    };
    if (!reach("first_battle") || !route.battleResult(BattleResult::Loss) ||
        !reach("mb03_battle_akiha") || !route.battleResult(BattleResult::Win) ||
        !reach("mb06_877") || !route.choose(0) || !reach("mb06_battle_maids") || !route.battleResult(BattleResult::Win) ||
        !reach("mb10_1_819") || !route.choose(0) || !reach("mb10_1_battle_ciel") || !route.battleResult(BattleResult::Win) ||
        !reach("mb10_2_battle_kohaku") || !route.battleResult(BattleResult::Win) ||
        !reach("mb10_3_353") || !route.choose(0) || !reach("mb10_3_battle_mech") || !route.battleResult(BattleResult::Win) ||
        !reach("mb15_1_battle_gakiha") || !route.save(1)) return "create a save before G-Akiha's battle";
    if (!route.battleResult(BattleResult::Win) || !reach("mb15_2_389") || !route.page().credits)
        return "play the ordinary ending before the prerequisite is met";
    const auto history = saves / (std::to_wstring(identity) + L"-endings.log");
    {
        std::ifstream log(history, std::ios::binary);
        std::string node;
        if (!std::getline(log, node) || node != "mb15_2_389") return "persist the ordinary ending";
    }
    // Fixture reproduces the stored 11_4 ending after clearing its separate route.
    {
        std::ofstream log(history, std::ios::binary | std::ios::app);
        log << "mb11_4_818\n";
        if (!log) return "seed the source prerequisite for the other ending";
    }
    for (const unsigned side : {0u, 1u}) {
        if (!route.open(profile, saves, "first_battle") || !route.load(1)) return "reload the unlocked battle save";
        BattleHandoff native;
        native.begin(side);
        native.recordResult(side ^ 1);
        auto defeat = route;
        if (!defeat.battleResult(*native.observe(25, 0xFF)) || defeat.id() != "mb15_1_G_1")
            return "keep G-Akiha defeat after unlocking Miyako";
        native.begin(side);
        native.recordResult(side);
        if (!route.battleResult(*native.observe(25, 0xFF)) || route.id() != "mb15_3_3" ||
            !route.save(2) || !route.load(2) || !reach("mb15_3_battle_miyako"))
            return "take the unlocked win branch and reload a save through its edge";
        if (const char* error = checkRouteCBattle(route, side)) return error;
    }
    puts("PASS: G-Akiha's route reads persistent endings and unlocks Miyako for P1 and P2");
    return nullptr;
}

static bool readEndingList(IDirect3DDevice9* device, const std::filesystem::path& profile,
                           const std::filesystem::path& saves, bool cleared, std::vector<DWORD>& frame) {
    using namespace vn_ingame;
    Overlay title;
    ULONGLONG now = 1;
    if (!title.open(profile, saves, now, true, "first_battle", true)) return false;
    const auto& session = title.session();
    const auto& titles = session.endingTitles();
    if (titles.size() != 8 || titles.front().node != "mb11_4_818" || titles.back().node != "mb15_4_396" ||
        session.clearedEnding(titles.front().node) != cleared) return false;
    title.updatePad(++now, PadInput::Left);
    std::vector<DWORD> menu, back;
    if (!title.draw(device) || !readFrame(device, menu)) return false;
    title.updatePad(++now, PadInput::Confirm);
    if (!title.draw(device) || !readFrame(device, frame) || frame == menu ||
        title.updatePad(++now, PadInput::Back) || !title.draw(device) || !readFrame(device, back))
        return false;
    const bool returned = menu == back && title.navigationOpen() && session.id() == "mb00_2";
    title.close();
    return returned;
}

static const char* checkTrueEnding(IDirect3DDevice9* device, const std::filesystem::path& profile,
                                  const std::filesystem::path& saves, vn_ingame::Session opening) {
    using namespace vn_ingame;
    const auto reach = [](Session& scene, const char* node) {
        while (scene.id() != node && scene.advance()) {}
        return scene.id() == node;
    };
    struct Match {
        const char* choice;
        const char* battle;
        const char* good;
        const char* bad;
        const char* gameOver;
        unsigned opponent, stage, rounds;
    };
    constexpr Match fights[] = {
        {nullptr, "mb11_1_battle_sion", "mb11_2_3", "mb11_1_G_2", "mb11_1_G_92", 11, 6, 2},
        {"mb11_2_750", "mb11_2_battle_warc", "mb11_3_3", "mb11_2_G_2", "mb11_2_G_97", 12, 13, 0},
        {"mb11_3_508", "mb11_3_battle_tatari", "mb11_4_3", "mb11_3_G_2", "mb11_3_G_73", 9, 7, 0},
    };
    for (unsigned side : {0u, 1u}) {
        for (unsigned middle : {0u, 1u}) {
            for (unsigned last : {0u, 1u}) {
                auto route = opening;
                const unsigned variants[] = {0, middle, last};
                for (size_t index = 0; index < std::size(fights); ++index) {
                    const auto& fight = fights[index];
                    const auto choice = variants[index];
                    if (fight.choice && (!reach(route, fight.choice) || !route.choose(choice)))
                        return "reach the original choice for the hidden route";
                    if (!reach(route, fight.battle)) return "reach the next hidden-route fight";
                    const auto preset = route.resolvedBattlePreset();
                    if (!preset || preset->player != (choice ? 0u : 7u) || preset->opponent != fight.opponent ||
                        preset->stage != fight.stage || preset->music != fight.stage || preset->roundsToWin != fight.rounds ||
                        preset->permanentMaxPorts(side) != (fight.rounds ? 1u << (side ^ 1) : 0))
                        return "select the original hidden-route opponents and rules";
                    auto death = route;
                    BattleHandoff native;
                    native.begin(side);
                    native.recordResult(side ^ 1);
                    if (!death.battleResult(*native.observe(25, 0xFF)) || death.id() != fight.bad ||
                        !reach(death, fight.gameOver) || !death.page().gameOver)
                        return "play each original hidden-route death to GAME OVER";
                    native.begin(side);
                    native.recordResult(side);
                    if (!route.battleResult(*native.observe(25, 0xFF)) || route.id() != fight.good)
                        return "continue from each hidden-route victory";
                }
                if (!reach(route, "mb11_4_818") || !route.page().credits || !route.save(2))
                    return "reach and save the true ending through the original fights";
                if (route.creditsArt() || route.page().credits->glow.empty() ||
                    route.page().music.stem() != L"mb96")
                    return "use the main story credits with either final fighter";
                if (side != middle) continue;
                Overlay playback;
                ULONGLONG now = 1;
                if (!playback.open(profile, saves, now, true, "first_battle", true))
                    return "open a saved ending in the D3D9 player";
                playback.update(++now, Action::Load);
                playback.updatePad(++now, PadInput::Right);
                playback.updatePad(++now, PadInput::Down);
                playback.updatePad(++now, PadInput::Confirm);
                if (playback.session().id() != route.id() || playback.session().creditsArt())
                    return "restore the story ending without an arcade illustration";
                now += 5000;
                playback.update(now);
                if (!playback.draw(device)) return "draw the main story roll";
                playback.updatePad(++now, PadInput::Confirm);
                playback.update(now + 1000);
                if (!playback.navigationOpen() || playback.session().id() != "mb00_2")
                    return "return to the title from the true ending";
                playback.close();
            }
        }
    }
    puts("PASS: three hidden-route fights, both selectable fighters, three death scripts and the shared main story ED");
    return nullptr;
}

static const char* checkParkEndingUnlock(IDirect3DDevice9* device, const std::filesystem::path& profile,
                                        const std::filesystem::path& saves,
                                        unsigned long long identity) {
    using namespace vn_ingame;
    Session route;
    if (!route.open(profile, saves, "first_battle")) return "open the park unlock profile";
    const auto reach = [&](const char* node) {
        while (route.id() != node && route.advance()) {}
        return route.id() == node;
    };
    if (!reach("first_battle") || !route.battleResult(BattleResult::Win) ||
        !reach("mb02_1840") || !route.choose(0) || !reach("mb02_battle_ciel") ||
        !route.battleResult(BattleResult::Win) || !reach("mb04_battle_arc") ||
        !route.battleResult(BattleResult::Win) || !reach("mb07A_battle_nero") || !route.save(1))
        return "save before the original 07A unlock match";
    if (!route.battleResult(BattleResult::Win) || !reach("mb12_1_2161") || !route.choose(0) ||
        !reach("mb12_1_battle_warc") || !route.battleResult(BattleResult::Win) ||
        !reach("mb12_2_373") || !route.page().credits)
        return "finish the ordinary ending with a clean history";
    const auto history = saves / (std::to_wstring(identity) + L"-endings.log");
    std::vector<DWORD> lockedList;
    if (!route.endingTitles().empty() && !readEndingList(device, profile, saves, false, lockedList))
        return "open and return from the original eight endings list on a fresh profile";
    constexpr const char* prerequisites[] = {
        "mb12_2_373", "mb13A_3_619", "mb13B_2_296", "mb14A_2_297", "mb14B_2_462", "mb15_2_389",
    };
    {
        std::ifstream log(history, std::ios::binary);
        std::string node;
        if (!std::getline(log, node) || node != prerequisites[0]) return "persist route 12 when entering its ED";
    }
    for (size_t missing = 0; missing <= std::size(prerequisites); ++missing) {
        {
            std::ofstream log(history, std::ios::binary | std::ios::trunc);
            for (size_t index = 0; index < std::size(prerequisites); ++index)
                if (index != missing) log << prerequisites[index] << '\n';
            log << "mb15_4_396\n";
            if (!log) return "create the original completion flag combinations";
        }
        const bool unlocked = missing == std::size(prerequisites);
        for (unsigned side : {0u, 1u}) {
            if (!route.open(profile, saves, "first_battle") || !route.load(1)) return "restore the 07A battle save";
            for (unsigned loss : {0u, 1u}) {
                auto result = route;
                BattleHandoff native;
                native.begin(side);
                native.recordResult(side ^ loss);
                const auto outcome = native.observe(25, 0xFF);
                if (!outcome || !result.battleResult(*outcome) ||
                    result.id() != (unlocked && !loss ? "mb11_1_3" : "mb12_1_3"))
                    return "require all six endings and a 07A win to unlock 11_1";
            }
        }
    }
    puts("PASS: each of the six original clear flags gates 11_1, across reopen, load, P1 and P2");
    if (!route.page("mb07A_battle_nero").battleUnlock) return "read the unlocked route";
    if (!route.battleResult(BattleResult::Win) || route.id() != "mb11_1_3") return "open the unlocked route";
    if (!reach("mb11_1_battle_sion")) return nullptr; // Earlier installed profile ended at the chapter card.
    if (const char* error = checkTrueEnding(device, profile, saves, route)) return error;
    std::ifstream record(history, std::ios::binary);
    std::string ending;
    while (std::getline(record, ending) && ending != "mb11_4_818") {}
    if (ending != "mb11_4_818") return "record the naturally reached true ending in persistent storage";
    std::vector<DWORD> clearedList;
    if (!lockedList.empty()) {
        if (!readEndingList(device, profile, saves, true, clearedList) || clearedList == lockedList)
            return "reopen the ending list with the persisted true ending";
        puts("PASS: ending list opens, reads persisted clear flags, and returns to the story title");
    }
    return nullptr;
}

static const char* checkAkihaContinuation(vn_ingame::Session decision, unsigned side, bool backAlley) {
    using namespace vn_ingame;
    const std::string choice = backAlley ? "mb05B_1193" : "mb06_877";
    const std::string battle = backAlley ? "mb05B_battle_ciel" : "mb06_battle_maids";
    const std::string retry = backAlley ? "mb05B_battle_retry" : "mb06_battle_retry";
    const unsigned stage = backAlley ? 8 : 2;
    unsigned lines = 0;
    while (decision.id() != choice && decision.linear()) {
        if (!decision.page().text.empty()) ++lines;
        decision.advance();
    }
    const unsigned actors[] = {7, 0, 3};
    const unsigned count = backAlley ? 3 : 2;
    if (decision.id() != choice || decision.page().choices.size() != count ||
        lines != (backAlley ? 131u : 101u)) return "reach the full source chapter's fighter choice";
    for (unsigned option = 0; option < count; ++option) {
        auto route = decision;
        if (!route.choose(option)) return "choose an original fighter";
        while (route.id() != battle && route.advance()) {}
        const auto preset = route.resolvedBattlePreset();
        if (route.id() != battle || !preset || preset->player != actors[option] ||
            preset->opponent != (backAlley ? 2u : 4u) || preset->stage != stage || preset->music != stage ||
            preset->roundsToWin || preset->permanentMaxPorts(side)) return "apply the selected fighter and venue";
        std::uint32_t fighters[22]{}, nativeRoute[12]{};
        setArcadeBattleParameters(fighters, nativeRoute, side, *preset, 4);
        if (fighters[11 * side + 2] != actors[option] ||
            fighters[11 * (side ^ 1) + 2] != preset->opponent ||
            nativeRoute[7] != stage || nativeRoute[8] != stage) return "keep controller-relative actor placement";
        if (!route.battleResult(BattleResult::Interrupted) || route.id() != retry ||
            !route.advance() || route.id() != battle || route.resolvedBattlePreset()->player != actors[option])
            return "keep the chosen fighter on interruption";
        for (unsigned loss : {0u, 1u}) {
            auto resultRoute = route;
            BattleHandoff native;
            native.begin(side);
            native.recordResult(side ^ loss);
            const auto outcome = native.observe(25, 0xFF);
            const auto entry = backAlley ? (loss ? "mb09B_3" : "mb08B_3")
                                         : (loss ? "mb06_G_2" : "mb10_1_3");
            if (!outcome || !resultRoute.battleResult(*outcome)) return "dispatch the continuation result";
            if (resultRoute.id() != entry) {
                fprintf(stderr, "Unexpected source entry %s, expected %s\n", resultRoute.id().c_str(), entry);
                return "use the source continuation outcome";
            }
            unsigned resultLines = 0;
            while (resultRoute.page().battleResults.empty()) {
                if (!resultRoute.page().text.empty()) ++resultLines;
                if (!resultRoute.advance()) break;
            }
            const bool death = !backAlley && loss;
            if (resultRoute.page().gameOver != death || !resultLines || (death && resultLines != 8))
                return "replay the translated outcome and original death ending";
            if (option == 0 && !resultRoute.page().choices.empty())
                if (const char* error = checkRouteCBattle(std::move(resultRoute), side)) return error;
        }
    }
    printf("PASS: P%u chapter %s, all %u fighters, both outcomes and replay after interruption\n",
           side + 1, backAlley ? "05B" : "06", count);
    return nullptr;
}

static const char* checkAkihaBattle(IDirect3DDevice9* device, vn_ingame::Overlay& overlay, ULONGLONG& now,
                                   unsigned side) {
    using namespace vn_ingame;
    const auto& story = overlay.session();
    const auto preset = story.resolvedBattlePreset();
    if (!preset || preset->player != 7 || preset->opponent != 3 || preset->stage != 4 || preset->music != 4 ||
        preset->roundsToWin != 2 || preset->permanentMaxPorts(side) != (1u << (side ^ 1)) ||
        !overlay.takeBattleRequest() || overlay.takeBattleRequest()) return "dispatch the Akiha fight with Re-ACT rules";
    const auto checkpoint = story.checkpointInfo(Checkpoint::Battle);
    if (!checkpoint || checkpoint->thumbnail.size() != ThumbnailBytes) return "save before the Akiha fight";
    overlay.resumeBattle(BattleResult::Interrupted, ++now);
    if (story.id() != "mb03_battle_retry") return "return to the Akiha retry prompt";
    overlay.update(++now, Action::Next);
    overlay.update(++now, Action::Next);
    if (story.id() != "mb03_battle_akiha" || !overlay.takeBattleRequest()) return "retry the Akiha fight";
    for (unsigned loss : {0u, 1u}) {
        if (loss) {
            overlay.update(++now, Action::Load);
            overlay.updatePad(++now, PadInput::Confirm);
            if (story.id() != "mb03_battle_akiha" || overlay.takeBattleRequest()) return "load the Akiha checkpoint";
            const auto restored = story.resolvedBattlePreset();
            if (!restored || restored->roundsToWin != 2 || restored->permanentMaxPorts(side) != (1u << (side ^ 1)))
                return "restore the source battle rules";
            overlay.update(++now, Action::Next);
            if (!overlay.takeBattleRequest()) return "confirm replay of the Akiha fight";
        }
        BattleHandoff native;
        native.begin(side);
        native.recordResult(side ^ loss);
        overlay.resumeBattle(*native.observe(25, 0xFF), ++now);
        const auto entry = loss ? "mb05B_4" : "mb06_3";
        const auto last = loss ? "mb05B_334" : "mb06_190";
        if (story.id() != entry) return "use the original Akiha win and loss destinations";
        unsigned dialogueCount = 0;
        for (unsigned nodes = 0; nodes < 120; ++nodes) {
            const auto& page = story.page();
            if (!overlay.draw(device)) return "render the translated Akiha outcome";
            if (page.sceneFrames) {
                now += (page.sceneFrames * 1000 + 59) / 60;
                overlay.update(now);
            } else {
                if (page.text.empty() || !overlay.musicPlaying()) return "render the outcome text and original story music";
                ++dialogueCount;
                overlay.update(++now, Action::Next);
                if (story.id() != last) overlay.update(++now, Action::Next);
            }
            if (story.id() == last && (loss || dialogueCount == 20)) break;
        }
        if (story.id() != last || dialogueCount != (loss ? 47u : 20u) ||
            story.routeLabel() != (loss ? L"E · 出战的大小姐们" : L"F · 这下糟了") || overlay.gameOverOpen())
            return "finish the localized Akiha outcome scene with its new chapter title";
        printf("PASS: P%u Akiha %s -> %s (%u dialogue nodes)\n", side + 1,
               loss ? "loss" : "win", entry, dialogueCount);
        if (story.linear())
            if (const char* error = checkAkihaContinuation(story, side, loss != 0)) return error;
    }
    return nullptr;
}

static const char* checkCielBattle(IDirect3DDevice9* device, const std::filesystem::path& profile,
                                  const std::filesystem::path& saves, bool park, bool tatari, bool nero, bool parkEnding) {
    using namespace vn_ingame;
    Overlay overlay;
    ULONGLONG now = 1;
    Session firstChoice;
    if (!firstChoice.open(profile, saves, "first_battle") || !firstChoice.loadCheckpoint(Checkpoint::Choice) ||
        firstChoice.id() != "mb02_1840") return "seed the independent chapter 02 scenarios";
    const auto choiceSlot = firstChoice.checkpointInfo(Checkpoint::Choice);
    if (!choiceSlot) return "preserve the chapter 02 choice thumbnail";
    for (unsigned side : {0u, 1u}) {
        for (unsigned actor : {7u, 0u}) {
            for (unsigned loss : {0u, 1u}) {
                if (!firstChoice.checkpoint(Checkpoint::Choice, choiceSlot->thumbnail))
                    return "reset the test checkpoint after a separate route";
                if (!overlay.open(profile, saves, ++now, false, "first_battle", true))
                    return "open choice checkpoint from another session";
                overlay.update(++now, Action::Load);
                overlay.updatePad(++now, PadInput::Down);
                overlay.updatePad(++now, PadInput::Confirm);
                const auto& story = overlay.session();
                if (story.id() != "mb02_1840" || story.page().choices.size() != 2 ||
                    story.page().window != Window::Lower || overlay.takeBattleRequest())
                    return "restore the original lower-window decision";
                overlay.update(++now, Action::Next);
                std::vector<DWORD> defaultChoice, secondChoice;
                if (!overlay.draw(device) || !readFrame(device, defaultChoice)) return "draw the lower choice list";
                overlay.updatePad(++now, PadInput::Down);
                if (!overlay.draw(device) || !readFrame(device, secondChoice)) return "render the new selection";
                const auto lower = 490 * Width;
                if (!std::equal(defaultChoice.begin(), defaultChoice.begin() + 310 * Width, secondChoice.begin()) ||
                    std::equal(defaultChoice.begin() + lower, defaultChoice.begin() + 620 * Width,
                               secondChoice.begin() + lower)) return "choice highlight must stay in the lower panel";
                if (actor == 7) overlay.updatePad(++now, PadInput::Up);
                overlay.updatePad(++now, PadInput::Confirm);
                for (unsigned frames = 0; story.page().sceneFrames && frames < 8; ++frames) {
                    now += (story.page().sceneFrames * 1000 + 59) / 60;
                    overlay.update(now);
                }
                const auto encounter = story.resolvedBattlePreset();
                if (story.id() != "mb02_battle_ciel" || !encounter || encounter->player != actor ||
                    encounter->opponent != 2 || encounter->stage != 8 || encounter->music != 8 ||
                    !overlay.takeBattleRequest() || overlay.takeBattleRequest())
                    return "dispatch the selected fighter against Ciel at the host's venue";
                const auto checkpoint = story.checkpointInfo(Checkpoint::Battle);
                if (!checkpoint || checkpoint->thumbnail.size() != ThumbnailBytes) return "save before the Ciel fight";
                Session restored;
                if (!restored.open(profile, saves, "first_battle") || !restored.loadCheckpoint(Checkpoint::Battle) ||
                    restored.id() != story.id() || !restored.resolvedBattlePreset() ||
                    restored.resolvedBattlePreset()->player != actor) return "keep the chosen fighter on battle reload";
                if (actor == 0 && !loss) {
                    overlay.resumeBattle(BattleResult::Interrupted, ++now);
                    if (story.id() != "mb02_battle_retry") return "return only to the Ciel retry prompt";
                    overlay.update(++now, Action::Next);
                    overlay.update(++now, Action::Next);
                    if (!overlay.takeBattleRequest() || !story.resolvedBattlePreset() ||
                        story.resolvedBattlePreset()->player != actor) return "keep the chosen fighter on Ciel retry";
                }
                BattleHandoff native;
                native.begin(side);
                native.recordResult(side ^ loss);
                const auto result = native.observe(25, 0xFF);
                if (!result) return "dispatch the physical winner for the Ciel fight";
                overlay.resumeBattle(*result, ++now);
                const std::string entry = loss ? "mb05A_3" : "mb04_3";
                const std::string last = park ? (loss ? "mb05A_battle_arc" : "mb04_battle_arc")
                                              : (loss ? "mb05A_317" : "mb04_310");
                if (story.id() != entry) return "enter the chapter selected by the original route table";
                unsigned dialogues = 0;
                bool shakeSeen = false;
                for (unsigned nodes = 0; nodes < 400; ++nodes) {
                    const auto& page = story.page();
                    if (park && story.id() == last) break;
                    if (page.sceneFrames) {
                        if (!overlay.draw(device)) return "render a Ciel outcome scene";
                        if (page.shakeMode && !shakeSeen) {
                            std::vector<DWORD> first, shifted;
                            if (!readFrame(device, first)) return "read the first shake frame";
                            overlay.update(now + 17);
                            if (!overlay.draw(device) || !readFrame(device, shifted) || first == shifted)
                                return "render the second shake offset";
                            shakeSeen = true;
                        }
                        now += (page.sceneFrames * 1000 + 59) / 60;
                        overlay.update(now);
                    } else {
                        if (page.text.empty()) return "missing Ciel outcome dialogue";
                        overlay.update(++now, Action::Next);
                        if (!overlay.draw(device)) return "render the localized Ciel outcome";
                        ++dialogues;
                        if (story.id() == last) break;
                        overlay.update(++now, Action::Next);
                    }
                }
                if (story.id() != last || dialogues != (park ? (loss ? 266u : 249u) : 43u) || (park && !shakeSeen))
                    return "walk the complete localized route to the park encounter";
                printf("PASS: P%u fighter %u vs Ciel %s -> %s (%u dialogue nodes)\n",
                       side + 1, actor, loss ? "loss" : "win", last.c_str(), dialogues);
                if (park) {
                    const auto battle = story.resolvedBattlePreset();
                    const unsigned selectedActor = loss ? 7 : 0;
                    if (!battle || battle->player != selectedActor || battle->opponent != 1 ||
                        battle->stage != 8 || battle->music != 8 || !overlay.takeBattleRequest() ||
                        overlay.takeBattleRequest()) return "dispatch the correct fixed park matchup";
                    Session saved;
                    if (!saved.open(profile, saves, "first_battle") || !saved.loadCheckpoint(Checkpoint::Battle) ||
                        saved.id() != last) return "restore the future park battle checkpoint";
                    overlay.resumeBattle(BattleResult::Interrupted, ++now);
                    if (story.id() != (loss ? "mb05A_battle_retry" : "mb04_battle_retry"))
                        return "interrupt leads to this park matchup's retry";
                    overlay.update(++now, Action::Next);
                    overlay.update(++now, Action::Next);
                    if (story.id() != last || !overlay.takeBattleRequest()) return "retry the same park fight";
                    const bool parkLoss = actor == 0;
                    const char* parkEntry = loss ? (parkLoss ? "mb09A_4" : "mb08A_1_3")
                                                 : (parkLoss ? "mb07B_3" : "mb07A_2");
                    const char* end = loss ? (parkLoss ? "mb09A_179" : "mb08A_1_170")
                                           : (parkLoss ? "mb07B_175" : "mb07A_170");
                    native.begin(side);
                    native.recordResult(side ^ static_cast<unsigned>(parkLoss));
                    const auto parkResult = native.observe(25, 0xFF);
                    if (!parkResult) return "dispatch the physical winner for the park fight";
                    overlay.resumeBattle(*parkResult, ++now);
                    if (story.id() != parkEntry) return "enter the original park outcome chapter";
                    unsigned pages = 0;
                    for (unsigned nodes = 0; nodes < 100 && story.id() != end; ++nodes) {
                        const auto& page = story.page();
                        if (page.sceneFrames) {
                            now += (page.sceneFrames * 1000 + 59) / 60;
                            overlay.update(now);
                        } else {
                            if (page.text.empty()) return "render actual park outcome dialogue";
                            ++pages;
                            overlay.update(++now, Action::Next);
                            overlay.update(++now, Action::Next);
                        }
                        if (!overlay.draw(device)) return "render the localized park outcome";
                    }
                    const bool atTatariChapter = tatari && loss && parkLoss;
                    const bool atNeroChapter = nero && loss && !parkLoss;
                    if (pages < 10 || story.id() != end || story.linear() != (atTatariChapter || atNeroChapter || (parkEnding && !loss)))
                        return "walk the localized continuation of the park fight";
                    printf("PASS: P%u actor %u vs Arcueid %s -> %s\n",
                           side + 1, selectedActor, parkLoss ? "loss" : "win", end);
                    if (atTatariChapter)
                        if (const char* error = checkTatariGameOver(device, overlay, now, side)) return error;
                    if (atNeroChapter)
                        if (const char* error = checkNeroRematch(story, side)) return error;
                    if (parkEnding && !loss) {
                        auto route = story;
                        while (route.advance()) {}
                        const auto fight = route.resolvedBattlePreset();
                        if (route.id() != (parkLoss ? "mb07B_battle_nero" : "mb07A_battle_nero") ||
                            !fight || fight->player != 7 || fight->opponent != 10 || fight->stage != 8 || fight->music != 8)
                            return "use the original park Nero matchup and the MBAACC venue cue";
                        for (const auto neroResult : {BattleResult::Win, BattleResult::Loss}) {
                            // The independent unlock test exercises 07A wins with and without each flag.
                            if (!parkLoss && neroResult == BattleResult::Win) continue;
                            auto continuation = route;
                            if (!continuation.battleResult(neroResult) || continuation.id() != "mb12_1_3")
                                return "continue route 12 after either ordinary park Nero result";
                            if (!parkLoss || neroResult != BattleResult::Win) continue;
                            while (continuation.advance()) {}
                            if (const char* error = checkRouteCBattle(std::move(continuation), side)) return error;
                        }
                    }
                }
                overlay.close();
            }
        }
    }
    return nullptr;
}

static const char* checkLocalOpening(IDirect3DDevice9* device, const wchar_t* folder,
                                     const std::filesystem::path& saves) {
    using namespace vn_ingame;
    Overlay overlay;
    ULONGLONG now = 1;
    const std::filesystem::path profile(folder);
    auto base = loadStory(profile);
    if (base.start.empty()) return "load local battle profile";
    if (loadStory(profile / L"prologue").start.empty()) return "parse local opening timeline";
    if (!attachPrologue(base, profile, "first_battle")) return "attach local opening and media";
    const bool extended = base.pages.count("mb02_battle_ciel") != 0;
    if (extended && base.saveIdentity() != 12671324502345520061ULL)
        return "keep the exact installed Re-ACT save identity";
    if (!overlay.open(folder, saves, now, false, "first_battle", true) ||
        !overlay.navigationOpen() || overlay.musicPlaying()) return "open the story entry menu";
    overlay.updatePad(++now, PadInput::Down);
    overlay.updatePad(++now, PadInput::Right);
    overlay.updatePad(++now, PadInput::Confirm);
    if (!overlay.saveScreenOpen() || !overlay.draw(device)) return "open load directly from the entry menu";
    overlay.updatePad(++now, PadInput::Back);
    if (overlay.saveScreenOpen() || !overlay.navigationOpen()) return "cancel load back to the entry menu";
    overlay.updatePad(++now, PadInput::Up);
    overlay.updatePad(++now, PadInput::Left);
    overlay.updatePad(++now, PadInput::Confirm);
    if (overlay.navigationOpen() || overlay.session().id() != "mb00_2") return "start a new story from the entry menu";
    size_t dialogues = 0, scenes = 0, portraits = 0, musicStarts = 0;
    bool layerSeen = false, layerCleared = false, soundSeen = false;
    bool narrationSampled = false;
    bool pageTurnSampled = false, inactiveInkSampled = false, hintSampled = false;
    unsigned backgroundModes = 0, musicFades = 0;
    while (overlay.session().id() != "first_battle") {
        const auto& session = overlay.session();
        if (dialogues + scenes >= 1000) return "local opening does not reach the battle";
        const auto& page = session.page();
        const auto& scene = session.presentation();
        if (!scene.layer.empty()) layerSeen = true;
        if (layerSeen && scene.layer.empty()) layerCleared = true;
        if (!page.sound.empty()) {
            if (!overlay.soundPlaying()) return "play the local sound effect";
            soundSeen = true;
        }
        if (page.stopMusicWithFade) ++musicFades;
        for (const auto& portrait : page.panelPortraits)
            if (!portrait.empty()) ++portraits;
        if (!page.music.empty() && page.music.stem() != L"-") {
            if (!overlay.musicPlaying()) return "the local music did not start";
            ++musicStarts;
        }
        if (!overlay.draw(device)) return "render the local opening frame";
        if (session.reactLayout() && session.id() == "mb01_561") {
            std::vector<DWORD> pixels;
            if (!readFrame(device, pixels)) return "read the retained upper dialogue";
            for (unsigned y = 48; y < 92; ++y)
                for (unsigned x = 234; x < 420; ++x)
                    if ((pixels[y * Width + x] & 0xFFFFFF) == 0xB8C0D0) inactiveInkSampled = true;
        }
        if (session.reactLayout() && !narrationSampled && page.window == Window::Narration &&
            scene.panels[static_cast<size_t>(Window::Narration)].windowVisible &&
            !(scene.screenTint >> 24) && !scene.background.empty() && scene.layer.empty()) {
            Gdiplus::Bitmap source(scene.background.c_str());
            Gdiplus::Color expected;
            if (source.GetPixel(4 * source.GetWidth() / Width, 360 * source.GetHeight() / Height, &expected) == Gdiplus::Ok &&
                expected.GetRed() + expected.GetGreen() + expected.GetBlue() >= 120) {
                std::vector<DWORD> pixels;
                if (!readFrame(device, pixels)) return "read Re-ACT narration frame";
                const DWORD sample = pixels[360 * Width + 4];
                const auto close = [](int original, int observed) { return std::abs(observed - original / 2) <= 16; };
                if (!close(expected.GetRed(), (sample >> 16) & 255) ||
                    !close(expected.GetGreen(), (sample >> 8) & 255) ||
                    !close(expected.GetBlue(), sample & 255)) return "Re-ACT narration background dimmer";
                narrationSampled = true;
            }
        }
        if (page.sceneFrames) {
            ++scenes;
            if (page.backgroundFadeFrames) {
                backgroundModes |= 1u << page.backgroundFadeMode;
                overlay.update(now + page.backgroundFadeFrames * 1000 / 120);
                if (!overlay.draw(device)) return "render a local background transition";
            }
            now += (page.sceneFrames * 1000 + 59) / 60;
            overlay.update(now);
        } else {
            ++dialogues;
            ++now;
            overlay.update(now, Action::Next);
            if (overlay.letters() != page.text.size()) return "reveal the local text";
            if (session.reactLayout() && session.id() == "mb01_561") {
                std::vector<DWORD> normal, stillVisible, hidden;
                if (!overlay.draw(device) || !readFrame(device, normal)) return "read the default dialogue footer";
                now += 5500;
                overlay.update(now);
                if (!overlay.draw(device) || !readFrame(device, stillVisible)) return "read the persistent shortcut hint";
                overlay.update(++now, Action::Hint);
                if (!overlay.draw(device) || !readFrame(device, hidden)) return "read the footer after hiding the hint";
                const auto bottom = 677 * Width;
                hintSampled = std::equal(normal.begin() + bottom, normal.end(), stillVisible.begin() + bottom) &&
                              !std::equal(normal.begin() + bottom, normal.end(), hidden.begin() + bottom);
            }
            if (session.reactLayout() && session.id() == "mb01_555") {
                std::vector<DWORD> initial, frame;
                if (!overlay.draw(device) || !readFrame(device, initial)) return "read the page-turn frame";
                for (unsigned wait = 0; wait < 3 && !pageTurnSampled; ++wait) {
                    Sleep(125);
                    if (!overlay.draw(device) || !readFrame(device, frame)) return "read the animated page-turn frame";
                    pageTurnSampled = initial != frame;
                }
            }
            ++now;
            overlay.update(now, Action::Next);
        }
    }
    const auto& setup = overlay.session().page().battlePreset;
    const bool react = overlay.session().reactLayout();
    const bool fallback = std::filesystem::is_regular_file(profile / L"battle/bgm/bgmme03.ogg");
    if (!setup || setup->player != 7 || setup->opponent != 0 || setup->stage != 1 ||
        setup->music != (react && !fallback ? 1u : 3u) ||
        !overlay.takeBattleRequest()) return "hand off the local opening to the native first battle";
    std::vector<DWORD> lastScene, handoff, battleScene;
    if (!readFrame(device, lastScene) || !overlay.draw(device, false) || !readFrame(device, handoff) ||
        handoff != lastScene) return "hold the last story frame while queuing a battle";
    overlay.releaseTexture();
    if (!overlay.draw(device, false) || !readFrame(device, battleScene))
        return "rebuild a clean battle scene if the handoff texture is lost";
    if (dialogues != 254 || scenes != 95 || portraits != 40 || musicStarts != 8 ||
        backgroundModes != 7 || musicFades != 5 ||
        !layerSeen || !layerCleared || !soundSeen ||
        (react && !narrationSampled)) return "incomplete local route and media bindings";
    if (react && (!pageTurnSampled || !inactiveInkSampled || !hintSampled))
        return "Re-ACT page-turn, inactive dialogue, or persistent shortcut hint";
    const auto beforeBattle = overlay.session().checkpointInfo(Checkpoint::Battle);
    if (!beforeBattle || beforeBattle->thumbnail.size() != ThumbnailBytes) return "automatically save before native battle";
    if (react && beforeBattle->route != L"A · 邂逅与再来")
        return "display the localized opening route on the battle checkpoint";
    overlay.resumeBattle(BattleResult::Win, now + 1);
    if (overlay.session().id() != (react ? "mb02_2" : "chapter02")) return "return to chapter 02";
    if (react) {
        ++now;
        for (unsigned cut = 0; overlay.session().page().sceneFrames && cut < 30; ++cut) {
            now += (overlay.session().page().sceneFrames * 1000 + 59) / 60;
            overlay.update(now);
            if (!overlay.draw(device)) return "render the chapter 02 opening";
        }
        if (overlay.session().id() != "mb02_71" || !overlay.musicPlaying())
            return "source scene and music lead to the first chapter 02 line";
    }
    overlay.close();
    if (react) {
        if (!overlay.open(folder, saves, ++now, false, "first_battle", true) ||
            GetPrivateProfileIntW(L"Interface", L"ShowControls", 1, (saves / L"options.ini").c_str()) != 0)
            return "reopen with persisted hidden hints";
        overlay.updatePad(++now, PadInput::Right);
        overlay.updatePad(++now, PadInput::Confirm);
        overlay.updatePad(++now, PadInput::Confirm);
        if (overlay.navigationOpen() || overlay.session().id() != "first_battle" || overlay.takeBattleRequest())
            return "default to the battle checkpoint and wait for confirmation after load";
        std::vector<DWORD> hidden, shown;
        if (!overlay.draw(device) || !readFrame(device, hidden)) return "draw the restored hidden hint";
        const auto accent = 331 * Width + 300;
        if ((hidden[accent] & 0xFFFFFF) != 0xAF1C1C || hidden[accent] == battleScene[accent])
            return "display the battle confirmation only at the loaded checkpoint";
        overlay.update(++now, Action::Hint);
        if (!overlay.draw(device) || !readFrame(device, shown) ||
            std::equal(hidden.begin() + 677 * Width, hidden.end(), shown.begin() + 677 * Width))
            return "toggle the restored hint back on";
        overlay.update(++now, Action::Next);
        if (!overlay.takeBattleRequest()) return "confirm the restored battle";
        overlay.close();
        puts("PASS: entry menu, both automatic save types, restored battle confirmation, persistent controls");
        const bool akiha = base.pages.count("mb03_battle_akiha") != 0;
        Session firstBattleSave;
        if (akiha && (!firstBattleSave.open(profile, saves, "first_battle") ||
                      !firstBattleSave.loadCheckpoint(Checkpoint::Battle) || firstBattleSave.id() != "first_battle"))
            return "preserve the opening checkpoint";
        for (unsigned side : {0u, 1u}) {
            if (side && akiha && !firstBattleSave.checkpoint(Checkpoint::Battle, beforeBattle->thumbnail))
                return "restore the opening checkpoint for the second controller port";
            for (unsigned index = 0; index < 2; ++index) {
                if (!overlay.open(folder, saves, ++now, false, "first_battle", true))
                    return "open Re-ACT result route";
                overlay.update(++now, Action::Load);
                overlay.updatePad(++now, PadInput::Confirm);
                const auto& story = overlay.session();
                overlay.update(++now, Action::Next);
                if (story.id() != "first_battle" || !overlay.takeBattleRequest())
                    return "restore and request first battle";
                BattleHandoff native;
                if (index == 0) {
                    native.begin(side);
                    const auto interrupted = native.observe(25, 0xFF);
                    if (interrupted != BattleResult::Interrupted) return "read interrupted encounter result";
                    overlay.resumeBattle(*interrupted, ++now);
                    if (story.id() != "interrupted" || !overlay.draw(device))
                        return "render the interruption retry prompt";
                    overlay.update(++now, Action::Next);
                    overlay.update(++now, Action::Next);
                    if (story.id() != "first_battle" || !overlay.takeBattleRequest() || overlay.takeBattleRequest())
                        return "retry launches exactly one first battle";
                    printf("PASS: P%u interrupted first battle -> retry\n", side + 1);
                }
                native.begin(side);
                native.recordResult(side ^ index);
                const auto result = native.observe(25, 0xFF);
                if (!result) return "dispatch Re-ACT result";
                overlay.resumeBattle(*result, ++now);
                const std::string prefix = index == 0 ? "mb02_" : "mb03_";
                const auto entry = index == 0 ? "mb02_2" : "mb03_3";
                const auto first = index == 0 ? "mb02_71" : "mb03_68";
                const bool choiceExpected = index == 0 && extended;
                const bool akihaExpected = index == 1 && akiha;
                const auto last = index == 0 ? (extended ? "mb02_1840" : "mb02_1831") :
                    (akihaExpected ? "mb03_battle_akiha" : "mb03_2334");
                if (story.id() != entry) return "correct source chapter entry from the native winner";
                if (!story.save(1)) return "save the source result route";
                const auto slot = story.slotInfo(1);
                if (!slot || slot->route != (index == 0 ? L"B · 阿特拉斯之女" : L"C · 阿特拉斯的炼金术师"))
                    return "save identifies the actual result route";
                unsigned lines = 0, scenesAfterBattle = 0;
                bool hasPortrait = false, hasBackground = false, hasMusic = false;
                for (;;) {
                    if (akihaExpected && story.id() == last) break;
                    if (story.id().compare(0, prefix.size(), prefix) || lines + scenesAfterBattle > 1000)
                        return "Re-ACT result progression";
                    const auto& page = story.page();
                    if (page.sceneFrames) ++scenesAfterBattle;
                    else {
                        if (!lines && story.id() != first) return "first source dialogue in the outcome chapter";
                        if (page.text.empty()) return "missing result dialogue";
                        ++lines;
                    }
                    for (const auto& asset : {page.background, page.music, page.sound,
                         page.panelPortraits[0], page.panelPortraits[1], page.panelPortraits[2]})
                        if (!asset.empty() && asset.stem() != L"-" && !std::filesystem::is_regular_file(asset))
                            return "missing result scene asset";
                    for (const auto& portrait : page.panelPortraits)
                        hasPortrait = hasPortrait || !portrait.empty();
                    hasBackground = hasBackground || (!page.background.empty() && page.background.stem() != L"-");
                    if (!page.music.empty() && page.music.stem() != L"-") {
                        if (!overlay.musicPlaying()) return "start the local result music";
                        hasMusic = true;
                    }
                    if (!page.sceneFrames) overlay.update(++now, Action::Next);
                    if (!overlay.draw(device)) return "render the local result frame";
                    const auto before = story.id();
                    if (page.sceneFrames) {
                        now += (page.sceneFrames * 1000 + 59) / 60;
                        overlay.update(now);
                    } else overlay.update(++now, Action::Next);
                    if (story.id() == before) break;
                }
                if (lines != (index == 0 ? 276u + choiceExpected : 396u) || !scenesAfterBattle ||
                    !hasPortrait || !hasBackground || !hasMusic)
                    return "all packaged result dialogue and media";
                if (story.id() != last || story.page().next != (choiceExpected || akihaExpected ? "" : "-") ||
                    story.page().choices.size() != (choiceExpected ? 2u : 0u) ||
                    (!akihaExpected && overlay.takeBattleRequest())) return "expected installed boundary before the second encounter";
                if (choiceExpected) {
                    const auto choice = story.checkpointInfo(Checkpoint::Choice);
                    if (!choice || choice->thumbnail.size() != ThumbnailBytes) return "save before Ciel's opponent choice";
                }
                printf("P%u %s: rendered %u dialogue + %u timed scenes, stops at %s\n",
                       side + 1, index == 0 ? "win" : "loss", lines, scenesAfterBattle, story.id().c_str());
                if (akihaExpected)
                    if (const char* error = checkAkihaBattle(device, overlay, now, side)) return error;
                overlay.close();
            }
        }
        if (extended) {
            const bool park = base.pages.count("mb04_battle_arc") != 0;
            const bool tatari = base.pages.count("mb09A_G_90") != 0;
            const bool nero = base.pages.count("mb08A_1_battle_nero") != 0;
            const bool parkEnding = base.pages.count("mb12_2_373") != 0;
            if (const char* error = checkCielBattle(device, profile, saves, park, tatari, nero, parkEnding)) return error;
            if (parkEnding)
                if (const char* error = checkParkEndingUnlock(device, profile, saves / "park-unlocks", base.saveIdentity())) return error;
            if (base.pages.count("mb15_1_battle_gakiha"))
                if (const char* error = checkMiyakoUnlock(profile, saves / "unlocks", base.saveIdentity())) return error;
            if (base.pages.count("mb11_4_818")) puts("PASS: every original victory ending is connected");
            else if (tatari) puts(akiha ? "INCOMPLETE: later chapters remain beyond the installed continuation scenes"
                                   : "INCOMPLETE: later chapters and battle setup 03:2336");
            else if (park) puts("INCOMPLETE: 07A/07B/08A_1/09A after their opening scenes and battle setup 03:2336");
            else puts("INCOMPLETE: later dialogue in 04 and 05A, and battle setup 03:2336 are outside the installed timelines");
        } else puts("INCOMPLETE: source choice 02:1840 and battle setup 03:2336 are outside the installed timelines");
    }
    if (extended && base.pages.count("mb11_4_818")) {
        for (const auto* suffix : {"-read.log", "-endings.log"}) {
            std::ifstream log(saves / (std::to_string(base.saveIdentity()) + suffix), std::ios::binary);
            std::unordered_set<std::string> ids;
            std::string id;
            while (std::getline(log, id))
                if (!ids.insert(id).second) return "duplicate persisted ID across route sessions";
            if (!log.eof() || log.bad() || ids.empty()) return "missing route history";
            printf("PASS: %zu unique IDs in %s across route sessions\n", ids.size(), suffix);
        }
    }
    if (narrationSampled) puts("PASS: original Re-ACT narration dimmer sampled against the background");
    printf("PASS: local 00/01, %zu dialogue nodes and %zu timed scenes, %zu portrait changes, "
           "three background modes, %zu music starts, %u music fades, layer show/clear, "
           "sound, first battle request and route 02\n", dialogues, scenes, portraits, musicStarts, musicFades);
    return nullptr;
}

static const char* checkFailedOpen(const std::filesystem::path& assets) {
    const auto folder = assets / L"invalid-levels";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / L"story.tsv") << "start\tintro\npage\tintro\t-\t\tIntro\t\t\t\t\n";
    const auto levels = folder / L"audio-levels.json";
    std::ofstream(levels) << R"({"track.ogg":"bad level"})";
    vn_ingame::Overlay reader;
    if (reader.open(folder, {}, 0) || reader.active()) return "invalid audio levels left overlay open";
    std::ofstream(levels) << "{}";
    if (!reader.open(folder, {}, 1) || !reader.active()) return "reopen after invalid audio levels";
    reader.close();
    puts("PASS: malformed audio levels rejected and overlay reopened successfully");
    return nullptr;
}

// Replay from the actual entry point for every outgoing edge. The history of
// cleared endings survives restart, so unlocks must be earned in dependency order.
static const char* traverseVn(vn_ingame::Session& session, const vn_ingame::Story& graph,
                              const nlohmann::json& index, const std::string& code) {
    using namespace vn_ingame;
    struct Step { std::string source, target; size_t action; };
    using Path = std::vector<Step>;
    std::vector<Path> work(1), gated;
    std::unordered_set<std::string> seen, chapters;
    unsigned battles = 0, results = 0, choices = 0, options = 0, deaths = 0, endings = 0, unlocks = 0;
    while (!work.empty() || !gated.empty()) {
        if (work.empty()) {
            const auto ready = std::find_if(gated.begin(), gated.end(), [&](const auto& path) {
                const auto& gate = *session.page(path.back().source).battleUnlock;
                return std::all_of(gate.endings.begin(), gate.endings.end(),
                    [&](const auto& id) { return session.clearedEnding(id); });
            });
            if (ready == gated.end()) return "unreachable unlock prerequisites";
            work.push_back(std::move(*ready));
            gated.erase(ready);
            ++unlocks;
        }
        auto path = std::move(work.back());
        work.pop_back();
        session.restart();
        for (const auto& step : path) {
            while (session.linear())
                if (!session.advance() || session.trail().size() > graph.pages.size()) return "loop before branch";
            if (session.id() != step.source) return "branch source drift";
            const bool ok = session.page().choices.empty() ?
                session.battleResult(static_cast<BattleResult>(step.action)) : session.choose(step.action);
            if (!ok || session.id() != step.target) {
                fprintf(stderr, "%s index %zu expected %s got %s\n", step.source.c_str(), step.action,
                        step.target.c_str(), session.id().c_str());
                return "branch target drift";
            }
        }
        while (seen.insert(session.id()).second) {
            const auto& page = session.page();
            if (session.linear()) {
                if (!session.advance()) return "linear progression";
                continue;
            }
            const auto schedule = [&](const std::string& target, size_t action, bool locked = false) {
                auto branch = path;
                branch.push_back({session.id(), target, action});
                (locked ? gated : work).push_back(std::move(branch));
            };
            if (!page.battleResults.empty()) {
                if (!session.resolvedBattlePreset() || page.battleResults.size() != 3) return "battle preset";
                ++battles;
                // LIFO: test the locked win before a loss can earn its last prerequisite.
                for (size_t i = page.battleResults.size(); i-- > 0;) {
                    schedule(page.battleResults[i], i);
                    ++results;
                }
                if (page.battleUnlock) schedule(page.battleUnlock->victory, 0, true);
            } else if (!page.choices.empty()) {
                ++choices;
                for (size_t i = 0; i < page.choices.size(); ++i) {
                    if (page.choices[i].label.empty()) return "blank choice";
                    schedule(page.choices[i].next, i);
                    ++options;
                }
            } else if (page.credits && session.clearedEnding(session.id())) ++endings;
            else if (page.gameOver) ++deaths;
            else return "unexpected dead end";
            break;
        }
    }
    const auto reachable = seen.size();
    // local_opening.py installs the 08A_1_G death alias without an incoming
    // edge. Exercise its presentation independently, never invent a battle edge.
    Presentation alias;
    std::string node = "mb08A_1_G_2";
    while (node != "-") {
        if (node.compare(0, 10, "mb08A_1_G_") || !seen.insert(node).second) return "death alias topology";
        const auto& page = session.page(node);
        alias.apply(page);
        if (page.next == "-" && !page.gameOver) return "alias must terminate in game over";
        node = page.next;
    }
    for (auto it = index.begin(); it != index.end(); ++it) {
        if (!seen.count(it.key()) || session.page(it.key()).text.empty()) return "unverified source dialogue";
        chapters.insert(it.value().at("chapter").get<std::string>());
    }
    printf("%s: %zu chapters, %zu reachable nodes + %zu detached, %u battles/%u results, "
           "%u choices/%u options, %u unlocks, %u deaths + alias, %u endings\n", code.c_str(),
           chapters.size(), reachable, seen.size()-reachable, battles, results, choices, options, unlocks, deaths, endings);
    if (chapters.size() != 59 || index.size() != 4888 || seen.size() != graph.pages.size() ||
        reachable != 6728 || seen.size() != 6738 || battles != 29 || results != 87 ||
        choices != 13 || options != 29 || unlocks != 2 || deaths != 20 || endings != 8)
        return "VN coverage totals";
    return nullptr;
}

static bool checkJapaneseIndent() {
    using namespace Gdiplus;
    Bitmap bitmap(240,240,PixelFormat32bppARGB);
    Graphics canvas(&bitmap);
    Font font(L"Yu Gothic",27,FontStyleRegular,UnitPixel);
    if (font.GetLastStatus()!=Ok) return false;
    // Six 27-pixel cells per line, including each automatically inserted indent.
    for (const std::wstring prefix : {L"「",L"　",L"　　"}) {
        const bool hang = prefix.size()==1;
        const auto source = prefix + std::wstring((hang ? 16 : 18)-prefix.size(),L'あ');
        const auto expected = source.substr(0,6) + (hang ? L"\n　" : L"\n") +
            source.substr(6,hang ? 5 : 6) + (hang ? L"\n　" : L"\n") + source.substr(hang ? 11 : 12);
        const auto breaks = vn_ingame::protectedBreaks(source);
        for (size_t n=0; n<=source.size(); ++n) {
            const auto partial = vn_ingame::reflowDialogue(canvas,source,static_cast<int>(n),font,164,false,breaks,true);
            const size_t extra = (hang ? 2u : 1u) * ((n>6 ? 1u : 0u) + (n>(hang ? 11u : 12u) ? 1u : 0u));
            if (partial!=expected.substr(0,n+extra)) return false;
        }
    }
    puts("PASS: Japanese 27 px hanging indent, multiple fullwidth spaces and every reveal step");
    return true;
}

static const char* checkTrilang(IDirect3DDevice9* device, const std::filesystem::path& root,
                                const std::filesystem::path& legacy, const std::filesystem::path& saves) {
    using namespace vn_ingame;
    if (const char* failure = checkPadMapping()) return failure;
    const auto common = root / "common/vn";
    std::ifstream file(common / "nodes.json");
    const auto index = nlohmann::json::parse(file);
    auto original = loadStory(legacy);
    if (!attachPrologue(original, legacy, "first_battle") || original.saveIdentity() != 12671324502345520061ULL)
        return "legacy graph or namespace";
    Overlay overlay;
    Session session;
    if (!session.open(legacy, saves, "first_battle") || !overlay.open(legacy, saves, 0, true, "first_battle", true) ||
        !overlay.draw(device)) return "legacy single-root playback";
    if (!checkJapaneseIndent()) return "Japanese dialogue reflow";
    while (session.id() != "first_battle") if (!session.advance()) return "legacy prologue";
    if (!session.battleResult(BattleResult::Win)) return "legacy first battle";
    while (session.id() != "mb02_1840") if (!session.advance()) return "legacy first choice";
    if (!session.save(1) || !session.checkpoint(Checkpoint::Choice)) return "legacy save";
    const auto choiceTrail = session.trail();
    const auto v1 = saves / "12671324502345520061-slot-3.sav";
    std::ostringstream legacyRecord;
    legacyRecord << "MBAACC-VN1 " << original.saveIdentity() << ' ' << choiceTrail.size() << '\n';
    for (const auto& id : choiceTrail) legacyRecord << id << '\n';
    legacyRecord << "mb00_62\n";
    std::ofstream(v1, std::ios::binary) << legacyRecord.str();
    const auto slot = saves / "12671324502345520061-slot-1.sav";
    const auto bytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto oldSave = bytes(slot);
    if (oldSave.empty() || oldSave.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_- \n")
        != std::string::npos) return "localized data in save";
    std::vector<std::string> actorTrail;
    std::vector<DWORD> previous;
    ULONGLONG now = 1;
    for (const std::string code : {"jpn", "eng", "zh"}) {
        const auto locale = root / code / "vn";
        auto graph = loadStory(common, locale, code);
        if (!attachPrologue(graph, common, "first_battle", locale, code) ||
            graph.saveIdentity() != original.saveIdentity() || graph.pages.size() != original.pages.size() ||
            graph.endingTitles.size() != 8 || graph.speakers.size() != 13 || graph.creditsText.size() != 41)
            return "translated graph identity";
        for (const auto& [id, page] : graph.pages) {
            const auto& ref = original.pages.at(id);
            if (ref.next != page.next || ref.battleResults != page.battleResults || ref.choices.size() != page.choices.size()
                || ref.sceneFrames != page.sceneFrames || ref.window != page.window || ref.append != page.append ||
                ref.playerActor != page.playerActor) return "legacy page drift";
            for (size_t i = 0; i < ref.choices.size(); ++i)
                if (ref.choices[i].next != page.choices[i].next) return "legacy choice drift";
            if (page.credits && (page.credits->staff != locale / "credits/staff.png" ||
                                 page.credits->glow != common / "credits/glow.png")) return "credits roots";
            if (index.contains(id) && !index.at(id).at("speaker").is_null() &&
                graph.speakers.at(index.at(id).at("speaker").get<std::string>()) != page.speaker)
                return "speaker lookup";
        }
        if (!session.open(common, locale, code, {}, "first_battle")) return "dual root session";
        if (const char* failure = traverseVn(session, graph, index, code)) return failure;
        if (!session.open(common, locale, code, saves, "first_battle") ||
            !session.load(3) || session.trail() != choiceTrail || bytes(v1) != legacyRecord.str() ||
            !session.loadCheckpoint(Checkpoint::Choice) || session.trail() != choiceTrail ||
            !session.load(1) || session.trail() != choiceTrail || !session.slotInfo(1) ||
            session.slotInfo(1)->text != graph.pages.at("mb02_1840").text ||
            session.slotInfo(1)->route != graph.chapterTitles.at("mb02_2")) return "cross-language load";
        if (!session.choose(1)) return "choose actor";
        while (session.linear()) if (!session.advance()) return "advance to battle";
        if (!session.resolvedBattlePreset() || session.page().battleResults.empty())
            return "inherited actor";
        if (code == "jpn") actorTrail = session.trail();
        else if (!session.load(2) || session.trail() != actorTrail || !session.resolvedBattlePreset() ||
                 !session.loadCheckpoint(Checkpoint::Battle) || session.trail() != actorTrail) return "load JP battle";
        if (!session.save(2) || !session.checkpoint(Checkpoint::Battle) || !session.load(1) || !session.wasRead())
            return "progress/read replay";
        if (!overlay.open(common, locale, code, saves, ++now, true, "first_battle", true) ||
            !overlay.draw(device)) return "locale switch title";
        std::vector<DWORD> pixels;
        if (!readFrame(device, pixels) || pixels == previous) return "stale locale texture";
        previous.swap(pixels);
        overlay.updatePad(++now, PadInput::Right);
        overlay.updatePad(++now, PadInput::Confirm);
        if (!overlay.saveScreenOpen() || !overlay.draw(device)) return "localized slot screen";
        overlay.updatePad(++now, PadInput::Right);
        overlay.updatePad(++now, PadInput::Confirm);
        if (overlay.session().trail() != choiceTrail || !overlay.draw(device)) return "overlay save replay";
        overlay.update(++now, Action::Next);
        if (!overlay.draw(device)) return "choice rendering";
        overlay.updatePad(++now, PadInput::Back);
        if (overlay.inputScreen() != Overlay::InputScreen::PadMenu || !overlay.draw(device)) return "pause menu";
    }
    if (overlay.open(common, root / "eng/vn", "jpn", saves, ++now, true, "first_battle", true) ||
        !overlay.active()) return "reject wrong-language root";
    overlay.close();
    if (!session.open(legacy, saves, "first_battle") || !session.load(2) || session.trail() != actorTrail ||
        bytes(slot) != oldSave || bytes(v1) != legacyRecord.str()) return "legacy round trip/original slot preservation";
    puts("PASS: pad repeat/debounce, D3D9 locale switches, legacy -> JP -> EN -> ZH -> legacy, VN1/VN2 slots/checkpoints/read IDs");
    return nullptr;
}

static const char* checkOverlayRegressions(IDirect3DDevice9* device, const std::filesystem::path& root) {
    using namespace vn_ingame;
    const auto writeSilentWav = [](const std::filesystem::path& path, unsigned samples = 16000) -> bool {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        const std::uint32_t dataBytes = samples;
        const std::uint32_t riffSize = 36 + dataBytes;
        const std::uint32_t fmtSize = 16, rate = 8000, byteRate = 8000;
        const std::uint16_t pcm = 1, channels = 1, blockAlign = 1, bits = 8;
        out.write("RIFF", 4); out.write(reinterpret_cast<const char*>(&riffSize), 4);
        out.write("WAVEfmt ", 8); out.write(reinterpret_cast<const char*>(&fmtSize), 4);
        out.write(reinterpret_cast<const char*>(&pcm), 2); out.write(reinterpret_cast<const char*>(&channels), 2);
        out.write(reinterpret_cast<const char*>(&rate), 4); out.write(reinterpret_cast<const char*>(&byteRate), 4);
        out.write(reinterpret_cast<const char*>(&blockAlign), 2); out.write(reinterpret_cast<const char*>(&bits), 2);
        out.write("data", 4); out.write(reinterpret_cast<const char*>(&dataBytes), 4);
        std::vector<char> silence(dataBytes, static_cast<char>(0x80));
        out.write(silence.data(), static_cast<std::streamsize>(silence.size()));
        return static_cast<bool>(out);
    };
    const auto writeSolidPng = [](const std::filesystem::path& path, BYTE r, BYTE g, BYTE b) -> bool {
        std::filesystem::create_directories(path.parent_path());
        ULONG_PTR token = 0;
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return false;
        bool ok = false;
        {
            Gdiplus::Bitmap bmp(16, 16, PixelFormat32bppARGB);
            Gdiplus::Graphics gfx(&bmp);
            Gdiplus::SolidBrush brush(Gdiplus::Color(255, r, g, b));
            gfx.FillRectangle(&brush, 0, 0, 16, 16);
            static constexpr CLSID pngClsid{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
            ok = bmp.Save(path.c_str(), &pngClsid, nullptr) == Gdiplus::Ok;
        }
        Gdiplus::GdiplusShutdown(token);
        return ok;
    };

    // 1. P1 #2: GAME OVER -> returnToTitle() must stop death BGM, clear currentMusic_,
    //    and clear stale activeTint_ / previousTint_ so a new game restarts cleanly.
    {
        const auto folder = root / L"gameover-leak";
        std::filesystem::create_directories(folder);
        if (!writeSilentWav(folder / L"bgm" / L"death.wav")) return "create death wav";
        std::ofstream script(folder / L"story.tsv", std::ios::binary);
        script << "layout\treact\n"
                  "start\topening\n"
                  "scene\topening\tintro\t4\t\t\n"
                  "screen\topening\t00FF0000\n"
                  "page\tintro\ttint_scene\t\tOpening.\t\t\tdeath\t\n"
                  "window\tintro\tupper\treplace\tinstant\n"
                  "scene\ttint_scene\tdead\t2\t\t\n"
                  "screen\ttint_scene\tC0FF0000\n"
                  "gameover\tdead\n";
        script.close();
        Overlay overlay;
        ULONGLONG now = 100;
        if (!overlay.open(folder, folder / L"saves", now, false, nullptr, false, false))
            return "open gameover-leak fixture";
        now += 100;
        overlay.update(now);
        if (overlay.session().id() != "intro") return "advance to intro with death BGM";
        const bool hadAudio = overlay.musicPlaying();
        overlay.update(++now); // reveal instant page
        overlay.update(++now, Action::Next);
        if (overlay.session().id() != "tint_scene") return "enter tinted death scene";
        now += 100;
        overlay.update(now);
        if (!overlay.gameOverOpen()) return "reach GAME OVER";
        // Confirm "Return to Title" from GAME OVER.
        overlay.updatePad(++now, PadInput::Confirm);
        if (overlay.gameOverOpen() || !overlay.titleMenuOpen() ||
            overlay.musicPlaying() || overlay.voicePlaying() || overlay.soundPlaying())
            return "GAME OVER returnToTitle leaked audio or failed to open title";
        // Start a new game from title: tint must not interpolate from stale death tint,
        // and the opening track must restart cleanly.
        overlay.updatePad(++now, PadInput::Confirm);
        if (overlay.titleMenuOpen() || overlay.session().id() != "opening")
            return "restart new game from title after GAME OVER";
        std::vector<DWORD> pixels;
        if (!overlay.draw(device) || !readFrame(device, pixels)) return "draw restarted opening";
        const DWORD px = pixels[100 * Width + 100];
        const unsigned red = (px >> 16) & 0xFFu;
        if (red > 80) return "stale death screen tint leaked into new game";
        now += 100;
        overlay.update(now);
        if (overlay.session().id() != "intro" || (hadAudio && !overlay.musicPlaying()))
            return "BGM did not restart cleanly on new game after GAME OVER";
        overlay.close();
    }

    // 2. P1 #3 & P2 #12: background crossfade pauses during Save/History/PadMenu and shifts
    //    fadeStarted_ on close; menu fade handles unfocused stall and resumeBattle() updates menuTime_.
    {
        const auto folder = root / L"fade-pause";
        std::filesystem::create_directories(folder);
        if (!writeSolidPng(folder / L"backgrounds" / L"bg_a.png", 0x20, 0x90, 0x20) ||
            !writeSolidPng(folder / L"backgrounds" / L"bg_b.png", 0x20, 0x20, 0xD0))
            return "create fade PNGs";
        std::ofstream script(folder / L"story.tsv", std::ios::binary);
        script << "layout\treact\n"
                  "start\tp1\n"
                  "page\tp1\tp2\t\tFirst.\t\tbg_a\t\t\n"
                  "window\tp1\tupper\treplace\tinstant\n"
                  "visibility\tp1\tnarration\twindow\thide\n"
                  "visibility\tp1\tlower\twindow\thide\n"
                  "page\tp2\tfight\t\tSecond.\t\tbg_b\t\t\n"
                  "window\tp2\tupper\treplace\tinstant\n"
                  "fade\tp2\t60\t0\n"
                  "battle\tfight\tafter\tafter\tafter\n"
                  "page\tafter\t-\t\tAfter.\t\tbg_b\t\t\n"
                  "window\tafter\tupper\treplace\tinstant\n";
        script.close();
        Overlay overlay;
        ULONGLONG now = 1000;
        if (!overlay.open(folder, folder / L"saves", now, false, nullptr, true, true))
            return "open fade-pause fixture";
        // Entry fade active at t=1000 until 1160; duplicate draw while unfocused keeps exact pixels.
        std::vector<DWORD> fade1, fade2, fadeDone;
        if (!overlay.draw(device) || !readFrame(device, fade1) ||
            !overlay.draw(device) || !readFrame(device, fade2) || fade1 != fade2)
            return "unfocused menu fade stability";
        now = 1160;
        overlay.update(now);
        if (!overlay.draw(device) || !readFrame(device, fadeDone) || fadeDone == fade1)
            return "menu fade completion";
        overlay.close();

        // Now test background crossfade pause across Save, History, and PadMenu.
        now = 1000;
        if (!overlay.open(folder, folder / L"saves", now, false, nullptr, false, false))
            return "reopen fade-pause fixture";
        overlay.update(now); // reveal instant p1
        overlay.update(now, Action::Next); // advance to p2 (1000 ms fade from bg_a to bg_b)
        if (overlay.session().id() != "p2") return "enter p2 crossfade";
        now = 1500; // 50% crossfade
        overlay.update(now);
        std::vector<DWORD> mid, afterSave, afterHistory, afterPad, finished;
        if (!overlay.draw(device) || !readFrame(device, mid)) return "capture midpoint fade";
        const auto sampleBlue = [](const std::vector<DWORD>& buf) { return buf[360 * Width + 480] & 0xFFu; };
        const unsigned midBlue = sampleBlue(mid);
        if (midBlue < 80 || midBlue > 155) return "midpoint fade expected blended blue";

        // Pause in Save screen for 3000 ms (longer than full 1000 ms fade).
        overlay.update(now, Action::Save);
        now += 3000;
        overlay.update(now);
        overlay.updatePad(now, PadInput::Back);
        overlay.update(now);
        if (!overlay.draw(device) || !readFrame(device, afterSave) || sampleBlue(afterSave) != midBlue)
            return "background fade advanced during Save screen";

        // Pause in History for 3000 ms.
        overlay.update(now, Action::History);
        now += 3000;
        overlay.update(now);
        overlay.update(now, Action::History);
        overlay.update(now);
        if (!overlay.draw(device) || !readFrame(device, afterHistory) || sampleBlue(afterHistory) != midBlue)
            return "background fade advanced during History";

        // Pause in PadMenu for 3000 ms.
        overlay.updatePad(now, PadInput::Back);
        now += 3000;
        overlay.update(now);
        overlay.updatePad(now, PadInput::Back);
        overlay.update(now);
        if (!overlay.draw(device) || !readFrame(device, afterPad) || sampleBlue(afterPad) != midBlue)
            return "background fade advanced during PadMenu";

        // Resume remaining 500 ms of fade -> must complete cleanly to bg_b (blue 0xD0).
        now += 500;
        overlay.update(now);
        if (!overlay.draw(device) || !readFrame(device, finished) || sampleBlue(finished) < 200)
            return "background fade did not finish cleanly after pauses";

        // Advance to battle, resumeBattle with a later timestamp, verify draw works cleanly.
        overlay.update(++now, Action::Next);
        overlay.update(++now, Action::Next);
        if (!overlay.takeBattleRequest()) return "dispatch synthetic battle";
        now += 5000;
        overlay.resumeBattle(BattleResult::Win, now);
        if (overlay.session().id() != "after" || !overlay.draw(device))
            return "resumeBattle updates menuTime_ and renders cleanly";
        overlay.close();
    }

    puts("PASS: GAME OVER returnToTitle audio/tint cleanup, unfocused menu fade, crossfade pause/resume");
    return nullptr;
}

int wmain(int argc, wchar_t* argv[]) try {
    const bool local = argc == 3 && wcscmp(argv[2], L"--local-opening") == 0;
    const bool trilang = argc == 4 && wcscmp(argv[1], L"--trilang") == 0;
    if (argc != 2 && !local && !trilang) return 2;
    const TempProfile scratch;
    if (const char* failure = checkHistoryRetry(scratch.path / "history-retry")) {
        fprintf(stderr, "FAIL: %s\n", failure);
        return 1;
    }
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW, 0, 0, 960, 720,
                                  nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) return 3;
    auto* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) { DestroyWindow(window); return 4; }
    D3DPRESENT_PARAMETERS params{};
    params.Windowed = TRUE;
    params.hDeviceWindow = window;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params.BackBufferWidth = vn_ingame::Width;
    params.BackBufferHeight = vn_ingame::Height;
    params.BackBufferFormat = D3DFMT_X8R8G8B8;
    IDirect3DDevice9* device = nullptr;
    const HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                         D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device);
    const char* error = "create D3D9 device";
    if (SUCCEEDED(hr)) {
        error = checkOverlayRegressions(device, scratch.path / L"regressions");
    }
    if (SUCCEEDED(hr) && !error && trilang) {
        try {
            error = checkTrilang(device, std::filesystem::absolute(argv[2]), std::filesystem::absolute(argv[3]),
                                 scratch.path);
        } catch (const std::exception& exception) {
            fprintf(stderr, "%s\n", exception.what());
            error = "trilang exception";
        }
        device->Release();
    } else if (SUCCEEDED(hr) && !error && local) {
        error = checkLocalOpening(device, argv[1], scratch.path);
        device->Release();
    } else if (SUCCEEDED(hr) && !error) {
        vn_ingame::Overlay preview;
        error = check(device, params, argv[1], scratch.path / L"saves", preview);
        preview.close();
        if (!error) error = checkFailedOpen(scratch.path);
        if (!error) error = checkPad(device, argv[1], scratch.path / L"pad-saves");
        if (!error) error = checkPanels(device, argv[1], scratch.path / L"layer-saves");
        if (!error) error = checkTransition(device, argv[1]);
        if (!error) error = checkFirstFight(device, argv[1]);
        if (!error) error = checkPrologue(device, argv[1]);
        device->Release();
    } else if (SUCCEEDED(hr)) {
        device->Release();
    }
    d3d->Release();
    DestroyWindow(window);
    if (error) { fprintf(stderr, "FAIL: %s (device HRESULT %08lX)\n", error, hr); return 1; }
    if (local || trilang) return 0;
    puts("PASS: D3D9 pixels / alpha / reset, routes, backlog, slots, auto, unread skip boundary, three simulated results");
    puts("PASS: controller mapping, backlog, quick menu, slot 20, save thumbnail pixels, load and exit");
    puts("PASS: layered portraits, inherited background, reveal timings, append, battle, and save replay");
    puts("PASS: stacked dialogue texture and background fade pixels");
    puts("PASS: one-stage arcade preset, autostart and direct P1/P2 win/lose/cancel story return");
    puts("PASS: opening text, timed cuts, independent window and portrait visibility, BGM and first-battle handoff");
    if (!checkAudio(argv[1])) { fputs("FAIL: WAV overlap / voice end / BGM restart\n", stderr); return 1; }
    puts("PASS: WAV BGM and voice overlap, voice completes independently, music loops");
    if (!checkVoiceGate(argv[1])) { fputs("FAIL: auto advance waits for page voice\n", stderr); return 1; }
    puts("PASS: auto advance waits for page voice before advancing");
    if (!checkBattleAudio(argv[1])) { fputs("FAIL: battle handoff and audio lifecycle\n", stderr); return 1; }
    puts("PASS: both player sides, final winner/draw/cancellation, BGM holds at confirmation and resumes after battle");
    if (!checkSaveFormat(argv[1], scratch.path / L"save-format")) { fputs("FAIL: 20-slot capacity or save format migration\n", stderr); return 1; }
    if (!checkReadHistory(scratch.path)) { fputs("FAIL: read history across routes and saves\n", stderr); return 1; }
    puts("PASS: read history survives reopening and older saves, unread routes stay unread");
    if (!checkInheritedActor(scratch.path)) { fputs("FAIL: inherited battle player across choice and saves\n", stderr); return 1; }
    puts("PASS: selected and inherited fighters survive battle and choice checkpoints");
    puts("PASS: all 20 snapshot slots, legacy save compatibility, truncated save rejection");
    return 0;
} catch (const std::exception& error) {
    fprintf(stderr, "FAIL: %s\n", error.what());
    return 1;
}
