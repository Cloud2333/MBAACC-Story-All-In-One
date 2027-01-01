#pragma once
#include "../core/image_decode.h"

// Special gallery image decoding aliases and luma-mask premultiplied alpha composition.
namespace special::gallery {
using mbaa::image::Bitmap;
using mbaa::image::Bytes;
using mbaa::image::decode;
using mbaa::image::Format;
namespace codec = mbaa::image::codec;

// Luma masks are independent coverage. Apply coverage to pre-multiplied
// channels directly. Straight RGB is multiplied by the final alpha once.
inline bool compose(Bitmap& b, const Bitmap* mask = nullptr) noexcept {
    if (!b.width || !b.height || uint64_t(b.width) * b.height * 4 != b.size() ||
        (mask && (mask->width != b.width || mask->height != b.height ||
                  mask->size() != b.size()))) {
        return false;
    }
    BYTE* const dst = b.pixels.data();
    const BYTE* const maskData = mask ? mask->pixels.data() : nullptr;
    const size_t n = b.size();
    const bool premul = b.premultiplied;
    if (!maskData) {
        if (premul) {
            for (size_t i = 0; i < n; i += 4) {
                if (!dst[i + 3]) {
                    dst[i] = dst[i + 1] = dst[i + 2] = 0;
                }
            }
        } else {
            for (size_t i = 0; i < n; i += 4) {
                BYTE* c = dst + i;
                const BYTE a = c[3];
                if (!a) {
                    c[0] = c[1] = c[2] = 0;
                } else if (a != 255) {
                    c[0] = codec::product(c[0], a);
                    c[1] = codec::product(c[1], a);
                    c[2] = codec::product(c[2], a);
                }
            }
        }
    } else {
        for (size_t i = 0; i < n; i += 4) {
            BYTE* c = dst + i;
            const BYTE* m = maskData + i;
            const BYTE coverage = BYTE((29 * m[0] + 150 * m[1] + 77 * m[2] + 128) >> 8);
            c[3] = codec::product(c[3], coverage);
            if (!c[3]) {
                c[0] = c[1] = c[2] = 0;
            } else if (const BYTE factor = premul ? coverage : c[3]; factor != 255) {
                c[0] = codec::product(c[0], factor);
                c[1] = codec::product(c[1], factor);
                c[2] = codec::product(c[2], factor);
            }
        }
    }
    b.premultiplied = true;
    return true;
}
} // namespace special::gallery
