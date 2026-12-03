// Tests of EXTRA's selection and formats, from what F2 System's program does. No game data.

#include <cmath>
#include <cstring>
#include <optional>
#include <cstdio>
#include <string>
#include <vector>

#include "core/extra_select.h"
#include "extractor/extra_formats.h"

namespace {

int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FALLA: %s\n", what);
    ++failures;
  }
}

class FakeIo : public piu::ExtraSelect::Io {
 public:
  std::string cfg;
  int credits = 0;
  std::vector<std::string> log;
  unsigned seed = 1;
  std::optional<std::string> read_text(const std::string& path) override {
    if (path == "game.cfg") return cfg;
    if (path.rfind("spr/", 0) == 0) {
      // 80 tiles of one texture each, enough for every sheet.
      std::string text = "TYPE TILE\r\n";
      for (int i = 0; i < 80; ++i) text += "T t" + std::to_string(i) + " a.tga 0 0 32 32 0 0 32 32\r\n";
      return text;
    }
    return std::nullopt;
  }
  piu::Texture texture(const std::string&) override { return {1, 256, 256}; }
  bool credit_available() override { return credits > 0; }
  void spend_credit() override { --credits; }
  bool event_mode() override { return false; }
  void play_music(int song) override { log.push_back("music " + std::to_string(song)); }
  void play_preview(int song) override { log.push_back("preview " + std::to_string(song)); }
  void stop_music() override {}
  void sound(int, int effect, int) override { log.push_back("sound " + std::to_string(effect)); }
  int random() override {
    seed = seed * 0x41c64e6du + 0x3039u;
    return static_cast<int>(seed >> 16 & 0x7fff);
  }
  void draw_overlays(piu::Gl2D&) override {}
};

const char* kCfg =
    "// comment\r\n"
    "MODENAME NORMAL  0\r\nSONG 15 1 0\r\nSONG 47 1 0\r\nSONG 44 2 0\r\nSONG 41 2 0\r\nSONG 17 2 0\r\n"
    "MODENAME HARD 0\r\nSONG 44 4 0\r\nSONG 41 4 0\r\n"
    "MODENAME XX 0\r\nSONG 39 0 0\r\nSONG 39 0 2\r\nSONG 40 0 0\r\nSONG 40 0 2\r\n"
    "MODENAME DOUBLE 0\r\nSONG 17 3 0\r\nSONG 41 4 0\r\n"
    "MODENAME REMIX 0\r\nSONG 28 3 0\r\nSONG 28 3 2\r\nSONG 27 4 0\r\nSONG 27 4 2\r\n"
    "MODENAME BATTLE 0\r\nSONG 44 4 0\r\nSONG 41 4 0\r\nSONG 42 5 0\r\n";

struct Rig {
  FakeIo io;
  piu::ExtraSelect sel;
  piu::ExtraPlayers shared;
  piu::DrawList list;
  Rig(std::uint32_t players) {
    io.cfg = kCfg;
    shared.players = players;
    sel.power_on(io, 6);
    sel.enter(shared);
  }
  std::optional<piu::ExtraStart> step(std::uint32_t pressed = 0, std::uint32_t held = 0) {
    list.clear();
    piu::Gl2D gl(list);
    return sel.frame(io, shared, pressed, held, gl);
  }
};

void test_formats() {
  const auto tiles = piu::parse_sp2("TYPE TILE\r\nNUM 1\r\nT se11 bar1.tga 0 0 210 128 255 0 -210 128\r\nT x a.TGA 2 3 4 5 6 7 8 9\r\n");
  check(tiles.size() == 2, "sp2: two tiles");
  check(tiles[0].texture == "bar1" && tiles[0].x1 == 210 && tiles[0].y1 == 128, "sp2: rectangle");
  check(std::fabs(tiles[0].u0 - 255.0f / 256) < 1e-6f && std::fabs(tiles[0].u1 - 45.0f / 256) < 1e-6f, "sp2: flipped u over 256");
  check(tiles[1].x0 == 2 && tiles[1].x1 == 6 && tiles[1].y1 == 8 && tiles[1].texture == "a", "sp2: offset and lower case");

  const piu::ExtraLists l = piu::parse_game_cfg(kCfg);
  check(l.count[0] == 5 && l.count[2] == 4 && l.count[5] == 3, "game.cfg: counts");
  check(l.entry[2][1].song == 39 && l.entry[2][1].type == 2 && l.entry[0][2].level == 2, "game.cfg: entries");
  check(l.entry[0][7].type == 2, "game.cfg: unused places are type 2");
  {
    // A 2x2 .bmp of F2's container: bottom row first, BGR, two bytes after the pixels.
    std::vector<std::uint8_t> bmp(54 + 12 + 2, 0);
    bmp[0] = 'B', bmp[1] = 'M', bmp[10] = 54, bmp[18] = 2, bmp[22] = 2, bmp[28] = 24;
    const std::uint8_t px[12] = {1, 2, 3, 0, 0, 0, 10, 20, 30, 40, 50, 60};
    std::memcpy(bmp.data() + 54, px, sizeof px);
    const auto image = piu::extract::decode_f2_bmp(bmp.data(), bmp.size());
    check(image && image->width == 2 && image->height == 2 && image->channels == 3, "bmp: size");
    check(image && image->pixels[0] == 30 && image->pixels[2] == 10 && image->pixels[6] == 3 && image->pixels[8] == 1, "bmp: upside down, BGR");
    check(!piu::extract::decode_f2_bmp(bmp.data(), 60), "bmp: too short");
  }

  // A "pump 5.0" chart of 3 rows: a tap in column 0, a held note in column 9 from row 1 to 2.
  std::vector<std::uint8_t> not5(216 + 18, 0);
  std::snprintf(reinterpret_cast<char*>(not5.data()), 9, "pump 5.0");
  not5[10] = 3;
  const float bpm = 120.5f;
  std::memcpy(&not5[16], &bpm, 4);
  not5[16 + 0x78] = 2;
  not5[16 + 0x80] = 4;
  not5[216 + 0] = 0x00, not5[216 + 1] = 0x02;  // taps[0] = 0x200: column 0
  not5[216 + 6 + 2] = 0x01;                    // starts[1] = 1: column 9
  not5[216 + 12 + 4] = 0x01;                   // ends[2] = 1
  const std::string json = piu::extract::not5_to_json(not5, "04_N1.NOT");
  check(json.find("\"bpm\":[120.5,0,") != std::string::npos, "not5: bpm");
  check(json.find("{\"row\":0,\"a\":512,\"b\":0,\"c\":0}") != std::string::npos, "not5: tap");
  check(json.find("{\"row\":1,\"a\":0,\"b\":1,\"c\":0}") != std::string::npos, "not5: hold start");
  check(json.find("{\"row\":2,\"a\":0,\"b\":0,\"c\":1}") != std::string::npos, "not5: hold end");
  not5.pop_back();
  check(piu::extract::not5_to_json(not5, "x").empty(), "not5: wrong size");
}

void test_moves() {
  Rig r(1);
  r.step();  // phase 2: loads
  check(r.sel.phase() == 3 && r.sel.visible(2) == 15 && r.sel.visible(0) == 41 && r.sel.visible(4) == 44, "visible five");
  // Held DR: one move, then none until the titles counter passes 20 (22 frames).
  int moves = 0, last = 0;
  for (int f = 1; f <= 60; ++f) {
    const int before = r.sel.cursor(0);
    r.step(0, 0x02);
    if (r.sel.cursor(0) != before) ++moves, last = f;
  }
  check(moves == 3 && last == 45, "held DR repeats every 22 frames");
  // The five shown change on the 10th frame of the slide.
  Rig q(1);
  q.step();
  q.step(0, 0x02);
  for (int f = 0; f < 9; ++f) q.step();
  check(q.sel.visible(2) == 15, "titles change after the slide's first half (not yet)");
  q.step();
  check(q.sel.visible(2) == 47, "titles change after the slide's first half");
  // UL from NORMAL wraps to REMIX; the next move waits for the modes counter (> 60).
  Rig m(1);
  m.step();
  m.step(0, 0x08);
  check(m.sel.mode() == 4, "UL wraps NORMAL to REMIX");
  int f = 0;
  while (m.sel.mode() == 4 && f < 100) m.step(0, 0x08), ++f;
  check(f == 62, "next mode after 62 frames");
}

void test_start() {
  Rig r(1);
  r.step();
  r.step(0x04);
  check(r.sel.marked() && r.io.log.back() == "preview 15", "first C plays the preview");
  r.step(0x04);
  const auto s = r.step();
  check(s && s->chart == "15_n1" && s->flag == "-S" && s->bga == "15" && s->title == "t15", "NORMAL, one player");
  check((r.shared.players & 0x10) != 0, "NORMAL bit");
  check(r.sel.lists().count[0] == 4 && r.sel.lists().entry[0][0].song == 47, "the song played leaves its list");

  Rig two(3);
  two.step();
  check(two.sel.lists().count[2] == 2 && two.sel.lists().entry[2][1].song == 40, "two players: XX without doubles");
  // DOUBLE with two players is BATTLE: _h, P2 the same steps, so "1".
  for (int k = 0; k < 3; ++k) {
    two.step(0, 0x10);
    for (int f = 0; f < 61; ++f) two.step();
  }
  check(two.sel.mode() == 3, "UR three times: DOUBLE");
  two.step(0x04);
  two.step(0x04);
  const auto b = two.step();
  check(b && b->chart == "44_h1" && (two.shared.players & 0x1040) == 0x1040, "BATTLE: 44_h1");
  check(two.sel.lists().count[5] == 2, "BATTLE's list loses the song");

  // XX: the hidden song after the 1st stage, single and double.
  Rig x(1);
  x.step();
  for (int k = 0; k < 2; ++k) {
    x.step(0, 0x10);
    for (int f = 0; f < 61; ++f) x.step();
  }
  check(x.sel.mode() == 2, "XX");
  x.step(0x04);
  x.step(0x04);
  const auto c = x.step();
  check(c && c->chart == "39_x1" && (x.shared.players & 0x400) != 0, "XX single: _x1");
  check(x.sel.lists().count[2] == 5 && x.sel.lists().entry[2][3].song == 7 && x.sel.lists().entry[2][4].type == 2, "XX gains 07");
}

void test_timeout_and_codes() {
  Rig r(1);
  r.step();
  std::optional<piu::ExtraStart> s;
  int f = 0;
  while (!s && f < 4000) s = r.step(), ++f;
  check(s && f == 3601, "60 seconds, then the song in the middle");

  Rig c(1);
  c.step();
  for (const std::uint32_t p : {8u, 16u, 8u, 16u, 4u}) c.step(p);
  check((c.shared.mods[0] & 2) != 0 && !c.sel.marked(), "speed code, its C plays no preview");
  for (const std::uint32_t p : {8u, 16u, 8u, 16u, 4u}) c.step(p);
  check((c.shared.mods[0] & 0x0e) == 4, "speed 2 then 4");
  for (const std::uint32_t p : {1u, 16u, 1u, 16u, 1u, 16u, 8u, 4u}) c.step(p);
  check(c.shared.arrow_skin == 1, "code 12: skin 1");
  for (const std::uint32_t p : {1u, 2u, 1u, 2u, 1u, 2u, 1u, 2u}) c.step(p);
  check(c.shared.mods[0] == 0 && c.shared.arrow_skin == 0, "code 0: all off");
}

}  // namespace

int main() {
  test_formats();
  test_moves();
  test_start();
  test_timeout_and_codes();
  if (failures == 0) std::printf("extra_test: todo bien\n");
  return failures == 0 ? 0 : 1;
}
