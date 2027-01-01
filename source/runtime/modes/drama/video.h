#pragma once
// Media Foundation H.264 video decoder and D3D9 texture uploader for Radio drama episodes.
#include "../../core/d3d_quad.h"
#include <d3d9.h>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#pragma push_macro("R")
#undef R
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#pragma pop_macro("R")

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "delayimp.lib")

namespace drama {

// Decode the original H.264 stream only. The game's DirectSound cursor is the
// common clock for captions and picture, including pauses and duplicate Presents.
class Video {
    using Reader = Microsoft::WRL::ComPtr<IMFSourceReader>;
    using Sample = Microsoft::WRL::ComPtr<IMFSample>;
    Reader reader_;
    Sample current_, next_;
    Microsoft::WRL::ComPtr<IDirect3DTexture9> texture_;
    bool com_ = false, mf_ = false, end_ = false, dirty_ = false, hadSample_ = false;
    LONGLONG nextTime_ = 0, lastTime_ = 0;
    LONG stride_ = 0, nextStride_ = 0;
    UINT width_ = 0, height_ = 0, decodedHeight_ = 0, nextHeight_ = 0;
    static constexpr DWORD stream = DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);

    bool format() {
        Microsoft::WRL::ComPtr<IMFMediaType> output;
        GUID subtype{};
        UINT w = 0, h = 0;
        if (FAILED(reader_->GetCurrentMediaType(stream, &output)) ||
            FAILED(output->GetGUID(MF_MT_SUBTYPE, &subtype)) || subtype != MFVideoFormat_RGB32 ||
            FAILED(MFGetAttributeSize(output.Get(), MF_MT_FRAME_SIZE, &w, &h)) || !w || w > 4096 ||
            h > 2304) {
            return false;
        }
        // Keep the container's display aperture. The first decoded sample
        // can add macroblock padding (640x360 becomes 640x368).
        if (!width_) {
            if (w * 9 != h * 16) {
                return false;
            }
            width_ = w;
            height_ = h;
        }
        if (w != width_ || h < height_ || h - height_ > 15) {
            return false;
        }
        // Reading ahead may negotiate a new layout while current_ still needs uploading.
        nextHeight_ = h;
        nextStride_ =
            static_cast<LONG>(MFGetAttributeUINT32(output.Get(), MF_MT_DEFAULT_STRIDE, w * 4));
        return true;
    }

    // Count every ReadSample, including ticks and format changes. One budget
    // spans the whole update, including the lookahead for the following frame.
    static constexpr unsigned SampleBudget = 64;
    unsigned stalled_ = 0;

    bool readNext(unsigned& remaining) {
        while (!next_ && !end_ && remaining) {
            --remaining;
            DWORD flags = 0;
            if (FAILED(reader_->ReadSample(stream, 0, nullptr, &flags, &nextTime_, &next_)) ||
                (flags & MF_SOURCE_READERF_ERROR)) {
                next_.Reset();
                return false;
            }
            // H.264 commonly finalizes the output stride on the first sample.
            if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) && !format()) {
                next_.Reset();
                return false;
            }
            end_ = (flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0;
        }
        return next_ || end_;
    }

    bool firstScanline(BYTE*& scan, DWORD size) const {
        const auto stride = std::abs(static_cast<LONGLONG>(stride_));
        if (!scan || !decodedHeight_ || decodedHeight_ < height_ || stride < width_ * 4 ||
            stride * decodedHeight_ > size || stride * decodedHeight_ > PTRDIFF_MAX) {
            return false;
        }
        if (stride_ < 0) {
            scan += static_cast<ptrdiff_t>(stride) * static_cast<ptrdiff_t>(decodedHeight_ - 1);
        }
        return true;
    }

    bool upload(IDirect3DDevice9* device) {
        if (!width_ || !height_) {
            return false;
        }
        if (!texture_ && (FAILED(device->CreateTexture(width_, height_, 1, 0, D3DFMT_X8R8G8B8,
                                                       D3DPOOL_MANAGED, &texture_, nullptr)) ||
                          !texture_)) {
            return false;
        }
        if (!current_) {
            // A positive first PTS (also after a seek) leaves a black frame until due.
            const auto result = mbaa::writeTexture(texture_.Get(), nullptr, [&](const auto& dst) {
                if (!mbaa::writable(dst, width_ * 4, height_)) {
                    return false;
                }
                for (UINT y = 0; y < height_; ++y) {
                    std::memset(static_cast<BYTE*>(dst.pBits) + ptrdiff_t(y) * dst.Pitch, 0,
                                width_ * 4);
                }
                return true;
            });
            if (result != mbaa::TextureWrite::Written) {
                if (result != mbaa::TextureWrite::LockFailed) {
                    releaseTexture();
                }
                return false;
            }
            dirty_ = false;
            return true;
        }
        Microsoft::WRL::ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(current_->ConvertToContiguousBuffer(&buffer))) {
            return false;
        }
        Microsoft::WRL::ComPtr<IMF2DBuffer> plane;
        BYTE* scan = nullptr;
        LONG pitch = stride_;
        if (SUCCEEDED(buffer.As(&plane))) {
            if (FAILED(plane->Lock2D(&scan, &pitch))) {
                return false;
            }
        } else {
            DWORD size = 0;
            if (FAILED(buffer->Lock(&scan, nullptr, &size))) {
                return false;
            }
            if (!firstScanline(scan, size)) {
                buffer->Unlock();
                return false;
            }
        }
        const auto rowBytes = std::abs(static_cast<LONGLONG>(pitch));
        bool uploaded = false;
        if (scan && rowBytes >= width_ * 4 && rowBytes * height_ <= PTRDIFF_MAX) {
            const auto result = mbaa::writeRows(texture_.Get(), scan, pitch, width_ * 4, height_);
            uploaded = result == mbaa::TextureWrite::Written;
            if (!uploaded && result != mbaa::TextureWrite::LockFailed) {
                releaseTexture();
            }
        }
        const HRESULT unlocked = plane ? plane->Unlock2D() : buffer->Unlock();
        dirty_ = !uploaded || FAILED(unlocked);
        return !dirty_;
    }

  public:
    Video() = default;
    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;

    ~Video() {
        close();
    }

    explicit operator bool() const {
        return reader_ != nullptr;
    }

    IDirect3DTexture9* texture() const {
        return texture_.Get();
    }

    UINT width() const {
        return width_;
    }

    UINT height() const {
        return height_;
    }

    void releaseTexture() {
        texture_.Reset();
        dirty_ = true;
    }

    void close() {
        releaseTexture();
        next_.Reset();
        current_.Reset();
        reader_.Reset();
        if (mf_) {
            MFShutdown();
        }
        if (com_) {
            CoUninitialize();
        }
        mf_ = com_ = end_ = dirty_ = hadSample_ = false;
        stride_ = nextStride_ = 0;
        nextTime_ = lastTime_ = 0;
        stalled_ = 0;
        width_ = height_ = decodedHeight_ = nextHeight_ = 0;
    }

    bool openChapter(const std::filesystem::path& commonRoot, const wchar_t* chapter) {
        auto path = commonRoot / L"chapters" / chapter;
        path += L".mp4";
        return open(path);
    }

    bool open(const std::filesystem::path& file) {
        close();
        if (openReader(file)) {
            return true;
        }
        close();
        return false;
    }

  private:
    bool openReader(const std::filesystem::path& file) {
        // Keep the two audio albums and the game available on Windows N.
        for (const auto* name : {L"mfplat.dll", L"mfreadwrite.dll"}) {
            auto module = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!module) {
                return false;
            }
            FreeLibrary(module);
        }
        const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(init) && init != RPC_E_CHANGED_MODE) {
            return false;
        }
        com_ = SUCCEEDED(init);
        if (FAILED(MFStartup(MF_VERSION))) {
            return false;
        }
        mf_ = true;
        Microsoft::WRL::ComPtr<IMFAttributes> attrs;
        Microsoft::WRL::ComPtr<IMFMediaType> rgb;
        if (FAILED(MFCreateAttributes(&attrs, 1)) ||
            FAILED(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) ||
            FAILED(MFCreateSourceReaderFromURL(file.c_str(), attrs.Get(), &reader_)) ||
            FAILED(reader_->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE)) ||
            FAILED(reader_->SetStreamSelection(stream, TRUE)) || FAILED(MFCreateMediaType(&rgb)) ||
            FAILED(rgb->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video)) ||
            FAILED(rgb->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32)) ||
            FAILED(reader_->SetCurrentMediaType(stream, nullptr, rgb.Get())) || !format()) {
            return false;
        }
        return advance(0);
    }

  public:
    bool advance(unsigned ms) {
        if (!reader_) {
            return false;
        }
        const LONGLONG time = LONGLONG(ms) * 10000;
        if (time < lastTime_ || (!end_ && time - lastTime_ > 20000000)) {
            PROPVARIANT pos{};
            pos.vt = VT_I8;
            pos.hVal.QuadPart = time;
            if (FAILED(reader_->SetCurrentPosition(GUID_NULL, pos))) {
                return false;
            }
            next_.Reset();
            current_.Reset();
            dirty_ = true;
            end_ = false;
            stalled_ = 0;
        }
        lastTime_ = time;
        // Discard late frames without uploading them; keep one pending sample
        // so a future PTS is never shown early.
        unsigned remaining = SampleBudget;
        if (!readNext(remaining)) {
            return false;
        }
        while (next_ && nextTime_ <= time && remaining) {
            const auto previous = nextTime_;
            current_ = std::move(next_);
            decodedHeight_ = nextHeight_;
            stride_ = nextStride_;
            dirty_ = true;
            if (!readNext(remaining)) {
                return false;
            }
            if (next_ && nextTime_ <= previous) {
                if (++stalled_ >= 4) {
                    return false;
                }
            } else {
                stalled_ = 0;
            }
        }
        if (current_ || next_) {
            hadSample_ = true;
            return true;
        }
        return end_ && hadSample_;
    }

    bool prepare(IDirect3DDevice9* device, unsigned ms) {
        return device && advance(ms) && ((!dirty_ && texture_) || upload(device));
    }
};

} // namespace drama
