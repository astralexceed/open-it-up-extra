// EXTRA's sprite sheets.

#include "core/extra_sheet.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace piu {
namespace {

std::vector<std::string> tokens(const std::string& line) {
  std::vector<std::string> out;
  std::string word;
  for (const char c : line) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!word.empty()) out.push_back(word);
      word.clear();
    } else {
      word += c;
    }
  }
  if (!word.empty()) out.push_back(word);
  return out;
}

void tile_quad(Gl2D& gl, const ExtraSheet& s, std::size_t i) {
  const Sp2Tile& t = s.tiles[i];
  const auto f = [](int v) { return static_cast<float>(v); };
  gl.tile(s.textures[i].id, s.textures[i].width, s.textures[i].height, {f(t.x0), f(t.y1), t.u0, t.v0},
          {f(t.x1), f(t.y1), t.u1, t.v0}, {f(t.x1), f(t.y0), t.u1, t.v1},
          {f(t.x0), f(t.y0), t.u0, t.v1});
}

}  // namespace

std::vector<Sp2Tile> parse_sp2(std::string_view text) {
  // "T name texture x0 y0 w h sx sy sw sh"; the rest of the lines are skipped.
  std::vector<Sp2Tile> out;
  std::istringstream in{std::string(text)};
  std::string line;
  while (std::getline(in, line)) {
    const std::vector<std::string> t = tokens(line);
    if (t.empty() || t[0] != "T" || t.size() < 3) continue;
    Sp2Tile tile;
    std::string texture = t[2];
    std::transform(texture.begin(), texture.end(), texture.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::size_t dot = texture.rfind('.');
    tile.texture = dot == std::string::npos ? texture : texture.substr(0, dot);
    const auto field = [&](std::size_t i) { return i < t.size() ? std::atoi(t[i].c_str()) : 0; };
    tile.x0 = static_cast<std::int16_t>(field(3));
    tile.y0 = static_cast<std::int16_t>(field(4));
    tile.x1 = static_cast<std::int16_t>(field(5) + tile.x0);
    tile.y1 = static_cast<std::int16_t>(field(6) + tile.y0);
    tile.u0 = static_cast<float>(field(7)) * 0.00390625f;
    tile.v0 = static_cast<float>(field(8)) * 0.00390625f;
    tile.u1 = static_cast<float>(field(9)) * 0.00390625f + tile.u0;
    tile.v1 = static_cast<float>(field(10)) * 0.00390625f + tile.v0;
    out.push_back(tile);
  }
  return out;
}

ExtraSheet load_extra_sheet(const ReadText& read, const LoadTexture& texture, const std::string& res,
                            const std::string& name) {
  ExtraSheet sheet;
  // The library finds files by stem: "spr/select/select" for select.sp2.
  const std::string stem = name.substr(0, name.rfind('.'));
  if (const std::optional<std::string> text = read("spr/" + res + "/" + stem)) sheet.tiles = parse_sp2(*text);
  for (const Sp2Tile& t : sheet.tiles) sheet.textures.push_back(texture("png/" + res + "/" + t.texture));
  return sheet;
}

void sheet_origin(Gl2D& gl, const ExtraSheet& s, std::size_t i) {
  if (s.has(i)) tile_quad(gl, s, i);
}

void sheet_at(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y) {
  if (!s.has(i)) return;
  const Sp2Tile& t = s.tiles[i];
  gl.push();
  gl.translate(static_cast<float>(x - t.x1 / 2), static_cast<float>(y - t.y1 / 2));
  tile_quad(gl, s, i);
  gl.pop();
}

void sheet_scaled(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y, float scale) {
  if (!s.has(i)) return;
  const Sp2Tile& t = s.tiles[i];
  gl.push();
  gl.translate(static_cast<float>(x) - static_cast<float>(t.x1) * scale * 0.5f,
               static_cast<float>(y) - static_cast<float>(t.y1) * scale * 0.5f);
  gl.scale(scale, scale);
  tile_quad(gl, s, i);
  gl.pop();
}

void sheet_rotated(Gl2D& gl, const ExtraSheet& s, std::size_t i, int dx, int dy, float angle, float scale) {
  if (!s.has(i)) return;
  const Sp2Tile& t = s.tiles[i];
  gl.push();
  const int px = t.x1 / 2 - dx, py = t.y1 / 2 - dy;
  gl.translate(static_cast<float>(px), static_cast<float>(py));
  gl.rotate(angle);
  gl.translate(static_cast<float>(dx) - static_cast<float>(t.x1) * scale * 0.5f,
               static_cast<float>(dy) - static_cast<float>(t.y1) * scale * 0.5f);
  gl.scale(scale, scale);
  tile_quad(gl, s, i);
  gl.pop();
}

void sheet_additive(Gl2D& gl, const ExtraSheet& s, std::size_t i, int x, int y) {
  gl.set_additive(true);
  sheet_at(gl, s, i, x, y);
  gl.set_additive(false);
}

void sheet_strip(Gl2D& gl, const ExtraSheet& s, std::size_t i, int top, int bottom) {
  if (!s.has(i)) return;
  const Sp2Tile& t = s.tiles[i];
  const auto f = [](int v) { return static_cast<float>(v); };
  gl.tile(s.textures[i].id, s.textures[i].width, s.textures[i].height, {f(t.x0), f(top), t.u0, t.v0},
          {f(t.x1), f(top), t.u1, t.v0}, {f(t.x1), f(bottom), t.u1, t.v1},
          {f(t.x0), f(bottom), t.u0, t.v1});
}

}  // namespace piu
