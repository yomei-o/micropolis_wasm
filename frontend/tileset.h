// Tile and sprite artwork, loaded from the PNG sheets in assets/tilesets.
//
// The map atlas is 512x512: thirty-two columns of sixteen-pixel tiles, so tile
// N sits at ((N % 32) * 16, (N / 32) * 16).  That is the same numbering the
// engine uses for the low ten bits of a map cell, which is why nothing here
// needs a translation table.
//
// Each sprite kind has its own strip, one row of frames laid out left to
// right, each frame as wide as the engine's SimSprite::width for that kind.

#ifndef MICROPOLIS_WASM_TILESET_H
#define MICROPOLIS_WASM_TILESET_H

#include <string>

#include "gfx.h"

class Tileset {
  public:
    static constexpr int kTilePixels = 16;
    static constexpr int kColumns = 32;

    /// Load `<dir>/<name>.png` and the seven `<name>-sprite-*.png` strips.
    /// Returns false only if the map atlas is missing; sprite strips are
    /// optional and simply leave that sprite kind undrawn.
    bool load(const std::string &dir, const std::string &name);

    bool valid() const { return atlas_.valid(); }
    const std::string &name() const { return name_; }
    const gfx::Bitmap &atlas() const { return atlas_; }

    static gfx::Rect tileRect(int tile) {
        const int t = tile & 0x3FF;
        return gfx::Rect((t % kColumns) * kTilePixels,
                         (t / kColumns) * kTilePixels, kTilePixels,
                         kTilePixels);
    }

    /// Average colour of a tile, for the one-pixel-per-tile overview map.
    gfx::Color tileColor(int tile) const { return tileColor_[tile & 0x3FF]; }

    /// Sprite strip for a SpriteType, or nullptr when it failed to load.
    const gfx::Bitmap *spriteSheet(int spriteType) const;
    /// Frame rectangle within that strip; `frame` is the engine's 1-based one.
    gfx::Rect spriteFrameRect(int spriteType, int frame, int width,
                              int height) const;

  private:
    void buildTileColors();

    std::string name_;
    gfx::Bitmap atlas_;
    gfx::Bitmap sprites_[8];  // indexed by SpriteType, 0 unused
    gfx::Color tileColor_[1024] = {};
};

#endif  // MICROPOLIS_WASM_TILESET_H
