// Tests of EXTRA's machine, screens and charts. Needs no game data.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#include "core/bga_player.h"
#include "core/gl2d.h"
#include "core/host.h"
#include "core/machine.h"
#include "core/png.h"
#include "core/ui3.h"

namespace {

int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FALLA: %s\n", what);
    ++failures;
  }
}
bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

class FakeHost : public piu::Host {
 public:
  std::map<std::string, std::string> files;
  std::map<std::string, piu::Pixels> pictures;
  std::vector<int> tracks;  // -1 = stop.
  std::vector<int> sounds;  // sound | channel << 8.
  unsigned next_id = 1;

  std::optional<std::string> read_text(const std::string& path) override {
    const auto it = files.find(path);
    if (it == files.end()) return std::nullopt;
    return it->second;
  }
  piu::Texture texture(const std::string& path) override {
    const auto it = pictures.find(path);
    if (it == pictures.end()) return {};
    return piu::Texture{next_id++, it->second.width, it->second.height};
  }
  std::optional<piu::Pixels> pixels(const std::string& path) override {
    const auto it = pictures.find(path);
    if (it != pictures.end()) ++uploads, last_upload = path;
    if (it == pictures.end()) return std::nullopt;
    return it->second;
  }
  piu::Texture upload(piu::TextureId id, const piu::Pixels& image) override {
    return piu::Texture{id != 0 ? id : next_id++, image.width, image.height};
  }
  std::size_t uploads = 0;
  std::string last_upload;
  void play_track(int track) override { tracks.push_back(track); }
  void play_preview(int track) override { tracks.push_back(1000 + track); }
  void stop_track() override { tracks.push_back(-1); }
  void play_sound(int sound, int channel, bool) override { sounds.push_back(sound | channel << 8); }
  std::optional<std::vector<std::uint8_t>> eeprom;
  int eeprom_writes = 0;
  std::optional<std::vector<std::uint8_t>> read_eeprom() override { return eeprom; }
  void write_eeprom(const std::vector<std::uint8_t>& bytes) override {
    eeprom = bytes;
    ++eeprom_writes;
  }
};

piu::Pixels picture(int w, int h) {
  piu::Pixels p;
  p.width = w;
  p.height = h;
  p.channels = 3;
  p.data.assign(static_cast<std::size_t>(w * h * 3), 0);
  return p;
}

const char* kEmptyBga = "{\"source\":\"X.BGA\",\"strt\":0,\"layers\":[]}";

// A "pump 5.0" chart at 60 bpm, 2 rows a beat, 40 rows: a tap on row 8 (DL) and a held note
// on UR from row 12 to row 16.
const char* kChart5 =
    "{\"source\":\"15_N1.NOT\",\"format\":5,\"bpm\":[60,60,60,60,60,60,60,60,60,60],\"start\":[0,0,0,0,0,0,0,0,0,0],"
    "\"change\":[0,0,0,0,0,0,0,0,0,0],\"rows_per_beat\":2,\"cd_track\":4,\"rows\":40,"
    "\"steps\":[{\"row\":8,\"a\":512,\"b\":0,\"c\":0},{\"row\":12,\"a\":0,\"b\":64,\"c\":0},{\"row\":16,\"a\":0,\"b\":0,\"c\":64}]}";

FakeHost make_host() {
  FakeHost host;
  host.pictures["png/00/font"] = picture(256, 256);
  host.pictures["png/00/event"] = picture(256, 256);
  host.pictures["png/00/arrow01"] = picture(256, 256);
  std::string sp2 = "TYPE TILE\nNUM 60\n";
  for (int i = 0; i < 60; ++i) sp2 += "T p" + std::to_string(i) + " arrow01.tga -8 -8 16 16 0 0 16 16\n";
  for (const char* name : {"arrow541", "arrow542", "arrow543", "arrow544", "arrow545"}) {
    host.files[std::string("spr/00/") + name] = sp2;
  }
  for (const char* res : {"81", "03", "15"}) host.files[std::string("bga/") + res] = kEmptyBga;
  host.files["charts/15_n1"] = kChart5;
  // The demo's songs, "NN_h2".
  for (const int song : {41, 44, 42, 15, 4, 17, 13, 16, 45, 47, 14, 6, 9, 40, 11, 5, 39, 19}) {
    char name[32];
    std::snprintf(name, sizeof name, "charts/%02d_h2", song);
    host.files[name] = kChart5;
  }
  host.files["game.cfg"] = "MODENAME NORMAL 0\r\nSONG 15 1 0\r\nSONG 17 1 0\r\n";
  return host;
}

void run_frames(piu::Machine& m, piu::DrawList& list, int n) {
  for (int i = 0; i < n; ++i) m.frame(list);
}

void press(piu::Machine& m, piu::DrawList& list, std::uint32_t bits) {
  m.set_held(bits);
  m.frame(list);
  m.set_held(0);
  m.frame(list);
}

void test_chart5() {
  const std::optional<piu::ChartEx> c = piu::parse_chart_ex(kChart5);
  check(c.has_value(), "carga el formato 5");
  if (!c) return;
  check(c->end_row == 40, "termina en sus filas");
  check(c->cells[8][0] == '9' && c->holds[8][0] == 0, "tap");
  check(c->holds[12][3] == 1 && c->cells[12][3] == '0', "inicio de nota larga: celda 1, flecha '0'");
  check(c->holds[13][3] == 3 && c->holds[15][3] == 3 && c->cells[14][3] == '0', "cuerpo: celda 3");
  check(c->holds[16][3] == 2 && c->holds[17][3] == 0, "fin: celda 2");
  check(c->change[1] == 9999999 && c->change[9] == 9999999, "cambios sin orden: nunca");
}

void test_attract_loop() {
  FakeHost host = make_host();
  piu::Machine m(host);
  piu::DrawList list;
  check(m.power_on(piu::MachineConfig{}), "enciende");
  m.frame(list);
  check(m.state() == 0xd, "estado 0 -> logo");
  m.frame(list);
  check(m.state() == 0xe, "logo cargado");
  run_frames(m, list, 500);
  check(m.state() == 0xe, "500 cuadros de logo");
  m.frame(list);
  check(m.state() == 0, "vuelve al estado 0");
  m.frame(list);
  check(m.state() == 0x10, "luego la intro");
  m.frame(list);
  check(m.state() == 0x11, "intro corriendo");
  check(std::find(host.tracks.begin(), host.tracks.end(), 1) == host.tracks.end(), "sin DEMO SOUND no hay pista 1");
  run_frames(m, list, 1020);
  check(m.state() == 0x11, "1020 cuadros de OPEN.DAT");
  m.frame(list);
  check(m.state() == 0x14, "la intro termina en el titulo");
  run_frames(m, list, 899);
  check(m.state() == 0x14, "titulo durante 900 cuadros");
  m.frame(list);
  check(m.state() == 0, "sin creditos vuelve al estado 0");
  m.frame(list);
  check(m.state() == 0, "turno 2: nada");
  m.frame(list);
  check(m.state() == 2 && (m.players() & 0x100000) != 0 && m.players() == 0x100533, "turno 3: la demo (-demo)");
}

void test_coins_and_start() {
  FakeHost host = make_host();
  piu::Machine m(host);
  piu::DrawList list;
  m.power_on(piu::MachineConfig{});
  for (int i = 0; i < 4; ++i) m.coin();
  check(host.sounds.size() == 4 && host.sounds.back() == 0, "moneda suelta: efecto 0, canal 0");
  m.coin();
  check(host.sounds.back() == 0x15, "moneda que completa un credito: efecto 0x15");
  m.frame(list);
  check(m.state() == 0x13, "con monedas, al titulo");
  m.frame(list);
  check(m.state() == 0x14, "titulo cargado");
  m.set_held(piu::input::kCenter);
  m.frame(list);
  check(m.players() == 1 && m.coins() == 0, "Start de P1 gasta el credito");
  check(host.sounds.back() == (3 | 2 << 8), "efecto 3 en el canal 2");
  m.set_held(0);
  run_frames(m, list, 0x3c);
  check(m.state() == 0x14, "espera 61 cuadros");
  m.frame(list);
  check(m.state() == 0xb, "a la seleccion");
}

void test_song_flow() {
  // Title, the selection's 60 seconds, the song in AUTO PLAY, CLEARED, the results and back.
  FakeHost host = make_host();
  piu::Machine m(host);
  piu::DrawList list;
  piu::MachineConfig config;
  config.coins_per_credit = 0;
  m.power_on(config);
  m.set_auto_play(true);
  m.frame(list);
  m.frame(list);
  m.set_held(piu::input::kCenter);
  m.frame(list);
  m.set_held(0);
  run_frames(m, list, 0x3d);
  check(m.state() == 0xb, "seleccion");
  int f = 0;
  while (m.state() == 0xb && f < 4000) m.frame(list), ++f;
  check(m.state() == 1, "se acaba el tiempo: run");
  f = 0;
  while (m.state() == 1 && f < 400) m.frame(list), ++f;
  check(m.state() == 2 && (m.players() & 0x11) == 0x11, "NORMAL, P1");
  f = 0;
  bool hold_drawn_held = false;
  while (m.state() == 2 && m.game_phase() == 0 && f < 2000) {
    m.frame(list), ++f;
    // The end of a held note goes once it passes the receptor while held.
    if (m.chart().holds[16][3] == 0 && m.chart().holds[15][3] == 0) hold_drawn_held = true;
  }
  check(hold_drawn_held, "AUTO PLAY: la nota larga se dibuja sostenida hasta su fin");
  const piu::PlayerEx& p = m.player(0);
  check(p.counts[0] == 6 && p.counts[4] == 0, "AUTO PLAY: el tap y la nota larga (inicio, tres filas de cuerpo y fin) en PERFECT");
  check(m.game_phase() == 2, "CLEARED");
  f = 0;
  while (m.state() == 2 && f < 400) m.frame(list), ++f;
  check(m.state() == 5 || m.state() == 4, "resultados");
  check(f > 300, "negro 1.75 s y CLEARED 3.5 s (estimaciones del port)");
  f = 0;
  while ((m.state() == 4 || m.state() == 5) && f < 500) m.frame(list), ++f;
  check(m.state() == 10 && m.stage() == 1, "siguiente etapa");
}

void test_eeprom() {
  check(piu::settings_checksum(reinterpret_cast<const std::uint8_t*>("Wikipedia"), 9) == 0x11e60398, "Adler-32");
  FakeHost host = make_host();
  piu::Machine m(host);
  check(m.power_on(), "enciende con EEPROM");
  check(host.eeprom_writes == 1 && host.eeprom->size() == 0x80, "EEPROM en blanco: se escribe");
  const std::vector<std::uint8_t>& e = *host.eeprom;
  check(e[0x70] == 'P' && e[0x71] == 'I' && e[0x72] == 'U' && e[0x73] == '4', "firma PIU4");
  const std::uint8_t factory[8] = {0, 1, 0, 0, 0, 0, 5, 1};
  check(std::equal(factory, factory + 8, e.begin() + 0x78), "valores de fabrica");
  FakeHost host2 = make_host();
  host2.eeprom = e;
  (*host2.eeprom)[0x7c] = 1;
  piu::Machine m2(host2);
  m2.power_on();
  check(m2.config().demo_sound == 0 && host2.eeprom_writes == 0, "suma mala: fabrica sin escribir");
}

void test_service_menu() {
  FakeHost host = make_host();
  piu::Machine m(host);
  piu::DrawList list;
  m.power_on();
  run_frames(m, list, 2);
  m.set_held(piu::input::kTest);
  m.frame(list);
  check(m.state() == 0x1c, "TEST en el logo: al servicio");
  m.set_held(0);
  m.frame(list);
  check(m.state() == 0x1d, "menu de servicio");
  for (int i = 0; i < 3; ++i) press(m, list, piu::input::kTest);
  press(m, list, piu::input::kService);
  // DEMO SOUND is item 3.
  for (int i = 0; i < 3; ++i) press(m, list, piu::input::kTest);
  press(m, list, piu::input::kService);
  check(m.config().demo_sound == 1, "DEMO SOUND ON");
  // STAGE COUNT, item 2: one TEST back round would be long; SAVE AND EXIT is item 6.
  for (int i = 0; i < 3; ++i) press(m, list, piu::input::kTest);
  press(m, list, piu::input::kService);
  check(host.eeprom_writes == 2 && (*host.eeprom)[0x7c] == 1, "SAVE AND EXIT escribe la EEPROM");
  // EXIT of the list is item 6: three more TEST from GAME OPTION.
  for (int i = 0; i < 3; ++i) press(m, list, piu::input::kTest);
  m.set_held(piu::input::kService);
  m.frame(list);
  m.frame(list);
  check(m.state() == 0, "EXIT vuelve al estado 0");
  m.set_held(0);
  piu::Machine again(host);
  again.power_on();
  check(again.config().demo_sound == 1, "la EEPROM conserva DEMO SOUND");
  run_frames(again, list, 1 + 1 + 500 + 1 + 1 + 1);
  check(std::find(host.tracks.begin(), host.tracks.end(), 1) != host.tracks.end(), "con DEMO SOUND la intro toca la pista 1");
}

void test_service_coin() {
  FakeHost host = make_host();
  piu::Machine m(host);
  piu::DrawList list;
  m.power_on(piu::MachineConfig{});
  press(m, list, piu::input::kService);
  check(m.coins() == 1 && host.sounds.back() == 0, "SERVICE es una moneda");
  press(m, list, piu::input::kClear);
  check(m.coins() == 0, "CLEAR borra las monedas");
}

void test_gl2d() {
  piu::DrawList list;
  piu::Gl2D gl(list);
  gl.translate(100, 50);
  gl.scale(2, 2);
  gl.quad(7, {0, 0, 0, 0}, {10, 0, 1, 0}, {10, 10, 1, 1}, {0, 10, 0, 1});
  const auto& v = list.vertices();
  check(v.size() == 6, "un quad son dos triangulos");
  check(near(v[0].x, 100) && near(v[0].y, 430), "y hacia arriba: (100, 50) es (100, 430) en pantalla");
  check(near(v[1].x, 120) && near(v[1].y, 430), "escala 2");
  check(near(v[2].x, 120) && near(v[2].y, 410), "esquina de arriba");
  gl.identity();
  gl.rotate(90);
  list.clear();
  gl.quad(7, {10, 0, 0, 0}, {10, 0, 0, 0}, {10, 0, 0, 0}, {10, 0, 0, 0});
  check(near(list.vertices()[0].x, 0) && near(list.vertices()[0].y, 470), "giro de 90 grados como glRotatef");
  // What the BGAs draw straight into the list follows the same matrix (y down there).
  gl.identity();
  gl.translate(320, 240);
  gl.rotate(30);
  gl.translate(-320, -240);
  list.clear();
  gl.quad(7, {100, 400, 0, 0}, {100, 400, 0, 0}, {100, 400, 0, 0}, {100, 400, 0, 0});
  const piu::Matrix m = piu::list_matrix(gl);
  const float lx = 100, ly = 480 - 400;
  check(near(m.a * lx + m.b * ly + m.c, list.vertices()[0].x) && near(m.d * lx + m.e * ly + m.f, list.vertices()[0].y),
        "la matriz de los BGA es la de Gl2D");
}

void test_sheet_edges() {
  // HARD of arrow0.sp2: snow02.tga from (188, 87), 68x11, with the next tile right below.
  // Scaled up, the sampling stays inside the centers of its own texels.
  piu::DrawList list;
  piu::Gl2D gl(list);
  const float u0 = 188 / 256.0f, v0 = 87 / 256.0f, u1 = 256 / 256.0f, v1 = 98 / 256.0f;
  gl.tile(7, 256, 256, {0, 11, u0, v0}, {68, 11, u1, v0}, {68, 0, u1, v1}, {0, 0, u0, v1});
  const piu::Vertex& v = list.vertices()[0];
  check(near(v.u_min, 188.5f / 256) && near(v.u_max, 255.5f / 256), "a tile is sampled from its first to its last texel");
  check(near(v.v_min, 87.5f / 256) && near(v.v_max, 97.5f / 256), "the row below a tile does not blend into it");
  check(near(v.u, u0) && near(v.v, v0), "a tile keeps its texture coordinates");
  // A transparent texel takes the colour of its visible neighbours; the alpha stays.
  piu::Pixels p{3, 1, 4, {10, 20, 30, 255, 252, 252, 252, 0, 252, 252, 252, 0}};
  piu::bleed_transparent(p);
  check(p.data[4] == 10 && p.data[5] == 20 && p.data[6] == 30 && p.data[7] == 0, "a transparent texel takes its neighbour's colour");
  check(p.data[8] == 10 && p.data[11] == 0, "two texels deep");
}

void test_ui_text_and_sp2() {
  FakeHost host = make_host();
  piu::Ui ui;
  check(ui.load(host), "carga la interfaz");
  check(ui.arrow541.pieces.size() == 60, "60 piezas");
  const piu::Sp2 sp2 = piu::load_sp2(host, "00", "T b1 arrow01.tga -35 -35 70 70 140 0 70 70\n");
  check(sp2.pieces.size() == 1 && sp2.pieces[0].x1 == 35 && near(sp2.pieces[0].u0, 140.0f / 256) &&
            near(sp2.pieces[0].u1, 210.0f / 256),
        "uv en pixeles por 1/256");
  piu::DrawList list;
  piu::Gl2D gl(list);
  ui.text(gl, 600, 459, "3 A");
  check(list.vertices().size() == 12, "el espacio no se dibuja");
  const auto& a = list.vertices()[6];
  check(near(a.x, 616) && near(a.u, (0x41 - 0x20) % 32 * 0.03125f) && near(a.v, 1 * 0.05859375f),
        "la A avanza 16 px y va en la fila 1 de la rejilla");
}

void test_bga_alpha_and_truncation() {
  FakeHost host;
  host.pictures["png/x/t"] = picture(256, 256);
  const char* json =
      "{\"source\":\"X.BGA\",\"strt\":0,\"layers\":[{\"index\":0,\"name\":\"a.spr\",\"keys\":["
      "{\"tick\":0,\"visible\":1,\"x\":0,\"y\":0,\"pivot_x\":0,\"pivot_y\":0,\"scale\":1,\"rotation\":0,\"red\":1,\"green\":1,\"blue\":1,\"alpha\":1},"
      "{\"tick\":100,\"visible\":1,\"x\":0,\"y\":0,\"pivot_x\":0,\"pivot_y\":0,\"scale\":1,\"rotation\":0,\"red\":1,\"green\":1,\"blue\":1,\"alpha\":1}]}]}";
  const std::optional<piu::Bga> bga = piu::parse_bga(json);
  check(bga.has_value(), "BGA valido");
  if (!bga) return;
  piu::Assets assets;
  piu::request_bga_assets(*bga, assets);
  while (const auto r = assets.next_request()) {
    if (r->compare(0, 4, "spr:") == 0) {
      assets.set_sprite(r->substr(4), "TYPE ANI\nNUM 3\nT t.tga 0 0 8 8 0 0 8 8\nT t.tga 0 0 8 8 8 0 16 8\nT t.tga 0 0 8 8 16 0 24 8\n");
    } else {
      assets.set_texture(r->substr(4), piu::Texture{5, 256, 256});
    }
  }
  std::vector<std::string> missing;
  const piu::BgaPlayer player(*bga, assets, missing);
  piu::DrawList list;
  const std::optional<piu::Color> last = player.draw(list, 50.0f, 0.5f, 0.25f);
  check(last && near(last->r, 0.5f) && near(last->a, 0.25f), "RGB por el brillo y alfa por su factor");
  check(!list.vertices().empty() && near(list.vertices()[0].u, 8.0f / 256.0f) &&
            near(list.vertices()[0].u_min, 8.5f / 256.0f) && near(list.vertices()[0].u_max, 15.5f / 256.0f),
        "ANI: cuadro trunc(3 x 0.5) = 1, muestreo dentro de sus texeles");
}

void test_bezel_window() {
  // A 40x30 frame, opaque, with a see-through window from (8, 5) to (32, 25) and a soft edge.
  piu::RgbaImage image;
  image.width = 40;
  image.height = 30;
  image.pixels.assign(40 * 30 * 4, 0);
  for (int y = 0; y < 30; ++y) {
    for (int x = 0; x < 40; ++x) {
      const bool inside = x >= 8 && x < 32 && y >= 5 && y < 25;
      const bool edge = inside && (x == 8 || y == 5);
      image.pixels[static_cast<std::size_t>((y * 40 + x) * 4 + 3)] = inside ? (edge ? 120 : 0) : 255;
    }
  }
  const auto hole = piu::find_bezel_hole(image);
  check(hole && std::fabs(hole->left - 8.0f / 40.0f) < 1e-6f && std::fabs(hole->right - 32.0f / 40.0f) < 1e-6f,
        "the bezel's window goes from x 8 to 32");
  check(hole && std::fabs(hole->top - 5.0f / 30.0f) < 1e-6f && std::fabs(hole->bottom - 25.0f / 30.0f) < 1e-6f,
        "the bezel's window goes from y 5 to 25");
  // An opaque middle has no window: the CRT then has black bars.
  for (std::size_t i = 3; i < image.pixels.size(); i += 4) image.pixels[i] = 255;
  check(!piu::find_bezel_hole(image).has_value(), "no window, no bezel");
  // A damaged PNG gives nothing.
  const std::uint8_t junk[8] = {0x89, 'P', 'N', 'G', 0, 0, 0, 0};
  check(!piu::decode_png(junk, sizeof junk).has_value(), "rejects a damaged PNG");
}

}  // namespace

int main() {
  test_gl2d();
  test_sheet_edges();
  test_ui_text_and_sp2();
  test_bga_alpha_and_truncation();
  test_chart5();
  test_attract_loop();
  test_coins_and_start();
  test_song_flow();
  test_eeprom();
  test_service_menu();
  test_service_coin();
  test_bezel_window();
  if (failures == 0) std::printf("core_test: todo bien\n");
  return failures == 0 ? 0 : 1;
}
