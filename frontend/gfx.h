// Software rasteriser for the Micropolis front end.
//
// Everything this port draws - map tiles, sprites, panels, text, dialogs -
// lands in a single RGBA8888 buffer that JavaScript hands to a 2D canvas as
// ImageData.  There is no OpenGL and no WebGL anywhere in the pipeline.
//
// Pixels are stored in memory order R,G,B,A, which is what ImageData wants,
// so on a little-endian target a Color is 0xAABBGGRR.

#ifndef MICROPOLIS_WASM_GFX_H
#define MICROPOLIS_WASM_GFX_H

#include <cstdint>
#include <string>
#include <vector>

namespace gfx {

using Color = std::uint32_t;

constexpr Color rgb(int r, int g, int b) {
    return 0xFF000000u | (static_cast<Color>(b) << 16) |
           (static_cast<Color>(g) << 8) | static_cast<Color>(r);
}

constexpr Color rgba(int r, int g, int b, int a) {
    return (static_cast<Color>(a) << 24) | (static_cast<Color>(b) << 16) |
           (static_cast<Color>(g) << 8) | static_cast<Color>(r);
}

constexpr int redOf(Color c) { return static_cast<int>(c & 0xFF); }
constexpr int greenOf(Color c) { return static_cast<int>((c >> 8) & 0xFF); }
constexpr int blueOf(Color c) { return static_cast<int>((c >> 16) & 0xFF); }
constexpr int alphaOf(Color c) { return static_cast<int>((c >> 24) & 0xFF); }

/// Mix `b` into `a` by `t` in 0..255.
Color mix(Color a, Color b, int t);

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;

    constexpr Rect() = default;
    constexpr Rect(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}

    constexpr int right() const { return x + w; }
    constexpr int bottom() const { return y + h; }
    constexpr bool empty() const { return w <= 0 || h <= 0; }

    constexpr bool contains(int px, int py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }

    Rect intersect(const Rect &o) const;
    Rect inset(int d) const { return Rect(x + d, y + d, w - 2 * d, h - 2 * d); }
};

/// A bitmap font of at most eight pixels per row, one byte per row.
struct Font {
    const unsigned char *rows;  ///< 128 glyphs of `height` bytes each.
    int width;
    int height;

    int advance() const { return width; }
};

extern const Font kSmallFont;  ///< Spleen 6x12, for dense readouts.
extern const Font kBigFont;    ///< Spleen 8x16, for headings and buttons.

int textWidth(const Font &font, const char *text);
int textWidth(const Font &font, const std::string &text);

/// An owned RGBA8888 image.
class Bitmap {
  public:
    Bitmap() = default;
    Bitmap(int w, int h) : width_(w), height_(h), pixels_(std::size_t(w) * h, 0) {}

    bool valid() const { return width_ > 0 && height_ > 0; }
    int width() const { return width_; }
    int height() const { return height_; }
    Rect bounds() const { return Rect(0, 0, width_, height_); }

    Color *pixels() { return pixels_.data(); }
    const Color *pixels() const { return pixels_.data(); }

    /// Take ownership of `w * h` RGBA bytes as produced by stb_image.
    void adopt(unsigned char *rgba, int w, int h);

  private:
    int width_ = 0;
    int height_ = 0;
    std::vector<Color> pixels_;
};

/// Draws into a borrowed pixel buffer, honouring a stack of clip rectangles.
class Canvas {
  public:
    Canvas(Color *pixels, int w, int h);

    int width() const { return width_; }
    int height() const { return height_; }
    Rect bounds() const { return Rect(0, 0, width_, height_); }
    const Rect &clip() const { return clip_; }

    void pushClip(const Rect &r);
    void popClip();

    void clear(Color c);
    void fill(const Rect &r, Color c);
    void fillBlend(const Rect &r, Color c, int alpha);
    void frame(const Rect &r, Color c);
    void frameThick(const Rect &r, Color c, int thickness);
    void hline(int x, int y, int w, Color c);
    void vline(int x, int y, int h, Color c);

    /// Vertical two-stop gradient, used for panel and button backgrounds.
    void gradient(const Rect &r, Color top, Color bottom);

    /// A rounded 3D bevel: light on top and left, dark on bottom and right.
    void bevel(const Rect &r, Color light, Color dark);

    void blit(const Bitmap &src, const Rect &srcRect, int dx, int dy);
    void blitAlpha(const Bitmap &src, const Rect &srcRect, int dx, int dy);
    /// Nearest-neighbour scale; `alpha` selects src-over instead of a copy.
    void blitScaled(const Bitmap &src, const Rect &srcRect, const Rect &dst,
                    bool alpha);
    /// As blitScaled, but every opaque pixel is mixed toward `tint`.
    void blitScaledTinted(const Bitmap &src, const Rect &srcRect,
                          const Rect &dst, bool alpha, Color tint, int amount);

    void text(const Font &font, int x, int y, const char *s, Color c);
    void text(const Font &font, int x, int y, const std::string &s, Color c) {
        text(font, x, y, s.c_str(), c);
    }
    /// Text with a one-pixel drop shadow, for labels over busy backgrounds.
    void textShadow(const Font &font, int x, int y, const char *s, Color c,
                    Color shadow);
    void textCentered(const Font &font, const Rect &r, const char *s, Color c);
    void textRight(const Font &font, const Rect &r, const char *s, Color c);

    // The UI wants a few marks the bitmap fonts do not carry.
    void triangleUp(int cx, int cy, int size, Color c);
    void triangleDown(int cx, int cy, int size, Color c);
    void triangleRight(int cx, int cy, int size, Color c);
    void checkMark(int x, int y, int size, Color c);
    void crossMark(int x, int y, int size, Color c);

  private:
    Color *pixels_;
    int width_;
    int height_;
    Rect clip_;
    std::vector<Rect> clipStack_;

    inline Color *rowAt(int y) { return pixels_ + std::size_t(y) * width_; }
};

}  // namespace gfx

#endif  // MICROPOLIS_WASM_GFX_H
