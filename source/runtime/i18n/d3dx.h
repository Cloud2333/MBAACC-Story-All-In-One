#pragma once
// ID3DXFont COM proxy and D3DXCreateFontA redirect: maps ANSI draw/preload calls
// through the active locale code page and preferred wide font family.
#include "gdi.h"
#include <unknwn.h>
#include <new>

namespace i18n::d3dx {
// --- ID3DXFont ABI proxy ---
// ABI-only ID3DXFont declaration. The SDK's opaque sprite, texture, device
// and font descriptor pointers are forwarded unchanged.
struct Font : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDevice(void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDescA(void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDescW(void*) = 0;
    virtual BOOL STDMETHODCALLTYPE GetTextMetricsA(TEXTMETRICA*) = 0;
    virtual BOOL STDMETHODCALLTYPE GetTextMetricsW(TEXTMETRICW*) = 0;
    virtual HDC STDMETHODCALLTYPE GetDC() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGlyphData(UINT, void**, RECT*, POINT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE PreloadCharacters(UINT, UINT) = 0;
    virtual HRESULT STDMETHODCALLTYPE PreloadGlyphs(UINT, UINT) = 0;
    virtual HRESULT STDMETHODCALLTYPE PreloadTextA(LPCSTR, INT) = 0;
    virtual HRESULT STDMETHODCALLTYPE PreloadTextW(LPCWSTR, INT) = 0;
    virtual INT STDMETHODCALLTYPE DrawTextA(void*, LPCSTR, INT, RECT*, DWORD, DWORD) = 0;
    virtual INT STDMETHODCALLTYPE DrawTextW(void*, LPCWSTR, INT, RECT*, DWORD, DWORD) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnLostDevice() = 0;
    virtual HRESULT STDMETHODCALLTYPE OnResetDevice() = 0;
};
class FontProxy final : public Font {
    Font* real;
    std::atomic<ULONG> refs{1};
public:
    explicit FontProxy(Font* f) : real(f) {}
    FontProxy(const FontProxy&) = delete;
    FontProxy& operator=(const FontProxy&) = delete;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!IsEqualIID(iid, __uuidof(IUnknown))) {
            void* p = nullptr;
            const HRESULT hr = real->QueryInterface(iid, &p);
            if (FAILED(hr)) return hr;
            // Only expose the wrapped object's single IUnknown/ID3DXFont identity.
            if (!p) return E_NOINTERFACE;
            static_cast<IUnknown*>(p)->Release();
            if (p != real) return E_NOINTERFACE;
        }
        *out = static_cast<Font*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --refs;
        if (!n) { real->Release(); delete this; }
        return n;
    }
    HRESULT STDMETHODCALLTYPE GetDevice(void** p) override { return real->GetDevice(p); }
    HRESULT STDMETHODCALLTYPE GetDescA(void* p) override { return real->GetDescA(p); }
    HRESULT STDMETHODCALLTYPE GetDescW(void* p) override { return real->GetDescW(p); }
    BOOL STDMETHODCALLTYPE GetTextMetricsA(TEXTMETRICA* p) override { return real->GetTextMetricsA(p); }
    BOOL STDMETHODCALLTYPE GetTextMetricsW(TEXTMETRICW* p) override { return real->GetTextMetricsW(p); }
    HDC STDMETHODCALLTYPE GetDC() override { return real->GetDC(); }
    HRESULT STDMETHODCALLTYPE GetGlyphData(UINT g, void** tex, RECT* box, POINT* cell) override {
        return real->GetGlyphData(g, tex, box, cell);
    }
    HRESULT STDMETHODCALLTYPE PreloadCharacters(UINT a, UINT b) override { return real->PreloadCharacters(a, b); }
    HRESULT STDMETHODCALLTYPE PreloadGlyphs(UINT a, UINT b) override { return real->PreloadGlyphs(a, b); }
    template <class Fn>
    static auto withWideA(LPCSTR s, INT count, Fn&& fn) {
        if (count == 0) return fn(L"", 0);
        if (count < 0 && !*s) return fn(L"", -1);
        const UINT cp = codePage(currentLang());
        wchar_t stackBuf[256];
        const int cap = count < 0 ? static_cast<int>(std::size(stackBuf))
                                  : static_cast<int>(std::size(stackBuf) - 1);
        const int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, count, stackBuf, cap);
        if (n > 0) {
            if (count > 0) stackBuf[n] = L'\0';
            return fn(stackBuf, count < 0 ? -1 : n);
        }
        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            const std::wstring w = wideText(s, count, cp);
            if (!w.empty()) return fn(w.c_str(), count < 0 ? -1 : static_cast<int>(w.size()));
        }
        return fn(nullptr, 0);
    }
    HRESULT STDMETHODCALLTYPE PreloadTextA(LPCSTR s, INT count) override {
        if (!s || count < -1) return E_INVALIDARG;
        try {
            return withWideA(s, count, [&](LPCWSTR w, INT n) {
                return w ? real->PreloadTextW(w, n) : E_INVALIDARG;
            });
        } catch (...) { return E_OUTOFMEMORY; }
    }
    HRESULT STDMETHODCALLTYPE PreloadTextW(LPCWSTR s, INT n) override { return real->PreloadTextW(s, n); }
    INT STDMETHODCALLTYPE DrawTextA(void* sprite, LPCSTR s, INT count, RECT* box,
                                    DWORD flags, DWORD color) override {
        if (!s || count < -1) return 0;
        try {
            return withWideA(s, count, [&](LPCWSTR w, INT n) {
                return w ? real->DrawTextW(sprite, w, n, box, flags, color) : 0;
            });
        } catch (...) { return 0; }
    }
    INT STDMETHODCALLTYPE DrawTextW(void* sprite, LPCWSTR s, INT count, RECT* box,
                                    DWORD flags, DWORD color) override {
        return real->DrawTextW(sprite, s, count, box, flags, color);
    }
    HRESULT STDMETHODCALLTYPE OnLostDevice() override { return real->OnLostDevice(); }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return real->OnResetDevice(); }
};

// --- D3DXCreateFontA redirect ---
using CreateW = HRESULT(WINAPI*)(void*, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD,
                                 DWORD, LPCWSTR, Font**);
inline CreateW siblingFactory() {
    const auto source = global<LPCWSTR>(0x16B3F4);
    HMODULE library = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, source, &library)) return nullptr;
    const auto sibling = GetProcAddress(library, "D3DXCreateFontW");
    CreateW result;
    static_assert(sizeof(result) == sizeof(sibling));
    memcpy(&result, &sibling, sizeof(result));
    return result;
}
inline HRESULT createFont(CreateW factory, void* device, INT height, UINT width, UINT weight, UINT levels,
                          BOOL italic, DWORD precision, DWORD quality, DWORD pitch, LPCSTR, Font** out) noexcept {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!factory) return E_NOINTERFACE;
    try {
        const auto lang = currentLang();
        const auto chain = faces(lang);
        Font* f = nullptr;
        const HRESULT hr = factory(device, height, width, weight, levels, italic, chain.charset,
                                   precision, quality, pitch, preferredFace(lang), &f);
        if (FAILED(hr)) return hr;
        if (!f) return E_UNEXPECTED;
        *out = new (std::nothrow) FontProxy(f);
        if (!*out) { f->Release(); return E_OUTOFMEMORY; }
        return hr;
    } catch (...) { return E_OUTOFMEMORY; }
}
inline HRESULT WINAPI createFontA(void* device, INT height, UINT width, UINT weight, UINT levels,
                                  BOOL italic, DWORD, DWORD precision, DWORD quality, DWORD pitch,
                                  LPCSTR face, Font** out) noexcept {
    return createFont(siblingFactory(), device, height, width, weight, levels, italic,
                      precision, quality, pitch, face, out);
}
} // namespace i18n::d3dx
namespace i18n {
inline const Hook d3dxHooks[] = {indirect(0x110C59, 0x16B3F4, d3dx::createFontA)};
} // namespace i18n
