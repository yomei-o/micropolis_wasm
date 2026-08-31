#include "tileset.h"

#include <cstdio>
#include <cstdlib>

#include "stb_image.h"

namespace {

// Strip file suffixes, indexed by SpriteType (1..7); slot 0 is unused.
const char *const kSpriteSuffix[8] = {
    nullptr, "train", "chopper", "plane", "ship", "monster", "tornado",
    "explode",
};

/// The sprite sheets are palette PNGs with no alpha channel and no transparent
/// index: each one is drawn on a flat background colour instead - pure black
/// for most of them, a very dark blue for the monster.  Take the colour of the
/// top-left pixel, which is background on every sheet, and knock it out.
void colorKey(gfx::Bitmap *bitmap) {
    if (!bitmap->valid()) return;
    gfx::Color *px = bitmap->pixels();
    const gfx::Color key = px[0] | 0xFF000000u;
    const std::size_t n = std::size_t(bitmap->width()) * bitmap->height();
    for (std::size_t i = 0; i < n; ++i) {
        if ((px[i] | 0xFF000000u) == key) px[i] = 0;
    }
}

bool loadPng(const std::string &path, gfx::Bitmap *out) {
    int w = 0, h = 0, channels = 0;
    unsigned char *data = stbi_load(path.c_str(), &w, &h, &channels, 4);
    if (!data) {
        std::fprintf(stderr, "tileset: cannot read %s (%s)\n", path.c_str(),
                     stbi_failure_reason() ? stbi_failure_reason() : "?");
        return false;
    }
    out->adopt(data, w, h);
    stbi_image_free(data);
    return true;
}

}  // namespace

bool Tileset::load(const std::string &dir, const std::string &name) {
    name_ = name;
    if (!loadPng(dir + "/" + name + ".png", &atlas_)) return false;
    buildTileColors();

    for (int i = 1; i < 8; ++i) {
        const std::string path = dir + "/" + name + "-sprite-" +
                                 kSpriteSuffix[i] + ".png";
        if (loadPng(path, &sprites_[i]))  // absence is not fatal
            colorKey(&sprites_[i]);
    }
    return true;
}

void Tileset::buildTileColors() {
    const int cols = atlas_.width() / kTilePixels;
    const int rows = atlas_.height() / kTilePixels;
    for (int tile = 0; tile < 1024; ++tile) {
        const int cx = tile % kColumns;
        const int cy = tile / kColumns;
        if (cx >= cols || cy >= rows) {
            tileColor_[tile] = gfx::rgb(0, 0, 0);
            continue;
        }
        long r = 0, g = 0, b = 0;
        for (int y = 0; y < kTilePixels; ++y) {
            const gfx::Color *row =
                atlas_.pixels() +
                std::size_t(cy * kTilePixels + y) * atlas_.width() +
                cx * kTilePixels;
            for (int x = 0; x < kTilePixels; ++x) {
                r += gfx::redOf(row[x]);
                g += gfx::greenOf(row[x]);
                b += gfx::blueOf(row[x]);
            }
        }
        const int n = kTilePixels * kTilePixels;
        tileColor_[tile] = gfx::rgb(int(r / n), int(g / n), int(b / n));
    }
}

const gfx::Bitmap *Tileset::spriteSheet(int spriteType) const {
    if (spriteType < 1 || spriteType > 7) return nullptr;
    const gfx::Bitmap &b = sprites_[spriteType];
    return b.valid() ? &b : nullptr;
}

gfx::Rect Tileset::spriteFrameRect(int spriteType, int frame, int width,
                                   int height) const {
    const gfx::Bitmap *sheet = spriteSheet(spriteType);
    if (!sheet || width <= 0 || height <= 0) return gfx::Rect();
    const int count = sheet->width() / width;
    if (count <= 0) return gfx::Rect();

    // The engine numbers frames from one; zero means the sprite is inactive.
    int index = frame - 1;

    // The train strip is drawn in order of angle - vertical, "/", horizontal,
    // "\" - and not in the order the engine numbers its frames, where 1 is
    // north/south, 2 is east/west and 3 and 4 are the two turns.  Taking the
    // strip at face value put a diagonal carriage on every straight east-west
    // run.  The other kinds do line up frame for frame.
    if (spriteType == 1) {  // SPRITE_TRAIN
        static const int kTrainSlot[5] = {0, 2, 1, 3, 4};
        if (frame >= 1 && frame <= 5) index = kTrainSlot[frame - 1];
    }

    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    return gfx::Rect(index * width, 0, width, height);
}
