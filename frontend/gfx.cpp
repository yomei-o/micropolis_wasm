#include "gfx.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "font_data.h"

namespace gfx {

const Font kSmallFont = {&kFontSmall[0][0], FONTSMALL_W, FONTSMALL_H};
const Font kBigFont = {&kFontBig[0][0], FONTBIG_W, FONTBIG_H};

Color mix(Color a, Color b, int t) {
    if (t <= 0) return a;
    if (t >= 255) return b;
    const int inv = 255 - t;
    const int r = (redOf(a) * inv + redOf(b) * t) / 255;
    const int g = (greenOf(a) * inv + greenOf(b) * t) / 255;
    const int bl = (blueOf(a) * inv + blueOf(b) * t) / 255;
    return rgb(r, g, bl);
}

Rect Rect::intersect(const Rect &o) const {
    const int nx = std::max(x, o.x);
    const int ny = std::max(y, o.y);
    const int nr = std::min(right(), o.right());
    const int nb = std::min(bottom(), o.bottom());
    return Rect(nx, ny, nr - nx, nb - ny);
}

int textWidth(const Font &font, const char *text) {
    int n = 0;
    for (const char *p = text; *p; ++p) ++n;
    return n * font.width;
}

int textWidth(const Font &font, const std::string &text) {
    return static_cast<int>(text.size()) * font.width;
}

void Bitmap::adopt(unsigned char *rgba, int w, int h) {
    width_ = w;
    height_ = h;
    pixels_.assign(std::size_t(w) * h, 0);
    std::memcpy(pixels_.data(), rgba, std::size_t(w) * h * 4);
}

Canvas::Canvas(Color *pixels, int w, int h)
    : pixels_(pixels), width_(w), height_(h), clip_(0, 0, w, h) {}

void Canvas::pushClip(const Rect &r) {
    clipStack_.push_back(clip_);
    clip_ = clip_.intersect(r);
}

void Canvas::popClip() {
    if (clipStack_.empty()) {
        clip_ = bounds();
        return;
    }
    clip_ = clipStack_.back();
    clipStack_.pop_back();
}

void Canvas::clear(Color c) {
    std::fill(pixels_, pixels_ + std::size_t(width_) * height_, c);
}

void Canvas::fill(const Rect &r, Color c) {
    const Rect a = r.intersect(clip_);
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        Color *row = rowAt(y) + a.x;
        std::fill(row, row + a.w, c);
    }
}

void Canvas::fillBlend(const Rect &r, Color c, int alpha) {
    const Rect a = r.intersect(clip_);
    if (a.empty() || alpha <= 0) return;
    if (alpha >= 255) {
        fill(r, c);
        return;
    }
    for (int y = a.y; y < a.bottom(); ++y) {
        Color *row = rowAt(y);
        for (int x = a.x; x < a.right(); ++x) row[x] = mix(row[x], c, alpha);
    }
}

void Canvas::frame(const Rect &r, Color c) { frameThick(r, c, 1); }

void Canvas::frameThick(const Rect &r, Color c, int t) {
    if (r.empty() || t <= 0) return;
    fill(Rect(r.x, r.y, r.w, t), c);
    fill(Rect(r.x, r.bottom() - t, r.w, t), c);
    fill(Rect(r.x, r.y + t, t, r.h - 2 * t), c);
    fill(Rect(r.right() - t, r.y + t, t, r.h - 2 * t), c);
}

void Canvas::hline(int x, int y, int w, Color c) { fill(Rect(x, y, w, 1), c); }
void Canvas::vline(int x, int y, int h, Color c) { fill(Rect(x, y, 1, h), c); }

void Canvas::gradient(const Rect &r, Color top, Color bottom) {
    if (r.h <= 0) return;
    for (int i = 0; i < r.h; ++i) {
        const int t = r.h > 1 ? (i * 255) / (r.h - 1) : 0;
        fill(Rect(r.x, r.y + i, r.w, 1), mix(top, bottom, t));
    }
}

void Canvas::bevel(const Rect &r, Color light, Color dark) {
    if (r.empty()) return;
    hline(r.x, r.y, r.w, light);
    vline(r.x, r.y, r.h, light);
    hline(r.x, r.bottom() - 1, r.w, dark);
    vline(r.right() - 1, r.y, r.h, dark);
}

void Canvas::blit(const Bitmap &src, const Rect &srcRect, int dx, int dy) {
    if (!src.valid()) return;
    const Rect s = srcRect.intersect(src.bounds());
    if (s.empty()) return;
    Rect d(dx + (s.x - srcRect.x), dy + (s.y - srcRect.y), s.w, s.h);
    const Rect a = d.intersect(clip_);
    if (a.empty()) return;
    const int ox = a.x - d.x, oy = a.y - d.y;
    for (int y = 0; y < a.h; ++y) {
        const Color *sp = src.pixels() +
                          std::size_t(s.y + oy + y) * src.width() + (s.x + ox);
        Color *dp = rowAt(a.y + y) + a.x;
        std::memcpy(dp, sp, std::size_t(a.w) * sizeof(Color));
    }
}

void Canvas::blitAlpha(const Bitmap &src, const Rect &srcRect, int dx, int dy) {
    if (!src.valid()) return;
    const Rect s = srcRect.intersect(src.bounds());
    if (s.empty()) return;
    Rect d(dx + (s.x - srcRect.x), dy + (s.y - srcRect.y), s.w, s.h);
    const Rect a = d.intersect(clip_);
    if (a.empty()) return;
    const int ox = a.x - d.x, oy = a.y - d.y;
    for (int y = 0; y < a.h; ++y) {
        const Color *sp = src.pixels() +
                          std::size_t(s.y + oy + y) * src.width() + (s.x + ox);
        Color *dp = rowAt(a.y + y) + a.x;
        for (int x = 0; x < a.w; ++x) {
            const Color c = sp[x];
            const int al = alphaOf(c);
            if (al == 0) continue;
            dp[x] = (al == 255) ? c : mix(dp[x], c, al);
        }
    }
}

void Canvas::blitScaled(const Bitmap &src, const Rect &srcRect, const Rect &dst,
                        bool alpha) {
    blitScaledTinted(src, srcRect, dst, alpha, 0, 0);
}

void Canvas::blitScaledTinted(const Bitmap &src, const Rect &srcRect,
                              const Rect &dst, bool alpha, Color tint,
                              int amount) {
    if (!src.valid() || dst.empty() || srcRect.empty()) return;
    const Rect a = dst.intersect(clip_);
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        const int sy = srcRect.y + ((y - dst.y) * srcRect.h) / dst.h;
        if (sy < 0 || sy >= src.height()) continue;
        const Color *srow = src.pixels() + std::size_t(sy) * src.width();
        Color *drow = rowAt(y);
        for (int x = a.x; x < a.right(); ++x) {
            const int sx = srcRect.x + ((x - dst.x) * srcRect.w) / dst.w;
            if (sx < 0 || sx >= src.width()) continue;
            Color c = srow[sx];
            if (alpha) {
                const int al = alphaOf(c);
                if (al == 0) continue;
                if (amount > 0) c = mix(c, tint, amount);
                drow[x] = (al == 255) ? c : mix(drow[x], c, al);
            } else {
                drow[x] = amount > 0 ? mix(c, tint, amount) : c;
            }
        }
    }
}

void Canvas::text(const Font &font, int x, int y, const char *s, Color c) {
    if (!s) return;
    const int h = font.height;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s);
         *p; ++p, x += font.width) {
        const unsigned char ch = *p < 128 ? *p : '?';
        if (ch <= 32) continue;
        if (x + font.width <= clip_.x) continue;
        if (x >= clip_.right()) break;
        const unsigned char *glyph = font.rows + std::size_t(ch) * h;
        for (int gy = 0; gy < h; ++gy) {
            const int py = y + gy;
            if (py < clip_.y || py >= clip_.bottom()) continue;
            const unsigned bits = glyph[gy];
            if (!bits) continue;
            Color *row = rowAt(py);
            for (int gx = 0; gx < font.width; ++gx) {
                if (!(bits & (0x80u >> gx))) continue;
                const int px = x + gx;
                if (px < clip_.x || px >= clip_.right()) continue;
                row[px] = c;
            }
        }
    }
}

void Canvas::textShadow(const Font &font, int x, int y, const char *s, Color c,
                        Color shadow) {
    text(font, x + 1, y + 1, s, shadow);
    text(font, x, y, s, c);
}

void Canvas::textCentered(const Font &font, const Rect &r, const char *s,
                          Color c) {
    const int w = textWidth(font, s);
    text(font, r.x + (r.w - w) / 2, r.y + (r.h - font.height) / 2, s, c);
}

void Canvas::textRight(const Font &font, const Rect &r, const char *s, Color c) {
    const int w = textWidth(font, s);
    text(font, r.right() - w, r.y + (r.h - font.height) / 2, s, c);
}

void Canvas::triangleUp(int cx, int cy, int size, Color c) {
    for (int i = 0; i < size; ++i)
        fill(Rect(cx - i, cy + i - size / 2, 2 * i + 1, 1), c);
}

void Canvas::triangleDown(int cx, int cy, int size, Color c) {
    for (int i = 0; i < size; ++i) {
        const int w = size - 1 - i;
        fill(Rect(cx - w, cy + i - size / 2, 2 * w + 1, 1), c);
    }
}

void Canvas::triangleRight(int cx, int cy, int size, Color c) {
    for (int i = 0; i < size; ++i) {
        const int h = size - 1 - i;
        fill(Rect(cx + i - size / 2, cy - h, 1, 2 * h + 1), c);
    }
}

void Canvas::checkMark(int x, int y, int size, Color c) {
    const int h = size / 2;
    for (int i = 0; i < h; ++i) fill(Rect(x + i, y + size / 2 + i, 2, 2), c);
    for (int i = 0; i < size; ++i) fill(Rect(x + h + i, y + size - 1 - i, 2, 2), c);
}

void Canvas::crossMark(int x, int y, int size, Color c) {
    for (int i = 0; i < size; ++i) {
        fill(Rect(x + i, y + i, 2, 2), c);
        fill(Rect(x + size - 1 - i, y + i, 2, 2), c);
    }
}

}  // namespace gfx
