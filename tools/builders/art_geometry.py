"""Shared Heroine12 book lettering geometry. Compositing stays with each renderer."""

import cv2
import numpy as np
from PIL import Image


def book_alpha(font, lines, quad, size, *, pad_x, pad_y):
    """Project centered glyph masks onto a page at four times the target resolution."""
    glyphs = []
    for line in lines:
        mask = font.getmask(line, mode="L")
        image = Image.frombytes("L", mask.size, bytes(mask))
        glyphs.append(image.crop(image.getbbox()))

    gap = round(max(g.height for g in glyphs) * 0.24)
    width = max(g.width for g in glyphs)
    height = sum(g.height for g in glyphs) + gap * (len(glyphs) - 1)
    mx, my = round(width * pad_x), round(height * pad_y)
    src = np.zeros((height + 2 * my, width + 2 * mx), np.uint8)
    y = my
    for glyph in glyphs:
        x = mx + (width - glyph.width) // 2
        src[y:y + glyph.height, x:x + glyph.width] = np.asarray(glyph)
        y += glyph.height + gap

    sh, sw = src.shape
    corners = np.float32([(0, 0), (sw, 0), (sw, sh), (0, sh)])
    transform = cv2.getPerspectiveTransform(corners, np.float32(quad) * 4)
    warped = cv2.warpPerspective(src, transform, (size[0] * 4, size[1] * 4), flags=cv2.INTER_CUBIC)
    return Image.fromarray(warped).resize(size, Image.Resampling.LANCZOS)
