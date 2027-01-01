#pragma once
// TEAM BATTLE top-combat fighter outline sidecar (D3D9 PS 3.0).
// Steam PE32 11270cf2...5e6c46.
// Four call sites are observed: fighter primary submit (0x072073), main queue
// flush (0x08AEBE), batch append at the combat->UI boundary (0x1116A8), and
// final batch flush for HUD-less frames (0x1116B4). No host data is patched here.
// Device callbacks must be serialized with the host renderer (Present / Reset).
#include "../../core/pe.h"
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "state.h"
#include "outline_ps.h"

#if !defined(_MSC_VER) || !defined(_M_IX86) || defined(__AVX__)
#error TEAM outlines require MSVC x86 with FXSR/SSE2 and no AVX.
#endif

namespace team_outline {

using Bytes = const uint8_t*;
using BattleGate = bool (*)(uint32_t matchId, uint32_t roundTick) noexcept;
static_assert(sizeof(void*) == 4 && team::kSlotCount == 4);

// Lowest UI/HUD sprite-queue bucket in battle:
// - Stage BG (< 0x100), Fighters (0x10D..0x180), Large/Small Combat FX
//   (0x100..0x240), Screen Fade (0x1FA), Stage FG FX (0x258) are all < 0x2BC.
// - TEAM HUD (0x2BC..0x2C6), Stock Battle HUD (0x2C1..0x2CC), Pause Menu
//   (0x2F1), Netplay overlays (0x300+), and Round/KO banners (0x3FA..0x3FF)
//   are all >= 0x2BC.
inline constexpr uint32_t kUiBucket = 0x2BCu;

namespace detail {

enum class Phase : uint8_t {
    Idle,
    Fighters,
    PrimaryCall,
    ReadyToWalk,
    Walking,
    Spent
};

using BatchFlushFn = HRESULT(__thiscall*)(void* batch);

} // namespace detail

// --- Diagnostics & State Enums ---

enum class InitStatus : uint8_t { Uninitialized, Ready, Retryable, Unsupported, Faulted };
enum class Reject : uint8_t {
    None,
    Signature,
    Target,
    Overlap,
    Gate,
    Device,
    Capabilities,
    Formats,
    Shader,
    Reentry,
    Mode,
    Scene,
    AutoInactive,
    Generation,
    Queue,
    Primary,
    NoEmitter,
    Batch,
    Pipeline,
    TargetSurface,
    Stream,
    Texture,
    Getter,
    Setter,
    Draw,
    Restore,
    MissingFlush
};
enum class Skip : uint8_t {
    None,
    State,
    Affine,
    Texture
};
enum class Probe : uint8_t {
    None,
    Fvf,
    VertexShader,
    PixelShader,
    TexCoord,
    Transform,
    Frequency,
    Viewport,
    Target,
    Surface,
    Scissor,
    TextureOwner,
    TextureDesc,
    Constants,
    Texture,
    Sampler,
    RenderState,
    ColorMask,
    Stream
};

// Render-thread snapshot. Only scalar identities survive invalidation. Counts
// accumulate across frames, while rejection and slot details describe one capture.
struct SlotDiagnostics {
    uint32_t flags[3], diffuse, specular, depth, ordinalDelta, effectCount;
    uint32_t textureWidth, textureHeight, textureFormat;
    float edge[4];
    int16_t group;
    uint16_t sprite, effect, aux;
    uint8_t kind, blend, filter;
};

struct CaptureDiagnostics {
    Reject firstRejectReason;
    detail::Phase firstRejectPhase;
    Skip slotReason[4];
    SlotDiagnostics slots[4];
    uint32_t lastFrameSerial, match, tick, mode, epoch, sceneFlags;
    uint32_t original, frozen, alive, allowed, seen, emitting;
    uint32_t lo, used, visited, anchorBucket;
    uint32_t batch, geometry, expectedTarget, observedTarget, width, height, format;
    D3DVIEWPORT9 viewport;
    uint32_t stream, streamOffset, streamStride;
    DWORD fvf;
    uint32_t slot, stage, state;
    Probe probe;
    bool triggered;
    HRESULT failure;
};

struct Diagnostics : CaptureDiagnostics {
    InitStatus initStatus;
    bool registered;
    uint32_t site, conflict, conflictSpan, hitMask, presents, starts, armed;
    uint32_t thread, device, attemptedDraws, succeededDraws, restoreFailures, skippedSlots;
};

namespace detail {
inline Diagnostics diag{};
} // namespace detail

inline const Diagnostics& diagnostics() noexcept {
    return detail::diag;
}

namespace detail {

// --- Memory Probing & Span Cache ---

// These reads are unaligned in several stock structures. Fixed RVAs are for
// the already authenticated image. Validate each separately allocated span.
template <class T = uint32_t> inline T at(const void* base, size_t offset = 0) noexcept {
    return mbaa::load<T>(base, offset);
}

struct ReadSpan {
    uintptr_t first, end;
};

struct SpanCache {
    ReadSpan slots[8]{};
    unsigned next{};

    void clear() noexcept {
        std::memset(slots, 0, sizeof slots);
        next = 0;
    }
};

// Render-thread-only per-frame span cache, cleared at frame entry, queue walk
// start, invalidation, and device loss so cached regions never outlive one pass.
inline SpanCache* activeSpanCache = nullptr;

struct ScopedSpanCache {
    SpanCache* prev;

    explicit ScopedSpanCache(SpanCache* next) noexcept : prev(activeSpanCache) {
        activeSpanCache = next;
    }

    ScopedSpanCache(const ScopedSpanCache&) = delete;
    ScopedSpanCache& operator=(const ScopedSpanCache&) = delete;

    ~ScopedSpanCache() noexcept {
        activeSpanCache = prev;
    }
};

inline bool readable(const void* p, size_t bytes, ReadSpan* local = nullptr) noexcept {
    uintptr_t addr = reinterpret_cast<uintptr_t>(p);
    if (addr < 0x10000 || !bytes || bytes > UINTPTR_MAX - addr) {
        return false;
    }
    const uintptr_t end = addr + bytes;
    if (local && addr >= local->first && end <= local->end) {
        return true;
    }
    SpanCache* const cache = activeSpanCache;
    while (addr < end) {
        if (cache && cache->next) {
            const unsigned count = cache->next < 8u ? cache->next : 8u;
            bool hit = false;
            for (unsigned i = 0; i < count; ++i) {
                const auto& s = cache->slots[i];
                if (addr >= s.first && addr < s.end) {
                    if (local) {
                        *local = s;
                    }
                    if (end <= s.end) {
                        return true;
                    }
                    addr = s.end;
                    hit = true;
                    break;
                }
            }
            if (hit) {
                continue;
            }
        }
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(reinterpret_cast<const void*>(addr), &info, sizeof info) ||
            info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
            !(info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                              PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
            return false;
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (next <= addr) {
            return false;
        }
        if (local) {
            *local = {reinterpret_cast<uintptr_t>(info.BaseAddress), next};
        }
        if (cache) {
            cache->slots[cache->next++ & 7u] = {reinterpret_cast<uintptr_t>(info.BaseAddress),
                                                next};
        }
        addr = next;
    }
    return true;
}

inline Bytes element(Bytes base, unsigned index, size_t stride, size_t bytes) noexcept {
    const auto start = reinterpret_cast<uintptr_t>(base);
    if (!base || !stride || index > (UINTPTR_MAX - start) / stride) {
        return nullptr;
    }
    const auto p = reinterpret_cast<Bytes>(start + index * stride);
    return readable(p, bytes) ? p : nullptr;
}

// Native containers use either an array of records or a table of pointers.
inline Bytes item(Bytes list, uint32_t index, size_t bytes) noexcept {
    if (!readable(list, 16)) {
        return nullptr;
    }
    const auto n = at(list, 12);
    if (index >= n || n > 65536) {
        return nullptr;
    }
    const auto data = at<Bytes>(list, 4);
    if (at(list)) {
        const auto slot = element(data, index, 4, 4);
        const auto p = slot ? at<Bytes>(slot) : nullptr;
        return readable(p, bytes) ? p : nullptr;
    }
    const auto stride = at(list, 8);
    return stride >= bytes && stride <= 65536 ? element(data, index, stride, bytes) : nullptr;
}

// --- Render Queue & Shader Data Structures ---

struct Vertex {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};

struct Node {
    Bytes next;
    uint8_t kind, padding[3];
    Vertex v[4];
    IDirect3DTexture9* texture; // queue owns the AddRef until 111540
    uint8_t blend, filter;
    uint16_t effect, aux, unused;
};

struct Float4 {
    float x, y, z, w;
};

struct Band {
    Float4 u, v, uvBox, screenBox, ink, stepFx;
};

static_assert(sizeof(Vertex) == 0x20 && offsetof(Node, texture) == 0x88 &&
              offsetof(Node, aux) == 0x90 && sizeof(Node) == 0x94 && sizeof(Band) == 96);

struct Technique {
    Bytes entry, wrapper, handle, effect, param[3];
    uint32_t index;
};

struct Device {
    IDirect3DDevice9* dev;           // borrowed
    IDirect3DPixelShader9* shader;   // owned
    IDirect3DTexture9* partTex[4];   // owned, lazily allocated for multi-part bosses (e.g. G666)
    IDirect3DSurface9* partSurf[4];  // owned
    uint32_t partW[4], partH[4];
    uint32_t epoch, targets, techniquesEpoch;
    bool linear, mrt, argb, xrgb, blendOne, techniquesReady;
    Technique techniques[3];
};

inline constexpr unsigned kMaxPrimaryParts = 64u;

struct PrimaryPart {
    Bytes address;
    Node node;
    Band band;
    uint32_t ordinal;
};

struct InitAttempt {
    uintptr_t identity;
    uint32_t epoch, thread, remaining;
};

inline InitAttempt attempt{};
constexpr unsigned retryInterval = 60;

struct Primary {
    uint32_t slot, bucket, ordinal;
    Bytes pose;
    Float4 edge;
    uint32_t diffuse, specular;
    bool activity;
};

struct Mask {
    Bytes address;
    Node node;
    Band band;
    uint32_t bucket, ordinal;
    Float4 edge;
    uint32_t partCount, repPart;
    IDirect3DTexture9* compositeTex;
    Band compositeBand;
};

struct Registry {
    Bytes entries;
    unsigned count;

    bool load(Bytes image, unsigned rva, unsigned limit) noexcept {
        entries = at<Bytes>(image, rva);
        const auto begin = reinterpret_cast<uintptr_t>(entries), end = at(image, rva + 4);
        if (end <= begin || (end - begin) % 4 || end - begin > limit * 4 ||
            !readable(entries, end - begin)) {
            return false;
        }
        count = (end - begin) / 4;
        return true;
    }

    Bytes get(unsigned i) const noexcept {
        return i < count ? at<Bytes>(entries, 4 * i) : nullptr;
    }
};

struct Frame {
    Phase phase{};
    Bytes image{}, sentinels{}, pool{};
    IDirect3DDevice9* device{};
    uint32_t epoch{}, match{}, tick{}, frame{}, mode{}, generation{};
    uint32_t lo{}, used{}, buckets{}, seen{}, allowed = 0xFu, count{}, order[4]{};
    Primary primary{};
    Mask masks[4]{};
    PrimaryPart parts[4][kMaxPrimaryParts]{};
    Bytes uiAnchor{};
    Registry names{};
    bool namesLoaded{};
    uint8_t techVerifiedMask{};
    SpanCache spans{};

    // Reset all per-frame metadata and masks without zeroing the 64 KB parts scratch
    // buffer; parts[slot][0..partCount-1] is only read when masks[slot].address != nullptr
    // and masks[slot].partCount > 1, both cleared here and rewritten in finishPrimary.
    void reset() noexcept {
        phase = Phase::Idle;
        image = sentinels = pool = nullptr;
        device = nullptr;
        epoch = match = tick = frame = mode = generation = 0;
        lo = used = buckets = seen = count = 0;
        allowed = 0xFu;
        std::memset(order, 0, sizeof order);
        primary = {};
        for (auto& m : masks) {
            m = {};
        }
        uiAnchor = nullptr;
        names = {};
        namesLoaded = false;
        techVerifiedMask = 0;
        spans.clear();
    }
};

inline Device gpu{};
alignas(16) inline Frame frame{};
inline BattleGate battleGate = nullptr;
inline Bytes patchedImage = nullptr;
inline BatchFlushFn nativeBatchFlush = nullptr;
inline volatile LONG ownerThread = 0;
inline volatile LONG generation = 0;
inline bool busy = false; // render thread only
inline unsigned wrapperDepth = 0;

inline bool reject(Reject reason, HRESULT hr = S_OK) noexcept {
    if (diag.firstRejectReason == Reject::None) {
        diag.firstRejectReason = reason;
        diag.firstRejectPhase = frame.phase;
        diag.failure = hr;
    }
    return false;
}

inline void skipSlot(unsigned slot, Skip reason) noexcept {
    if (diag.slotReason[slot] == Skip::None) {
        diag.slotReason[slot] = reason;
        ++diag.skippedSlots;
    }
    diag.emitting &= ~(1u << slot);
}

inline bool fatalError(HRESULT hr) noexcept {
    return hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICENOTRESET ||
           hr == D3DERR_DRIVERINTERNALERROR;
}

inline bool onOwner() noexcept {
    return static_cast<DWORD>(ownerThread) == GetCurrentThreadId();
}

template <class T> inline void release(T*& object) noexcept {
    if (object) {
        auto* p = object;
        object = nullptr;
        p->Release();
    }
}

inline constexpr bool isDrawableNodeKind(uint8_t kind) noexcept {
    return kind == 1 || kind == 8 || kind == 9;
}

inline constexpr bool isAlphaTextureFormat(D3DFORMAT fmt) noexcept {
    switch (fmt) {
    case D3DFMT_A1R5G5B5:
    case D3DFMT_A8R8G8B8:
    case D3DFMT_A4R4G4B4:
    case D3DFMT_A8B8G8R8:
    case D3DFMT_A2R10G10B10:
    case D3DFMT_A2B10G10R10:
    case D3DFMT_A8L8:
    case D3DFMT_A4L4:
    case D3DFMT_A8:
    case D3DFMT_DXT1:
    case D3DFMT_DXT2:
    case D3DFMT_DXT3:
    case D3DFMT_DXT4:
    case D3DFMT_DXT5:
        return true;
    default:
        return false;
    }
}

} // namespace detail

// Only the render thread touches the sidecar. A foreign callback can revoke
// its token without dereferencing a single borrowed pointer.
inline volatile LONG g_outlineArmed = 0;
inline volatile LONG g_outlineWalking = 0;
inline void* g_outlineUiAnchor = nullptr;

inline void invalidateGeneration() noexcept {
    InterlockedExchange(&g_outlineWalking, 0);
    InterlockedExchange(&g_outlineArmed, 0);
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&g_outlineUiAnchor), nullptr);
    InterlockedIncrement(&detail::generation);
    if (detail::onOwner()) {
        detail::activeSpanCache = nullptr;
        if (!detail::busy &&
            (detail::frame.phase != detail::Phase::Idle || detail::frame.image != nullptr)) {
            detail::frame.reset();
        }
    }
}

// --- Device Lifecycle & Pixel Shader Init ---

inline void onDeviceLost() noexcept {
    invalidateGeneration();
    // Reset can interrupt a native wrapper before its post-observer runs.
    // The old owner's outstanding depth must not poison a new epoch.
    detail::wrapperDepth = 0;
    if (!detail::busy) {
        detail::frame.reset();
    }
    auto* shader = detail::gpu.shader;
    IDirect3DSurface9* surfs[4]{};
    IDirect3DTexture9* texs[4]{};
    for (unsigned i = 0; i < 4; ++i) {
        surfs[i] = detail::gpu.partSurf[i];
        texs[i] = detail::gpu.partTex[i];
    }
    detail::gpu = {};
    detail::attempt = {};
    detail::diag.initStatus = InitStatus::Uninitialized;
    InterlockedExchange(&detail::ownerThread, 0);
    for (unsigned i = 0; i < 4; ++i) {
        detail::release(surfs[i]);
        detail::release(texs[i]);
    }
    detail::release(shader);
}

inline void releaseAll() noexcept {
    onDeviceLost();
}

namespace detail {

inline InitStatus initFailure(Reject reason, HRESULT hr = D3DERR_NOTAVAILABLE) noexcept {
    reject(reason, hr);
    if (fatalError(hr)) {
        return InitStatus::Faulted;
    }
    if (hr == D3DERR_NOTAVAILABLE &&
        (reason == Reject::Capabilities || reason == Reject::Formats)) {
        return InitStatus::Unsupported;
    }
    return InitStatus::Retryable;
}

inline InitStatus initialize(Device& candidate) noexcept {
    auto* dev = candidate.dev;
    D3DCAPS9 caps{};
    D3DDEVICE_CREATION_PARAMETERS cp{};
    constexpr DWORD filters = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT;
    constexpr DWORD linear = D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR;
    constexpr DWORD mrt =
        D3DPMISCCAPS_INDEPENDENTWRITEMASKS | D3DPMISCCAPS_MRTPOSTPIXELSHADERBLENDING;
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) {
        return initFailure(Reject::Capabilities);
    }
    HRESULT hr = dev->GetCreationParameters(&cp);
    if (SUCCEEDED(hr)) {
        hr = dev->GetDeviceCaps(&caps);
    }
    if (FAILED(hr)) {
        return initFailure(Reject::Device, hr);
    }
    if ((cp.BehaviorFlags & D3DCREATE_PUREDEVICE) ||
        caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.MaxSimultaneousTextures < 4 ||
        caps.MaxPixelShader30InstructionSlots < 512 || !caps.NumSimultaneousRTs ||
        caps.NumSimultaneousRTs > 4 || !(caps.PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE) ||
        !(caps.SrcBlendCaps & D3DPBLENDCAPS_SRCALPHA) ||
        !(caps.DestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA) ||
        !(caps.TextureAddressCaps & D3DPTADDRESSCAPS_CLAMP) ||
        (caps.TextureFilterCaps & filters) != filters) {
        return initFailure(Reject::Capabilities);
    }

    IDirect3D9* api = nullptr;
    D3DDISPLAYMODE mode{};
    hr = dev->GetDirect3D(&api);
    if (SUCCEEDED(hr) && api) {
        hr = dev->GetDisplayMode(0, &mode);
    }
    if (FAILED(hr) || !api) {
        release(api);
        return initFailure(Reject::Device, FAILED(hr) ? hr : E_FAIL);
    }
    const auto supports = [&](D3DFORMAT format, DWORD usage, D3DRESOURCETYPE type) noexcept {
        if (FAILED(hr)) {
            return false;
        }
        const auto result = api->CheckDeviceFormat(cp.AdapterOrdinal, cp.DeviceType, mode.Format,
                                                   usage, type, format);
        if (FAILED(result) && result != D3DERR_NOTAVAILABLE) {
            hr = result;
        }
        return SUCCEEDED(result);
    };
    const bool alpha = supports(D3DFMT_A1R5G5B5, 0, D3DRTYPE_TEXTURE) ||
                       supports(D3DFMT_A8R8G8B8, 0, D3DRTYPE_TEXTURE);
    candidate.linear = (caps.TextureFilterCaps & linear) == linear &&
                       supports(D3DFMT_A1R5G5B5, D3DUSAGE_QUERY_FILTER, D3DRTYPE_TEXTURE);
    constexpr DWORD target = D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING;
    candidate.argb = supports(D3DFMT_A8R8G8B8, target, D3DRTYPE_TEXTURE);
    candidate.xrgb = supports(D3DFMT_X8R8G8B8, target, D3DRTYPE_TEXTURE);
    release(api);
    if (FAILED(hr)) {
        return initFailure(Reject::Formats, hr);
    }
    if (!alpha || (!candidate.argb && !candidate.xrgb)) {
        return initFailure(Reject::Formats);
    }
    candidate.targets = caps.NumSimultaneousRTs;
    candidate.mrt = (caps.PrimitiveMiscCaps & mrt) == mrt;
    candidate.blendOne = (caps.SrcBlendCaps & D3DPBLENDCAPS_ONE) != 0;
    hr = dev->CreatePixelShader(reinterpret_cast<const DWORD*>(kTeamOutlinePsBytecode),
                                &candidate.shader);
    if (FAILED(hr) || !candidate.shader) {
        return initFailure(Reject::Shader, FAILED(hr) ? hr : E_FAIL);
    }
    return InitStatus::Ready;
}

template <class Initialize>
inline void publishDevice(IDirect3DDevice9* dev, uint32_t epoch, Initialize create) noexcept {
    const DWORD tid = GetCurrentThreadId();
    if (ownerThread && !onOwner()) {
        invalidateGeneration();
        return;
    }
    ++diag.presents;
    if (!dev) {
        onDeviceLost();
        return;
    }
    if (diag.initStatus == InitStatus::Ready && gpu.shader && onOwner() && gpu.epoch == epoch &&
        gpu.dev == dev) {
        return;
    }
    if (diag.initStatus == InitStatus::Faulted && attempt.epoch == epoch) {
        return;
    }
    const auto identity = reinterpret_cast<uintptr_t>(dev);
    if (attempt.identity == identity && attempt.epoch == epoch) {
        if (diag.initStatus == InitStatus::Unsupported) {
            return;
        }
        if (diag.initStatus == InitStatus::Retryable &&
            (attempt.thread != tid || (attempt.remaining && --attempt.remaining))) {
            return;
        }
    }
    onDeviceLost();
    static_cast<CaptureDiagnostics&>(diag) = {};
    diag.thread = tid;
    diag.device = identity;
    diag.epoch = epoch;
    attempt = {identity, epoch, tid, retryInterval};
    Device candidate{};
    candidate.dev = dev;
    candidate.epoch = epoch;
    diag.initStatus = create(candidate);
    if (diag.initStatus != InitStatus::Ready || !candidate.shader) {
        release(candidate.shader);
        if (diag.initStatus == InitStatus::Ready) {
            diag.initStatus = initFailure(Reject::Shader, E_FAIL);
        }
        return;
    }
    gpu = candidate;
    InterlockedExchange(&ownerThread, static_cast<LONG>(tid));
}
} // namespace detail

inline void onDeviceReady(IDirect3DDevice9* dev, uint32_t deviceEpoch) noexcept {
    detail::publishDevice(dev, deviceEpoch, detail::initialize);
}

namespace detail {

// --- Fighter Liveness, Activity & Geometry Math ---

inline Bytes body(Bytes image, unsigned slot) noexcept {
    return image + 0x1BC374 + 0xAFC * slot;
}

inline bool living(Bytes image, unsigned slot) noexcept {
    if (!image || slot >= 4u) {
        return false;
    }
    const auto b = body(image, slot);
    // Reject inactive slots, KO'd fighters, teamExcludeCorpse targets, and zero-HP frames.
    // Do not reject settlement bit (b[0x1B1] & 0x10) unconditionally because native 0x0CD496
    // and script opcode 0xFF can set it on a living winner.
    if (!b[-4] || b[0x1B2] || b[0x175] || at<int32_t>(b, 0xB8) <= 0) {
        return false;
    }
    // Round-end defeated side (Sudden Death / Time Over / Double KO collapsed losers whose
    // 0x1B2 stays 0 and HP > 0). Native 0x0CC37A / 0x0CCE63 stores 0xFF in 0x1BB6A1 for
    // Double KO and tied timeout. Guard 0x1C513F for synthetic test images smaller than PE size.
    if ((image == patchedImage || readable(image + 0x1C513F, 1)) && image[0x1C513F]) {
        const unsigned w = image[0x1BB6A1];
        if (w == 0xFFu || (w < 2u && (slot & 1u) != w)) {
            return false;
        }
    }
    return true;
}

inline bool fightVisible(Bytes image) noexcept {
    // Allow round intro/transitions, pause (1C441F), and silhouette blackout
    // (1C4455: fighter RGB zeroed during superflash/Arc Drive, silhouette is
    // still drawn and benefits most from team outlines). Skip only when native
    // drawFighters is disabled (1C513E) or full black fade (1C9C80 alpha==FF).
    diag.sceneFlags = (at(image, mbaa::rva::battle::kMode) != team::kTeamBattleMode ? 1u : 0u) |
                      (!at(image, 0x1CA984) ? 2u : 0u) | (image[0x1C513E] ? 8u : 0u) |
                      (image[0x1C9C80 + 3] == 0xFF ? 256u : 0u);
    return !diag.sceneFlags;
}

inline float opacity(uint32_t mode, bool eligible, bool activity) noexcept {
    // AUTO's trigger was already tested before arming.
    return eligible ? team::teamOutlineTargetAlpha(mode, true, activity) : 0.f;
}

inline Float4 fighterInk(unsigned slot, float alpha) noexcept {
    return (slot & 1) ? Float4{54.f / 255.f, 145.f / 255.f, 1.f, alpha}
                      : Float4{1.f, 64.f / 255.f, 76.f / 255.f, alpha};
}

inline bool edgeActive(const Float4& e) noexcept {
    return e.x != 0 || e.y != 0 || e.z != 0 || e.w != 0;
}

inline bool finite(const Float4& e) noexcept {
    return std::isfinite(e.x) && std::isfinite(e.y) && std::isfinite(e.z) && std::isfinite(e.w);
}

inline bool tinted(uint32_t diffuse, uint32_t specular) noexcept {
    return (diffuse & 0xffffff) != 0xffffff || specular != 0;
}

inline void readActivity(Bytes b, Primary& p) noexcept {
    const uint8_t circuit = b[0xE4];
    p.activity = edgeActive(p.edge) || (circuit >= 1 && circuit <= 3) || circuit == 5 ||
                 at<uint16_t>(b, 0x194) || at<uint16_t>(b, 0x196) || b[0x1F3] || b[0x1A3] ||
                 b[0x1A0] || b[0x16E] || b[0x177] || b[0x172] || b[0x174] || at(b, 0x1A8) ||
                 b[0x1DC] || b[0x1E2] || b[0x313] == 1 || b[0x313] == 2 ||
                 tinted(p.diffuse, p.specular);
    const auto pose = p.pose;
    if (p.activity || !pose) {
        return;
    }
    const auto flags = at<Bytes>(pose, 0x38);
    if (flags && readable(flags, 0x1C) && (at(flags, 0x14) & 0x700) &&
        !(at(flags, 0x18) & 0x80000000u)) {
        p.activity = true;
        return;
    }
    const unsigned count = pose[0x40];
    const auto list = at<Bytes>(pose, 0x44);
    if (!count || !readable(list, count * 4)) {
        return;
    }
    for (unsigned i = 0; i < count; ++i) {
        const auto entry = at<Bytes>(list, 4 * i);
        if (entry && readable(entry, 4) && at(entry) == 0x33) {
            p.activity = true;
            break;
        }
    }
}

// Optional metadata enrichment mirroring 071167 / 02EA90. Never used to drop
// outlines for multi-part (group 1) or 32-bit sprites.
inline Bytes sourceOf(Bytes b, SlotDiagnostics& info) noexcept {
    const auto resources = at<Bytes>(b, 0x32C);
    if (!readable(resources, 8)) {
        return nullptr;
    }
    const auto ha = at<Bytes>(resources), cg = at<Bytes>(resources, 4);
    if (!readable(ha, 8) || !readable(cg, 0x32F8)) {
        return nullptr;
    }
    const auto pattern = item(at<Bytes>(ha, 4), at(b, 0xC), 0x38);
    if (!pattern) {
        return nullptr;
    }
    const auto pose = item(at<Bytes>(pattern, 0x34), at(b, 0x10), 0x48);
    if (!pose || pose != at<Bytes>(b, 0x31C)) {
        return nullptr;
    }
    info.group = at<int16_t>(pose);
    const unsigned id = info.sprite = at<uint16_t>(pose, 2);
    if (!info.group && id < 3000 && at(cg) <= 3000) {
        const auto index = at(cg, 0x410 + id * 4);
        if (index < at(cg)) {
            if (const auto record = element(at<Bytes>(cg, 0x32F4), index, 0x58, 0x58)) {
                info.depth = at(record, 0x2C);
            }
        }
    }
    return pose;
}

inline bool affine(const Vertex (&v)[4], Band& band) noexcept {
    const auto& a = v[0];
    if (!std::isfinite(a.rhw) || a.rhw <= 0) {
        return false;
    }
    band.screenBox = {a.x, a.y, a.x, a.y};
    float minU = a.u, minV = a.v, maxU = a.u, maxV = a.v;
    auto& box = band.screenBox;
    for (const auto& p : v) {
        if (!finite({p.x, p.y, p.z, p.rhw}) || !std::isfinite(p.u) || !std::isfinite(p.v) ||
            std::abs(p.x) > 1048576 || std::abs(p.y) > 1048576 || p.u < -1e-3f || p.v < -1e-3f ||
            p.u > 1.001f || p.v > 1.001f || p.rhw <= 0 ||
            std::abs(double(p.rhw) - a.rhw) > double(a.rhw) * 5.e-2) {
            return false;
        }
        box.x = (std::min)(box.x, p.x);
        box.y = (std::min)(box.y, p.y);
        box.z = (std::max)(box.z, p.x);
        box.w = (std::max)(box.w, p.y);
        minU = (std::min)(minU, p.u);
        minV = (std::min)(minV, p.v);
        maxU = (std::max)(maxU, p.u);
        maxV = (std::max)(maxV, p.v);
    }
    const double x1 = double(v[1].x) - a.x, y1 = double(v[1].y) - a.y;
    const double x2 = double(v[2].x) - a.x, y2 = double(v[2].y) - a.y;
    const double u1 = double(v[1].u) - a.u, t1 = double(v[1].v) - a.v;
    const double u2 = double(v[2].u) - a.u, t2 = double(v[2].v) - a.v;
    const double det = x1 * y2 - x2 * y1;
    const double uvDet = u1 * t2 - u2 * t1;
    if (std::abs(det) <= 1.e-5 * std::sqrt((x1 * x1 + y1 * y1) * (x2 * x2 + y2 * y2)) ||
        std::abs(uvDet) <= 1.e-10 || std::abs(v[3].x - x1 - v[2].x) > .5 ||
        std::abs(v[3].y - y1 - v[2].y) > .5 || std::abs(v[3].u - u1 - v[2].u) > 1.e-3 ||
        std::abs(v[3].v - t1 - v[2].v) > 1.e-3) {
        return false;
    }
    const auto row = [&](double first, double second, double origin) noexcept {
        const double x = (first * y2 - second * y1) / det;
        const double y = (second * x1 - first * x2) / det;
        return Float4{float(x), float(y), float(origin - x * a.x - y * a.y), 0};
    };
    band.u = row(u1, u2, a.u);
    band.v = row(t1, t2, a.v);
    band.uvBox = {std::clamp(minU, 0.f, 1.f), std::clamp(minV, 0.f, 1.f),
                  std::clamp(maxU, 0.f, 1.f), std::clamp(maxV, 0.f, 1.f)};
    return finite(band.u) && finite(band.v);
}

// --- D3DX Effect Technique Inspection ---

// 110179 creates a D3DX9_36 effect in *wrapper. Verify the two read-only
// ID3DXBaseEffect methods used by 11018C and 02D148 before calling either.
inline constexpr const char* labels[] = {"TecCharaDraw", "TecCharaDrawEx", "TecCharaDraw_Edge"};

inline bool namedEntry(Bytes entry, unsigned index, unsigned k) noexcept {
    const size_t span = std::strlen(labels[k]) + 1;
    return readable(entry, 12 + span) && at(entry) == index &&
           !std::memcmp(entry + 12, labels[k], span);
}

inline bool sameTechnique(const Technique& t, const Registry& names, unsigned k) noexcept {
    return t.entry && names.get(t.index) == t.entry && namedEntry(t.entry, t.index, k) &&
           at<Bytes>(t.entry, 4) == t.wrapper && at<Bytes>(t.entry, 8) == t.handle &&
           readable(t.wrapper, 4) && at<Bytes>(t.wrapper) == t.effect;
}

inline bool resolveTechnique(Technique& t, Bytes entry, unsigned i, unsigned k) noexcept {
    const auto wrapper = at<Bytes>(entry, 4), handle = at<Bytes>(entry, 8);
    if (!handle || !readable(wrapper, 4)) {
        return false;
    }
    const auto effect = at<Bytes>(wrapper);
    if (!readable(effect, 4)) {
        return false;
    }
    const auto table = at<Bytes>(effect);
    if (!readable(table, 0x38)) {
        return false;
    }
    const auto isExecutable = [](Bytes addr) noexcept {
        MEMORY_BASIC_INFORMATION info{};
        return addr && VirtualQuery(addr, &info, sizeof info) && info.State == MEM_COMMIT &&
               !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
               (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                PAGE_EXECUTE_WRITECOPY));
    };
    if (!isExecutable(at<Bytes>(table, 0x24)) || !isExecutable(at<Bytes>(table, 0x34))) {
        return false;
    }
    using FindTechnique = Bytes(WINAPI*)(Bytes, const char*);
    using FindParam = Bytes(WINAPI*)(Bytes, Bytes, const char*);
    if (at<FindTechnique>(table, 0x34)(effect, labels[k]) != handle) {
        return false;
    }
    const auto find = at<FindParam>(table, 0x24);
    Technique candidate{entry,
                        wrapper,
                        handle,
                        effect,
                        {find(effect, nullptr, "fTexelN"), find(effect, nullptr, "fTexelX"),
                         find(effect, nullptr, "fEdgeColor")},
                        i};
    const auto& h = candidate.param;
    if (!h[1] || !h[2] || h[1] == h[2] || h[0] == h[1] || h[0] == h[2]) {
        return false;
    }
    t = candidate;
    return true;
}

// Run before arming, outside native queue processing. A replaced registry
// entry, wrapper, technique or effect invalidates all three parameter handles.
inline void prepareTechniques(Bytes image) noexcept {
    SpanCache localSpans{};
    ScopedSpanCache spanGuard(&localSpans);

    Registry names{};
    if (!names.load(image, 0x3EA5E0, 1024)) {
        for (auto& t : gpu.techniques) {
            t = {};
        }
        gpu.techniquesReady = false;
        gpu.techniquesEpoch = gpu.epoch;
        return;
    }
    unsigned missing = 0;
    for (unsigned k = 0; k < 3; ++k) {
        if (!sameTechnique(gpu.techniques[k], names, k)) {
            gpu.techniques[k] = {};
            missing |= 1u << k;
        }
    }
    for (unsigned i = 1; i < names.count && missing; ++i) {
        const auto entry = names.get(i);
        if (!entry) {
            continue;
        }
        for (unsigned k = 0; k < 3; ++k) {
            if ((missing & (1u << k)) && namedEntry(entry, i, k) &&
                resolveTechnique(gpu.techniques[k], entry, i, k)) {
                missing &= ~(1u << k);
                break;
            }
        }
    }
    gpu.techniquesReady = missing == 0;
    gpu.techniquesEpoch = gpu.epoch;
}

// A context ID indexes a frame-local vector, never the technique registry.
inline const Technique* identify(Frame& f, Bytes context, bool& edgeOnly) noexcept {
    if (!readable(context, 16)) {
        return nullptr;
    }
    if (!f.namesLoaded) {
        if (!f.names.load(f.image, 0x3EA5E0, 1024)) {
            return nullptr;
        }
        f.namesLoaded = true;
    }
    const auto wrapper = at<Bytes>(context, 4), handle = at<Bytes>(context, 8);
    if (!wrapper || !handle) {
        return nullptr;
    }
    for (unsigned k = 0; k < 3; ++k) {
        auto& t = gpu.techniques[k];
        if (t.wrapper != wrapper || t.handle != handle) {
            continue;
        }
        const uint8_t bit = static_cast<uint8_t>(1u << k);
        if (!(f.techVerifiedMask & bit)) {
            if (!sameTechnique(t, f.names, k)) {
                t = {};
                gpu.techniquesReady = false;
                return nullptr;
            }
            f.techVerifiedMask |= bit;
        }
        edgeOnly = k == 2;
        return &t;
    }
    return nullptr;
}

inline Bytes effectContext(Bytes image, uint16_t id) noexcept {
    Registry contexts{};
    return id && contexts.load(image, 0x3EA544, 65536) ? contexts.get(id) : nullptr;
}

// 02EE69/AA/BE append optional N followed by X and Edge. When an unfamiliar
// shader context appears, fall back to direct alpha punch-out (stepFx.z=4.5)
// instead of dropping the fighter's outline.
inline void readEffect(Frame& f, Mask& m, bool& edgeOnly,
                       SlotDiagnostics* info = nullptr) noexcept {
    edgeOnly = false;
    m.band.stepFx = {0, 0, 4.5f, 0};
    if (!m.node.effect) {
        return;
    }
    const auto context = effectContext(f.image, m.node.effect);
    auto* t = identify(f, context, edgeOnly);
    if (!t) {
        return;
    }
    const auto list = at<Bytes>(context, 12);
    if (!readable(list, 16)) {
        return;
    }
    const auto n = at(list, 12);
    if (info) {
        info->effectCount = n;
    }
    if (n != 2 && n != 3) {
        return;
    }
    Bytes data[3]{};
    for (unsigned i = 0; i < n; ++i) {
        const auto entry = item(list, i, 16);
        if (!entry) {
            return;
        }
        const unsigned k = i + (3 - n);
        const unsigned size = k == 2 ? 16 : 8;
        data[k] = at<Bytes>(entry, 8);
        if (!t->param[k] || at<Bytes>(entry, 4) != t->param[k] || at(entry, 12) != size ||
            !readable(data[k], size)) {
            return;
        }
    }
    const float x = at<float>(data[1]), y = at<float>(data[1], 4);
    if (!std::isfinite(x) || !std::isfinite(y) || !x || !y) {
        return;
    }
    const Float4 fxEdge = at<Float4>(data[2]);
    const bool hasEdge = edgeOnly || (finite(fxEdge) && edgeActive(fxEdge)) || edgeActive(m.edge);
    m.band.stepFx = {x, y, hasEdge ? .5f : 1.5f, 0};
}

inline bool current() noexcept {
    const auto& f = frame;
    if (!g_outlineArmed || f.generation != static_cast<uint32_t>(generation) || !f.image ||
        f.image != patchedImage || f.epoch != gpu.epoch || f.device != gpu.dev || !gpu.shader ||
        diag.initStatus != InitStatus::Ready ||
        at<IDirect3DDevice9*>(f.image, mbaa::rva::d3d::kDevice) != f.device ||
        at(f.image, 0x3DC208) != f.frame) {
        return reject(Reject::Generation);
    }
    if (!battleGate || !battleGate(f.match, f.tick)) {
        return reject(Reject::Gate);
    }
    return fightVisible(f.image) || reject(Reject::Scene);
}

// --- Primary Capture & Queue Walk ---

inline Bytes queue(const Frame& f) noexcept {
    return f.image + 0x1BC2F0;
}

inline uint32_t used(const Frame& f) noexcept {
    return at(queue(f), 0x18);
}

inline Bytes head(const Frame& f, unsigned bucket) noexcept {
    return at<Bytes>(f.sentinels, 16 * bucket);
}

inline bool sameQueue(const Frame& f) noexcept {
    const auto q = queue(f);
    return at<Bytes>(q) == f.sentinels && at(q, 4) == f.buckets && at<Bytes>(q, 8) == f.pool &&
           !at(f.sentinels, 8) && at(f.sentinels, 12) == f.buckets && !f.sentinels[4] &&
           used(f) >= f.used && used(f) <= at(f.pool, 12) && at(f.pool, 12) <= 65536;
}

inline bool fighterNodeValid(const Node& n) noexcept {
    return n.kind == 1 && n.texture && n.blend <= 7 && (n.filter == 1 || n.filter == 2) && !n.aux;
}

inline bool hasVisibleVertexAlpha(const Node& n) noexcept {
    return ((n.v[0].diffuse | n.v[1].diffuse | n.v[2].diffuse | n.v[3].diffuse) >> 24) != 0u;
}

inline bool preparePrimary(Frame& f, Bytes d) noexcept {
    if (f.phase != Phase::Fighters || !sameQueue(f) || !readable(d, 0x38)) {
        return false;
    }
    Primary& p = f.primary;
    p = {};
    const auto b = at<Bytes>(d);
    while (p.slot < 4 && body(f.image, p.slot) != b) {
        ++p.slot;
    }
    if (p.slot == 4 || (f.seen & (1u << p.slot))) {
        return false;
    }
    f.seen |= 1u << p.slot;
    diag.seen = f.seen;
    diag.slot = p.slot;
    auto& info = diag.slots[p.slot];
    const int64_t bucket = int64_t(at<int32_t>(d, 0x24)) + 0x100;
    p.bucket = (bucket >= 0 && bucket < f.buckets) ? static_cast<unsigned>(bucket) : UINT32_MAX;
    p.ordinal = f.used = used(f);
    p.diffuse = info.diffuse = at(d, 0x1C);
    p.specular = info.specular = at(d, 0x20);
    info.flags[0] = at(d, 0x28);
    info.flags[1] = at(d, 0x30);
    info.flags[2] = at(d, 0x34);
    const auto edge = at<Bytes>(d, 0x2C);
    if (edge && readable(edge, 16)) {
        const Float4 e = at<Float4>(edge);
        if (finite(e)) {
            p.edge = e;
            std::memcpy(info.edge, &p.edge, sizeof p.edge);
        }
    }
    p.pose = sourceOf(b, info);
    readActivity(b, p);
    f.phase = Phase::PrimaryCall;
    return true;
}

inline bool finishPrimary(Frame& f) noexcept {
    if (f.phase != Phase::PrimaryCall || !sameQueue(f)) {
        return false;
    }
    const auto& p = f.primary;
    f.used = used(f);
    if (f.used < p.ordinal || f.used - f.lo > 8192) {
        return false;
    }
    auto& info = diag.slots[p.slot];
    const unsigned delta = info.ordinalDelta = f.used - p.ordinal;
    f.phase = Phase::Fighters;
    if (!delta) {
        return true; // native cull
    }
    if (!(f.allowed & (1u << p.slot)) || !living(f.image, p.slot)) {
        // Corpses and disallowed slots neither emit outlines nor punch holes in living fighters.
        return true;
    }

    unsigned partCount = 0;
    unsigned bestIdx = 0;
    double bestArea = -1.0;
    unsigned bestVisibleIdx = 0;
    double bestVisibleArea = -1.0;
    const unsigned limit = (std::min)(delta, kMaxPrimaryParts);
    for (unsigned i = 0; i < limit; ++i) {
        const uint32_t ord = p.ordinal + i;
        const auto candPtr = item(f.pool, ord, sizeof(Node));
        if (!candPtr || candPtr[4] != 1) {
            continue;
        }
        auto& part = f.parts[p.slot][partCount];
        part.node = at<Node>(candPtr);
        if (!fighterNodeValid(part.node)) {
            continue;
        }
        part.band = {};
        if (!affine(part.node.v, part.band)) {
            continue;
        }
        part.address = candPtr;
        part.ordinal = ord;
        const double area = double(part.band.screenBox.z - part.band.screenBox.x) *
                            double(part.band.screenBox.w - part.band.screenBox.y);
        if (area > bestArea) {
            bestArea = area;
            bestIdx = partCount;
        }
        if (hasVisibleVertexAlpha(part.node) && area > bestVisibleArea) {
            bestVisibleArea = area;
            bestVisibleIdx = partCount;
        }
        ++partCount;
    }
    if (!partCount) {
        skipSlot(p.slot, Skip::Affine);
        return true;
    }

    const unsigned chosenIdx = bestVisibleArea >= 0.0 ? bestVisibleIdx : bestIdx;
    const auto& best = f.parts[p.slot][chosenIdx];
    Mask m{};
    m.address = best.address;
    m.node = best.node;
    m.band = best.band;
    m.ordinal = best.ordinal;
    m.edge = p.edge;
    m.partCount = partCount;
    m.repPart = chosenIdx;
    // Fast-path bucket hint when the single quad went directly into p.bucket;
    // Giant Bosses / multi-part draws may remap buckets and are found in prepareWalk.
    m.bucket = (delta == 1 && p.bucket < f.buckets && head(f, p.bucket) == best.address)
                   ? p.bucket
                   : UINT32_MAX;
    info.kind = m.node.kind;
    info.blend = m.node.blend;
    info.filter = m.node.filter;
    info.effect = m.node.effect;
    info.aux = m.node.aux;
    bool edgeOnly = false;
    readEffect(f, m, edgeOnly, &info);

    const auto& v = m.node.v[0];
    uint32_t spriteAlpha = 0u;
    for (unsigned vi = 0; vi < 4u; ++vi) {
        spriteAlpha = (std::max)(spriteAlpha, m.node.v[vi].diffuse >> 24);
    }
    const uint32_t fadeAlpha = f.image[0x1C9C80 + 3];
    const bool emits = spriteAlpha > 0 && fadeAlpha < 255u;
    if (!emits) {
        return true;
    }
    const bool activity = p.activity || edgeOnly || tinted(v.diffuse, v.specular) ||
                          at(f.image, 0x1C9C60) || at(f.image, 0x1BFB60 + p.slot * 0x30C);
    const float alphaScale = (float(spriteAlpha) / 255.f) * (float(255u - fadeAlpha) / 255.f);
    m.band.ink = fighterInk(p.slot, opacity(f.mode, emits, activity) * alphaScale);
    f.masks[p.slot] = m;
    if (m.band.ink.w > 0.f) {
        diag.emitting |= 1u << p.slot;
    }
    return true;
}

inline bool stillOwned(const Frame& f, unsigned slot) noexcept {
    if (slot >= 4u) {
        return false;
    }
    const auto& m = f.masks[slot];
    if (!m.address || !(f.allowed & (1u << slot)) || !living(f.image, slot) ||
        m.ordinal < f.lo || m.ordinal >= f.used ||
        item(f.pool, m.ordinal, sizeof(Node)) != m.address ||
        std::memcmp(m.address, &m.node, sizeof(Node)) != 0) {
        return false;
    }
    if (m.partCount > 1u) {
        const unsigned count = (std::min)(m.partCount, kMaxPrimaryParts);
        for (unsigned k = 0; k < count; ++k) {
            if (k == m.repPart) {
                continue;
            }
            const auto& part = f.parts[slot][k];
            if (!part.address || part.ordinal < f.lo || part.ordinal >= f.used ||
                item(f.pool, part.ordinal, sizeof(Node)) != part.address ||
                std::memcmp(part.address, &part.node, sizeof(Node)) != 0) {
                return false;
            }
        }
    }
    return true;
}

// Read the sorted list under the native queue lock to determine exact
// front-to-back fighter draw order and locate the first UI drawable node at
// bucket >= kUiBucket so outlines draw at top combat priority, strictly under UI.
inline bool prepareWalk(Frame& f, Bytes s) noexcept {
    if (f.phase != Phase::ReadyToWalk || s != f.sentinels || !sameQueue(f)) {
        return false;
    }
    f.phase = Phase::Walking;
    f.used = diag.used = used(f);
    f.count = 0;
    f.uiAnchor = nullptr;

    unsigned expected = 0;
    bool emits = false;
    bool allBucketsKnown = true;
    uint32_t scanLo = f.buckets, scanHi = 0;
    Bytes maskAddr[4]{};
    for (unsigned i = 0; i < 4; ++i) {
        if (!f.masks[i].address) {
            continue;
        }
        if (!stillOwned(f, i)) {
            f.masks[i].address = nullptr;
            continue;
        }
        maskAddr[i] = f.masks[i].address;
        expected |= 1u << i;
        emits |= f.masks[i].band.ink.w > 0.f;
        if (f.masks[i].bucket < f.buckets) {
            scanLo = (std::min)(scanLo, f.masks[i].bucket);
            scanHi = (std::max)(scanHi, f.masks[i].bucket + 1u);
        } else {
            allBucketsKnown = false;
        }
    }
    if (!emits || !expected) {
        return reject(Reject::NoEmitter);
    }
    if (!allBucketsKnown) {
        scanLo = 0;
        scanHi = f.buckets;
    }

    ReadSpan local{};
    unsigned remaining = expected;
    uint32_t maxFighterBucket = 0;
    bool anyEmittingFound = false;
    uint32_t visited = 0;
    for (uint32_t bucket = scanLo; bucket < scanHi && remaining; ++bucket) {
        const auto end = bucket + 1u == f.buckets ? nullptr : s + (bucket + 1u) * 16;
        for (auto node = head(f, bucket); node != end; node = at<Bytes>(node)) {
            if (++visited > 65536 || !readable(node, 5, &local) || !node[4]) {
                diag.visited = visited;
                return false;
            }
            for (unsigned i = 0; i < 4; ++i) {
                const unsigned bit = 1u << i;
                if (!(remaining & bit) || node != maskAddr[i]) {
                    continue;
                }
                f.masks[i].bucket = bucket;
                f.order[f.count++] = i;
                remaining &= ~bit;
                anyEmittingFound |= f.masks[i].band.ink.w > 0.f;
                maxFighterBucket = (std::max)(maxFighterBucket, bucket);
                break;
            }
            if (!remaining) {
                break;
            }
        }
    }

    if (!f.count || !anyEmittingFound) {
        diag.visited = visited;
        return reject(Reject::NoEmitter);
    }

    const uint32_t uiStart = (std::max)(kUiBucket, maxFighterBucket + 1u);
    diag.anchorBucket = uiStart;
    for (uint32_t bucket = uiStart; bucket < f.buckets && !f.uiAnchor; ++bucket) {
        const auto end = bucket + 1u == f.buckets ? nullptr : s + (bucket + 1u) * 16;
        for (auto node = head(f, bucket); node != end; node = at<Bytes>(node)) {
            if (++visited > 65536 || !readable(node, 5, &local) || !node[4]) {
                diag.visited = visited;
                return false;
            }
            if (isDrawableNodeKind(node[4])) {
                f.uiAnchor = node;
                diag.anchorBucket = bucket;
                break;
            }
        }
    }
    diag.visited = visited;
    return true;
}

// --- D3D9 State Transaction & Outline Pass ---

struct RenderSetting {
    D3DRENDERSTATETYPE state;
    DWORD value;
};

inline constexpr RenderSetting settings[] = {{D3DRS_ALPHABLENDENABLE, TRUE},
                                             {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
                                             {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
                                             {D3DRS_BLENDOP, D3DBLENDOP_ADD},
                                             {D3DRS_SEPARATEALPHABLENDENABLE, FALSE},
                                             {D3DRS_COLORWRITEENABLE, 7},
                                             {D3DRS_ZENABLE, FALSE},
                                             {D3DRS_ZWRITEENABLE, FALSE},
                                             {D3DRS_STENCILENABLE, FALSE},
                                             {D3DRS_ALPHATESTENABLE, FALSE},
                                             {D3DRS_FOGENABLE, FALSE},
                                             {D3DRS_CULLMODE, D3DCULL_NONE},
                                             {D3DRS_FILLMODE, D3DFILL_SOLID},
                                             {D3DRS_WRAP0, 0},
                                             {D3DRS_CLIPPLANEENABLE, 0},
                                             {D3DRS_SRGBWRITEENABLE, 0},
                                             {D3DRS_COLORWRITEENABLE1, 0},
                                             {D3DRS_COLORWRITEENABLE2, 0},
                                             {D3DRS_COLORWRITEENABLE3, 0}};
inline constexpr D3DSAMPLERSTATETYPE samplerStates[] = {
    D3DSAMP_ADDRESSU,  D3DSAMP_ADDRESSV,    D3DSAMP_MINFILTER,  D3DSAMP_MAGFILTER,
    D3DSAMP_MIPFILTER, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE};
inline constexpr unsigned samplerCount = _countof(samplerStates);
inline constexpr unsigned regularStates = _countof(settings) - 3;

struct Draw {
    Band bands[4];
    IDirect3DTexture9* textures[4];
    DWORD filter[4];
    Vertex v[4];
};

inline bool intersect(RECT& rect, const RECT& limits) noexcept {
    rect.left = (std::max)(rect.left, limits.left);
    rect.top = (std::max)(rect.top, limits.top);
    rect.right = (std::min)(rect.right, limits.right);
    rect.bottom = (std::min)(rect.bottom, limits.bottom);
    return rect.left < rect.right && rect.top < rect.bottom;
}

inline bool buildDraw(const Frame& f, const RECT& bounds, unsigned fightHeight,
                      Draw& draw) noexcept {
    if (!f.count || !fightHeight || bounds.left >= bounds.right || bounds.top >= bounds.bottom) {
        return false;
    }
    const auto scale = std::clamp(float(fightHeight) / 480.f, 1.f, 4.f);
    const float inner = 1.70f * scale, outer = 2.30f * scale;
    const float pad = std::ceil(outer) + 1.f;
    RECT out{bounds.right, bounds.bottom, bounds.left, bounds.top};
    for (unsigned i = 0; i < 4; ++i) {
        auto& band = draw.bands[i];
        if (i >= f.count) {
            band = {};
            band.ink.w = -1;
            draw.textures[i] = draw.textures[0];
            draw.filter[i] = draw.filter[0];
            continue;
        }
        // The last native draw is in front and wins equal-alpha ties.
        const auto slot = f.order[f.count - 1 - i];
        const auto& m = f.masks[slot];
        if (m.compositeTex) {
            draw.textures[i] = m.compositeTex;
            draw.filter[i] = D3DTEXF_POINT;
            band = m.compositeBand;
        } else {
            draw.textures[i] = m.node.texture;
            draw.filter[i] = (m.node.filter == 2 && gpu.linear) ? D3DTEXF_LINEAR : D3DTEXF_POINT;
            band = m.band;
        }
        band.u.w = inner;
        band.v.w = outer;
        auto& box = band.screenBox;
        box.x -= pad;
        box.y -= pad;
        box.z += pad;
        box.w += pad;
        if (band.ink.w <= 0) {
            continue;
        }
        out.left = (std::min)(out.left, LONG(std::floor(box.x)));
        out.top = (std::min)(out.top, LONG(std::floor(box.y)));
        out.right = (std::max)(out.right, LONG(std::ceil(box.z)));
        out.bottom = (std::max)(out.bottom, LONG(std::ceil(box.w)));
    }
    if (!intersect(out, bounds)) {
        return false;
    }
    for (unsigned i = 0; i < 4; ++i) {
        const auto x = float((i & 1) ? out.right : out.left) - .5f;
        const auto y = float((i & 2) ? out.bottom : out.top) - .5f;
        draw.v[i] = {x, y, 0, 1, 0xFFFFFFFF, 0, x, y};
    }
    return true;
}

// A setter can fail *after* changing state. The dirty bitmasks include the
// current attempt, and unwinding never short-circuits on a second failure.
struct Transaction {
    struct TexCacheEntry {
        IDirect3DTexture9* tex;
        D3DSURFACE_DESC desc;
        bool valid;
    };

    IDirect3DDevice9* dev;
    IDirect3DPixelShader9* ps{};
    IDirect3DVertexShader9* vs{};
    IDirect3DVertexDeclaration9* vdecl{};
    IDirect3DVertexBuffer9* stream{};
    IDirect3DBaseTexture9* textures[4]{};
    IDirect3DBaseTexture9* curTextures[4]{};
    IDirect3DSurface9* targets[4]{};
    UINT offset{}, stride{}, freq = 1;
    DWORD fvf{}, texCoord{}, texTransform{};
    DWORD render[_countof(settings)]{}, curRender[_countof(settings)]{};
    DWORD samplers[4][samplerCount]{}, curSamplers[4][samplerCount]{};
    float constants[24 * 4]{};
    TexCacheEntry texCache[16]{};
    unsigned texCacheCount{};
    unsigned stateCount = regularStates;
    uint32_t dirtyTextures{}, dirtySamplers{}, dirtyStates{};
    uint8_t dirtyTss{};
    bool wroteVS{}, wroteFvf{}, wroteFreq{}, wrotePS{}, wroteConstants{}, triedDraw{};
    bool failedCall{}, fatal{};
    const uint32_t epoch = gpu.epoch;
    static_assert(_countof(settings) <= 32 && 4 * samplerCount <= 32);

    explicit Transaction(IDirect3DDevice9* device) noexcept : dev(device) {}

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    static bool check(Probe which, bool passed, unsigned stage = 0, unsigned state = 0) noexcept {
        if (!passed) {
            diag.probe = which;
            diag.stage = stage;
            diag.state = state;
        }
        return passed;
    }

    bool ok(HRESULT hr) noexcept {
        if (SUCCEEDED(hr)) {
            return true;
        }
        failedCall = true;
        fatal |= fatalError(hr);
        return reject(triedDraw ? Reject::Draw
                      : (wroteVS || wroteFvf || wroteFreq || wrotePS || wroteConstants ||
                         dirtyTextures || dirtySamplers || dirtyStates || dirtyTss)
                          ? Reject::Setter
                          : Reject::Getter,
                      hr);
    }

    void restore(HRESULT hr) noexcept {
        if (FAILED(hr)) {
            fatal = true;
            ++diag.restoreFailures;
            reject(Reject::Restore, hr);
        }
    }

    ~Transaction() noexcept {
        if (triedDraw) {
            restore(dev->SetStreamSource(0, stream, offset, stride));
        }
        if (wroteFreq) {
            restore(dev->SetStreamSourceFreq(0, freq));
        }
        if (dirtyStates) {
            for (unsigned i = stateCount; i-- > 0;) {
                if (dirtyStates & (1u << i)) {
                    restore(dev->SetRenderState(settings[i].state, render[i]));
                }
            }
        }
        if (dirtyTss & 2u) {
            restore(dev->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, texTransform));
        }
        if (dirtyTss & 1u) {
            restore(dev->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, texCoord));
        }
        if (dirtySamplers) {
            for (unsigned n = 4 * samplerCount; n-- > 0;) {
                if (dirtySamplers & (1u << n)) {
                    const unsigned i = n / samplerCount, k = n % samplerCount;
                    restore(dev->SetSamplerState(i, samplerStates[k], samplers[i][k]));
                }
            }
        }
        if (dirtyTextures) {
            for (unsigned i = 4; i-- > 0;) {
                if (dirtyTextures & (1u << i)) {
                    restore(dev->SetTexture(i, textures[i]));
                }
            }
        }
        if (wroteConstants) {
            restore(dev->SetPixelShaderConstantF(0, constants, 24));
        }
        if (wrotePS) {
            restore(dev->SetPixelShader(ps));
        }
        if (wroteFvf) {
            if (fvf) {
                restore(dev->SetFVF(fvf));
            } else {
                restore(dev->SetVertexDeclaration(vdecl));
            }
        }
        if (wroteVS) {
            restore(dev->SetVertexShader(vs));
        }
        release(stream);
        for (auto& t : textures) {
            release(t);
        }
        for (auto& surface : targets) {
            release(surface);
        }
        release(ps);
        release(vdecl);
        release(vs);
        if (fatal && dev == gpu.dev && epoch == gpu.epoch) {
            diag.initStatus = InitStatus::Faulted;
            invalidateGeneration();
        }
    }

    DWORD scissorEnabled = 0;
    RECT savedScissor{};
    bool hasScissorRect = false;

    bool setRenderState(unsigned i, DWORD val) noexcept {
        if (curRender[i] == val) {
            return true;
        }
        dirtyStates |= (1u << i);
        if (!ok(dev->SetRenderState(settings[i].state, val))) {
            return false;
        }
        curRender[i] = val;
        return true;
    }

    bool setSamplerState(unsigned stage, unsigned k, DWORD val) noexcept {
        if (curSamplers[stage][k] == val) {
            return true;
        }
        dirtySamplers |= (1u << (stage * samplerCount + k));
        if (!ok(dev->SetSamplerState(stage, samplerStates[k], val))) {
            return false;
        }
        curSamplers[stage][k] = val;
        return true;
    }

    bool setTextureState(unsigned stage, IDirect3DBaseTexture9* t) noexcept {
        if (curTextures[stage] == t) {
            return true;
        }
        dirtyTextures |= (1u << stage);
        if (!ok(dev->SetTexture(stage, t))) {
            return false;
        }
        curTextures[stage] = t;
        return true;
    }

    bool setNullVertexShader() noexcept {
        if (!wroteVS && vs) {
            wroteVS = true;
            if (!ok(dev->SetVertexShader(nullptr))) {
                return false;
            }
        }
        return true;
    }

    bool setQuadFvf() noexcept {
        if (!wroteFvf && fvf != 0x1C4) {
            wroteFvf = true;
            if (!ok(dev->SetFVF(0x1C4))) {
                return false;
            }
        }
        return true;
    }

    bool setUnitStreamFreq() noexcept {
        if (!wroteFreq && freq != 1) {
            wroteFreq = true;
            if (!ok(dev->SetStreamSourceFreq(0, 1))) {
                return false;
            }
        }
        return true;
    }

    bool setDefaultTexStage0() noexcept {
        if (!(dirtyTss & 1u) && texCoord != 0) {
            dirtyTss |= 1u;
            if (!ok(dev->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0))) {
                return false;
            }
        }
        if (!(dirtyTss & 2u) && texTransform != D3DTTFF_DISABLE) {
            dirtyTss |= 2u;
            if (!ok(dev->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE))) {
                return false;
            }
        }
        return true;
    }

    bool targetBounds(const Frame& f, RECT& bounds, unsigned& height) noexcept {
        diag.probe = Probe::Viewport;
        auto& vp = diag.viewport;
        if (!ok(dev->GetViewport(&vp)) || !vp.Width || !vp.Height) {
            return false;
        }
        D3DSURFACE_DESC first{};
        for (unsigned i = 0; i < gpu.targets; ++i) {
            auto& rt = targets[i];
            const auto hr = dev->GetRenderTarget(i, &rt);
            if (i && hr == D3DERR_NOTFOUND && !rt) {
                continue;
            }
            diag.probe = Probe::Target;
            diag.stage = i;
            if (!ok(hr) || !rt || i >= 4 || (i && !gpu.mrt)) {
                return false;
            }

            // Mirrors 08AE3B..AB. Wrapper +00/+04 are logical dimensions
            // (1280x720 on the stock path), not the padded texture extents.
            const auto handle = i < 3 ? at<Bytes>(f.image, 0x1BB5C0 + i * 4) : nullptr;
            IDirect3DSurface9* expected = nullptr;
            unsigned width = 0, logicalHeight = 0;
            if (handle) {
                if (!readable(handle, 4)) {
                    return false;
                }
                const auto wrapper = at<Bytes>(handle);
                if (!readable(wrapper, 16)) {
                    return false;
                }
                expected = at<IDirect3DSurface9*>(wrapper, 12);
                width = at(wrapper);
                logicalHeight = at(wrapper, 4);
                if (!width || !logicalHeight) {
                    return false;
                }
            } else if (!i) {
                expected = at<IDirect3DSurface9*>(f.image, 0x3CDAB8);
            }
            diag.expectedTarget = reinterpret_cast<uintptr_t>(expected);
            diag.observedTarget = reinterpret_cast<uintptr_t>(rt);
            D3DSURFACE_DESC desc{};
            if (expected && rt != expected) {
                return false;
            }
            diag.probe = Probe::Surface;
            if (!ok(rt->GetDesc(&desc))) {
                return false;
            }
            diag.width = desc.Width;
            diag.height = desc.Height;
            diag.format = desc.Format;
            if (!(desc.Usage & D3DUSAGE_RENDERTARGET) ||
                !((desc.Format == D3DFMT_A8R8G8B8 && gpu.argb) ||
                  (desc.Format == D3DFMT_X8R8G8B8 && gpu.xrgb)) ||
                !desc.Width || !desc.Height || desc.Width > 16384 || desc.Height > 16384 ||
                width > desc.Width || logicalHeight > desc.Height) {
                return false;
            }
            if (i) {
                if (desc.Format != first.Format || desc.Width != first.Width ||
                    desc.Height != first.Height) {
                    return false;
                }
                stateCount = (std::max)(stateCount, regularStates + i);
                continue;
            }
            diag.probe = Probe::Viewport;
            if (vp.X >= desc.Width || vp.Y >= desc.Height || vp.Width > desc.Width - vp.X ||
                vp.Height > desc.Height - vp.Y) {
                return false;
            }
            first = desc;
            const RECT logical{0, 0, LONG(width ? width : desc.Width),
                               LONG(logicalHeight ? logicalHeight : desc.Height)};
            const RECT viewport{LONG(vp.X), LONG(vp.Y), LONG(vp.X + vp.Width),
                                LONG(vp.Y + vp.Height)};
            bounds = logical;
            if (!intersect(bounds, viewport)) {
                return false;
            }
            height = unsigned(bounds.bottom - bounds.top);
        }
        DWORD scissor = 0;
        diag.probe = Probe::Scissor;
        if (!ok(dev->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissor))) {
            return false;
        }
        scissorEnabled = scissor;
        const HRESULT srHr = dev->GetScissorRect(&savedScissor);
        if (SUCCEEDED(srHr)) {
            hasScissorRect = true;
            return !scissor || intersect(bounds, savedScissor);
        }
        if (scissor) {
            return ok(srHr);
        }
        fatal |= fatalError(srHr);
        return !fatal;
    }

    bool verifyTexturePtr(IDirect3DTexture9* t, unsigned slot, bool recordDiag) noexcept {
        if (!t) {
            return false;
        }
        for (unsigned i = 0; i < texCacheCount; ++i) {
            if (texCache[i].tex == t) {
                if (recordDiag && texCache[i].valid) {
                    auto& info = diag.slots[slot];
                    info.textureWidth = texCache[i].desc.Width;
                    info.textureHeight = texCache[i].desc.Height;
                    info.textureFormat = texCache[i].desc.Format;
                }
                return texCache[i].valid;
            }
        }
        D3DSURFACE_DESC desc{};
        if (!readable(t, 4) || !readable(at<Bytes>(t), 18 * 4) ||
            t->GetType() != D3DRTYPE_TEXTURE || t->GetLevelCount() < 1) {
            return false;
        }
        IDirect3DDevice9* owner = nullptr;
        const bool local =
            check(Probe::TextureOwner, ok(t->GetDevice(&owner)) && owner == dev, slot);
        release(owner);
        if (!local || !check(Probe::TextureDesc, ok(t->GetLevelDesc(0, &desc)), slot)) {
            return false;
        }
        const bool valid = isAlphaTextureFormat(desc.Format) &&
                           desc.MultiSampleType == D3DMULTISAMPLE_NONE && desc.Width >= 1 &&
                           desc.Height >= 1 && desc.Width <= 16384 && desc.Height <= 16384;
        if (recordDiag) {
            auto& info = diag.slots[slot];
            info.textureWidth = desc.Width;
            info.textureHeight = desc.Height;
            info.textureFormat = desc.Format;
        }
        if (texCacheCount < _countof(texCache)) {
            texCache[texCacheCount++] = {t, desc, valid};
        }
        return valid;
    }

    bool verifyTexture(const Mask& m, unsigned slot) noexcept {
        return verifyTexturePtr(m.node.texture, slot, true);
    }

    // Composite all visible PAni parts of a multi-part fighter (e.g. Black G666's 13 parts)
    // into one per-slot A8R8G8B8 render-target mask aligned to `bounds`, so the existing
    // single-pass PS 3.0 outline shader outlines and hole-punches the entire unified silhouette.
    bool compositeMultiPart(Frame& f, unsigned slot, const RECT& bounds) noexcept {
        auto& m = f.masks[slot];
        m.compositeTex = nullptr;
        m.compositeBand = {};
        if (m.partCount <= 1u || !gpu.argb || bounds.left >= bounds.right ||
            bounds.top >= bounds.bottom) {
            return true;
        }
        const unsigned rtW = static_cast<unsigned>(bounds.right - bounds.left);
        const unsigned rtH = static_cast<unsigned>(bounds.bottom - bounds.top);
        if (!rtW || !rtH || rtW > 4096u || rtH > 4096u) {
            return true;
        }
        const unsigned partCount = (std::min)(m.partCount, kMaxPrimaryParts);
        bool validPart[kMaxPrimaryParts]{};
        unsigned validCount = 0;
        Float4 unionBox{float(bounds.right), float(bounds.bottom), float(bounds.left),
                        float(bounds.top)};
        for (unsigned k = 0; k < partCount; ++k) {
            const auto& part = f.parts[slot][k];
            if (!hasVisibleVertexAlpha(part.node)) {
                continue;
            }
            if (!verifyTexturePtr(part.node.texture, slot, false)) {
                if (failedCall) {
                    return false;
                }
                diag.probe = Probe::None;
                continue;
            }
            validPart[k] = true;
            ++validCount;
            unionBox.x = (std::min)(unionBox.x, part.band.screenBox.x);
            unionBox.y = (std::min)(unionBox.y, part.band.screenBox.y);
            unionBox.z = (std::max)(unionBox.z, part.band.screenBox.z);
            unionBox.w = (std::max)(unionBox.w, part.band.screenBox.w);
        }
        if (validCount <= 1u) {
            return true;
        }
        unionBox.x = std::clamp(unionBox.x, float(bounds.left), float(bounds.right));
        unionBox.y = std::clamp(unionBox.y, float(bounds.top), float(bounds.bottom));
        unionBox.z = std::clamp(unionBox.z, float(bounds.left), float(bounds.right));
        unionBox.w = std::clamp(unionBox.w, float(bounds.top), float(bounds.bottom));
        if (unionBox.x >= unionBox.z || unionBox.y >= unionBox.w) {
            return true;
        }
        if (!gpu.partTex[slot] || !gpu.partSurf[slot] || gpu.partW[slot] != rtW ||
            gpu.partH[slot] != rtH) {
            release(gpu.partSurf[slot]);
            release(gpu.partTex[slot]);
            gpu.partW[slot] = gpu.partH[slot] = 0;
            IDirect3DTexture9* tex = nullptr;
            IDirect3DSurface9* surf = nullptr;
            const HRESULT createHr = dev->CreateTexture(
                rtW, rtH, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex,
                nullptr);
            if (FAILED(createHr) || !tex) {
                release(tex);
                return fatalError(createHr) ? ok(createHr) : true; // graceful fallback on non-fatal errors
            }
            const HRESULT surfHr = tex->GetSurfaceLevel(0, &surf);
            if (FAILED(surfHr) || !surf) {
                release(surf);
                release(tex);
                return fatalError(surfHr) ? ok(surfHr) : true;
            }
            gpu.partTex[slot] = tex;
            gpu.partSurf[slot] = surf;
            gpu.partW[slot] = rtW;
            gpu.partH[slot] = rtH;
        }

        // Save the extra RT / depth-stencil / fixed-function TSS states modified only here.
        struct OffscreenGuard {
            Transaction& tx;
            IDirect3DSurface9* savedDs{};
            DWORD tss0ColorOp{}, tss0ColorArg1{}, tss0AlphaOp{}, tss0AlphaArg1{};
            DWORD tss1ColorOp{}, tss1AlphaOp{};
            bool swappedRt{}, clearedDs{}, changedViewport{}, changedScissor{}, changedTss{};

            explicit OffscreenGuard(Transaction& owner) noexcept : tx(owner) {}

            OffscreenGuard(const OffscreenGuard&) = delete;
            OffscreenGuard& operator=(const OffscreenGuard&) = delete;

            ~OffscreenGuard() noexcept {
                // D3D9 SetRenderTarget resets both viewport and scissor rect to the full RT extents
                // and requires depth-stencil compatibility: restore RT -> DS -> Viewport -> ScissorRect -> Scissor -> TSS.
                if (swappedRt) {
                    for (unsigned i = 0; i < gpu.targets; ++i) {
                        if (tx.targets[i] || i == 0) {
                            tx.restore(tx.dev->SetRenderTarget(i, tx.targets[i]));
                        }
                    }
                }
                if (clearedDs) {
                    tx.restore(tx.dev->SetDepthStencilSurface(savedDs));
                }
                if (swappedRt || changedViewport) {
                    tx.restore(tx.dev->SetViewport(&diag.viewport));
                }
                if (swappedRt && tx.hasScissorRect) {
                    tx.restore(tx.dev->SetScissorRect(&tx.savedScissor));
                }
                if (changedScissor) {
                    tx.restore(tx.dev->SetRenderState(D3DRS_SCISSORTESTENABLE, tx.scissorEnabled));
                }
                if (changedTss) {
                    tx.restore(tx.dev->SetTextureStageState(1, D3DTSS_ALPHAOP, tss1AlphaOp));
                    tx.restore(tx.dev->SetTextureStageState(1, D3DTSS_COLOROP, tss1ColorOp));
                    tx.restore(tx.dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, tss0AlphaArg1));
                    tx.restore(tx.dev->SetTextureStageState(0, D3DTSS_ALPHAOP, tss0AlphaOp));
                    tx.restore(tx.dev->SetTextureStageState(0, D3DTSS_COLORARG1, tss0ColorArg1));
                    tx.restore(tx.dev->SetTextureStageState(0, D3DTSS_COLOROP, tss0ColorOp));
                }
                release(savedDs);
            }
        };

        {
            OffscreenGuard offscreen(*this);
            const HRESULT dsHr = dev->GetDepthStencilSurface(&offscreen.savedDs);
            if (FAILED(dsHr) && dsHr != D3DERR_NOTFOUND) {
                return ok(dsHr);
            }
            if (!ok(dev->GetTextureStageState(0, D3DTSS_COLOROP, &offscreen.tss0ColorOp)) ||
                !ok(dev->GetTextureStageState(0, D3DTSS_COLORARG1, &offscreen.tss0ColorArg1)) ||
                !ok(dev->GetTextureStageState(0, D3DTSS_ALPHAOP, &offscreen.tss0AlphaOp)) ||
                !ok(dev->GetTextureStageState(0, D3DTSS_ALPHAARG1, &offscreen.tss0AlphaArg1)) ||
                !ok(dev->GetTextureStageState(1, D3DTSS_COLOROP, &offscreen.tss1ColorOp)) ||
                !ok(dev->GetTextureStageState(1, D3DTSS_ALPHAOP, &offscreen.tss1AlphaOp))) {
                return false;
            }

            // Detach depth-stencil before binding offscreen RT to avoid size/MSAA mismatch,
            // then clear alpha to 0.
            if (offscreen.savedDs) {
                offscreen.clearedDs = true;
                if (!ok(dev->SetDepthStencilSurface(nullptr))) {
                    return false;
                }
            }
            offscreen.swappedRt = true;
            if (!ok(dev->SetRenderTarget(0, gpu.partSurf[slot]))) {
                return false;
            }
            for (unsigned i = 1; i < gpu.targets; ++i) {
                if (targets[i] && !ok(dev->SetRenderTarget(i, nullptr))) {
                    return false;
                }
            }
            D3DVIEWPORT9 maskVp{0, 0, rtW, rtH, 0.f, 1.f};
            offscreen.changedViewport = true;
            if (!ok(dev->SetViewport(&maskVp))) {
                return false;
            }
            if (scissorEnabled) {
                offscreen.changedScissor = true;
                if (!ok(dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE))) {
                    return false;
                }
            }
            if (!ok(dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0x00000000u, 1.f, 0))) {
                return false;
            }

            // Fixed-function alpha union pass into partSurf[slot].
            if (!setNullVertexShader()) {
                return false;
            }
            if (!wrotePS && ps) {
                wrotePS = true;
                if (!ok(dev->SetPixelShader(nullptr))) {
                    return false;
                }
            }
            if (!setQuadFvf() || !setUnitStreamFreq() || !setDefaultTexStage0()) {
                return false;
            }
            offscreen.changedTss = true;
            if (!ok(dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1)) ||
                !ok(dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE)) ||
                !ok(dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1)) ||
                !ok(dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE)) ||
                !ok(dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE)) ||
                !ok(dev->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE))) {
                return false;
            }
            const DWORD srcBlend = gpu.blendOne ? D3DBLEND_ONE : D3DBLEND_SRCALPHA;
            for (unsigned i = 0; i < regularStates; ++i) {
                DWORD val = settings[i].value;
                if (settings[i].state == D3DRS_COLORWRITEENABLE) {
                    val = 0xFu; // write alpha channel into A8R8G8B8 mask RT
                } else if (settings[i].state == D3DRS_SRCBLEND) {
                    val = srcBlend;
                }
                if (!setRenderState(i, val)) {
                    return false;
                }
            }
            static_assert(samplerStates[2] == D3DSAMP_MINFILTER &&
                          samplerStates[3] == D3DSAMP_MAGFILTER);
            const DWORD baseSampler[] = {D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTEXF_POINT,
                                         D3DTEXF_POINT,     D3DTEXF_NONE,      0,
                                         0};
            for (unsigned k = 0; k < samplerCount; ++k) {
                if (!setSamplerState(0, k, baseSampler[k])) {
                    return false;
                }
            }

            triedDraw = true;
            const float offX = float(bounds.left), offY = float(bounds.top);
            for (unsigned k = 0; k < partCount; ++k) {
                if (!validPart[k]) {
                    continue;
                }
                const auto& part = f.parts[slot][k];
                if (!setTextureState(0, part.node.texture)) {
                    return false;
                }
                const DWORD wantFilter =
                    (part.node.filter == 2 && gpu.linear) ? D3DTEXF_LINEAR : D3DTEXF_POINT;
                if (!setSamplerState(0, 2, wantFilter) || !setSamplerState(0, 3, wantFilter)) {
                    return false;
                }
                Vertex shifted[4];
                for (unsigned vi = 0; vi < 4; ++vi) {
                    shifted[vi] = part.node.v[vi];
                    shifted[vi].x -= offX;
                    shifted[vi].y -= offY;
                    shifted[vi].z = 0.f;
                    shifted[vi].rhw = 1.f;
                }
                if (!ok(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, shifted, sizeof(Vertex)))) {
                    return false;
                }
            }
        }
        if (fatal) {
            return false;
        }

        Band comp{};
        comp.u = {1.f / float(rtW), 0.f, (-float(bounds.left) + .5f) / float(rtW), 0.f};
        comp.v = {0.f, 1.f / float(rtH), (-float(bounds.top) + .5f) / float(rtH), 0.f};
        comp.uvBox = {0.f, 0.f, 1.f, 1.f};
        comp.screenBox = unionBox;
        comp.ink = m.band.ink;
        comp.stepFx = {0.f, 0.f, 4.5f, 0.f};
        m.compositeTex = gpu.partTex[slot];
        m.compositeBand = comp;
        return true;
    }

    bool snapshot(Frame& f, Draw& draw) noexcept {
        if (!dev || dev != gpu.dev || dev != f.device || diag.initStatus != InitStatus::Ready ||
            !check(Probe::Fvf, ok(dev->GetFVF(&fvf))) ||
            (!fvf && !check(Probe::Fvf, ok(dev->GetVertexDeclaration(&vdecl)))) ||
            !check(Probe::VertexShader, ok(dev->GetVertexShader(&vs))) ||
            !check(Probe::PixelShader, ok(dev->GetPixelShader(&ps))) ||
            !check(Probe::TexCoord,
                   ok(dev->GetTextureStageState(0, D3DTSS_TEXCOORDINDEX, &texCoord))) ||
            !check(Probe::Transform, ok(dev->GetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                                  &texTransform))) ||
            !check(Probe::Frequency, ok(dev->GetStreamSourceFreq(0, &freq)))) {
            return reject(Reject::Pipeline);
        }
        diag.fvf = fvf;
        RECT bounds{};
        unsigned height = 0;
        if (!targetBounds(f, bounds, height)) {
            return reject(Reject::TargetSurface);
        }
        diag.probe = Probe::None;
        unsigned accepted = 0;
        bool emits = false;
        bool hasMultiPart = false;
        for (unsigned i = 0; i < f.count; ++i) {
            const auto slot = f.order[i];
            const auto& m = f.masks[slot];
            if (!verifyTexture(m, slot)) {
                if (failedCall) {
                    return false;
                }
                diag.probe = Probe::None;
                skipSlot(slot, Skip::Texture);
                continue;
            }
            f.order[accepted++] = slot;
            emits |= m.band.ink.w > 0;
            hasMultiPart |= m.partCount > 1u;
        }
        f.count = accepted;
        if (!emits) {
            return reject(Reject::NoEmitter);
        }
        if (!check(Probe::Constants, ok(dev->GetPixelShaderConstantF(0, constants, 24)))) {
            return false;
        }
        for (unsigned i = 0; i < 4; ++i) {
            if (!check(Probe::Texture, ok(dev->GetTexture(i, &textures[i])), i)) {
                return false;
            }
            curTextures[i] = textures[i];
            for (unsigned k = 0; k < samplerCount; ++k) {
                if (!check(Probe::Sampler,
                           ok(dev->GetSamplerState(i, samplerStates[k], &samplers[i][k])), i,
                           samplerStates[k])) {
                    return false;
                }
                curSamplers[i][k] = samplers[i][k];
            }
        }
        for (unsigned i = 0; i < stateCount; ++i) {
            if (!check(Probe::RenderState, ok(dev->GetRenderState(settings[i].state, &render[i])),
                       0, settings[i].state)) {
                return false;
            }
            curRender[i] = render[i];
        }
        static_assert(settings[5].state == D3DRS_COLORWRITEENABLE);
        if (!check(Probe::ColorMask, (render[5] & 7) == 7)) {
            return reject(Reject::Pipeline);
        }
        if (!check(Probe::Stream, ok(dev->GetStreamSource(0, &stream, &offset, &stride)))) {
            return false;
        }
        if (!stream) {
            // DrawIndexedPrimitiveUP clears stream 0 to NULL but some drivers keep stale
            // offset/stride values. Normalize before restoring SetStreamSource(0, NULL, 0, 0).
            offset = 0;
            stride = 0;
        } else if (!check(Probe::Stream, stride != 0)) {
            return reject(Reject::Stream);
        }
        diag.stream = reinterpret_cast<uintptr_t>(stream);
        diag.streamOffset = offset;
        diag.streamStride = stride;
        if (hasMultiPart) {
            for (unsigned i = 0; i < f.count; ++i) {
                const auto slot = f.order[i];
                if (f.masks[slot].partCount > 1u && !compositeMultiPart(f, slot, bounds)) {
                    return false;
                }
            }
        }
        if (!buildDraw(f, bounds, height, draw)) {
            return reject(Reject::NoEmitter);
        }
        return true;
    }

    void submit(const Draw& draw) noexcept {
        if (!setNullVertexShader() || !setQuadFvf()) {
            return;
        }
        wrotePS = true;
        if (!ok(dev->SetPixelShader(gpu.shader))) {
            return;
        }
        wroteConstants = true;
        if (!ok(dev->SetPixelShaderConstantF(0, &draw.bands[0].u.x, 24))) {
            return;
        }
        for (unsigned i = 0; i < 4; ++i) {
            if (!setTextureState(i, draw.textures[i])) {
                return;
            }
            const DWORD values[] = {D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, draw.filter[i],
                                    draw.filter[i],    D3DTEXF_NONE,      0,
                                    0};
            for (unsigned k = 0; k < samplerCount; ++k) {
                if (!setSamplerState(i, k, values[k])) {
                    return;
                }
            }
        }
        if (!setDefaultTexStage0()) {
            return;
        }
        for (unsigned i = 0; i < stateCount; ++i) {
            if (!setRenderState(i, settings[i].value)) {
                return;
            }
        }
        if (!setUnitStreamFreq()) {
            return;
        }
        triedDraw = true;
        ++diag.attemptedDraws;
        if (ok(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, draw.v, sizeof(Vertex)))) {
            ++diag.succeededDraws;
        }
    }
};

inline bool executeOutlinePass(Frame& f) noexcept {
    InterlockedExchange(&g_outlineWalking, 0);
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&g_outlineUiAnchor), nullptr);
    f.phase = Phase::Spent;
    if (!current() || !sameQueue(f) || used(f) != f.used) {
        return reject(Reject::Batch);
    }
    unsigned kept = 0;
    bool emits = false;
    for (unsigned i = 0; i < f.count; ++i) {
        const auto slot = f.order[i];
        if (!stillOwned(f, slot)) {
            continue;
        }
        f.order[kept++] = slot;
        emits |= f.masks[slot].band.ink.w > 0.f;
    }
    f.count = kept;
    if (!kept || !emits) {
        return reject(Reject::NoEmitter);
    }
    alignas(16) Draw draw{};
    Transaction transaction(f.device);
    if (transaction.snapshot(f, draw)) {
        transaction.submit(draw);
    }
    return false; // one attempt per frame
}

// --- Hook Observers & Public Capture API ---

template <class Observer> inline void observe(Observer observer) noexcept {
    if (!onOwner() || busy) {
        if (onOwner()) {
            reject(Reject::Reentry);
        }
        invalidateGeneration();
        return;
    }
    if (!g_outlineArmed) {
        return;
    }
    busy = true;
    bool keep = false;
    {
        ScopedSpanCache spanGuard(&frame.spans);
        keep = observer(frame);
    }
    if (!keep && frame.phase != Phase::Spent) {
        reject(Reject::Queue);
    }
    busy = false;
    if (!keep || !g_outlineArmed) {
        invalidateGeneration();
    }
}

inline void __stdcall beforePrimary(Bytes d) noexcept {
    if (onOwner()) {
        ++wrapperDepth;
    }
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 1;
        return (wrapperDepth == 1 && current() && preparePrimary(f, d)) || reject(Reject::Primary);
    });
}

inline void __stdcall afterPrimary() noexcept {
    if (onOwner() && wrapperDepth) {
        --wrapperDepth;
    }
    observe([](Frame& f) noexcept {
        return (current() && finishPrimary(f)) || reject(Reject::Primary);
    });
}

inline void __stdcall beforeQueue(Bytes s) noexcept {
    if (onOwner()) {
        ++wrapperDepth;
    }
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 4;
        // Clear spans cached during fighter capture before walking the locked queue.
        f.spans.clear();
        if (wrapperDepth != 1 || !current() || !prepareWalk(f, s)) {
            return false;
        }
        InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&g_outlineUiAnchor),
                                   const_cast<uint8_t*>(f.uiAnchor));
        InterlockedExchange(&g_outlineWalking, 1);
        return true;
    });
}

inline void __stdcall afterQueue() noexcept {
    if (onOwner() && wrapperDepth) {
        --wrapperDepth;
    }
    if (onOwner() && g_outlineArmed) {
        reject(Reject::MissingFlush);
    }
    invalidateGeneration();
}

inline void __stdcall appendUiBoundary(Bytes batch, Bytes geometry, Bytes node,
                                       Bytes argument) noexcept {
    if (!g_outlineWalking) {
        return;
    }
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 8;
        if (f.phase != Phase::Walking || argument != node || node != f.uiAnchor || !batch ||
            !geometry || !readable(batch, 0x78) || !readable(geometry, 0x14) ||
            at<Bytes>(batch, 0x14) != geometry) {
            return reject(Reject::Batch);
        }
        diag.batch = reinterpret_cast<uintptr_t>(batch);
        diag.geometry = reinterpret_cast<uintptr_t>(geometry);
        if (at(geometry) || at(geometry, 8)) {
            // Last combat batch shared state with f.uiAnchor; flush combat geometry first
            // so all combat sprites/effects are on the RT before the outline pass runs.
            if (!nativeBatchFlush) {
                return reject(Reject::Batch);
            }
            const HRESULT flushHr = nativeBatchFlush(const_cast<uint8_t*>(batch));
            if (FAILED(flushHr)) {
                f.phase = Phase::Spent;
                return reject(Reject::Draw, flushHr);
            }
            const auto rotated = at<Bytes>(batch, 0x14);
            if (!readable(rotated, 0x14) || at(rotated) || at(rotated, 8)) {
                return reject(Reject::Batch);
            }
            diag.geometry = reinterpret_cast<uintptr_t>(rotated);
        }
        return executeOutlinePass(f);
    });
}

inline void __stdcall afterFinalFlush(Bytes batch, HRESULT flushHr) noexcept {
    if (!g_outlineWalking) {
        return;
    }
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 16;
        // Only draw on HUD-less frames (no UI node >= kUiBucket). If f.uiAnchor existed
        // and was somehow missed, refuse to draw at the end so outlines never cover UI.
        if (f.phase != Phase::Walking || f.uiAnchor) {
            f.phase = Phase::Spent;
            return false;
        }
        if (FAILED(flushHr)) {
            f.phase = Phase::Spent;
            return reject(Reject::Draw, flushHr);
        }
        diag.batch = reinterpret_cast<uintptr_t>(batch);
        return executeOutlinePass(f);
    });
}

} // namespace detail

// Save all four original visibility values before TEAM's frozen-slot override.
// Keep the capture tightly scoped around the single native fighter call.
inline void beginFightersCapture(uint8_t* image, uint32_t matchId, uint32_t roundTick,
                                 uint32_t outlineMode, uint32_t matchup,
                                 const uint32_t takeoverBannerTicks[2], uint32_t frozenMask,
                                 const uint32_t origVis[4]) noexcept {
    using namespace detail;
    if (!onOwner() || busy || wrapperDepth || (g_outlineArmed && frame.phase == Phase::Fighters)) {
        if (onOwner()) {
            reject(Reject::Reentry);
        }
        invalidateGeneration();
        return;
    }
    invalidateGeneration();
    ++diag.starts;
    static_cast<CaptureDiagnostics&>(diag) = {};
    diag.match = matchId;
    diag.tick = roundTick;
    diag.mode = outlineMode;
    diag.frozen = frozenMask;
    diag.epoch = gpu.epoch;
    if (!image || image != patchedImage || !battleGate || !takeoverBannerTicks || !origVis ||
        !battleGate(matchId, roundTick)) {
        reject(Reject::Gate);
        return;
    }
    diag.lastFrameSerial = at(image, 0x3DC208);
    if (!gpu.shader || diag.initStatus != InitStatus::Ready ||
        at<IDirect3DDevice9*>(image, mbaa::rva::d3d::kDevice) != gpu.dev) {
        reject(Reject::Device);
        return;
    }
    if (outlineMode > team::kTeamOutlineLegacyMax || outlineMode == 2) {
        reject(Reject::Mode);
        return;
    }
    if (!fightVisible(image)) {
        reject(Reject::Scene);
        return;
    }
    uint32_t origMask = 0, aliveMask = 0;
    std::array<uint32_t, 4> charIds{};
    std::array<bool, 4> aliveFlags{};
    for (unsigned i = 0; i < 4; ++i) {
        if (origVis[i]) {
            origMask |= 1u << i;
        }
        const bool alive = living(image, i);
        aliveFlags[i] = alive;
        if (alive) {
            aliveMask |= 1u << i;
        }
        if (!outlineMode) {
            charIds[i] = body(image, i)[1];
        }
    }
    if (!outlineMode) {
        team::TeamConfig cfg{};
        cfg.matchup = matchup;
        diag.triggered = team::shouldShowTeamOutlineAuto(
            cfg, roundTick, charIds, aliveFlags, {takeoverBannerTicks[0], takeoverBannerTicks[1]});
        if (!diag.triggered) {
            reject(Reject::AutoInactive);
            return;
        }
    }
    auto& f = frame;
    f.image = image;
    f.generation = static_cast<uint32_t>(generation);
    f.device = gpu.dev;
    f.epoch = gpu.epoch;
    f.match = matchId;
    f.tick = roundTick;
    f.mode = team::normalizeTeamOutlineMode(outlineMode);
    f.frame = diag.lastFrameSerial;
    f.sentinels = at<Bytes>(queue(f));
    f.buckets = at(queue(f), 4);
    f.pool = at<Bytes>(queue(f), 8);
    f.spans.clear();
    bool queueOk = false;
    {
        ScopedSpanCache spanGuard(&f.spans);
        queueOk = f.buckets && f.buckets <= 0x640 && readable(f.sentinels, f.buckets * 16) &&
                  readable(f.pool, 16) && sameQueue(f);
    }
    if (!queueOk) {
        reject(Reject::Queue);
        f.reset();
        return;
    }
    f.lo = f.used = diag.lo = used(f);
    diag.original = origMask;
    diag.alive = aliveMask;
    f.allowed = diag.allowed = origMask & aliveMask & ~frozenMask;
    if (!f.allowed) {
        reject(Reject::NoEmitter);
        f.reset();
        return;
    }
    if (!gpu.techniquesReady || gpu.techniquesEpoch != gpu.epoch) {
        prepareTechniques(image);
    }
    ++diag.armed;
    f.phase = Phase::Fighters;
    InterlockedExchange(&g_outlineArmed, 1);
}

inline void endFightersCapture() noexcept {
    using namespace detail;
    if (!g_outlineArmed) {
        return;
    }
    observe([](Frame& f) noexcept {
        if (f.phase != Phase::Fighters || !current() || !sameQueue(f)) {
            return false;
        }
        f.phase = Phase::ReadyToWalk;
        return true;
    });
}

} // namespace team_outline
