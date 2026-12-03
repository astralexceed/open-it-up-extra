// EXTRA's machine (F2 System's program, 2001), one pass of its main loop per frame: attract,
// selection, game, results and service.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/assets.h"
#include "core/bga_player.h"
#include "core/clock.h"
#include "core/draw_list.h"
#include "core/extra_select.h"
#include "core/extra_sheet.h"
#include "core/f2_scene.h"
#include "core/gl2d.h"
#include "core/host.h"
#include "core/song_data.h"
#include "core/ui3.h"

namespace piu {

// The machine's settings, as the EEPROM keeps them (8 bytes). Defaults of
// DEFAULT SETTING.
struct MachineConfig {
  int game_mode = 0;         // 0 NORMAL, 1 EVENT. EXTRA's menu has no item for it (it sets 0).
  int level = 1;             // 0 1.EASY, 1 2.NORMAL, 2 3.HARD.
  int stage_break = 0;       // STAGE BREAK: 0 OFF, 1 to 3 "%d Stage".
  int stage_count = 0;       // STAGE COUNT: 0 "Stage 3 + 1", 1 "Stage 2 + 1".
  int demo_sound = 0;        // DEMO SOUND: 0 OFF, 1 ON.
  int show_help = 0;         // SHOW HELP: 0 OFF, 1 ON.
  int coins_per_credit = 5;  // COIN SETTING: 0 FREE, 1 to 10.
  int byte7 = 1;             // The 8th byte (factory 1); nothing reads it.
};

// The EEPROM holds 0x80 bytes, kept in memory. The settings sit at 0x70: the signature
// "PIU4", the Adler-32 of the eight setting bytes and the bytes.
inline constexpr std::size_t kEepromSize = 0x80;
inline constexpr std::size_t kEepromSettings = 0x70;
std::uint32_t settings_checksum(const std::uint8_t* bytes, std::size_t size);

// Inputs in the game's own bits: the five panels of each player, then the cabinet's buttons.
namespace input {
inline constexpr std::uint32_t kDownLeft = 0x01;
inline constexpr std::uint32_t kDownRight = 0x02;
inline constexpr std::uint32_t kCenter = 0x04;
inline constexpr std::uint32_t kUpLeft = 0x08;
inline constexpr std::uint32_t kUpRight = 0x10;
inline constexpr int kPlayer2Shift = 8;
inline constexpr std::uint32_t kTest = 0x10000;
inline constexpr std::uint32_t kService = 0x20000;
inline constexpr std::uint32_t kClear = 0x40000;
inline constexpr std::uint32_t kCoin = 0x100000;  // Held while a coin passes.
}  // namespace input

// A chart as EXTRA keeps it: 2048 rows of 14 characters (columns 0 to 9, then the lamps of
// the older format) and, from "pump 5.0", a cell per column for the held notes (1 start,
// 3 body, 2 end). '0' empty, '9' an arrow still to step, '5' to '8' its judgment, '1' gone.
struct ChartEx {
  float bpm[10] = {};
  int start[10] = {};   // 1/100 s
  int change[10] = {};  // 1/100 s; a segment starts at each (none when change[0] is 0).
  int rows_per_beat = 2;
  int end_row = 0;
  std::vector<std::string> cells;
  std::vector<std::array<std::uint8_t, 10>> holds;
};
// The chart's JSON (format 5 or the older one) loaded as the game loads it.
std::optional<ChartEx> parse_chart_ex(const std::string& json);

// A player's record (41 bytes in the game).
struct PlayerEx {
  int score = 0;
  float ratio = 0;
  int life = 0;
  int gain = 0;
  int combo = 0;
  int max_combo = 0;
  int miss_combo = 0;
  int counts[5] = {0, 0, 0, 0, 0};  // PERFECT, GREAT, GOOD, BAD, MISS
  int effect_timer = 0;             // Rows left of RANDOM speed.
  int target = 0;
  int judge_timer = 0;
  char judge = 0;
};

// The C library's rand, seeded at power on with the time.
class WatcomRandom {
 public:
  void seed(std::uint32_t value) { seed_ = value; }
  int next() {
    seed_ = seed_ * 0x41c64e6du + 0x3039u;
    return static_cast<int>(seed_ >> 16 & 0x7fff);
  }

 private:
  std::uint32_t seed_ = 1;
};

class Machine : private ExtraSelect::Io {
 public:
  explicit Machine(Host& host);

  // Power on: 00.dat's interface. False, with error() set, when the library lacks it.
  // Reads the settings from the EEPROM through the host.
  bool power_on();
  // The same with the given settings and no EEPROM.
  bool power_on(const MachineConfig& config);
  const std::string& error() const { return error_; }

  // Port: the platform's clocks for the next frame, in ms (see the 3rd's port).
  void set_time(double now_ms, bool has_music, double song_ms, double input_ms) {
    timed_ = true;
    now_ms_ = now_ms;
    has_music_ = has_music;
    song_ms_ = song_ms;
    input_ms_ = input_ms;
  }
  void coin();
  void set_held(std::uint32_t bits) { held_ = bits; }
  // Port option, not part of the original game: every arrow is stepped on its exact time.
  void set_auto_play(bool on) { auto_play_ = on; }
  // Port option (anti screen burn): the life bar's flicker is drawn as its average.
  void set_steady_hud(bool on) { steady_hud_ = on; }
  // Port option: the machine's month (0 to 11) for the snow; -1 is the computer's.
  void set_month(int month) { month_override_ = month; }

  void frame(DrawList& out);

  int state() const { return state_; }
  const MachineConfig& config() const { return config_; }
  const PlayerEx& player(int k) const { return p_[k & 1]; }
  int stage() const { return stage_; }
  int coins() const { return coins_; }
  int game_phase() const { return game_phase_; }
  std::uint32_t players() const { return players_; }
  const ChartEx& chart() const { return chart_; }

 private:
  struct LoadedBga {
    std::unique_ptr<Bga> bga;
    Assets assets;
    std::unique_ptr<BgaPlayer> player;
  };
  bool start();
  bool load_bga(LoadedBga& into, const std::string& res);
  void draw_bga(Gl2D& gl, const LoadedBga& bga, int t);
  void unload_bga();
  void bga_color(float brightness, float alpha) {
    bga_brightness_ = brightness;
    bga_alpha_ = alpha;
  }
  ExtraSheet sheet(const std::string& res, const std::string& name);

  int coins_or_free() const;
  int credits() const;

  // ExtraSelect::Io.
  std::optional<std::string> read_text(const std::string& path) override { return host_.read_text(path); }
  Texture texture(const std::string& path) override { return host_.texture(path); }
  bool credit_available() override { return credits() != 0; }
  void spend_credit() override;
  bool event_mode() override { return config_.game_mode == 1; }
  void play_music(int song) override;
  void play_preview(int song) override { host_.play_preview(song); }
  void stop_music() override { host_.stop_track(); }
  void sound(int loop, int effect, int channel) override { host_.play_sound(effect, channel, loop != 0); }
  int random() override { return random_.next(); }
  void draw_overlays(Gl2D& gl) override {
    draw_icons(gl);
    draw_hud(gl);
  }

  // Attract (states 0, 0xd to 0x17).
  void attract_choice();
  void logo_load();
  void logo_play(Gl2D& gl);
  void intro_start();
  void intro_play(Gl2D& gl);
  void title_load();
  void title_play(Gl2D& gl);
  void help_load();
  void help_play(Gl2D& gl);
  void demo_start();
  // The selection (0xa, 0xb) and "run" (state 1).
  void select_enter();
  void select_play(Gl2D& gl);
  bool run(const std::string& chart, const std::string& flag, const std::string& bga);
  void song_load_play(Gl2D& gl);
  // The game (state 2).
  void game_play(Gl2D& gl);
  void game_step(Gl2D& gl);
  void game_reset_song();
  void judge(std::uint32_t pressed);
  void score(int player, char judgment);
  char row_state(int row, int first, int count) const;
  void apply_modifiers();
  void shuffle_rows(int base, int first, int count);
  void draw_receptors(Gl2D& gl, int base);
  void draw_step_flash(Gl2D& gl, int base);
  void draw_arrows(Gl2D& gl, int base, int pad);
  void draw_column_arrow(Gl2D& gl, int column, int frame);
  void draw_hit_flash(Gl2D& gl, int base);
  void draw_judgment(Gl2D& gl, int slot);
  void draw_score(Gl2D& gl, int value);
  void draw_life(Gl2D& gl, int player);
  void draw_grid(Gl2D& gl, const ExtraSheet& s);
  void game_over_reset();
  // Results (4, 5) and what follows.
  void results_play(Gl2D& gl);
  void next_stage();
  // EEPROM and the factory values.
  void eeprom_load();
  void eeprom_save();
  void factory_game();
  void factory_coin();
  // Service (0x1c, 0x1d).
  void service_enter();
  void service_play(Gl2D& gl);
  void service_main(Gl2D& gl);
  void service_io(Gl2D& gl);
  void service_eeprom(Gl2D& gl);
  void service_screen(Gl2D& gl);
  void service_game(Gl2D& gl);
  void service_coin(Gl2D& gl);
  void service_sound(Gl2D& gl);
  void service_footer(Gl2D& gl);
  void draw_pad(Gl2D& gl, int x, int y, std::uint32_t sensors);

  void draw_icons(Gl2D& gl);
  void draw_hud(Gl2D& gl);
  void draw_number(Gl2D& gl, int value, int x0, int x1);
  const ExtraSheet& column_sheet(int column) const;

  Host& host_;
  MachineConfig config_;
  std::string error_;
  Ui ui_;
  ExtraSheet columns_[5];  // arrow542, 541, 545, 543, 544 (DL, UL, C, UR, DR) as sheets.
  ExtraSheet arrow0_;      // bga\arrow.dat: holds, icons, the snow.
  ExtraSheet skin_;        // arrow%d.sp2 of the codes 12 to 19.
  ExtraSheet title_;
  ExtraSheet ending_;      // fail.sp2 or clear.sp2
  ExtraSheet gameover_;
  ExtraSheet heyman_;
  ExtraSheet grade_;
  LoadedBga screen_;       // The 2D BGA of the moment.
  F2Scene scene_;          // An F2 3D BGA (main.vsl) instead of screen_.
  float bga_brightness_ = 1.0f;
  float bga_alpha_ = 1.0f;
  WatcomRandom random_;
  Texture white_;
  std::uint8_t eeprom_[kEepromSize]{};
  Color gl_color_{1, 1, 1, 1};
  ExtraSelect select_;
  int month_override_ = -1;

  int state_ = 0;
  std::uint32_t held_ = 0, previous_ = 0, pressed_ = 0;
  int coins_ = 0;
  std::uint32_t players_ = 0;
  std::uint32_t mods_[2] = {0, 0};
  int arrow_skin_ = 0;
  int stage_ = 0;
  int stage_count_ = 0;        // Stages used this credit (REMIX takes 3).
  float stage_ratio_[4] = {0, 0, 0, 0};
  int attract_turn_ = 0;
  int frame_count_ = 0;
  int title_wait_ = 0;
  int intro_visits_ = 0;
  int lights_[6] = {13, 13, 13, 13, 13, 13};
  unsigned ticks_ = 0;
  unsigned since_reset_ = 0;

  // "run" and the song.
  int song_ = 0;
  bool other_version_ = false;  // Code 1
  float bga_bpm_ = 0;
  std::string chart_name_;
  Texture title_texture_;
  bool title_ready_ = false;
  static constexpr int kSongEndBlackFrames = 105;  // port: 1.75 s of black after a song (see game_play)
  static constexpr int kClearedFrames = 210;  // port: 3.5 s of CLEARED (see game_play)
  static constexpr int kLoadFrames = 240;  // port: 4 s of the song's picture (see song_load_play)
  int load_frames_ = 0;
  bool pending_run_ = false;
  std::string run_chart_, run_flag_, run_bga_;

  // The game.
  ChartEx chart_;
  PlayerEx p_[2];
  int game_phase_ = 0;
  int phase_count_ = 0;
  int game_frames_ = 0;
  bool game_begun_ = false;
  int bga_frames_ = 0;
  int clock_ = 0;
  int clock_max_ = 0;
  int segment_ = 0;
  int position_ = 0;
  int beat60_ = 0;
  int flash_ = 0;
  int row_ = 0;
  int last_row_ = 0;
  int last_scored_[2] = {0, 0};
  int scored_ = 0;
  int receptor_[10] = {};
  int receptor_scale_[10] = {};
  int hit_[10] = {};
  std::uint32_t item_[2] = {0, 0};  // RANDOM speed
  int window_perfect_ = 0, window_great_ = 0, window_good_ = 0;
  int gain_max_ = 0, gain_min_ = 0, gain_loss_ = 0;
  int arrow_rows_[3] = {0, 0, 0};
  int offset_ = 0, last_offset_ = 0;
  int flawed_ = 0;
  int cut_ = 0;                // See draw_arrows
  bool timed_ = false, auto_play_ = false, steady_hud_ = false;
  std::uint32_t auto_pressed_ = 0, auto_held_ = 0;  // AUTO PLAY's steps, for the drawing
  double now_ms_ = 0, song_ms_ = 0, input_ms_ = 0;
  bool has_music_ = false;
  FixedClock song_clock_;
  bool song_clock_running_ = false;
  std::uint32_t pending_pressed_ = 0;
  std::int64_t pending_tick_ = 0;

  // Service menu.
  int service_page_ = 0;
  int service_choice_ = 0;
  int service_item_ = 0;
  bool eeprom_tested_ = false;
  bool eeprom_ok_ = false;
  std::string eeprom_read_;
  int lock_ok_ = 0, lock_err_ = 0;
  int sound_track_ = 0;
  int sound_effect_ = 0;
};

// The Gl2D's current matrix in the draw list's coordinates, for the BGAs.
Matrix list_matrix(const Gl2D& gl);

}  // namespace piu
