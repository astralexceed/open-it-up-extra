// EXTRA's machine: power on, the main loop, coins and credits, the attract screens, the
// selection's glue, the codes' icons and the HUD.

#include "core/machine.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "core/gl2d.h"

namespace piu {
namespace {

constexpr int kStateChoice = 0;
constexpr int kStateSongLoad = 1;
constexpr int kStateSelectEnter = 10;
constexpr int kStateSelect = 0xb;
constexpr int kStateLogoLoad = 0xd;
constexpr int kStateLogo = 0xe;
constexpr int kStateIntroStart = 0x10;
constexpr int kStateIntro = 0x11;
constexpr int kStateTitleLoad = 0x13;
constexpr int kStateTitle = 0x14;
constexpr int kStateHelpLoad = 0x16;
constexpr int kStateHelp = 0x17;
constexpr int kStateServiceEnter = 0x1c;
constexpr int kStateService = 0x1d;

// Sound calls: effect and channel.
constexpr int kSoundStart = 3, kChannelStart = 2;
constexpr int kSoundCredit = 0x15, kChannelCoin = 0;
constexpr int kSoundCoin = 0;

// arrow541.sp2 pieces used by the HUD.
constexpr int kPieceInsert = 0x24;
constexpr int kPiecePress = 0x25;
constexpr int kPieceWait = 0x26;
constexpr int kPieceCredit = 0x27;
constexpr int kPieceLeft = 0x29;
constexpr int kPieceRight = 0x2a;
constexpr int kPieceSlash = 0x2b;
// arrow542.sp2 pieces drawn at a translation.
constexpr int kPieceEvent = 39;
constexpr int kPieceFreePlay = 40;

// The songs with no other version: opening the music turns code 1 off for them.
constexpr int kNoOtherVersion[21] = {1, 2, 3, 5, 21, 28, 29, 36, 52, 57, 59, 61, 62, 63, 64, 65, 80, 81, 51, 54, 66};
// The demo's songs, one drawn with rand() % 19.
constexpr int kDemoSongs[19] = {41, 44, 42, 15, 4, 17, 13, 16, 13, 45, 47, 14, 6, 9, 40, 11, 5, 39, 19};
// The title's lights grow and fade, by their counter / 2.
constexpr int kLightPiece[15] = {7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6, 7};

ExtraSheet sheet_of(const Sp2& sp2) {
  ExtraSheet s;
  for (const Sp2Piece& p : sp2.pieces) {
    Sp2Tile t;
    t.x0 = p.x0, t.y0 = p.y0, t.x1 = p.x1, t.y1 = p.y1;
    t.u0 = p.u0, t.v0 = p.v0, t.u1 = p.u1, t.v1 = p.v1;
    s.tiles.push_back(t);
    s.textures.push_back(p.texture);
  }
  return s;
}

std::string two_digits(int n) {
  char text[16];
  std::snprintf(text, sizeof text, "%02d", n);
  return text;
}

}  // namespace

Machine::Machine(Host& host) : host_(host) {}

bool Machine::power_on() {
  eeprom_load();
  return start();
}

bool Machine::power_on(const MachineConfig& config) {
  config_ = config;
  return start();
}

bool Machine::start() {
  white_ = host_.upload(0, Pixels{1, 1, 4, {255, 255, 255, 255}});
  if (!ui_.load(host_)) {
    error_ = "missing-ui";
    return false;
  }
  columns_[0] = sheet_of(ui_.arrow542);
  columns_[1] = sheet_of(ui_.arrow541);
  columns_[2] = sheet_of(ui_.arrow545);
  columns_[3] = sheet_of(ui_.arrow543);
  columns_[4] = sheet_of(ui_.arrow544);
  arrow0_ = sheet("arrow", "arrow0.sp2");
  // srand(time(0)); the snow's 300 flakes take the first numbers.
  const std::time_t now = std::time(nullptr);
  random_.seed(static_cast<std::uint32_t>(now));
  int month = month_override_;
  if (month < 0) {
    const std::tm* local = std::localtime(&now);
    month = local != nullptr ? local->tm_mon : 0;
  }
  select_.power_on(*this, month);
  select_.load_arrow0(*this);
  state_ = kStateChoice;
  return true;
}

ExtraSheet Machine::sheet(const std::string& res, const std::string& name) {
  return load_extra_sheet([this](const std::string& path) { return host_.read_text(path); },
                          [this](const std::string& path) { return host_.texture(path); }, res, name);
}

const ExtraSheet& Machine::column_sheet(int column) const { return columns_[column % 5]; }

Matrix list_matrix(const Gl2D& gl) {
  const std::array<float, 6> m = gl.list_matrix();
  return {m[0], m[1], m[2], m[3], m[4], m[5]};
}

bool Machine::load_bga(LoadedBga& into, const std::string& res) {
  // The BGA of the moment is freed first; F2's 3D BGAs (BGA\NN.DAT holding main.vsl) go to
  // the scene, the rest to the BGA player.
  into = LoadedBga{};
  std::vector<TextureId> ids = scene_.release_textures();
  scene_ = F2Scene{};
  scene_.reuse_textures(std::move(ids));
  const std::optional<std::string> json = host_.read_text("bga/" + res);
  if (!json) {
    return scene_.load(
        res, [this](const std::string& path) { return host_.read_text(path); },
        [this](const std::string& path) { return host_.pixels(path); },
        [this](TextureId id, const Pixels& image) { return host_.upload(id, image); });
  }
  std::optional<Bga> bga = parse_bga(*json);
  if (!bga) return false;
  // The BGA's sprites and pictures live in its own DAT, extracted under the DAT's name. Three
  // DATs keep a BGA named after the older numbering (10.DAT holds 501.BGA, 70.DAT 506.BGA and
  // 72.DAT 308.BGA); the game maps those three by name, so the DAT is the container, never the
  // name inside the BGA file.
  bga->container = asset_key(res);
  into.bga = std::make_unique<Bga>(std::move(*bga));
  request_bga_assets(*into.bga, into.assets);
  while (const std::optional<std::string> request = into.assets.next_request()) {
    const std::string key = request->substr(4);
    if (request->compare(0, 4, "tex:") == 0) {
      const Texture texture = host_.texture("png/" + key);
      if (texture.valid()) {
        into.assets.set_texture(key, texture);
      } else {
        into.assets.mark_texture_missing(key);
      }
    } else if (const std::optional<std::string> text = host_.read_text("spr/" + key)) {
      into.assets.set_sprite(key, *text);
    } else {
      into.assets.mark_sprite_missing(key);
    }
  }
  std::vector<std::string> missing;
  into.player = std::make_unique<BgaPlayer>(*into.bga, into.assets, missing);
  return true;
}

void Machine::unload_bga() {
  screen_ = LoadedBga{};
  // The 3D scene's textures wait to be reused by the next one.
  std::vector<TextureId> ids = scene_.release_textures();
  scene_ = F2Scene{};
  scene_.reuse_textures(std::move(ids));
}

void Machine::draw_bga(Gl2D& gl, const LoadedBga& bga, int t) {
  // The BGA, or the 3D scene.
  if (&bga == &screen_ && scene_.loaded()) {
    scene_.draw(gl.list(), t < 0 ? 0 : t);
    return;
  }
  if (!bga.player) return;
  if (const std::optional<Color> last =
          bga.player->draw(gl.list(), static_cast<float>(t < 0 ? 0 : t), bga_brightness_, bga_alpha_, list_matrix(gl))) {
    gl.color(*last);
  }
}

int Machine::coins_or_free() const {
  if (config_.coins_per_credit == 0 || config_.game_mode == 1) return 99;
  return coins_;
}

int Machine::credits() const {
  if (config_.coins_per_credit == 0 || config_.game_mode == 1) return 99;
  return coins_ / config_.coins_per_credit;
}

void Machine::spend_credit() {
  if (credits() == 0 || config_.game_mode == 1) return;
  coins_ -= config_.coins_per_credit;
}

void Machine::coin() {
  // The slot only counts in NORMAL with a price; a coin that completes a credit sounds
  // 0x15, any other 0, both on channel 0.
  if (config_.coins_per_credit == 0 || config_.game_mode == 1) return;
  ++coins_;
  host_.play_sound(coins_ % config_.coins_per_credit == 0 ? kSoundCredit : kSoundCoin, kChannelCoin, false);
}

void Machine::play_music(int song) {
  // AUDIO\NN.AUD, or AUDIO\rNN.AUD with code 1, which any song of
  // kNoOtherVersion turns off (the selection's own music, 2, too). Port: track 100 + n is rNN.
  if (other_version_) {
    for (const int n : kNoOtherVersion) {
      if (n == song) other_version_ = false;
    }
  }
  host_.play_track(other_version_ ? 100 + song : song);
}

void Machine::frame(DrawList& out) {
  out.clear();
  ticks_ += 4;
  since_reset_ += 4;
  pressed_ = held_ & ~previous_;
  previous_ = held_;
  // The SERVICE button outside the service menu and EVENT is a coin of its own. In FREE
  // PLAY it only sounds.
  if (state_ != kStateService && (pressed_ & input::kService) != 0 && config_.game_mode != 1) {
    bool credit = true;
    if (config_.coins_per_credit != 0) {
      ++coins_;
      credit = coins_ % config_.coins_per_credit == 0;
    }
    host_.play_sound(credit ? kSoundCredit : kSoundCoin, kChannelCoin, false);
  }
  if ((pressed_ & input::kClear) != 0) coins_ = 0;

  Gl2D gl(out);
  gl.color(gl_color_);
  switch (state_) {
    case kStateLogoLoad: logo_load(); break;
    case kStateLogo: logo_play(gl); break;
    case kStateIntroStart: intro_start(); break;
    case kStateIntro: intro_play(gl); break;
    case kStateTitleLoad: title_load(); break;
    case kStateTitle: title_play(gl); break;
    case kStateHelpLoad: help_load(); break;
    case kStateHelp: help_play(gl); break;
    case kStateSelectEnter: select_enter(); break;
    case kStateSelect: select_play(gl); break;
    case kStateServiceEnter: service_enter(); break;
    case kStateService: service_play(gl); break;
    case kStateSongLoad: song_load_play(gl); break;
    case 2: game_play(gl); break;
    case 4:
    case 5: results_play(gl); break;
    default: attract_choice(); break;
  }
  gl_color_ = gl.color();
}

void Machine::attract_choice() {
  // The main loop's default case: with coins the title; else logo, intro, nothing, demo.
  if (coins_or_free() != 0) {
    state_ = kStateTitleLoad;
    return;
  }
  const int turn = attract_turn_ % 4;
  ++attract_turn_;
  if (turn == 0) {
    state_ = kStateLogoLoad;
  } else if (turn == 1) {
    state_ = kStateIntroStart;
  } else if (turn == 3 && coins_or_free() == 0) {
    demo_start();
  }
}

void Machine::logo_load() {
  // With credits it names the title, then sets the logo anyway.
  host_.stop_track();
  frame_count_ = 0;
  load_bga(screen_, "81");
  bga_color(1, 1);
  state_ = kStateLogo;
}

void Machine::logo_play(Gl2D& gl) {
  // 500 frames of 81.dat, until a coin.
  if ((pressed_ & input::kTest) != 0) {
    unload_bga();
    state_ = kStateServiceEnter;
    return;
  }
  if (frame_count_ < 500 && coins_or_free() == 0) {
    draw_bga(gl, screen_, frame_count_++);
    return;
  }
  unload_bga();
  state_ = kStateChoice;
}

void Machine::intro_start() {
  // OPEN.DAT, a 3D BGA; AUDIO\01.AUD with DEMO SOUND on every 7th visit. The arrows'
  // skin goes back to 0.
  host_.stop_track();
  unload_bga();
  load_bga(screen_, "open");
  if (config_.demo_sound != 0 && intro_visits_ % 7 == 0) play_music(1);
  frame_count_ = 0;
  arrow_skin_ = 0;
  ++intro_visits_;
  state_ = kStateIntro;
}

void Machine::intro_play(Gl2D& gl) {
  // 1020 frames, until a coin; then the title.
  if ((pressed_ & input::kTest) != 0) {
    state_ = kStateServiceEnter;
    host_.stop_track();
    unload_bga();
    return;
  }
  if (coins_or_free() == 0 && frame_count_ < 0x3fc) {
    draw_bga(gl, screen_, frame_count_++);
    return;
  }
  host_.stop_track();
  unload_bga();
  title_load();
}

void Machine::title_load() {
  host_.stop_track();
  title_wait_ = 0;
  frame_count_ = 0;
  mods_[0] = mods_[1] = 0;
  players_ = 0;
  stage_ = 0;
  unload_bga();
  title_ = sheet("title", "title.sp2");
  arrow_skin_ = 0;
  state_ = kStateTitle;
}

void Machine::title_play(Gl2D& gl) {
  if ((pressed_ & input::kTest) != 0) {
    title_ = ExtraSheet{};
    state_ = kStateServiceEnter;
    return;
  }
  if (frame_count_ < 0xb4) {
    for (int& l : lights_) l = 13;
  }
  if ((players_ & 3) != 0) ++title_wait_;
  // The lamps every 20 frames are left out.
  ++frame_count_;
  for (int& l : lights_) {
    if (l < 30) {
      ++l;
    } else {
      l = 30;
      if (random_.next() % 40 == 0) l = 0;
    }
  }
  gl.color(1, 1, 1, 1);
  sheet_at(gl, title_, 0, 128, 352);
  sheet_at(gl, title_, 1, 384, 352);
  sheet_at(gl, title_, 4, 576, 352);
  sheet_at(gl, title_, 2, 128, 112);
  sheet_at(gl, title_, 3, 384, 112);
  sheet_at(gl, title_, 5, 576, 112);
  // The six lights, added on: lights_ 0 and 3 at y 120, 1 and 4 at 260, 2 and 5 at 408.
  constexpr int kBase[6] = {12, 20, 28, 12, 20, 28};
  constexpr int kX[6] = {66, 115, 66, 573, 513, 573};
  constexpr int kY[6] = {120, 260, 408, 120, 260, 408};
  for (const int k : {0, 3, 1, 4, 2, 5}) {
    if (lights_[k] == 30) continue;
    sheet_additive(gl, title_, static_cast<std::size_t>(kLightPiece[lights_[k] >> 1] + kBase[k]), kX[k], kY[k]);
  }
  sheet_at(gl, title_, 6, 128, 352);
  sheet_at(gl, title_, 7, 384, 352);
  sheet_at(gl, title_, 10, 576, 352);
  if (frame_count_ >= 900) {
    // "PRESS START" fades in and out every 2 s; the color stays for the rest.
    const int m = frame_count_ % 120;
    gl.color(1, 1, 1, static_cast<float>(m < 60 ? m : 120 - m) * 0.016666668f);
  }
  sheet_at(gl, title_, 8, 128, 112);
  sheet_at(gl, title_, 9, 384, 112);
  sheet_at(gl, title_, 11, 576, 112);
  select_.draw_snow(*this, gl);
  draw_hud(gl);
  if (frame_count_ >= 900 && coins_or_free() == 0 && (players_ & 3) == 0) {
    title_ = ExtraSheet{};
    state_ = kStateChoice;
  }
  if (credits() != 0) {
    // A player who joins restarts the attract loop's turns.
    if ((players_ & 1) == 0 && (pressed_ & input::kCenter) != 0) {
      attract_turn_ = 0;
      spend_credit();
      players_ |= 1;
      host_.play_sound(kSoundStart, kChannelStart, false);
    } else if ((players_ & 2) == 0 && (pressed_ & (input::kCenter << input::kPlayer2Shift)) != 0) {
      attract_turn_ = 0;
      spend_credit();
      players_ |= 2;
      host_.play_sound(kSoundStart, kChannelStart, false);
    }
  }
  if (title_wait_ > 0x3c || (players_ & 3) == 3) {
    title_ = ExtraSheet{};
    state_ = kStateChoice;
    if (config_.show_help != 0 && config_.game_mode == 0) {
      help_load();
    } else {
      select_enter();
    }
  }
}

void Machine::help_load() {
  // 03.dat with AUDIO\03.AUD.
  host_.stop_track();
  load_bga(screen_, "03");
  bga_color(1, 1);
  play_music(3);
  state_ = kStateHelp;
  frame_count_ = 0;
}

void Machine::help_play(Gl2D& gl) {
  // 1920 frames; either C goes to the selection.
  if ((pressed_ & input::kTest) != 0) {
    host_.stop_track();
    unload_bga();
    select_enter();
    state_ = kStateServiceEnter;
    return;
  }
  if (frame_count_ < 0x780) {
    draw_bga(gl, screen_, frame_count_++);
  } else {
    host_.stop_track();
    unload_bga();
    select_enter();
  }
  if ((pressed_ & (input::kCenter | input::kCenter << input::kPlayer2Shift)) != 0) {
    host_.play_sound(kSoundStart, kChannelStart, false);
    host_.stop_track();
    unload_bga();
    select_enter();
  }
}

void Machine::demo_start() {
  // "run %02d_h2.not -demo %02d.dat" with a song of kDemoSongs, speed 2 on both pads.
  song_ = kDemoSongs[random_.next() % 19];
  mods_[0] = mods_[1] = 2;
  title_ready_ = false;
  if (!run(two_digits(song_) + "_h2", "-demo", two_digits(song_))) state_ = kStateChoice;
}

void Machine::select_enter() {
  // State 0xa. The lamps are left out.
  ExtraPlayers shared{players_, {mods_[0], mods_[1]}, arrow_skin_, stage_};
  select_.enter(shared);
  players_ = shared.players;
  mods_[0] = shared.mods[0];
  mods_[1] = shared.mods[1];
  arrow_skin_ = shared.arrow_skin;
  if (stage_ == 0) stage_count_ = 0;
  state_ = kStateSelect;
}

void Machine::select_play(Gl2D& gl) {
  if ((pressed_ & input::kTest) != 0) {
    state_ = kStateServiceEnter;
    host_.stop_track();
    return;
  }
  ExtraPlayers shared{players_, {mods_[0], mods_[1]}, arrow_skin_, stage_};
  const std::uint32_t pads = 0x1f | 0x1f << input::kPlayer2Shift;
  const std::optional<ExtraStart> start = select_.frame(*this, shared, pressed_ & pads, held_ & pads, gl);
  players_ = shared.players;
  mods_[0] = shared.mods[0];
  mods_[1] = shared.mods[1];
  arrow_skin_ = shared.arrow_skin;
  if (!start) return;
  // TITLE\tNN.PNZ goes on screen, the song and code 1 are kept and "run" starts.
  song_ = start->song;
  other_version_ = start->other_version;
  title_texture_ = host_.texture("png/title/" + start->title);
  title_ready_ = title_texture_.valid();
  run_chart_ = start->chart;
  run_flag_ = start->flag;
  run_bga_ = start->bga;
  pending_run_ = true;
  load_frames_ = 0;
  state_ = kStateSongLoad;
}

void Machine::song_load_play(Gl2D& gl) {
  // "run" is a command the selection gives the program's shell: it loads, then waits until
  // 1200 ticks (5 s) have passed since the clock's last reset (in a busy loop, with the
  // title on screen) and starts the game. The port spreads the wait over frames. That
  // reset comes at the end of the song before, so the wait has almost always passed and the
  // picture stays only as long as the loading from the CD (the chart, the BGA, up to 8 MB,
  // and the music). Loading takes no time here, so the port holds the picture for 4 seconds
  // at least, an estimate of that loading.
  ++load_frames_;
  if (title_ready_) {
    gl.color(1, 1, 1, 1);
    gl.quad(title_texture_.id, {0, 480, 0, 0}, {640, 480, 1, 0}, {640, 0, 1, 1}, {0, 0, 0, 1});
  }
  if (since_reset_ < 0x4b0 || load_frames_ < kLoadFrames) return;
  pending_run_ = false;
  if (!run(run_chart_, run_flag_, run_bga_)) {
    players_ = 0;
    stage_ = 0;
    state_ = kStateChoice;
  }
  since_reset_ = 0;
}

void Machine::draw_number(Gl2D& gl, int value, int x0, int x1) {
  // Digits of font.tga from the right, 16x16 at u = digit/16, v = 0.375, 12 pixels apart,
  // at least one digit.
  if (!ui_.font.valid()) return;
  do {
    const int digit = value % 10;
    const float u = static_cast<float>(digit % 10) * 0.0625f;
    const float v = static_cast<float>(digit / 10) * 0.0625f + 0.375f;
    const auto fx0 = static_cast<float>(x0), fx1 = static_cast<float>(x1);
    gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {fx0, 0x29, u, v}, {fx0, 0x19, u, v + 0.0625f}, {fx1, 0x19, u + 0.0625f, v + 0.0625f},
            {fx1, 0x29, u + 0.0625f, v});
    value /= 10;
    x0 -= 0xc;
    x1 -= 0xc;
  } while (value != 0);
}

void Machine::draw_icons(Gl2D& gl) {
  // The codes' icons beside each player's field, the stage and the mode, and DEMO.
  gl.color(1, 1, 1, 1);
  const auto at = [&](int x, int y, std::size_t piece) {
    gl.translate(static_cast<float>(x), static_cast<float>(y));
    if (piece < ui_.arrow541.pieces.size()) draw_piece(gl, ui_.arrow541.pieces[piece]);
    gl.translate(static_cast<float>(-x), static_cast<float>(-y));
  };
  const bool doubles = (players_ & 0x280) != 0;
  for (int p = 0; p < 2; ++p) {
    const int x = p == 0 ? 4 : 600, sx = p == 0 ? 21 : 617;
    // The modes' codes: on P1's side unless P2 plays DOUBLE alone, and the reverse.
    if (!(doubles && (players_ & (p == 0 ? 2u : 1u)) != 0) && (players_ & 0x40) == 0) {
      if ((players_ & 0x1000) != 0) at(x, 280, 24);  // "sync__"
      if ((players_ & 0x2000) != 0) at(x, 280, 30);  // "couple": the only use of this bit
      if ((players_ & 0x800) != 0) {
        // Code 1: during a song, icon 10 when the song has no other version.
        sheet_at(gl, arrow0_, state_ != 2 || other_version_ ? 11 : 10, sx, 337);
      }
    }
  }
  for (int p = 0; p < 2; ++p) {
    if (doubles && (players_ & (p == 0 ? 2u : 1u)) != 0) continue;
    const int x = p == 0 ? 4 : 600, sx = p == 0 ? 21 : 617;
    const std::uint32_t m = mods_[p];
    if ((m & 2) != 0) at(x, 240, 27);
    if ((m & 4) != 0) sheet_at(gl, arrow0_, 17, sx, 257);
    if ((m & 8) != 0) sheet_at(gl, arrow0_, 16, sx, 257);
    if ((m & 0x200) != 0) at(x, 240, 50);
    if ((m & 0x10) != 0) at(x, 200, 26);
    if ((m & 0x100) != 0) at(x, 200, 35);
    if ((m & 0x20) != 0) at(x, 160, 25);
    if ((m & 0x40) != 0) at(x, 120, 32);
    if ((m & 0x80) != 0) at(x, 80, 31);
  }
  if (state_ != 2 || game_phase_ != 0) return;
  if (stage_ >= 0 && stage_ <= 3) at(279, 440, static_cast<std::size_t>(44 + stage_));
  int mode = select_.mode();
  if (mode == 3 && (players_ & 3) == 3) mode = 5;
  sheet_at(gl, arrow0_, static_cast<std::size_t>(19 + mode), 320, 438);
  if ((players_ & 0x100000) != 0) {
    if (phase_count_ % 2 != 0) {
      gl.color(1, 1, 0.2f, 1);
    } else {
      gl.color(0, 0, 0, 0.5f);
    }
    gl.push();
    gl.translate(120, 20);
    if (38 < ui_.arrow542.pieces.size()) draw_piece(gl, ui_.arrow542.pieces[38]);
    gl.translate(400, 0);
    if (38 < ui_.arrow542.pieces.size()) draw_piece(gl, ui_.arrow542.pieces[38]);
    gl.pop();
  }
}

void Machine::draw_hud(Gl2D& gl) {
  // The credits, then INSERT COIN / PRESS START / WAIT blinking. EXTRA draws it on
  // the selection too and ends with glColor3f(1, 1, 1).
  const int price = config_.coins_per_credit;
  if (price == 0) {
    gl.push();
    gl.translate(320, 13);
    if (kPieceFreePlay < static_cast<int>(ui_.arrow542.pieces.size())) draw_piece(gl, ui_.arrow542.pieces[kPieceFreePlay]);
    gl.pop();
  } else {
    gl.color(1, 1, 1, 1);
    if (config_.game_mode == 1) {
      gl.push();
      gl.translate(320, 21);
      if (kPieceEvent < static_cast<int>(ui_.arrow542.pieces.size())) draw_piece(gl, ui_.arrow542.pieces[kPieceEvent]);
      gl.pop();
    } else if (coins_ % price == 0) {
      ui_.piece(gl, 0x107, 0x16, kPieceCredit);
      draw_number(gl, coins_ / price, 0x168, 0x178);
    } else {
      ui_.piece(gl, 0xef, 0x16, kPieceCredit);
      draw_number(gl, coins_ / price, 0x152, 0x162);
      ui_.piece(gl, 0x162, 0x15, kPieceLeft);
      draw_number(gl, coins_ % price, 0x166, 0x176);
      ui_.piece(gl, 0x174, 0x15, kPieceSlash);
      if (price < 10) {
        draw_number(gl, price, 0x17a, 0x18a);
        ui_.piece(gl, 0x186, 0x15, kPieceRight);
      } else {
        draw_number(gl, price, 0x184, 0x194);
        ui_.piece(gl, 400, 0x15, kPieceRight);
      }
    }
  }
  const auto blink = static_cast<float>(std::fabs(static_cast<float>(static_cast<int>(ticks_ % 200) - 100) * 0.01f) + 0.2);
  gl.color(1, 1, 1, blink);
  if (state_ == 2) {
    if ((players_ & 0x100000) == 0) {
      if ((players_ & 1) == 0) ui_.piece(gl, 0x30, 0x16, kPieceWait);
      if ((players_ & 2) == 0) ui_.piece(gl, 0x1a8, 0x16, kPieceWait);
    }
  } else if (state_ == kStateTitle || state_ == kStateSelect) {
    // The selection too (EXTRA); a DOUBLE mode (0x280) shows WAIT for the other pad.
    if ((players_ & 0x280) != 0) {
      if ((players_ & 1) == 0) ui_.piece(gl, 0x30, 0x16, kPieceWait);
      if ((players_ & 2) == 0) ui_.piece(gl, 0x1a8, 0x16, kPieceWait);
    } else if (credits() != 0) {
      if ((players_ & 1) == 0) ui_.piece(gl, 0xe, 0x16, kPiecePress);
      if ((players_ & 2) == 0) ui_.piece(gl, 0x198, 0x16, kPiecePress);
    } else {
      if ((players_ & 1) == 0) ui_.piece(gl, 0x30, 0x16, kPieceInsert);
      if ((players_ & 2) == 0) ui_.piece(gl, 0x1a8, 0x16, kPieceInsert);
    }
  }
  gl.color(1, 1, 1, 1);
}

}  // namespace piu
