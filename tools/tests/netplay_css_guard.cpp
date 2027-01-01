#define SPECIAL_RUNTIME_TEST
#define NOMINMAX
#include "modes/netplay/native_art.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%d %s\n", __LINE__, #x); std::exit(1); } } while (false)
namespace i18n {
unsigned invalid{}, valid{};
void captureUI(void* handle, const int*) {
    auto* wrapper = handle ? *static_cast<mbaa::NativeTexture**>(handle) : nullptr;
    ++(wrapper && wrapper->texture ? valid : invalid);
}
}
#define menuQuad captureUI
#include "modes/netplay/css_sync.h"
#undef menuQuad

static unsigned hostCalls;
static void __cdecl captureHost() {
    ++hostCalls;
}

static void liveCards(BYTE* image, void* real, void* missing) {
    using namespace netplay;
    auto put = [&](unsigned at, DWORD value) { bridge::detail::put(image + at, value); };
    put(0x1BB170, DWORD(image + bridge::detail::settings));
    put(0x1CA9B8, DWORD(image + bridge::detail::manager));
    put(bridge::detail::screen, 25);
    wire::Room room{};
    room.flags = wire::kScoped;
    room.revision = 1;
    room.rules = {wire::NetMode::Vs1v1, 1, 1, 1, 1, 0, 2, 2, 0, 0, 0, 12345};
    for (unsigned id : {0u, 2u}) {
        room.seats[id] = {id + 1, wire::SeatRole::Human, 1, 1, 0, 0, 1, 0};
    }
    CssSync css;
    NativeCss visit;
    CHECK(css.begin(room, 1, 1) && visit.open(image, 0, css) && visit.start(css));
    struct Card { void *title, *art, *preview; };
    Card content[3]{};
    Card* cards[100]{};
    for (unsigned i = 0; i < 3; ++i) {
        put(0x3B6230 + i * 4, 1);
        cards[i] = &content[i];
        content[i] = {nullptr, real, real};
    }
    put(0x41E940, DWORD(cards));
    put(0x41E944, DWORD(cards + 100));
    CHECK(visit.startStage(css));
    put(0x3B6228, 1);
    cards[2] = nullptr; // Invalidating an unused card cannot prevent this draw.
    CHECK(visit.stageDrawable());
    for (unsigned i : {0u, 1u}) {
        cards[i] = nullptr;
        CHECK(!visit.stageDrawable());
        cards[i] = &content[i];
        for (auto field : {&Card::title, &Card::art, &Card::preview}) {
            content[i].*field = missing;
            CHECK(!visit.stageDrawable());
            content[i].*field = nullptr;
            CHECK(visit.stageDrawable() == (field == &Card::title));
            content[i].*field = real;
            CHECK(visit.stageDrawable());
        }
    }
    put(0x3B6228, 100);
    CHECK(!visit.stageDrawable());
    put(0x3B6228, 1);
    put(0x41E958, UINT_MAX);
    CHECK(!visit.stageDrawable());
    put(0x41E958, 0);
    for (DWORD end : {DWORD(cards + 99), DWORD(cards + 100) + 4, DWORD(0)}) {
        put(0x41E944, end);
        CHECK(!visit.stageDrawable());
    }
    mbaa::diagnostics::cssSite = 0x825E0;
    mbaa::diagnostics::cssSeat = 2;
    visit.close();
    visit.afterUpdate(false);
    CHECK(visit.release(false) && !visit.stageDrawable());
    CHECK(!mbaa::diagnostics::cssSite && !mbaa::diagnostics::cssSeat);
}

int main() {
    using namespace netplay;
    std::vector<BYTE> image(bridge::imageSize);
    menu::ui::Skin skin{};
    CssSync::NativeDraw q{{skin, 0x1d0, 0}, image.data()};
    CssSync css;
    NativeMarks marks;
    mbaa::NativeTexture good{}, empty{};
    good.texture = reinterpret_cast<IDirect3DTexture9*>(&good); // opaque, never called
    good.w = good.h = 512;
    auto* missing = static_cast<mbaa::NativeTexture*>(nullptr);
    auto* real = &good;
    auto* unloaded = &empty;
    auto* base = reinterpret_cast<BYTE*>(DWORD(&captureHost) - mbaa::rva::d3d::kDrawQuad);
    mbaa::Quad box{};
    i18n::drawHostQuad(base, &missing, box);
    i18n::drawHostQuad(base, &unloaded, box);
    empty.texture = good.texture;
    empty.w = 1;
    i18n::drawHostQuad(base, &unloaded, box);
    empty.w = 0;
    empty.h = 1;
    i18n::drawHostQuad(base, &unloaded, box);
    CHECK(!hostCalls);
    i18n::drawHostQuad(base, nullptr, box);
    i18n::drawHostQuad(base, &real, box);
    CHECK(hostCalls == 2);
    empty = {};
    unsigned brokenDraws{}, workingDraws{};
    for (const unsigned at : {CssSync::parts, CssSync::cursor, CssSync::icon, CssSync::wheel,
                              0x3D8C7Cu, 0x3D8CD4u, 0x3D8CE4u, 0x3D8C98u}) {
        auto& slot = *reinterpret_cast<mbaa::NativeTexture***>(image.data() + at);
        CHECK(!slot && NativeMarks::drawable(image.data()));
        for (auto** handle : {&missing, &unloaded, &real}) {
            slot = handle;
            CHECK(NativeMarks::drawable(image.data()) == (handle == &real));
            q.sprite(at, 0, 0, 1, 1, 0, 0, 1, 1, ~0u, 0x1d0);
            marks.scene(image.data(), css, [&] {
                if (slot && (!*slot || !(*slot)->texture)) ++brokenDraws;
                if (slot == &real) ++workingDraws;
            });
            CHECK(slot == handle);
        }
        slot = nullptr;
    }
    liveCards(image.data(), &real, &missing);
    static_assert(CssSync::kStripMargin == 160 && CssSync::kStripWidth == 156 &&
                  CssSync::kStripHeight == 32);
    static_assert(CssSync::barY(false, false, 0) == 329 &&
                  CssSync::barY(false, false, 1) == 364);
    static_assert(CssSync::barY(false, true, 0) == 346);
    static_assert(CssSync::barY(true, false, 0) == 357);
    std::printf("supplement invalid=%u valid=%u original invalid=%u valid=%u\n",
                i18n::invalid, i18n::valid, brokenDraws, workingDraws);
    CHECK(!i18n::invalid && !brokenDraws && i18n::valid == 8 && workingDraws == 8);
    std::puts("PASS host quad, 8 atlases, current/previous stage cards, vector bounds, CSS release");
}
