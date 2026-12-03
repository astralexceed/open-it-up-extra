// EXTRA's sprite sheets (.SP2 lists of tiles over 256x256 textures) and the game's ways of
// drawing a tile: at its own place, centred on a point, scaled, rotated, added on, or
// stretched between two heights.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/assets.h"
#include "core/gl2d.h"

namespace piu {

// A line "T name texture.tga x0 y0 w h sx sy sw sh" of a .SP2 file. The picture covers
// (x0, y0) to (x0 + w, y0 + h), y up; its texture coordinates are always over 256, as
// the game reads them, whatever the texture's size (sw < 0 flips it).
struct Sp2Tile {
  std::string texture;  // Without the extension: the .tga is the .png of the same name.
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};
std::vector<Sp2Tile> parse_sp2(std::string_view text);

// A .SP2 loaded with its textures (the game's tables of 44-byte tiles).
struct ExtraSheet {
  std::vector<Sp2Tile> tiles;
  std::vector<Texture> textures;
  bool has(std::size_t i) const { return i < tiles.size() && textures[i].valid(); }
};

using ReadText = std::function<std::optional<std::string>(const std::string&)>;
using LoadTexture = std::function<Texture(const std::string&)>;
// "name.sp2" of BGA\<res>.DAT: spr/<res>/<stem> and its textures png/<res>/<texture>.
ExtraSheet load_extra_sheet(const ReadText& read, const LoadTexture& texture, const std::string& res,
                            const std::string& name);

// The tile at its own place.
void sheet_origin(Gl2D& gl, const ExtraSheet& s, std::size_t i);
// The tile's corner at (x - x1 / 2, y - y1 / 2), in whole pixels.
void sheet_at(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y);
// glTranslatef(x - x1 s / 2, y - y1 s / 2), glScalef(s, s).
void sheet_scaled(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y, float scale);
// Scaled by s about the tile's centre and turned by `angle` degrees about the point
// (x1 / 2 - dx, y1 / 2 - dy).
void sheet_rotated(Gl2D& gl, const ExtraSheet& s, std::size_t i, int dx, int dy, float angle, float scale);
// As sheet_at, blended with GL_SRC_ALPHA / GL_ONE.
void sheet_additive(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y);
// The tile's columns x0 to x1 stretched from y = top (its first texture row) down
// to y = bottom (its last).
void sheet_strip(Gl2D& gl, const ExtraSheet& s, std::size_t i, int top, int bottom);

}  // namespace piu
