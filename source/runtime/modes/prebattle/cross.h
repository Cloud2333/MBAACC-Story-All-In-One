#pragma once
// Legacy Arcueid vs. Ciel cross-clash intro: PAT 992 verification, audio cues, cut-in & effects.
#include "events.h"
#include "../voice/registration.h"

inline namespace mbaacc {
namespace intro {
// --- Constants, Audio Cues & Script Validation ---

// Projection uses the native intro queue without allocating live combat objects.
constexpr DWORD crossPat = 992;
constexpr unsigned crossLength = 216;
constexpr unsigned crossImpact = 104;
constexpr unsigned crossCutStart = crossImpact + 4;
constexpr unsigned crossCutDuration = 47;
constexpr unsigned crossLanding = 184;
constexpr int crossLayer = 0x164;
// PAT 992 ticks. Native dash and swing cues, normal guard (020) on all five blocks.
// The 5B and 5C swings coincide with the defense. Play the shared impact/landing once.
constexpr unsigned crossCues[] = {
    12, 13, 22, 23, 34, 35, 47, 48, 61, 61, 76, 76, crossImpact - 1, crossImpact, crossLanding
};
constexpr const char* crossFiles[] = {
    "se/normal_se/se028.wav", "se/normal_se/se050.wav", "se/normal_se/se041.wav",
    "se/normal_se/se020.wav", "se/normal_se/se042.wav", "se/normal_se/se020.wav",
    "se/normal_se/se041.wav", "se/normal_se/se020.wav", "se/normal_se/se042.wav",
    "se/normal_se/se020.wav", "se/normal_se/se043.wav", "se/normal_se/se020.wav",
    "se/normal_se/se043.wav", "se/normal_se/se002.wav", "se/normal_se/se040.wav"};
static_assert(crossCutStart + crossCutDuration + 3 + 26 == crossLanding);
static_assert(std::size(crossCues) < 32); // CrossClock::played bit mask
static_assert(std::size(crossCues) == std::size(crossFiles));
static_assert([] {
    for (size_t i = 1; i < std::size(crossCues); ++i) {
        if (crossCues[i] < crossCues[i - 1]) {
            return false;
        }
    }
    return true;
}());

bool isCross() noexcept {
    return g_prebattle.sideVariant[0] == IntroId::ArcCielCross_Legacy &&
           g_prebattle.sideVariant[1] == IntroId::ArcCielCross_Legacy;
}

bool crossScript(const BYTE* b, unsigned cid) noexcept {
    const auto* t = frames(b, crossPat);
    const auto* idle = frame(b, 0, 0);
    const auto* entry = frame(b, 50, 0);
    const auto* open = command(entry, 0, false);
    const WORD stand = cid == 1 ? 0 : 3;
    // 4B68D9..DF and 4B941D..25 dereference the AS pointer on every refresh.
    if (!t || t[3] != crossLength || !idle || !entry || !at<DWORD>(idle, 0x38) ||
        !at<DWORD>(entry, 0x38) || at<WORD>(idle, 2) != stand ||
        !(cid == 1 ? matches(open, {21, 21, 31})
                   : matches(open, {21, 32, 9, 10, 11, 12, 15, 17, 1}))) {
        return false;
    }
    for (unsigned j = 0; j < crossLength; ++j) {
        const auto* f = element(t, j);
        const bool last = j == crossLength - 1;
        if (!f || !at<DWORD>(f, 0x38) || at<WORD>(f, 0) || at<WORD>(f, 12) != 1 ||
            f[14] != BYTE(!last) || f[0x40] || f[0x41] != BYTE(last) ||
            (last && !matches(command(f, 0), {6, 254}))) {
            return false;
        }
        if ((!j || last) && at<WORD>(f, 2) != stand) {
            return false;
        }
        if (j >= crossImpact && j < crossCutStart + crossCutDuration &&
            at<WORD>(f, 2) != (cid == 1 ? 598 : 45)) {
            return false;
        }
        if (j == crossLanding && at<WORD>(f, 2) != (cid == 1 ? 402 : 360)) {
            return false;
        }
    }
    return true;
}

// --- Cross Clock & Asset Lifecycle ---

struct CrossClock {
    DWORD last = UINT32_MAX;
    unsigned repeats = 0, played = 0;

    // Called only at the unpaused round-zero scan, never from the draw path.
    bool accept(DWORD t) noexcept {
        if (t >= crossLength) {
            return false;
        }
        if (t == last) {
            return ++repeats < 8;
        }
        if (last != UINT32_MAX && t < last) {
            return false;
        }
        last = t;
        repeats = 0;
        return true;
    }

    template <class Play> void cue(DWORD t, Play play) noexcept {
        constexpr unsigned allPlayed = (1u << std::size(crossCues)) - 1u;
        if (played == allPlayed || t < crossCues[0] ||
            t > crossCues[std::size(crossCues) - 1]) {
            return;
        }
        for (unsigned i = 0; i < std::size(crossCues); ++i) {
            if (crossCues[i] > t) {
                break;
            }
            if (t != crossCues[i] || (played & (1u << i))) {
                continue;
            }
            played |= 1u << i;
            play(i);
        }
    }
};

struct CrossIntro {
    using Native = expui::detail::NativeTexture;
    std::mutex textureMutex{};
    expui::detail::Texture texture{};
    Native native{};
    Native* handle = nullptr;
    IDirect3DDevice9* device = nullptr;
    std::array<system_voice::HostObject, std::size(crossCues)> sounds{};
    DWORD generation = 0, table[2]{};
    DWORD cachedTick = UINT32_MAX;
    CrossClock clock{};

    static IDirectSoundBuffer* buffer(void* object) noexcept {
        if (!object || !mbaa::load<DWORD>(object, 0x10)) {
            return nullptr;
        }
        auto** bank = mbaa::load<IDirectSoundBuffer**>(object, 4);
        return bank ? bank[0] : nullptr;
    }

    template <class Read, class Create>
    bool loadSounds(bool audio, bool connected, Read read, Create create) {
        // Verify the same metadata on both peers. Construction and playback
        // are local and can fail independently for any one of the 15 cues.
        for (unsigned i = 0; i < sounds.size(); ++i) {
            system_voice::Bytes wave;
            if (!read(5, crossFiles[i], wave) || wave.size() < 44 ||
                std::memcmp(wave.data(), "RIFF", 4) || std::memcmp(wave.data() + 8, "WAVE", 4)) {
                return false;
            }
            if (audio) {
                sounds[i] = create(wave);
                if (!buffer(sounds[i].get())) {
                    sounds[i].reset();
                    if (!connected) {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    void releaseTexture() noexcept {
        std::lock_guard<std::mutex> lock(textureMutex);
        handle = nullptr;
        native = {};
        device = nullptr;
        texture.Reset();
    }

    void release() noexcept {
        releaseTexture();
        cachedTick = UINT32_MAX;
        for (auto& s : sounds) {
            if (s) {
                i18n::host<HRESULT(__thiscall*)(void*)>(0x066CC0)(s.get());
            }
            s.reset();
        }
    }

    bool load() {
        release();
        const auto snap = i18n::active();
        if (!snap || !snap->catalog || snap->epoch != g_introMatch.load.locale) {
            return false;
        }
        const auto* file = snap->catalog->listed("common/base/prebattle/grp/arc_ciel_cross.png");
        if (!file || !file->bytes || file->bytes > 4u * 1024u * 1024u) {
            return false;
        }
        const auto data = i18n::readDocument(snap->catalog->gameDirectory, file->relative);
        if (data.size() != file->bytes || i18n::sha256(data) != file->sha256) {
            return false;
        }
        special::gallery::Bitmap bitmap;
        if (!special::gallery::decode({data.begin(), data.end()}, bitmap) ||
            bitmap.format != special::gallery::Format::Png || bitmap.premultiplied ||
            bitmap.width != 512 || bitmap.height != 512 || bitmap.pixels.size() != 512 * 512 * 4) {
            return false;
        }
        // The host wave constructor copies into an independent DirectSound buffer.
        // Never enter E9.0 / 4B6310 or modify the shared SE bank.
        const bool audio = i18n::global<void*>(system_voice::soundDevice) != nullptr;
        const bool connected = online().ownsBattle();
        if ((audio || connected) &&
            !loadSounds(audio, connected, stockpac::read, system_voice::createSound)) {
            return false;
        }
        // Local D3D9 GPU texture upload is purely visual: a lost device or allocation
        // failure skips only the local cut-in via readyUnlocked() without aborting the match.
        auto* dev = at<IDirect3DDevice9*>(gameImage, mbaa::rva::d3d::kDevice);
        expui::detail::Texture uploaded{};
        if (dev && !deviceLost.load(std::memory_order_acquire) &&
            SUCCEEDED(dev->TestCooperativeLevel())) {
            uploaded = mbaa::uploadBgra(
                dev, {bitmap.pixels.data(), 512, 512, 2048, 0, bitmap.pixels.size()});
        }
        if (uploaded) {
            std::lock_guard<std::mutex> lock(textureMutex);
            if (!deviceLost.load(std::memory_order_acquire) &&
                dev == at<IDirect3DDevice9*>(gameImage, mbaa::rva::d3d::kDevice)) {
                device = dev;
                texture = std::move(uploaded);
                native.texture = texture.Get();
                native.w = native.h = 512;
                handle = &native;
            }
        }
        return true;
    }

    bool readyUnlocked() const noexcept {
        return handle && device &&
               device == at<IDirect3DDevice9*>(gameImage, mbaa::rva::d3d::kDevice);
    }

    bool ready() noexcept {
        std::lock_guard<std::mutex> lock(textureMutex);
        return readyUnlocked();
    }
} cross;

void crossDeviceLost() noexcept {
    cross.releaseTexture();
}

bool prepareCross() noexcept {
    if (!isCross()) {
        return true;
    }
    try {
        if (authorizedPrebattle(g_introMatch.load, false) && cross.load()) {
            return true;
        }
    } catch (...) {
    }
    cross.release();
    return false;
}

// --- Pattern Entry, Exit & Tick Synchronization ---

bool crossContext() noexcept {
    const auto& m = g_introMatch;
    const auto snap = i18n::active();
    return snap && inRound() && isCross() && m.stage == battleWord(kLoadedStage) &&
           introStage(m.load, m.stage, false) && m.load.locale == snap->epoch && starter(0) &&
           starter(1);
}

void applyPattern(BYTE* b, DWORD pat) noexcept {
    // Same initialization and optional frame refresh as 47DFD0..47E065.
    b[0x1B0] = pat ? 0 : 1;
    *reinterpret_cast<DWORD*>(b + 0x0C) = pat;
    *reinterpret_cast<DWORD*>(b + 0x10) = 0;
    *reinterpret_cast<WORD*>(b + 0x308) = 0xFFFF;
    reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetPattern)(b);
    if (battleWord(0xF1EE00) || battleWord(0xF1EE04) || !battleWord(0xF1EDDC)) {
        reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetFrame)(b);
    }
}

bool setCrossPattern(BYTE* b, DWORD pat) noexcept {
    applyPattern(b, pat);
    return on(b, pat, 0) && at<const BYTE*>(b, 0x31C) == frame(b, pat, 0);
}

template <class Set> bool enterCross(Set set) noexcept {
    const DWORD generation = g_introMatch.generation;
    for (unsigned s = 0; s < 2; ++s) {
        auto* b = tagFighterBody(s);
        if (!on(b, 50, 0) || b[0x1B0] || at<const BYTE*>(b, 0x31C) != frame(b, 50, 0) ||
            !crossScript(b, g_prebattle.starterCid[s])) {
            return false;
        }
        cross.table[s] = at<DWORD>(b, 0x32C);
    }
    if (!set(tagFighterBody(0), crossPat) || !set(tagFighterBody(1), crossPat) ||
        !g_prebattle.markSideApplied(0, generation) ||
        !g_prebattle.markSideApplied(1, generation)) {
        set(tagFighterBody(0), 50);
        set(tagFighterBody(1), 50);
        return false;
    }
    cross.clock = {};
    cross.cachedTick = UINT32_MAX;
    cross.generation = generation;
    return true;
}

bool crossOwned(unsigned s) noexcept {
    return cross.generation && cross.generation == g_introMatch.generation &&
           cross.table[s] == at<DWORD>(tagFighterBody(s), 0x32C) && g_prebattle.sideApplied[s];
}

template <class Set> void leaveCross(Set set) noexcept {
    for (unsigned s = 0; s < 2; ++s) {
        BYTE* b = tagFighterBody(s);
        if (crossOwned(s) && at<DWORD>(b, 0x0C) == crossPat) {
            set(b, 0);
        }
    }
}

void finishCross() noexcept {
    if (cross.generation && crossContext()) {
        leaveCross(setCrossPattern);
    }
    cross.generation = 0;
    cross.release();
}

DWORD crossTick() noexcept {
    if (!crossOwned(0) || !crossOwned(1)) {
        cross.cachedTick = UINT32_MAX;
        return UINT32_MAX;
    }
    const auto* b0 = tagFighterBody(0);
    const auto* b1 = tagFighterBody(1);
    const DWORD t = at<DWORD>(b0, 0x10);
    if (t >= crossLength || at<DWORD>(b0, 0x0C) != crossPat || !on(b1, crossPat, t) ||
        !crossContext() || at<const BYTE*>(b0, 0x31C) != frame(b0, crossPat, t) ||
        at<const BYTE*>(b1, 0x31C) != frame(b1, crossPat, t)) {
        cross.cachedTick = UINT32_MAX;
        return UINT32_MAX;
    }
    cross.cachedTick = t;
    return t;
}

void crossAudio(DWORD tick = crossTick()) noexcept {
    cross.clock.cue(tick, [](unsigned i) noexcept {
        if (auto* sound = cross.sounds[i].get()) {
            if (online().ownsBattle()) {
                auto* buffer = CrossIntro::buffer(sound);
                if (buffer && SUCCEEDED(buffer->Stop()) && SUCCEEDED(buffer->SetCurrentPosition(0))) {
                    buffer->SetVolume(i18n::global<int>(system_voice::seVolume));
                    buffer->SetPan(mbaa::load<int>(sound, 0x14));
                    buffer->Play(0, 0, mbaa::load<DWORD>(sound, 0x1C));
                }
                return;
            }
            system_voice::setVolume(sound, i18n::global<int>(system_voice::seVolume));
            i18n::host<HRESULT(__thiscall*)(void*)>(0x066C60)(sound);
        }
    });
}

// --- Cut-in, Camera Shake & Projected Effects ---

template <class Draw> void submitCross(DWORD tick, bool cielLeft, Draw draw) noexcept {
    if (tick < crossCutStart || tick >= crossCutStart + crossCutDuration) {
        return;
    }
    std::lock_guard<std::mutex> lock(cross.textureMutex);
    if (!cross.readyUnlocked()) {
        return;
    }
    // Preserve the Re-ACT PAni travel and scale. Ease in over six ticks,
    // then fade through the rest of the contact pose before either fighter recoils.
    const unsigned age = tick - crossCutStart;
    const float t = float(age) / crossCutDuration;
    constexpr unsigned rise = 6;
    const float a = age < rise ? float(rise - 1 - age) / rise : 0.f;
    const float alpha =
        age < rise ? 1.f - a * a : float(crossCutDuration - age) / (crossCutDuration - rise + 1);
    const float x = cielLeft ? 321.f : 319.f;
    const float y = 220.f - 22.f * t;
    const float dx = (1280.f + 640.f * t) * .001f * 256.f,
                dy = (1050.f + 570.f * t) * .001f * 256.f;
    const DWORD color = (DWORD(alpha * 255.f) << 24) | 0xffffff;
    const mbaa::Quad box = {
        int(x - dx),           int(y - dy), int(2 * dx), int(2 * dy), cielLeft ? 511 : -2, 0,
        cielLeft ? -513 : 513, 512,         int(color),  0,           crossLayer};
    auto* queue = at<BYTE*>(gameImage, 0x1BC2F0);
    if (!queue || at<DWORD>(gameImage, 0x1BC2F4) <= crossLayer) {
        return;
    }
    auto** head = reinterpret_cast<BYTE**>(queue + 16 * crossLayer);
    auto* previous = *head;
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    CrossIntro::Native** slot = &cross.handle; // 46D344 loads *slot, then +28/+2C, +8.
    draw(slot, box);
    // 46C160 only accepts integer coordinates. Keep the native allocation,
    // sorting and AddRef, then restore PAni's fractional XY and asymmetric UV
    // on the single new type-1 node (46CEB0, 46D3BB, 511508).
    BYTE* node = *head;
    if (!node || node == previous || node[4] != 1 || at<BYTE*>(node, 0) != previous ||
        at<IDirect3DTexture9*>(node, 0x88) != cross.native.texture) {
        return;
    }
    for (unsigned i = 0; i < 4; ++i) {
        auto* v = node + 8 + i * 32;
        const float xy[] = {i & 1 ? x + dx : x - dx, i & 2 ? y + dy : y - dy};
        const float uv[] = {(bool(i & 1) != cielLeft) ? .99804377556f : -.00390622439f,
                            i & 2 ? 1.f : .0008f};
        std::memcpy(v, xy, sizeof xy);
        std::memcpy(v + 24, uv, sizeof uv);
    }
}

// E6.1 requests vertical shake, not a darkening quad. Project it only while
// submitting world sprites. Never latch a global shake, slowdown or hitstop.
int crossShake(DWORD t) noexcept {
    // One full impulse at contact, then damp the four-tick oscillation.
    constexpr int delta[] = {0, 768, 1536, 768};
    constexpr int pulses = 6;
    if (t < crossImpact || t >= crossImpact + pulses * std::size(delta)) {
        return 0;
    }
    const DWORD n = t - crossImpact;
    return delta[n % std::size(delta)] * (pulses - int(n / std::size(delta))) / pulses;
}

DWORD crossStageTick() noexcept {
    if (!cross.generation) {
        return UINT32_MAX;
    }
    const auto* b0 = tagFighterBody(0);
    const DWORD t = at<DWORD>(b0, 0x10);
    if (!crossShake(t)) {
        return UINT32_MAX;
    }
    if (t == cross.cachedTick && crossOwned(0) && crossOwned(1) &&
        at<DWORD>(b0, 0x0C) == crossPat && on(tagFighterBody(1), crossPat, t)) {
        return t;
    }
    return crossTick();
}

// The stage path already multiplied its local matrix at 508970..7D before
// our 508A2C call site. 42EB1E..C2 copies sprite[15] synchronously. Offset
// the projected Y of a private copy, preserving the stage's own transform.
template <class Draw> void submitCrossStage(DWORD* sprite, DWORD tick, Draw draw) {
    const int dy = crossShake(tick);
    if (!dy || !sprite[15]) {
        return draw(sprite);
    }
    DWORD local[17];
    float matrix[16];
    std::memcpy(local, sprite, sizeof local);
    std::memcpy(matrix, reinterpret_cast<const void*>(sprite[15]), sizeof matrix);
    matrix[13] += float(dy) / 128.f;
    local[15] = reinterpret_cast<DWORD>(matrix);
    draw(local);
}

struct CrossProjection {
    const int offset;

    explicit CrossProjection(DWORD t) noexcept : offset(crossShake(t)) {
        if (offset) {
            shift(-offset);
        }
    }

    ~CrossProjection() noexcept {
        if (offset) {
            shift(offset);
        }
    }

    CrossProjection(const CrossProjection&) = delete;
    CrossProjection& operator=(const CrossProjection&) = delete;

    static void shift(int amount) noexcept {
        *reinterpret_cast<int*>(gameImage + kStageCameraY) += amount;
        reinterpret_cast<void(__cdecl*)()>(gameImage + kStoryStageCamera)();
    }
};

// Stock group-0 CGs only. E1/E8 allocate independent actors (4AB2E0) and
// the original E3.3 counter burst calls 479990. Sample their display tracks
// directly from the PAT 992 tick, without executing any effect commands.
template <class Draw> void submitCrossEffects(DWORD tick, bool cielLeft, Draw draw) noexcept {
    constexpr DWORD dust = 0x16A, claw = 0x181, spark = 0x182;
    if (tick >= crossLength || !at<BYTE*>(gameImage, 0x1BC2F0) ||
        at<DWORD>(gameImage, 0x1BC2F4) <= spark) {
        return;
    }
    const auto* arc = tagFighterBody(cielLeft ? 1 : 0);
    const auto* ciel = tagFighterBody(cielLeft ? 0 : 1);
    const float dir = cielLeft ? -1.f : 1.f;
    const float mid = .5f * ((at<int>(arc, 0x104) >> 7) + (at<int>(ciel, 0x104) >> 7));
    const float floorY = float(at<int>(arc, 0x108) >> 7);
    // Combined world-to-screen matrix (4A215E), including CrossProjection's shake.
    const auto* view = reinterpret_cast<const float*>(gameImage + 0x3E9D08);
    const auto validAtlas = [](const BYTE* bank) noexcept -> const BYTE* {
        const auto* atlas = bank ? at<const BYTE*>(bank, 4) : nullptr;
        return atlas && at<DWORD>(atlas, 0) && at<DWORD>(atlas, 0x32F4) && at<DWORD>(atlas, 0x3304)
                   ? atlas
                   : nullptr;
    };
    const auto* clawAtlas = validAtlas(at<const BYTE*>(arc, 0x32C));
    const auto* commonAtlas = validAtlas(at<const BYTE*>(gameImage, 0x1C9FC8));
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    auto emit = [&](DWORD layer, DWORD cg, float x, float y, float ox, float oy, float sx, float sy,
                    DWORD alpha = 255, float cosine = 1.f, float sine = 0.f) {
        // E8 uses the common bank and owner FE (4ABBFA). E1 inherits Arc's
        // bank and owner. Match 4713A9/42F7A3's native texture cache keys.
        const auto* atlas = layer == claw ? clawAtlas : commonAtlas;
        if (!atlas) {
            return;
        }
        const DWORD owner = layer == claw ? DWORD(arc[4]) + 1 : 0xFF;
        // Group 0 doubles local pixels. 42EA90 already subtracts (128,224)
        // from the CG bounds. Apply the AF offset BEFORE scale and rotation.
        const float xx = 2 * dir * sx * cosine, xy = 2 * sx * sine;
        const float yx = -2 * dir * sy * sine, yy = 2 * sy * cosine;
        const float tx = mid + 2 * dir * x + ox * xx + oy * yx,
                    ty = floorY + 2 * y + ox * xy + oy * yy;
        float matrix[16];
        for (int i = 0; i < 4; ++i) {
            matrix[i] = xx * view[i] + xy * view[4 + i];
            matrix[4 + i] = yx * view[i] + yy * view[4 + i];
            matrix[8 + i] = view[8 + i];
            matrix[12 + i] = tx * view[i] + ty * view[4 + i] + view[12 + i];
        }
        DWORD sprite[17]{};
        sprite[1] = layer;
        sprite[2] = layer == dust && tick < crossLanding ? 1 : 2;
        sprite[3] = (alpha << 24) | 0xFFFFFF;
        sprite[6] = (owner << 24) | cg;
        sprite[14] = cg;
        sprite[15] = reinterpret_cast<DWORD>(matrix);
        sprite[16] = reinterpret_cast<DWORD>(atlas);
        draw(sprite); // 42EB9B copies the matrix, 46D050 queues the textured quad.
    };

    const DWORD dash = tick - 13, land = tick - crossLanding;
    if (dash < 20) { // effect 77
        for (float side : {-1.f, 1.f}) {
            emit(dust, 222 + dash / 2, -54 * side, 0, -128, 16, .52f * side, .52f, 220 - 8 * dash);
        }
    }
    if (land < 22) { // effect 19, two ticks per cel
        const DWORD cel = land / 2;
        const float scale = 1.f + float(cel) / 32;
        const DWORD alpha = 5 * (32 - 3 * cel);
        for (float side : {-1.f, 1.f}) {
            emit(dust, 104 + cel, -64 * side, 0, 0, 6, scale * side, scale, alpha);
        }
    }
    // Arc 80/81 and the moving slash from 82 (rows 2..9), one tick per cel.
    auto swipe = [&](DWORD age, DWORD first, DWORD count, float x, float y, DWORD alpha) {
        if (age < count) {
            emit(claw, first + age, x, y, 0, 8, 1, 1, alpha - 4 * age);
        }
    };
    swipe(tick - 46, 32, 10, -37, -10, 255);
    swipe(tick - 60, 61, 14, -39, 0, 255);
    swipe(tick - 75, 104, 8, -37, 0, 247);

    // effect.ha6 PAT 6 (Block). Five two-tick sparks with the original
    // alpha falloff. Scale by attack strength at the Arc-left contact points.
    auto block = [&](DWORD age, float x, float y, float facing, float scale) {
        if (age >= 10) {
            return;
        }
        const DWORD cel = age / 2;
        emit(spark, 37 + cel, x, y, 0, 96, scale * facing, scale, 255 - 8 * cel);
    };
    block(tick - 23, -20, -76, 1, .68f);
    block(tick - 35, -9, -45, 1, .80f);
    block(tick - 48, 14, -79, -1, .68f);
    block(tick - 61, 8, -60, -1, .80f);
    block(tick - 76, 22, -72, -1, .92f);

    // Effect 5's core (166) and three fixed rays (165). Fade as the
    // glove cut-in rises. Nothing survives the current frame submission.
    const DWORD age = tick - crossImpact;
    constexpr BYTE burst[] = {17,17,17,18,18,18,19,19,20,20,21,21,22,24,26,28,30,32,34,36};
    if (age < std::size(burst)) {
        const DWORD alpha = age < 4 ? 255 : (20 - age) * 15;
        emit(spark, burst[age], 0, -75, 0, 96, .75f, .75f, alpha);
        const DWORD ray = 580 + age / 2;
        emit(spark, ray, 0, -75, 0, -64, .35f, .35f, alpha);
        for (float sine : {-.8660254f, .8660254f}) {
            emit(spark, ray, 0, -75, 0, -64, .35f, .35f, alpha, -.5f, sine);
        }
    }
}

void __cdecl drawPrebattleFighters() {
    if (netplay::rollback::StepScope::silent()) {
        // 0C6570 refreshes fighter frame caches (0B6B90), status RNG/effects (0718E0),
        // Heat/aura afterimages (0ABC20), and trail state (072320). Sprite/shader
        // submission is suppressed inside 0710E0 by rollback_x86::fighterSpriteHook.
        tagDrawFightersHook();
        return;
    }
    const DWORD tick = cross.generation ? crossTick() : UINT32_MAX;
    const bool cielLeft = g_prebattle.starterCid[0] == 2;
    submitCross(tick, cielLeft, i18n::menuQuad);
    const CrossProjection projection(tick);
    tagDrawFightersHook();
    submitCrossEffects(tick, cielLeft,
                       reinterpret_cast<void(__thiscall*)(DWORD*)>(gameImage + kSubmitSprite));
}
} // namespace intro
} // namespace mbaacc
