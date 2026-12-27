#pragma once
// Steam PE32 11270cf2...5e6c46. Included once from runtime_team.h.
// Only the five call sites below are observed. No host data is patched here.
// Device callbacks must be serialized with the host renderer (Present / Reset).
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "team_state.h"
#include "team_outline_ps.h"

#if !defined(_MSC_VER) || !defined(_M_IX86) || defined(__AVX__)
#error TEAM outlines require MSVC x86 with FXSR/SSE2 and no AVX.
#endif

namespace team_outline {

using Bytes = const uint8_t*;
using BattleGate = bool (*)(uint32_t matchId, uint32_t roundTick) noexcept;
static_assert(sizeof(void*) == 4 && team::kSlotCount == 4);

namespace detail {

enum class Phase : uint8_t { Idle, Fighters, PrimaryCall, Effects, Closed, Walking, Pending, Spent };
} // namespace detail

enum class InitStatus : uint8_t { Uninitialized, Ready, Retryable, Unsupported, Faulted };
enum class Reject : uint8_t {
    None, Signature, Target, Overlap, Gate, Device, Capabilities, Formats, Shader, Reentry,
    Mode, Scene, AutoInactive, Generation, Queue, Primary, NoEmitter, Anchor, Batch, Prefix,
    Pipeline, TargetSurface, Stream, Texture, Getter, Setter, Draw, Restore, MissingFlush
};
enum class Skip : uint8_t { None, Descriptor, Source, Multiple, State, Affine, Effect, Texture, Overlap };
enum class Probe : uint8_t {
    None, Fvf, VertexShader, PixelShader, TexCoord, Transform, Frequency, Wrap, Clip, Srgb,
    Viewport, Target, Surface, Scissor, TextureOwner, TextureDesc, Constants, Texture, Sampler,
    RenderState, ColorMask, Stream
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
    uint32_t lo, hi, used, visited, combat, anchorBucket, baseVertex, baseIndex;
    uint32_t batch, geometry, expectedTarget, observedTarget, width, height, format;
    uint32_t expectedTexture, observedTexture;
    D3DVIEWPORT9 viewport;
    uint32_t stream, streamOffset, streamStride;
    DWORD sampler[4];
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
inline const Diagnostics& diagnostics() noexcept { return detail::diag; }

namespace detail {

// These reads are unaligned in several stock structures. Fixed RVAs are for
// the already authenticated image. Validate each separately allocated span.
template<class T = uint32_t>
inline T at(const void* base, size_t offset = 0) noexcept {
    T value;
    std::memcpy(&value, static_cast<Bytes>(base) + offset, sizeof value);
    return value;
}
struct ReadSpan { uintptr_t first, end; };
inline bool readable(const void* p, size_t bytes, ReadSpan* local = nullptr) noexcept {
    uintptr_t addr = reinterpret_cast<uintptr_t>(p);
    if (addr < 0x10000 || !bytes || bytes > UINTPTR_MAX - addr) return false;
    const uintptr_t end = addr + bytes;
    if (local && addr >= local->first && end <= local->end) return true;
    while (addr < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(reinterpret_cast<const void*>(addr), &info, sizeof info) ||
            info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
            !(info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                              PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            return false;
        const uintptr_t next = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (next <= addr) return false;
        if (local) *local = {reinterpret_cast<uintptr_t>(info.BaseAddress), next};
        addr = next;
    }
    return true;
}
inline Bytes element(Bytes base, unsigned index, size_t stride, size_t bytes) noexcept {
    const auto start = reinterpret_cast<uintptr_t>(base);
    if (!base || !stride || index > (UINTPTR_MAX - start) / stride) return nullptr;
    const auto p = reinterpret_cast<Bytes>(start + index * stride);
    return readable(p, bytes) ? p : nullptr;
}
// Native containers use either an array of records or a table of pointers.
inline Bytes item(Bytes list, uint32_t index, size_t bytes) noexcept {
    if (!readable(list, 16)) return nullptr;
    const auto n = at(list, 12);
    if (index >= n || n > 65536) return nullptr;
    const auto data = at<Bytes>(list, 4);
    if (at(list)) {
        const auto slot = element(data, index, 4, 4);
        const auto p = slot ? at<Bytes>(slot) : nullptr;
        return readable(p, bytes) ? p : nullptr;
    }
    const auto stride = at(list, 8);
    return stride >= bytes && stride <= 65536 ? element(data, index, stride, bytes) : nullptr;
}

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
struct Float4 { float x, y, z, w; };
struct Band { Float4 u, v, uvBox, screenBox, ink, stepFx; };
static_assert(sizeof(Vertex) == 0x20 && offsetof(Node, texture) == 0x88 &&
              offsetof(Node, aux) == 0x90 && sizeof(Node) == 0x94 && sizeof(Band) == 96);

struct Technique {
    Bytes entry, wrapper, handle, effect, param[3];
    uint32_t index;
};
struct Device {
    IDirect3DDevice9* dev; // borrowed
    IDirect3DPixelShader9* shader; // owned
    uint32_t epoch, targets, techniquesEpoch;
    bool linear, mrt, argb, xrgb;
    Technique techniques[3];
};
struct InitAttempt {
    uintptr_t identity;
    uint32_t epoch, thread, remaining;
};
inline InitAttempt attempt{};
constexpr unsigned retryInterval = 60;
struct Source {
    Bytes pose, record;
    uint32_t width, height;
};
struct Primary {
    uint32_t slot, bucket, ordinal;
    Bytes oldHead;
    Source source;
    Float4 edge;
    uint32_t diffuse, specular;
    enum class State : uint8_t { Skip, Verified } state;
    bool activity, opaque;
};
struct Mask {
    Bytes address;
    Node node;
    Band band;
    Source source;
    uint32_t bucket, ordinal;
    Float4 edge;
};
struct SkippedRange {
    uint32_t begin, end;
    Float4 box;
    bool bounded;
};
struct Frame {
    Phase phase;
    Bytes image, sentinels, pool;
    IDirect3DDevice9* device;
    uint32_t epoch, match, tick, frame, mode, generation;
    uint32_t lo, hi, used, buckets, seen, allowed, count, order[4];
    Primary primary;
    Mask masks[4];
    SkippedRange skipped[4];
    Bytes anchor, batch, geometry, state;
    Bytes batchFirst;
    uint32_t baseVertex, baseIndex;
    Node first;
};

inline Device gpu{};
alignas(16) inline Frame frame{};
inline BattleGate battleGate = nullptr;
inline Bytes patchedImage = nullptr;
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
    return hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICENOTRESET || hr == D3DERR_DRIVERINTERNALERROR;
}

inline bool onOwner() noexcept {
    return static_cast<DWORD>(ownerThread) == GetCurrentThreadId();
}
template<class T> inline void release(T*& object) noexcept {
    if (object) {
        auto* p = object;
        object = nullptr;
        p->Release();
    }
}

} // namespace detail

// Only the render thread touches the sidecar. A foreign callback can revoke
// its token without dereferencing a single borrowed pointer.
inline volatile LONG g_outlineArmed = 0;
inline volatile LONG g_outlineWalking = 0;

inline void invalidateGeneration() noexcept {
    InterlockedExchange(&g_outlineWalking, 0);
    InterlockedExchange(&g_outlineArmed, 0);
    InterlockedIncrement(&detail::generation);
    if (detail::onOwner() && !detail::busy) detail::frame = {};
}

inline void onDeviceLost() noexcept {
    invalidateGeneration();
    // Reset can interrupt a native wrapper before its post-observer runs.
    // The old owner's outstanding depth must not poison a new epoch.
    detail::wrapperDepth = 0;
    if (!detail::busy) detail::frame = {};
    auto* shader = detail::gpu.shader;
    detail::gpu = {};
    detail::attempt = {};
    detail::diag.initStatus = InitStatus::Uninitialized;
    InterlockedExchange(&detail::ownerThread, 0);
    detail::release(shader);
}
inline void releaseAll() noexcept { onDeviceLost(); }

namespace detail {

inline InitStatus initFailure(Reject reason, HRESULT hr = D3DERR_NOTAVAILABLE) noexcept {
    reject(reason, hr);
    if (fatalError(hr)) return InitStatus::Faulted;
    if (hr == D3DERR_NOTAVAILABLE && (reason == Reject::Capabilities || reason == Reject::Formats))
        return InitStatus::Unsupported;
    return InitStatus::Retryable;
}

inline InitStatus initialize(Device& candidate) noexcept {
    auto* dev = candidate.dev;
    D3DCAPS9 caps{};
    D3DDEVICE_CREATION_PARAMETERS cp{};
    constexpr DWORD filters = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT;
    constexpr DWORD linear = D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR;
    constexpr DWORD mrt = D3DPMISCCAPS_INDEPENDENTWRITEMASKS | D3DPMISCCAPS_MRTPOSTPIXELSHADERBLENDING;
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE))
        return initFailure(Reject::Capabilities);
    HRESULT hr = dev->GetCreationParameters(&cp);
    if (SUCCEEDED(hr)) hr = dev->GetDeviceCaps(&caps);
    if (FAILED(hr)) return initFailure(Reject::Device, hr);
    if ((cp.BehaviorFlags & D3DCREATE_PUREDEVICE) || caps.PixelShaderVersion < D3DPS_VERSION(3, 0) ||
        caps.MaxSimultaneousTextures < 4 || caps.MaxPixelShader30InstructionSlots < 512 ||
        !caps.NumSimultaneousRTs || caps.NumSimultaneousRTs > 4 ||
        !(caps.PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE) ||
        !(caps.SrcBlendCaps & D3DPBLENDCAPS_SRCALPHA) || !(caps.DestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA) ||
        !(caps.TextureAddressCaps & D3DPTADDRESSCAPS_CLAMP) ||
        (caps.TextureFilterCaps & filters) != filters) return initFailure(Reject::Capabilities);

    IDirect3D9* api = nullptr;
    D3DDISPLAYMODE mode{};
    hr = dev->GetDirect3D(&api);
    if (SUCCEEDED(hr) && api) hr = dev->GetDisplayMode(0, &mode);
    if (FAILED(hr) || !api) {
        release(api);
        return initFailure(Reject::Device, FAILED(hr) ? hr : E_FAIL);
    }
    const auto supports = [&](D3DFORMAT format, DWORD usage, D3DRESOURCETYPE type) noexcept {
        if (FAILED(hr)) return false;
        const auto result = api->CheckDeviceFormat(cp.AdapterOrdinal, cp.DeviceType, mode.Format,
                                                    usage, type, format);
        if (FAILED(result) && result != D3DERR_NOTAVAILABLE) hr = result;
        return SUCCEEDED(result);
    };
    const bool alpha = supports(D3DFMT_A1R5G5B5, 0, D3DRTYPE_TEXTURE);
    candidate.linear = (caps.TextureFilterCaps & linear) == linear &&
        supports(D3DFMT_A1R5G5B5, D3DUSAGE_QUERY_FILTER, D3DRTYPE_TEXTURE);
    constexpr DWORD target = D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING;
    candidate.argb = supports(D3DFMT_A8R8G8B8, target, D3DRTYPE_TEXTURE);
    candidate.xrgb = supports(D3DFMT_X8R8G8B8, target, D3DRTYPE_TEXTURE);
    release(api);
    if (FAILED(hr)) return initFailure(Reject::Formats, hr);
    if (!alpha || (!candidate.argb && !candidate.xrgb)) return initFailure(Reject::Formats);
    candidate.targets = caps.NumSimultaneousRTs;
    candidate.mrt = (caps.PrimitiveMiscCaps & mrt) == mrt;
    hr = dev->CreatePixelShader(reinterpret_cast<const DWORD*>(kTeamOutlinePsBytecode), &candidate.shader);
    if (FAILED(hr) || !candidate.shader) return initFailure(Reject::Shader, FAILED(hr) ? hr : E_FAIL);
    return InitStatus::Ready;
}

template<class Initialize>
inline void publishDevice(IDirect3DDevice9* dev, uint32_t epoch, Initialize create) noexcept {
    const DWORD tid = GetCurrentThreadId();
    if (ownerThread && !onOwner()) {
        invalidateGeneration();
        return;
    }
    ++diag.presents;
    if (!dev) { onDeviceLost(); return; }
    if (diag.initStatus == InitStatus::Ready && gpu.shader && onOwner() &&
        gpu.epoch == epoch && gpu.dev == dev) return;
    if (diag.initStatus == InitStatus::Faulted && attempt.epoch == epoch) return;
    const auto identity = reinterpret_cast<uintptr_t>(dev);
    if (attempt.identity == identity && attempt.epoch == epoch) {
        if (diag.initStatus == InitStatus::Unsupported) return;
        if (diag.initStatus == InitStatus::Retryable &&
            (attempt.thread != tid || (attempt.remaining && --attempt.remaining))) return;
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
        if (diag.initStatus == InitStatus::Ready) diag.initStatus = initFailure(Reject::Shader, E_FAIL);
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

inline Bytes body(Bytes image, unsigned slot) noexcept { return image + 0x1BC374 + 0xAFC * slot; }
inline bool living(Bytes b) noexcept {
    return b[-4] && !b[0x1B2] && at<int32_t>(b, 0xB8) > 0;
}
inline bool fightVisible(Bytes image) noexcept {
    // Allow round intro / entrance poses (1CA79A), round transitions (1C513F / 1C5140),
    // pause frames (1C441F) and gameplay timers (1C5130) so outlines appear from Frame 1.
    diag.sceneFlags = (at(image, 0x1CA794) != team::kTeamBattleMode ? 1u : 0u) |
        (!at(image, 0x1CA984) ? 2u : 0u) |
        (image[0x1C513E] ? 8u : 0u) |
        (image[0x1C4455] ? 128u : 0u) | (image[0x1C9C80 + 3] == 0xFF ? 256u : 0u);
    return !diag.sceneFlags;
}
inline bool autoTrigger(Bytes image, uint32_t tick, uint32_t matchup, const uint32_t* banner) noexcept {
    team::TeamConfig cfg{};
    cfg.matchup = matchup;
    std::array<uint32_t, 4> ids{};
    std::array<bool, 4> alive{};
    for (unsigned i = 0; i < 4; ++i) {
        const auto b = body(image, i);
        ids[i] = b[1];
        alive[i] = living(b);
    }
    return team::shouldShowTeamOutlineAuto(cfg, tick, ids, alive, {banner[0], banner[1]});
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
inline bool readActivity(Bytes b, Primary& p) noexcept {
    const uint8_t circuit = b[0xE4];
    p.activity = edgeActive(p.edge) || (circuit >= 1 && circuit <= 3) || circuit == 5 ||
        at<uint16_t>(b, 0x194) || at<uint16_t>(b, 0x196) || b[0x1F3] || b[0x1A3] ||
        b[0x1A0] || b[0x16E] || b[0x177] || b[0x172] || b[0x174] || at(b, 0x1A8) ||
        b[0x1DC] || b[0x1E2] || b[0x313] == 1 || b[0x313] == 2 || tinted(p.diffuse, p.specular);
    const auto pose = p.source.pose;
    ReadSpan local{};
    const auto flags = at<Bytes>(pose, 0x38);
    if (flags) {
        if (!readable(flags, 0x1C, &local)) return false;
        if ((at(flags, 0x14) & 0x700) && !(at(flags, 0x18) & 0x80000000u)) p.activity = true;
    }
    const unsigned count = pose[0x40];
    const auto list = at<Bytes>(pose, 0x44);
    if (count && !readable(list, count * 4, &local)) return false;
    for (unsigned i = 0; i < count; ++i) {
        const auto entry = at<Bytes>(list, 4 * i);
        if (!entry) continue;
        if (!readable(entry, 4, &local)) return false;
        if (at(entry) == 0x33) p.activity = true;
    }
    return true;
}

// Resolve exactly the same pattern/frame and group-0 CG as 071167 and 02EA90.
// A pose in a live slot alone does not prove it generated the accepted quad.
inline bool sourceOf(Bytes b, Source& result, SlotDiagnostics& info) noexcept {
    const auto resources = at<Bytes>(b, 0x32C);
    if (!readable(resources, 8)) return false;
    const auto ha = at<Bytes>(resources), cg = at<Bytes>(resources, 4);
    if (!readable(ha, 8) || !readable(cg, 0x32F8)) return false;
    const auto pattern = item(at<Bytes>(ha, 4), at(b, 0xC), 0x38);
    if (!pattern) return false;
    const auto pose = item(at<Bytes>(pattern, 0x34), at(b, 0x10), 0x48);
    if (!pose || pose != at<Bytes>(b, 0x31C)) return false;
    info.group = at<int16_t>(pose);
    const unsigned id = info.sprite = at<uint16_t>(pose, 2);
    if (info.group || id >= 3000 || at(cg) > 3000) return false;
    const auto index = at(cg, 0x410 + id * 4);
    if (index >= at(cg)) return false;
    const auto record = element(at<Bytes>(cg, 0x32F4), index, 0x58, 0x58);
    if (!record) return false;
    info.depth = at(record, 0x2C);
    if (at(record, 0x20) != 0 || info.depth != 8) return false;
    const auto width = int64_t(at<int32_t>(record, 0x38)) - at<int32_t>(record, 0x30) + 1;
    const auto height = int64_t(at<int32_t>(record, 0x3C)) - at<int32_t>(record, 0x34) + 1;
    if (width < 1 || height < 1 || width > 16384 || height > 16384) return false;
    result = {pose, record, static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    return true;
}

inline bool affine(const Vertex (&v)[4], Band& band) noexcept {
    const auto& a = v[0];
    band.screenBox = {a.x, a.y, a.x, a.y};
    auto& box = band.screenBox;
    for (const auto& p : v) {
        if (!finite({p.x, p.y, p.z, p.rhw}) || !std::isfinite(p.u) || !std::isfinite(p.v) ||
            std::abs(p.x) > 1048576 || std::abs(p.y) > 1048576 ||
            p.u < 0 || p.v < 0 || p.u > 1 || p.v > 1 || p.rhw <= 0 ||
            std::abs(double(p.rhw) - a.rhw) > double(a.rhw) * 1.e-5) return false;
        box.x = (std::min)(box.x, p.x);
        box.y = (std::min)(box.y, p.y);
        box.z = (std::max)(box.z, p.x);
        box.w = (std::max)(box.w, p.y);
    }
    const double x1 = double(v[1].x) - a.x, y1 = double(v[1].y) - a.y;
    const double x2 = double(v[2].x) - a.x, y2 = double(v[2].y) - a.y;
    const double u1 = double(v[1].u) - a.u, t1 = double(v[1].v) - a.v;
    const double u2 = double(v[2].u) - a.u, t2 = double(v[2].v) - a.v;
    const double det = x1 * y2 - x2 * y1;
    if (std::abs(det) <= 1.e-5 * std::sqrt((x1*x1 + y1*y1) * (x2*x2 + y2*y2)) ||
        std::abs(v[3].x - x1 - v[2].x) > .01 || std::abs(v[3].y - y1 - v[2].y) > .01 ||
        std::abs(v[3].u - u1 - v[2].u) > 1.e-5 || std::abs(v[3].v - t1 - v[2].v) > 1.e-5 ||
        u1 <= 0 || t2 <= 0 || t1 != 0 || u2 != 0 || v[3].u != v[1].u || v[3].v != v[2].v) return false;
    const auto row = [&](double first, double second, double origin) noexcept {
        const double x = (first * y2 - second * y1) / det;
        const double y = (second * x1 - first * x2) / det;
        return Float4{float(x), float(y), float(origin - x*a.x - y*a.y), 0};
    };
    band.u = row(u1, u2, a.u);
    band.v = row(t1, t2, a.v);
    band.uvBox = {a.u, a.v, v[3].u, v[3].v};
    return finite(band.u) && finite(band.v);
}

struct Registry {
    Bytes entries;
    unsigned count;
    bool load(Bytes image, unsigned rva, unsigned limit) noexcept {
        entries = at<Bytes>(image, rva);
        const auto begin = reinterpret_cast<uintptr_t>(entries), end = at(image, rva + 4);
        if (end <= begin || (end - begin) % 4 || end - begin > limit * 4 ||
            !readable(entries, end - begin)) return false;
        count = (end - begin) / 4;
        return true;
    }
    Bytes get(unsigned i) const noexcept { return i < count ? at<Bytes>(entries, 4 * i) : nullptr; }
};

// 110179 creates a D3DX9_36 effect in *wrapper. Verify the two read-only
// ID3DXBaseEffect methods used by 11018C and 02D148 before calling either.
inline constexpr const char* labels[] = {"TecCharaDraw", "TecCharaDrawEx", "TecCharaDraw_Edge"};
inline bool namedEntry(Bytes entry, unsigned index, unsigned k) noexcept {
    const size_t span = std::strlen(labels[k]) + 1;
    return readable(entry, 12 + span) && at(entry) == index && !std::memcmp(entry + 12, labels[k], span);
}
inline bool sameTechnique(const Technique& t, const Registry& names, unsigned k) noexcept {
    return t.entry && names.get(t.index) == t.entry && namedEntry(t.entry, t.index, k) &&
           at<Bytes>(t.entry, 4) == t.wrapper && at<Bytes>(t.entry, 8) == t.handle &&
           readable(t.wrapper, 4) && at<Bytes>(t.wrapper) == t.effect;
}
inline bool resolveTechnique(Technique& t, Bytes entry, unsigned i, unsigned k) noexcept {
    const auto wrapper = at<Bytes>(entry, 4), handle = at<Bytes>(entry, 8);
    if (!handle || !readable(wrapper, 4)) return false;
    const auto effect = at<Bytes>(wrapper);
    if (!readable(effect, 4)) return false;
    const auto table = at<Bytes>(effect);
    if (!readable(table, 0x38)) return false;
    const auto isExecutable = [](Bytes addr) noexcept {
        MEMORY_BASIC_INFORMATION info{};
        return addr && VirtualQuery(addr, &info, sizeof info) &&
               info.State == MEM_COMMIT && !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
               (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                PAGE_EXECUTE_WRITECOPY));
    };
    if (!isExecutable(at<Bytes>(table, 0x24)) || !isExecutable(at<Bytes>(table, 0x34))) return false;
    using FindTechnique = Bytes (WINAPI*)(Bytes, const char*);
    using FindParam = Bytes (WINAPI*)(Bytes, Bytes, const char*);
    if (at<FindTechnique>(table, 0x34)(effect, labels[k]) != handle) return false;
    const auto find = at<FindParam>(table, 0x24);
    Technique candidate{entry, wrapper, handle, effect, {
        find(effect, nullptr, "fTexelN"), find(effect, nullptr, "fTexelX"),
        find(effect, nullptr, "fEdgeColor")}, i};
    const auto& h = candidate.param;
    if (!h[1] || !h[2] || h[1] == h[2] || h[0] == h[1] || h[0] == h[2]) return false;
    t = candidate;
    return true;
}

// Run before arming, outside native queue processing. A replaced registry
// entry, wrapper, technique or effect invalidates all three parameter handles.
inline void prepareTechniques(Bytes image) noexcept {
    Registry names{};
    const bool loaded = names.load(image, 0x3EA5E0, 1024);
    bool allReady = loaded;
    for (unsigned k = 0; k < 3; ++k) {
        auto& t = gpu.techniques[k];
        if (loaded && sameTechnique(t, names, k)) continue;
        t = {};
        if (!loaded) { allReady = false; continue; }
        for (unsigned i = 1; i < names.count; ++i) {
            const auto entry = names.get(i);
            if (entry && namedEntry(entry, i, k) && resolveTechnique(t, entry, i, k)) break;
        }
        if (!t.entry) allReady = false;
    }
    gpu.techniquesEpoch = allReady ? gpu.epoch : 0;
}

// A context ID indexes a frame-local vector, never the technique registry.
inline const Technique* identify(Bytes image, Bytes context, bool& edgeOnly) noexcept {
    Registry names{};
    if (!readable(context, 16) || !names.load(image, 0x3EA5E0, 1024)) return nullptr;
    const auto wrapper = at<Bytes>(context, 4), handle = at<Bytes>(context, 8);
    if (!wrapper || !handle) return nullptr;
    for (unsigned k = 0; k < 3; ++k) {
        auto& t = gpu.techniques[k];
        if (t.wrapper != wrapper || t.handle != handle) continue;
        if (!sameTechnique(t, names, k)) {
            t = {};
            return nullptr;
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
// 02EE69/AA/BE append optional N followed by X and Edge. 10FFA0 applies
// parameters and must never be used as a lookup during capture.
inline bool readEffect(Bytes image, Mask& m, bool& edgeOnly, SlotDiagnostics* info = nullptr) noexcept {
    edgeOnly = false;
    if (!m.node.effect) {
        m.band.stepFx = {0, 0, 4.5f, 0};
        return true;
    }
    const auto context = effectContext(image, m.node.effect);
    auto* t = identify(image, context, edgeOnly);
    if (!t) return false;
    const auto list = at<Bytes>(context, 12);
    if (!readable(list, 16)) return false;
    const auto n = at(list, 12);
    if (info) info->effectCount = n;
    if (n != 2 && n != 3) return false;
    Bytes data[3]{};
    for (unsigned i = 0; i < n; ++i) {
        const auto entry = item(list, i, 16);
        if (!entry) return false;
        const unsigned k = i + (3 - n);
        const unsigned size = k == 2 ? 16 : 8;
        data[k] = at<Bytes>(entry, 8);
        if (!t->param[k] || at<Bytes>(entry, 4) != t->param[k] ||
            at(entry, 12) != size || !readable(data[k], size)) return false;
    }
    if (std::memcmp(data[2], &m.edge, 16)) return false;
    const auto& uv = m.band.uvBox;
    if (data[0] && (std::abs(at<float>(data[0]) - 4.f * uv.x) > 1e-4f ||
                    std::abs(at<float>(data[0], 4) - 4.f * uv.y) > 1e-4f)) return false;
    const float x = at<float>(data[1]), y = at<float>(data[1], 4);
    if (!std::isfinite(x) || !std::isfinite(y) || !x || !y) return false;
    m.band.stepFx = {x, y, edgeOnly || edgeActive(m.edge) ? .5f : 1.5f, 0};
    return true;
}

inline bool current() noexcept {
    const auto& f = frame;
    if (!g_outlineArmed || f.generation != static_cast<uint32_t>(generation) ||
        !f.image || f.image != patchedImage || f.epoch != gpu.epoch ||
        f.device != gpu.dev || !gpu.shader || diag.initStatus != InitStatus::Ready ||
        at<IDirect3DDevice9*>(f.image, 0x3CDB08) != f.device ||
        at(f.image, 0x3DC208) != f.frame) return reject(Reject::Generation);
    if (!battleGate || !battleGate(f.match, f.tick)) return reject(Reject::Gate);
    return fightVisible(f.image) || reject(Reject::Scene);
}
inline Bytes queue(const Frame& f) noexcept { return f.image + 0x1BC2F0; }
inline uint32_t used(const Frame& f) noexcept { return at(queue(f), 0x18); }
inline Bytes head(const Frame& f, unsigned bucket) noexcept { return at<Bytes>(f.sentinels, 16 * bucket); }
inline bool sameQueue(const Frame& f) noexcept {
    const auto q = queue(f);
    return at<Bytes>(q) == f.sentinels && at(q, 4) == f.buckets && at<Bytes>(q, 8) == f.pool &&
           !at(f.sentinels, 8) && at(f.sentinels, 12) == f.buckets && !f.sentinels[4] &&
           used(f) >= f.used && used(f) <= at(f.pool, 12) && at(f.pool, 12) <= 65536;
}
inline bool stockState(const Node& n) noexcept {
    return n.kind == 1 && n.texture && n.blend >= 1 && n.blend <= 3 &&
           (n.filter == 1 || n.filter == 2) && !n.aux;
}
inline bool preparePrimary(Frame& f, Bytes d) noexcept {
    if (f.phase != Phase::Fighters || !sameQueue(f) || !readable(d, 0x38)) return false;
    Primary& p = f.primary;
    p = {};
    const auto b = at<Bytes>(d);
    while (p.slot < 4 && body(f.image, p.slot) != b) ++p.slot;
    if (p.slot == 4 || (f.seen & (1u << p.slot))) return false;
    f.seen |= 1u << p.slot;
    diag.seen = f.seen;
    diag.slot = p.slot;
    auto& info = diag.slots[p.slot];
    const int64_t bucket = int64_t(at<int32_t>(d, 0x24)) + 0x100;
    if (bucket < 0 || bucket >= f.buckets) return false;
    p.bucket = static_cast<unsigned>(bucket);
    p.oldHead = head(f, p.bucket);
    p.ordinal = f.used = used(f);
    p.diffuse = info.diffuse = at(d, 0x1C);
    p.specular = info.specular = at(d, 0x20);
    p.opaque = d[0x18] == 1 && (p.diffuse >> 24) == 255 && !(p.specular >> 24);
    // Unsupported material still has a paired observer. The post-call decides
    // whether this was a native cull, a skipped range or corrupt queue data.
    f.phase = Phase::PrimaryCall;
    const auto edge = at<Bytes>(d, 0x2C);
    info.flags[0] = at(d, 0x28);
    info.flags[1] = at(d, 0x30);
    info.flags[2] = at(d, 0x34);
    if (!info.flags[0] && !info.flags[1] && !info.flags[2] && readable(edge, 16)) {
        p.edge = at<Float4>(edge);
        std::memcpy(info.edge, &p.edge, sizeof p.edge);
        if (finite(p.edge) && sourceOf(b, p.source, info) && readActivity(b, p))
            p.state = Primary::State::Verified;
    }
    return true;
}

inline bool finishPrimary(Frame& f) noexcept {
    if (f.phase != Phase::PrimaryCall || !sameQueue(f)) return false;
    const auto& p = f.primary;
    const auto node = head(f, p.bucket);
    f.used = used(f);
    if (f.used < p.ordinal || f.used - f.lo > 8192) return false;
    auto& info = diag.slots[p.slot];
    const unsigned delta = info.ordinalDelta = f.used - p.ordinal;
    if (!delta && node != p.oldHead) return false;
    f.phase = Phase::Fighters;
    if (!delta) return true; // native cull
    const auto skip = [&](Skip reason) noexcept {
        f.skipped[p.slot] = {p.ordinal, f.used, {}, false};
        skipSlot(p.slot, reason);
        return true;
    };
    // Group-1 parts can sort into different buckets. The locked walk must
    // still find every ordinal in the skipped range exactly once.
    if (delta > 1) return skip(Skip::Multiple);
    const auto added = item(f.pool, p.ordinal, sizeof(Node));
    if (!added || added == p.oldHead || (node != p.oldHead &&
        (node != added || at<Bytes>(node) != p.oldHead))) return false;
    if (p.state == Primary::State::Skip)
        return skip(info.flags[0] || info.flags[1] || info.flags[2] ? Skip::Descriptor : Skip::Source);
    const auto b = body(f.image, p.slot);
    if (node != added || at<Bytes>(b, 0x31C) != p.source.pose) return false;

    Mask m{};
    m.address = node;
    m.node = at<Node>(node);
    m.bucket = p.bucket;
    m.ordinal = p.ordinal;
    m.source = p.source;
    m.edge = p.edge;
    info.kind = m.node.kind;
    info.blend = m.node.blend;
    info.filter = m.node.filter;
    info.effect = m.node.effect;
    info.aux = m.node.aux;
    bool edgeOnly = false;
    if (!stockState(m.node)) return skip(Skip::State);
    if (!affine(m.node.v, m.band)) return skip(Skip::Affine);
    if (!readEffect(f.image, m, edgeOnly, &info)) return skip(Skip::Effect);
    const auto& v = m.node.v[0];
    const bool emits = (f.allowed & (1u << p.slot)) && living(b) && p.opaque && !edgeOnly &&
                       m.node.blend == 1 && (v.diffuse >> 24) == 255 && !(v.specular >> 24);
    const bool activity = p.activity || tinted(v.diffuse, v.specular) ||
                          at(f.image, 0x1C9C60) || at(f.image, 0x1BFB60 + p.slot * 0x30C);
    m.band.ink = fighterInk(p.slot, opacity(f.mode, emits, activity));
    f.masks[p.slot] = m;
    if (emits) diag.emitting |= 1u << p.slot;
    return true;
}

// Hash only ordinals. No borrowed node pointer survives in this scratch
// table. Even the initial 8000-entry indirect pool fits below 50% load.
struct Ordinal { uint32_t generation, index; };
inline Ordinal ordinals[16384]{};
inline uint32_t tableSerial = 0;
struct Interval {
    Bytes data;
    uint32_t stride;
    bool indirect;

    Bytes pointer(unsigned index) const noexcept {
        return indirect ? at<Bytes>(data, index * 4) : data + index * stride;
    }
    static unsigned hash(Bytes p) noexcept {
        return ((reinterpret_cast<uintptr_t>(p) >> 2) * 2654435761u) >> 18;
    }
    bool build(const Frame& f) noexcept {
        indirect = at(f.pool) != 0;
        stride = indirect ? 4 : at(f.pool, 8);
        data = at<Bytes>(f.pool, 4);
        if (f.hi <= f.lo || f.hi > f.used || f.hi - f.lo > 8192 ||
            (!indirect && stride != sizeof(Node)) || !readable(data, f.used * stride)) return false;
        if (!indirect) return true;
        if (!++tableSerial) {
            std::memset(ordinals, 0, sizeof ordinals);
            ++tableSerial;
        }
        for (unsigned i = f.lo; i < f.hi; ++i) {
            const auto node = pointer(i);
            if (!node) return false;
            unsigned h = hash(node);
            while (ordinals[h].generation == tableSerial) {
                if (pointer(ordinals[h].index) == node) return false;
                h = (h + 1) & 16383;
            }
            ordinals[h] = {tableSerial, i};
        }
        return true;
    }
    unsigned ordinal(const Frame& f, Bytes node) const noexcept {
        if (!indirect) {
            const auto offset = reinterpret_cast<uintptr_t>(node) - reinterpret_cast<uintptr_t>(data);
            return offset >= f.lo * stride && offset < f.hi * stride && offset % stride == 0
                ? offset / stride : UINT32_MAX;
        }
        unsigned h = hash(node);
        while (ordinals[h].generation == tableSerial) {
            if (pointer(ordinals[h].index) == node) return ordinals[h].index;
            h = (h + 1) & 16383;
        }
        return UINT32_MAX;
    }
};

inline bool projectedBox(const Vertex (&vertices)[4], Float4& box) noexcept {
    box = {vertices[0].x, vertices[0].y, vertices[0].x, vertices[0].y};
    for (const auto& p : vertices) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) ||
            std::abs(p.x) > 1048576 || std::abs(p.y) > 1048576) return false;
        box.x = (std::min)(box.x, p.x);
        box.y = (std::min)(box.y, p.y);
        box.z = (std::max)(box.z, p.x);
        box.w = (std::max)(box.w, p.y);
    }
    return true;
}
inline void protectTranslucent(SkippedRange& range, const Node& n) noexcept {
    if (n.blend == 1 && (n.v[0].diffuse >> 24) == 255 && !(n.v[0].specular >> 24)) return;
    Float4 box{};
    if (!projectedBox(n.v, box)) return;
    if (range.bounded) {
        box.x = (std::min)(box.x, range.box.x);
        box.y = (std::min)(box.y, range.box.y);
        box.z = (std::max)(box.z, range.box.z);
        box.w = (std::max)(box.w, range.box.w);
    }
    range.box = box;
    range.bounded = true;
}
inline bool overlaps(const Float4& a, const Float4& b) noexcept {
    return a.x <= b.z && b.x <= a.z && a.y <= b.w && b.y <= a.w;
}

inline bool stillOwned(const Frame& f, unsigned slot) noexcept {
    const auto& m = f.masks[slot];
    if (m.ordinal < f.lo || m.ordinal >= f.hi || item(f.pool, m.ordinal, sizeof(Node)) != m.address ||
        std::memcmp(m.address, &m.node, sizeof(Node))) return false;
    const auto b = body(f.image, slot);
    return m.source.pose == at<Bytes>(b, 0x31C) && (!m.band.ink.w || living(b));
}

// Read the sorted list under the native queue lock. Its sentinel links also
// disambiguate LIFO ties and catch a combat primitive skipped by the walker.
inline bool prepareWalk(Frame& f, Bytes s) noexcept {
    if (f.phase != Phase::Closed || s != f.sentinels || !sameQueue(f)) return false;
    f.phase = Phase::Walking;
    f.used = diag.used = used(f);
    unsigned expected = 0;
    bool emits = false;
    for (unsigned i = 0; i < 4; ++i) if (f.masks[i].address) {
        if (!stillOwned(f, i)) return false;
        expected |= 1u << i;
        emits |= f.masks[i].band.ink.w > 0;
    }
    Interval interval{};
    if (!emits) return reject(Reject::NoEmitter);
    if (!interval.build(f)) return false;
    // This region cache lives only for the locked, read-only walk. The
    // stock pool can hold thousands of individual allocations on one heap.
    ReadSpan local{};
    unsigned found = 0;
    // Generation-local bitmap includes unsupported multipart submissions.
    uint32_t seen[8192 / 32]{};
    const uint32_t targetCombat = f.hi - f.lo;
    diag.visited = diag.combat = 0;
    for (unsigned bucket = 0; bucket < f.buckets && diag.combat < targetCombat; ++bucket) {
        const auto end = bucket + 1 == f.buckets ? nullptr : s + (bucket + 1) * 16;
        for (auto node = head(f, bucket); node != end; node = at<Bytes>(node)) {
            if (++diag.visited > 65536 || !readable(node, 5, &local) || !node[4]) return false;
            const unsigned ordinal = interval.ordinal(f, node);
            if (ordinal == UINT32_MAX) continue;
            const unsigned offset = ordinal - f.lo, bit = 1u << (offset % 32);
            if (seen[offset / 32] & bit) return false;
            seen[offset / 32] |= bit;
            ++diag.combat;
            if (!f.anchor && node[4] == 1 && readable(node, sizeof(Node), &local)) {
                const auto candidate = at<Node>(node);
                // Skip untextured or non-stock combat/system effects (e.g. 0x4B0971 darken quads
                // at bucket 0x10D). Every verified fighter mask passes stockState, so f.anchor
                // still lands at or before the earliest fighter mask in bucket order.
                if (stockState(candidate)) {
                    diag.anchorBucket = bucket;
                    f.anchor = node;
                    f.first = candidate;
                }
            }
            for (auto& range : f.skipped) {
                if (ordinal < range.begin || ordinal >= range.end || node[4] != 1) continue;
                if (!readable(node, sizeof(Node), &local)) return false;
                protectTranslucent(range, at<Node>(node));
            }
            for (unsigned i = 0; i < 4; ++i) if (node == f.masks[i].address) {
                if (f.masks[i].bucket != bucket || (found & (1u << i))) return false;
                found |= 1u << i;
                f.order[f.count++] = i;
            }
            if (diag.combat == targetCombat && found == expected) break;
        }
    }
    if (!f.anchor) return reject(Reject::Anchor);
    return diag.combat == targetCombat && found == expected;
}

inline bool stateMatches(Bytes state, const Node& n) noexcept {
    return readable(state, 0x16) && at(state) == D3DPT_TRIANGLELIST && at(state, 4) == 0x1C4 &&
           at(state, 8) == sizeof(Vertex) && at<IDirect3DTexture9*>(state, 12) == n.texture &&
           state[16] == n.blend && state[17] == n.filter && at<uint16_t>(state, 18) == n.effect &&
           at<uint16_t>(state, 20) == n.aux;
}
inline bool observeAppend(Frame& f, Bytes batch, Bytes geometry, Bytes node, Bytes argument) noexcept {
    if (argument != node || !geometry) return false;
    const auto vertices = at(geometry), indices = at(geometry, 8);
    if (f.phase == Phase::Pending) {
        // A failed BeginScene can bypass 10F994 and rotate out the geometry.
        return f.batch == batch && f.geometry == geometry && node != f.anchor &&
               vertices >= f.baseVertex + 4 && indices >= f.baseIndex + 6;
    }
    if (f.phase != Phase::Walking) return false;
    if (!vertices && !indices) {
        if (!batch || at<Bytes>(batch, 0x14) != geometry) return false;
        f.batchFirst = node;
        f.batch = batch;
        f.geometry = geometry;
        f.state = at<Bytes>(batch, 0x54);
    }
    if (node != f.anchor) return true;
    f.baseVertex = diag.baseVertex = vertices;
    f.baseIndex = diag.baseIndex = indices;
    diag.batch = reinterpret_cast<uintptr_t>(batch);
    diag.geometry = reinterpret_cast<uintptr_t>(geometry);
    if (!current() || !sameQueue(f) || used(f) != f.used ||
        f.batch != batch || f.geometry != geometry || !readable(batch, 0x58) || !readable(geometry, 0x14) ||
        at<Bytes>(batch, 0x14) != geometry || at<Bytes>(batch, 0x54) != f.state ||
        at(geometry, 16) != sizeof(Vertex) || vertices > 0x200000 - 4 ||
        vertices % 4 || indices != vertices / 4 * 6 ||
        !readable(node, sizeof(Node)) || std::memcmp(node, &f.first, sizeof(Node)) ||
        !stateMatches(f.state, f.first)) return false;
    if (vertices && (!readable(f.batchFirst, sizeof(Node)) || f.batchFirst[4] != 1 ||
        !stateMatches(f.state, at<Node>(f.batchFirst)))) return false;
    f.phase = Phase::Pending;
    return true;
}

inline bool quadIndices(Bytes ib, unsigned base) noexcept {
    constexpr uint32_t pattern[] = {0, 1, 2, 3, 2, 1};
    for (unsigned i = 0; i < 6; ++i)
        if (at(ib, i * 4) != base + pattern[i]) return false;
    return true;
}
inline bool matchesDraw(const Frame& f, IDirect3DDevice9* dev, Bytes batch, unsigned prim, unsigned fx) noexcept {
    const auto geo = f.geometry;
    if (!current() || !sameQueue(f) || used(f) != f.used || dev != f.device ||
        batch != f.batch || fx != f.first.effect || !prim || prim > 0x100000 ||
        !readable(batch, 0x58) || !readable(geo, 0x14) ||
        at<Bytes>(batch, 0x14) != geo || at<Bytes>(batch, 0x54) != f.state ||
        !stateMatches(f.state, f.first) || at(geo, 16) != sizeof(Vertex) ||
        at(geo) < f.baseVertex + 4 || at(geo, 8) < f.baseIndex + 6 || at(geo, 8) != prim * 3) return false;
    const auto vb = at<Bytes>(geo, 4), ib = at<Bytes>(geo, 12);
    if (!readable(vb, (f.baseVertex + 4) * sizeof(Vertex)) ||
        !readable(ib, (f.baseIndex + 6) * 4) ||
        std::memcmp(vb + f.baseVertex * sizeof(Vertex), f.first.v, sizeof(f.first.v)) ||
        !quadIndices(ib + f.baseIndex * 4, f.baseVertex)) return false;
    if (f.baseVertex && (!readable(f.batchFirst, sizeof(Node)) ||
        std::memcmp(vb, f.batchFirst + offsetof(Node, v), sizeof(f.first.v)))) return false;
    for (unsigned i = 0; i < f.count; ++i)
        if (!stillOwned(f, f.order[i])) return false;
    return true;
}

struct RenderSetting { D3DRENDERSTATETYPE state; DWORD value; };
inline constexpr RenderSetting settings[] = {
    {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
    {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
    {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 7},
    {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
    {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE},
    {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID},
    {D3DRS_COLORWRITEENABLE1, 0}, {D3DRS_COLORWRITEENABLE2, 0}, {D3DRS_COLORWRITEENABLE3, 0}
};
inline constexpr D3DSAMPLERSTATETYPE samplerStates[] = {
    D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER,
    D3DSAMP_MIPFILTER, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE
};
inline constexpr unsigned samplerCount = _countof(samplerStates);
inline constexpr unsigned regularStates = _countof(settings) - 3;

struct Draw {
    Band bands[4];
    IDirect3DTexture9* textures[4];
    DWORD filter[4];
    Vertex v[4];
};

// The pre-effect hook runs before the entire batch. It may precede a
// coalesced background prefix only when every indexed quad is disjoint
// from every padded emitter. Never flush or reorder the native queue here.
inline bool prefixClear(const Frame& f, const Draw& draw) noexcept {
    if (!f.baseVertex) return true;
    const auto vb = at<Bytes>(f.geometry, 4), ib = at<Bytes>(f.geometry, 12);
    if (!readable(vb, f.baseVertex * sizeof(Vertex)) || !readable(ib, f.baseIndex * 4)) return false;
    for (unsigned base = 0; base < f.baseVertex; base += 4) {
        Vertex quad[4];
        std::memcpy(quad, vb + base * sizeof(Vertex), sizeof quad);
        Float4 box{};
        if (!quadIndices(ib + base / 4 * 24, base) || !projectedBox(quad, box)) return false;
        for (const auto& band : draw.bands)
            if (band.ink.w > 0 && overlaps(band.screenBox, box)) return false;
    }
    return true;
}

inline bool intersect(RECT& rect, const RECT& limits) noexcept {
    rect.left = (std::max)(rect.left, limits.left);
    rect.top = (std::max)(rect.top, limits.top);
    rect.right = (std::min)(rect.right, limits.right);
    rect.bottom = (std::min)(rect.bottom, limits.bottom);
    return rect.left < rect.right && rect.top < rect.bottom;
}
inline bool buildDraw(const Frame& f, const RECT& bounds, unsigned fightHeight, Draw& draw) noexcept {
    if (!f.count || !fightHeight || bounds.left >= bounds.right || bounds.top >= bounds.bottom) return false;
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
        draw.textures[i] = m.node.texture;
        draw.filter[i] = m.node.filter == 1 ? D3DTEXF_POINT : D3DTEXF_LINEAR;
        band = m.band;
        band.u.w = inner;
        band.v.w = outer;
        auto& box = band.screenBox;
        box.x -= pad;
        box.y -= pad;
        box.z += pad;
        box.w += pad;
        for (const auto& range : f.skipped) {
            if (band.ink.w > 0 && range.bounded && overlaps(box, range.box)) {
                band.ink.w = 0; // keep this verified center as an occluder
                skipSlot(slot, Skip::Overlap);
            }
        }
        if (band.ink.w <= 0) continue;
        out.left = (std::min)(out.left, LONG(std::floor(box.x)));
        out.top = (std::min)(out.top, LONG(std::floor(box.y)));
        out.right = (std::max)(out.right, LONG(std::ceil(box.z)));
        out.bottom = (std::max)(out.bottom, LONG(std::ceil(box.w)));
    }
    if (!intersect(out, bounds)) return false;
    for (unsigned i = 0; i < 4; ++i) {
        const auto x = float((i & 1) ? out.right : out.left) - .5f;
        const auto y = float((i & 2) ? out.bottom : out.top) - .5f;
        draw.v[i] = {x, y, 0, 1, 0xFFFFFFFF, 0, x, y};
    }
    return true;
}

// A setter can fail *after* changing state. The counters include the
// current attempt, and unwinding never short-circuits on a second failure.
struct Transaction {
    IDirect3DDevice9* dev;
    IDirect3DPixelShader9* ps{};
    IDirect3DVertexShader9* vs{};
    IDirect3DVertexBuffer9* stream{};
    IDirect3DBaseTexture9* textures[4]{};
    IDirect3DSurface9* targets[4]{};
    UINT offset{}, stride{};
    DWORD render[_countof(settings)]{}, samplers[4][samplerCount]{};
    float constants[24 * 4]{};
    unsigned stateCount = regularStates;
    unsigned writtenTextures{}, writtenSamplers{}, writtenStates{};
    bool wrotePS{}, wroteConstants{}, triedDraw{}, failedCall{}, fatal{};
    const uint32_t epoch = gpu.epoch;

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
        if (SUCCEEDED(hr)) return true;
        failedCall = true;
        fatal |= fatalError(hr);
        return reject(triedDraw ? Reject::Draw : wrotePS ? Reject::Setter : Reject::Getter, hr);
    }
    void restore(HRESULT hr) noexcept {
        if (FAILED(hr)) {
            fatal = true;
            ++diag.restoreFailures;
            reject(Reject::Restore, hr);
        }
    }
    ~Transaction() noexcept {
        if (triedDraw) restore(dev->SetStreamSource(0, stream, offset, stride));
        while (writtenStates) {
            const auto i = --writtenStates;
            restore(dev->SetRenderState(settings[i].state, render[i]));
        }
        while (writtenSamplers) {
            const auto n = --writtenSamplers, i = n / samplerCount, k = n % samplerCount;
            restore(dev->SetSamplerState(i, samplerStates[k], samplers[i][k]));
        }
        while (writtenTextures) {
            const auto i = --writtenTextures;
            restore(dev->SetTexture(i, textures[i]));
        }
        if (wroteConstants) restore(dev->SetPixelShaderConstantF(0, constants, 24));
        if (wrotePS) restore(dev->SetPixelShader(ps));
        release(stream);
        for (auto& t : textures) release(t);
        for (auto& surface : targets) release(surface);
        release(ps);
        release(vs);
        if (fatal && dev == gpu.dev && epoch == gpu.epoch) {
            diag.initStatus = InitStatus::Faulted;
            invalidateGeneration();
        }
    }

    bool targetBounds(const Frame& f, RECT& bounds, unsigned& height) noexcept {
        diag.probe = Probe::Viewport;
        auto& vp = diag.viewport;
        if (!ok(dev->GetViewport(&vp)) || !vp.Width || !vp.Height) return false;
        D3DSURFACE_DESC first{};
        for (unsigned i = 0; i < gpu.targets; ++i) {
            auto& rt = targets[i];
            const auto hr = dev->GetRenderTarget(i, &rt);
            if (i && hr == D3DERR_NOTFOUND && !rt) continue;
            diag.probe = Probe::Target;
            diag.stage = i;
            if (!ok(hr) || !rt || i >= 4 || (i && !gpu.mrt)) return false;

            // Mirrors 08AE3B..AB. Wrapper +00/+04 are logical dimensions
            // (1280x720 on the stock path), not the padded texture extents.
            const auto handle = i < 3 ? at<Bytes>(f.image, 0x1BB5C0 + i * 4) : nullptr;
            IDirect3DSurface9* expected = nullptr;
            unsigned width = 0, logicalHeight = 0;
            if (handle) {
                if (!readable(handle, 4)) return false;
                const auto wrapper = at<Bytes>(handle);
                if (!readable(wrapper, 16)) return false;
                expected = at<IDirect3DSurface9*>(wrapper, 12);
                width = at(wrapper);
                logicalHeight = at(wrapper, 4);
                if (!width || !logicalHeight) return false;
            } else if (!i) {
                expected = at<IDirect3DSurface9*>(f.image, 0x3CDAB8);
            }
            diag.expectedTarget = reinterpret_cast<uintptr_t>(expected);
            diag.observedTarget = reinterpret_cast<uintptr_t>(rt);
            D3DSURFACE_DESC desc{};
            if (expected && rt != expected) return false;
            diag.probe = Probe::Surface;
            if (!ok(rt->GetDesc(&desc))) return false;
            diag.width = desc.Width;
            diag.height = desc.Height;
            diag.format = desc.Format;
            if (!(desc.Usage & D3DUSAGE_RENDERTARGET) ||
                !((desc.Format == D3DFMT_A8R8G8B8 && gpu.argb) || (desc.Format == D3DFMT_X8R8G8B8 && gpu.xrgb)) ||
                !desc.Width || !desc.Height || desc.Width > 16384 || desc.Height > 16384 ||
                width > desc.Width || logicalHeight > desc.Height) return false;
            if (i) {
                if (desc.Format != first.Format || desc.Width != first.Width || desc.Height != first.Height)
                    return false;
                stateCount = (std::max)(stateCount, regularStates + i);
                continue;
            }
            diag.probe = Probe::Viewport;
            if (vp.X >= desc.Width || vp.Y >= desc.Height || vp.Width > desc.Width - vp.X ||
                vp.Height > desc.Height - vp.Y) return false;
            first = desc;
            const RECT logical{0, 0, LONG(width ? width : desc.Width), LONG(logicalHeight ? logicalHeight : desc.Height)};
            const RECT viewport{LONG(vp.X), LONG(vp.Y), LONG(vp.X + vp.Width), LONG(vp.Y + vp.Height)};
            bounds = logical;
            if (!intersect(bounds, viewport)) return false;
            height = unsigned(bounds.bottom - bounds.top);
        }
        DWORD scissor = 0;
        diag.probe = Probe::Scissor;
        if (!ok(dev->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissor))) return false;
        RECT clip{};
        return !scissor || (ok(dev->GetScissorRect(&clip)) && intersect(bounds, clip));
    }

    bool verifyTexture(const Mask& m, unsigned slot) noexcept {
        auto* t = m.node.texture;
        D3DSURFACE_DESC desc{};
        if ((m.node.filter == 2 && !gpu.linear) || !readable(t, 4) || !readable(at<Bytes>(t), 18 * 4) ||
            t->GetType() != D3DRTYPE_TEXTURE || t->GetLevelCount() != 1) return false;
        IDirect3DDevice9* owner = nullptr;
        const bool local = check(Probe::TextureOwner, ok(t->GetDevice(&owner)) && owner == dev, slot);
        release(owner);
        if (!local || !check(Probe::TextureDesc, ok(t->GetLevelDesc(0, &desc)), slot)) return false;
        auto& info = diag.slots[slot];
        info.textureWidth = desc.Width;
        info.textureHeight = desc.Height;
        info.textureFormat = desc.Format;
        if (desc.Format != D3DFMT_A1R5G5B5 ||
            desc.MultiSampleType != D3DMULTISAMPLE_NONE ||
            desc.Width < 16 || desc.Height < 16 || desc.Width > 16384 || desc.Height > 16384 ||
            desc.Width < m.source.width || desc.Height < m.source.height) return false;
        const auto& box = m.band.uvBox;
        return std::abs(box.x - .25f / desc.Width) <= 1e-5f &&
               std::abs(box.y - .25f / desc.Height) <= 1e-5f &&
               std::abs(box.z - float(m.source.width) / desc.Width) <= 1e-5f &&
               std::abs(box.w - float(m.source.height) / desc.Height) <= 1e-5f;
    }

    bool snapshot(Frame& f, Draw& draw) noexcept {
        DWORD value = 0;
        UINT freq = 0;
        if (!dev || dev != gpu.dev || dev != f.device || diag.initStatus != InitStatus::Ready ||
            !check(Probe::Fvf, ok(dev->GetFVF(&diag.fvf)) && diag.fvf == 0x1C4) ||
            !check(Probe::VertexShader, ok(dev->GetVertexShader(&vs)) && !vs) ||
            !check(Probe::PixelShader, ok(dev->GetPixelShader(&ps)) && !ps) ||
            !check(Probe::TexCoord, ok(dev->GetTextureStageState(0, D3DTSS_TEXCOORDINDEX, &value)) && !value) ||
            !check(Probe::Transform, ok(dev->GetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, &value)) &&
                                     value == D3DTTFF_DISABLE) ||
            !check(Probe::Frequency, ok(dev->GetStreamSourceFreq(0, &freq)) && freq == 1) ||
            !check(Probe::Wrap, ok(dev->GetRenderState(D3DRS_WRAP0, &value)) && !value) ||
            !check(Probe::Clip, ok(dev->GetRenderState(D3DRS_CLIPPLANEENABLE, &value)) && !value) ||
            !check(Probe::Srgb, ok(dev->GetRenderState(D3DRS_SRGBWRITEENABLE, &value)) && !value))
            return reject(Reject::Pipeline);
        RECT bounds{};
        unsigned height = 0;
        if (!targetBounds(f, bounds, height)) return reject(Reject::TargetSurface);
        diag.probe = Probe::None;
        unsigned accepted = 0;
        bool emits = false;
        for (unsigned i = 0; i < f.count; ++i) {
            const auto slot = f.order[i];
            const auto& m = f.masks[slot];
            if (!verifyTexture(m, slot)) {
                if (failedCall) return false;
                diag.probe = Probe::None;
                protectTranslucent(f.skipped[slot], m.node);
                skipSlot(slot, Skip::Texture);
                continue;
            }
            f.order[accepted++] = slot;
            emits |= m.band.ink.w > 0;
        }
        f.count = accepted;
        if (!emits || !buildDraw(f, bounds, height, draw)) return reject(Reject::NoEmitter);
        if (!prefixClear(f, draw)) return reject(Reject::Prefix);
        if (!check(Probe::Constants, ok(dev->GetPixelShaderConstantF(0, constants, 24)))) return false;
        for (unsigned i = 0; i < 4; ++i) {
            if (!check(Probe::Texture, ok(dev->GetTexture(i, &textures[i])), i)) return false;
            for (unsigned k = 0; k < samplerCount; ++k)
                if (!check(Probe::Sampler, ok(dev->GetSamplerState(i, samplerStates[k], &samplers[i][k])),
                           i, samplerStates[k])) return false;
        }
        // Native address and filter settings are saved above and overridden
        // independently for each verified texture during submit.
        diag.expectedTexture = reinterpret_cast<uintptr_t>(f.first.texture);
        diag.observedTexture = reinterpret_cast<uintptr_t>(textures[0]);
        std::memcpy(diag.sampler, samplers[0], sizeof diag.sampler);
        if (!check(Probe::Texture, textures[0] == f.first.texture) ||
            !check(Probe::Sampler, !samplers[0][6], 0, D3DSAMP_SRGBTEXTURE)) return reject(Reject::Texture);
        for (unsigned i = 0; i < stateCount; ++i)
            if (!check(Probe::RenderState, ok(dev->GetRenderState(settings[i].state, &render[i])),
                       0, settings[i].state)) return false;
        if (!check(Probe::ColorMask, (render[5] & 7) == 7)) return reject(Reject::Pipeline);
        if (!check(Probe::Stream, ok(dev->GetStreamSource(0, &stream, &offset, &stride)))) return false;
        diag.stream = reinterpret_cast<uintptr_t>(stream);
        diag.streamOffset = offset;
        diag.streamStride = stride;
        if (!check(Probe::Stream, stream ? stride != 0 : (!offset && !stride))) return reject(Reject::Stream);
        return true;
    }
    void submit(const Draw& draw) noexcept {
        wrotePS = true;
        if (!ok(dev->SetPixelShader(gpu.shader))) return;
        wroteConstants = true;
        if (!ok(dev->SetPixelShaderConstantF(0, &draw.bands[0].u.x, 24))) return;
        for (unsigned i = 0; i < 4; ++i) {
            ++writtenTextures;
            if (textures[i] != draw.textures[i] && !ok(dev->SetTexture(i, draw.textures[i]))) return;
        }
        for (unsigned i = 0; i < 4; ++i) {
            const DWORD values[] = {D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, draw.filter[i], draw.filter[i],
                                    D3DTEXF_NONE, 0, 0};
            for (unsigned k = 0; k < samplerCount; ++k) {
                ++writtenSamplers;
                if (samplers[i][k] != values[k] && !ok(dev->SetSamplerState(i, samplerStates[k], values[k]))) return;
            }
        }
        for (unsigned i = 0; i < stateCount; ++i) {
            ++writtenStates;
            if (render[i] != settings[i].value && !ok(dev->SetRenderState(settings[i].state, settings[i].value))) return;
        }
        triedDraw = true;
        ++diag.attemptedDraws;
        if (ok(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, draw.v, sizeof(Vertex))))
            ++diag.succeededDraws;
    }
};

template<class Observer>
inline void observe(Observer observer) noexcept {
    if (!onOwner() || busy) {
        if (onOwner()) reject(Reject::Reentry);
        invalidateGeneration();
        return;
    }
    if (!g_outlineArmed) return;
    busy = true;
    const bool keep = observer(frame);
    if (!keep && frame.phase != Phase::Spent) reject(Reject::Queue);
    busy = false;
    if (!keep || !g_outlineArmed) invalidateGeneration();
}

inline void __stdcall beforePrimary(Bytes d) noexcept {
    if (onOwner()) ++wrapperDepth;
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 1;
        return (wrapperDepth == 1 && current() && preparePrimary(f, d)) || reject(Reject::Primary);
    });
}
inline void __stdcall afterPrimary() noexcept {
    if (onOwner() && wrapperDepth) --wrapperDepth;
    observe([](Frame& f) noexcept { return (current() && finishPrimary(f)) || reject(Reject::Primary); });
}
inline void __stdcall closeCombat() noexcept {
    observe([](Frame& f) noexcept {
        diag.hitMask |= 2;
        if (!current() || f.phase != Phase::Effects || !sameQueue(f)) return false;
        f.hi = f.used = diag.hi = used(f);
        f.phase = Phase::Closed;
        return f.hi > f.lo;
    });
}
inline void __stdcall beforeQueue(Bytes s) noexcept {
    if (onOwner()) ++wrapperDepth;
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 4;
        if (wrapperDepth != 1 || !current() || !prepareWalk(f, s)) return false;
        InterlockedExchange(&g_outlineWalking, 1);
        return true;
    });
}
inline void __stdcall afterQueue() noexcept {
    if (onOwner() && wrapperDepth) --wrapperDepth;
    if (onOwner() && g_outlineArmed) reject(Reject::MissingFlush);
    invalidateGeneration();
}
inline void __stdcall append(Bytes batch, Bytes geometry, Bytes node, Bytes argument) noexcept {
    // Secondary render-target flushes (e.g. ROUND/FIGHT banners at 0x4FE4A8/0x4FE521/0x4FBA34)
    // call 0x5116F0 during Phase::Effects or Phase::Closed; ignore them outside 0x48AEBE.
    if (!g_outlineWalking) return;
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 8;
        return observeAppend(f, batch, geometry, node, argument) || reject(Reject::Batch);
    });
}
inline void __stdcall beforeEffect(IDirect3DDevice9* dev, Bytes batch, unsigned prim, unsigned fx) noexcept {
    if (!g_outlineWalking) return;
    observe([&](Frame& f) noexcept {
        diag.hitMask |= 16;
        if (f.phase == Phase::Walking) return true; // background or empty initial flush
        if (f.phase != Phase::Pending) return false;
        if (!matchesDraw(f, dev, batch, prim, fx)) return reject(Reject::Batch);
        f.phase = Phase::Spent;
        alignas(16) Draw draw{};
        Transaction transaction(dev);
        if (transaction.snapshot(f, draw)) transaction.submit(draw);
        return false; // one attempt, even if a getter failed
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
        if (onOwner()) reject(Reject::Reentry);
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
        !battleGate(matchId, roundTick)) { reject(Reject::Gate); return; }
    diag.lastFrameSerial = at(image, 0x3DC208);
    if (!gpu.shader || diag.initStatus != InitStatus::Ready ||
        at<IDirect3DDevice9*>(image, 0x3CDB08) != gpu.dev) { reject(Reject::Device); return; }
    if (outlineMode > team::kTeamOutlineLegacyMax || outlineMode == 2) { reject(Reject::Mode); return; }
    if (!fightVisible(image)) { reject(Reject::Scene); return; }
    if (!outlineMode) {
        diag.triggered = autoTrigger(image, roundTick, matchup, takeoverBannerTicks);
        if (!diag.triggered) { reject(Reject::AutoInactive); return; }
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
    if (!f.buckets || f.buckets > 0x640 || !readable(f.sentinels, f.buckets * 16) ||
        !readable(f.pool, 16) || !sameQueue(f)) {
        reject(Reject::Queue);
        f = {};
        return;
    }
    f.lo = f.used = diag.lo = used(f);
    for (unsigned i = 0; i < 4; ++i) {
        if (origVis[i]) diag.original |= 1u << i;
        if (living(body(image, i))) diag.alive |= 1u << i;
    }
    f.allowed = diag.allowed = diag.original & diag.alive & ~frozenMask;
    if (!f.allowed) {
        reject(Reject::NoEmitter);
        f = {};
        return;
    }
    if (gpu.techniquesEpoch != gpu.epoch) prepareTechniques(image);
    ++diag.armed;
    f.phase = Phase::Fighters;
    InterlockedExchange(&g_outlineArmed, 1);
}

inline void endFightersCapture() noexcept {
    using namespace detail;
    if (!g_outlineArmed) return;
    observe([](Frame& f) noexcept {
        if (f.phase != Phase::Fighters || !current() || !sameQueue(f)) return false;
        f.phase = Phase::Effects;
        return true;
    });
}

// No work on unarmed calls except the flags-preserving test and tail jump.
// A wrapper's native call sees the original registers/flags/FP environment.
// Save its *result* separately around the post-observer, including EAX.
inline DWORD originalPrimary{}, originalClose{}, originalQueue{}, originalAppend{}, originalEffect{};

#define TEAM_OUTLINE_ENTER(flag, target) \
    __asm { pushfd } \
    __asm { cmp dword ptr [flag], 0 } \
    __asm { jne armed } \
    __asm { popfd } \
    __asm { jmp dword ptr [target] } \
    __asm { armed: }

#define TEAM_OUTLINE_SAVE() \
    __asm { pushad } \
    __asm { mov ebp, esp } \
    __asm { sub esp, 528 } \
    __asm { and esp, -16 } \
    __asm { fxsave [esp] } \
    __asm { fninit } \
    __asm { mov dword ptr [esp + 512], 1F80h } \
    __asm { ldmxcsr [esp + 512] } \
    __asm { cld }

#define TEAM_OUTLINE_RESTORE() \
    __asm { fxrstor [esp] } \
    __asm { mov esp, ebp } \
    __asm { popad } \
    __asm { popfd }

__declspec(naked) inline void outlineCapturePrimaryHook() {
    using detail::beforePrimary;
    using detail::afterPrimary;
    TEAM_OUTLINE_ENTER(g_outlineArmed, originalPrimary)
    TEAM_OUTLINE_SAVE()
    __asm {
        sub esp, 12
        push ecx
        call beforePrimary
        add esp, 12
    }
    TEAM_OUTLINE_RESTORE()
    __asm {
        lea esp, [esp - 12]
        call dword ptr [originalPrimary]
        lea esp, [esp + 12]
        pushfd
    }
    TEAM_OUTLINE_SAVE()
    __asm { call afterPrimary }
    TEAM_OUTLINE_RESTORE()
    __asm { ret }
}

__declspec(naked) inline void outlineCloseCombatIntervalHook() {
    using detail::closeCombat;
    TEAM_OUTLINE_ENTER(g_outlineArmed, originalClose)
    TEAM_OUTLINE_SAVE()
    __asm { call closeCombat }
    TEAM_OUTLINE_RESTORE()
    __asm { jmp dword ptr [originalClose] }
}

__declspec(naked) inline void outlineQueueFlushHook() {
    using detail::beforeQueue;
    using detail::afterQueue;
    TEAM_OUTLINE_ENTER(g_outlineArmed, originalQueue)
    TEAM_OUTLINE_SAVE()
    __asm {
        sub esp, 12
        push ecx
        call beforeQueue
        add esp, 12
    }
    TEAM_OUTLINE_RESTORE()
    __asm {
        lea esp, [esp - 12]
        call dword ptr [originalQueue]
        lea esp, [esp + 12]
        pushfd
    }
    TEAM_OUTLINE_SAVE()
    __asm { call afterQueue }
    TEAM_OUTLINE_RESTORE()
    __asm { ret }
}

__declspec(naked) inline void outlineBatchAppendHook() {
    using detail::append;
    TEAM_OUTLINE_ENTER(g_outlineWalking, originalAppend)
    TEAM_OUTLINE_SAVE()
    __asm {
        push dword ptr [ebp + 40]
        push esi
        push ecx
        push edi
        call append
    }
    TEAM_OUTLINE_RESTORE()
    __asm { jmp dword ptr [originalAppend] } // 10F600 owns ret 4
}

__declspec(naked) inline void outlineBeforeEffectHook() {
    using detail::beforeEffect;
    TEAM_OUTLINE_ENTER(g_outlineWalking, originalEffect)
    TEAM_OUTLINE_SAVE()
    __asm {
        push ecx
        push ebx
        push esi
        push edi
        call beforeEffect
    }
    TEAM_OUTLINE_RESTORE()
    __asm { jmp dword ptr [originalEffect] }
}

#undef TEAM_OUTLINE_RESTORE
#undef TEAM_OUTLINE_SAVE
#undef TEAM_OUTLINE_ENTER

struct OutlineHook {
    DWORD callSiteRva, expectedTargetRva;
    void (*hookProc)();
    DWORD* origTargetOutPtr;
    uint8_t stock[5];
};
inline constexpr OutlineHook outlineHooks[] = {
    {0x072073, 0x0710E0, outlineCapturePrimaryHook,      &originalPrimary, {0xE8, 0x68, 0xF0, 0xFF, 0xFF}},
    {0x07AA5F, 0x0CF4D0, outlineCloseCombatIntervalHook, &originalClose,   {0xE8, 0x6C, 0x4A, 0x05, 0x00}},
    {0x08AEBE, 0x1116F0, outlineQueueFlushHook,          &originalQueue,   {0xE8, 0x2D, 0x68, 0x08, 0x00}},
    {0x1116A8, 0x10F600, outlineBatchAppendHook,         &originalAppend,  {0xE8, 0x53, 0xDF, 0xFF, 0xFF}},
    {0x10F994, 0x10FFA0, outlineBeforeEffectHook,        &originalEffect,  {0xE8, 0x07, 0x06, 0x00, 0x00}}
};

inline bool checkOutlinePatch(const uint8_t* image) noexcept {
    auto& diag = detail::diag;
    diag.firstRejectReason = Reject::None;
    diag.site = diag.conflict = diag.conflictSpan = 0;
    for (const auto& h : outlineHooks) {
        const auto code = detail::element(image, h.callSiteRva, 1, 5);
        const bool target = code && code[0] == 0xE8 &&
            int64_t(h.callSiteRva) + 5 + detail::at<int32_t>(code, 1) != h.expectedTargetRva;
        if (!code || std::memcmp(code, h.stock, 5) || target) {
            diag.site = h.callSiteRva;
            diag.registered = false;
            detail::reject(target ? Reject::Target : Reject::Signature);
            detail::patchedImage = nullptr;
            invalidateGeneration();
            return false;
        }
    }
    return true;
}

// Call last in installTeamHooks, before validateBatch. Pass a lambda wrapping
// i18n::call and a noexcept gate rechecking TEAM active/circuit/result,
// matchId and round.tick. A false result omits all five optional calls.
template<class Hooks, class MakeCall>
inline bool registerOutlineHooks(const uint8_t* image, Hooks& hooks, MakeCall makeCall, BattleGate gate) {
    detail::patchedImage = nullptr;
    auto& diag = detail::diag;
    diag.registered = false;
    invalidateGeneration();
    if (!gate) return detail::reject(Reject::Gate);
    if (!checkOutlinePatch(image)) return false;
    for (const auto& h : outlineHooks) for (const auto& prior : hooks)
        if (prior.rva < h.callSiteRva + 5 && uint64_t(prior.rva) + prior.span > h.callSiteRva) {
            diag.site = h.callSiteRva;
            diag.conflict = prior.rva;
            diag.conflictSpan = prior.span;
            return detail::reject(Reject::Overlap);
        }
    typename Hooks::value_type calls[_countof(outlineHooks)]{};
    unsigned n = 0;
    for (const auto& h : outlineHooks)
        calls[n++] = makeCall(h.callSiteRva, h.expectedTargetRva, h.hookProc);
    hooks.insert(hooks.end(), calls, calls + n);
    for (const auto& h : outlineHooks)
        *h.origTargetOutPtr = reinterpret_cast<DWORD>(image + h.expectedTargetRva);
    detail::battleGate = gate;
    detail::patchedImage = image;
    diag.registered = true;
    return true;
}

} // namespace team_outline
