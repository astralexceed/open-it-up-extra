// EXTRA's song selection (state 0xb of F2 System's program): one screen with the wheel
// of modes on top, the song titles in the middle, the center button, a countdown and an
// equalizer. Every number here comes from the game program; see extra_select.cpp.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/assets.h"
#include "core/extra_sheet.h"
#include "core/gl2d.h"

namespace piu {


// GAME.CFG: "MODENAME <NORMAL|HARD|XX|DOUBLE|REMIX|BATTLE> n" sections of
// "SONG song level type" lines (type 0 normal, 1 crazy, 2 double, 3 hidden). 50 per mode.
inline constexpr int kExtraNormal = 0, kExtraHard = 1, kExtraCrazy = 2, kExtraDouble = 3, kExtraRemix = 4,
                     kExtraBattle = 5, kExtraModes = 6, kExtraListSize = 50;
struct ExtraEntry {
  int song = 0;
  int level = 0;
  int type = 2;  // Unused places are type 2, as the game fills them.
};
struct ExtraLists {
  ExtraEntry entry[kExtraModes][kExtraListSize];
  int count[kExtraModes] = {};
};
ExtraLists parse_game_cfg(std::string_view text);

// What the machine and the selection share (the players and modes, and the codes' modifiers).
struct ExtraPlayers {
  std::uint32_t players = 0;  // 1 P1, 2 P2, mode bits (0x10 NORMAL ... 0x400 XX), code bits.
  std::uint32_t mods[2] = {0, 0};
  int arrow_skin = 0;         // 0 to 8 (codes 12 to 19).
  int stage = 0;
};

// The song the selection starts: "run <chart> <flag> <bga>".
struct ExtraStart {
  int song = 0;
  std::string chart;  // "04_n1", "27_db"... (charts/ in the library).
  std::string flag;   // "-S" or "-D".
  std::string bga;    // "04" (BGA\04.DAT).
  std::string title;  // "t04": TITLE\T04.PNZ, shown while loading.
  bool other_version = false;  // Code 1, RUSH (bit 0x800): the music is RNN.AUD (20% faster) where there is one.
};

class ExtraSelect {
 public:
  class Io {
   public:
    virtual ~Io() = default;
    virtual std::optional<std::string> read_text(const std::string& path) = 0;
    virtual Texture texture(const std::string& path) = 0;
    virtual bool credit_available() = 0;
    virtual void spend_credit() = 0;
    virtual bool event_mode() = 0;        // GAME MODE = 1.
    virtual void play_music(int song) = 0;  // AUDIO\NN.AUD, or RNN with code 1.
    virtual void play_preview(int song) = 0;  // AUDIO\DNN.AUD.
    virtual void stop_music() = 0;
    virtual void sound(int loop, int effect, int channel) = 0;
    virtual int random() = 0;             // The C library's rand.
    // The codes' icons and the credits: drawn by the machine.
    virtual void draw_overlays(Gl2D& gl) = 0;
  };

  // Power on: the snow's flakes (rand) and the month (0 to 11) that decides whether it snows.
  void power_on(Io& io, int month);
  // State 0xa: a credit's first stage resets the mode and the modifiers.
  void enter(ExtraPlayers& shared);
  // One frame of state 0xb. Returns the song once phase 4 starts it.
  std::optional<ExtraStart> frame(Io& io, ExtraPlayers& shared, std::uint32_t pressed, std::uint32_t held, Gl2D& gl);

  // The snow, from October to April (the title draws it too).
  void draw_snow(Io& io, Gl2D& gl);
  // arrow0.sp2 of BGA\ARROW.DAT (the snow's flakes, the codes' icons).
  const ExtraSheet& arrow0() const { return arrow0_; }
  void load_arrow0(Io& io);

  int phase() const { return phase_; }
  int mode() const { return mode_; }
  int cursor(int mode) const { return cursor_[mode]; }
  const ExtraLists& lists() const { return lists_; }
  int visible(int k) const { return visible_[k]; }
  int clock() const { return clock_; }
  bool marked() const { return marked_; }
  // Tests: put lists in place without GAME.CFG.
  void set_lists(const ExtraLists& lists) { lists_ = lists; }
  void set_counters(int mode_anim, int song_anim) {
    mode_anim_ = mode_anim;
    song_anim_ = song_anim;
  }

 private:
  // The list of a mode on screen: DOUBLE with two players is BATTLE's.
  int list_of(int mode, const ExtraPlayers& s) const;
  int song_at(int mode, int offset, const ExtraPlayers& s) const;
  void update_visible(const ExtraPlayers& s);
  void remove_doubles();
  void remove_played(int list, int cursor, int stage);
  void load_phase(Io& io, ExtraPlayers& s);
  void join(Io& io, ExtraPlayers& s, std::uint32_t pressed);
  void codes(Io& io, ExtraPlayers& s, std::uint32_t pressed);
  void match_code(Io& io, ExtraPlayers& s, int player);
  void controls(Io& io, ExtraPlayers& s, std::uint32_t pressed, std::uint32_t held);
  std::optional<ExtraStart> start(Io& io, ExtraPlayers& s);

  void draw(Io& io, ExtraPlayers& s, std::uint32_t pressed, std::uint32_t held, Gl2D& gl);
  void draw_titles_moving(Gl2D& gl, int s);
  void draw_titles(Gl2D& gl, const ExtraPlayers& s, int t);
  void draw_modes(Gl2D& gl, const ExtraPlayers& s);
  void draw_buttons(Gl2D& gl);
  void draw_equalizer(Io& io, Gl2D& gl);
  void draw_next(Gl2D& gl);

  using Sheet = ExtraSheet;
  void sprite(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y);
  void sprite_scaled(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y, float scale);
  void glow(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y, int f, bool title);
  void load_sheet(Io& io, Sheet& into, const std::string& res, const std::string& name);
  Sheet se_, sel_, st_, next_, arrow0_;

  ExtraLists lists_;
  int phase_ = 2;
  int mode_ = 0, previous_mode_ = 0, direction_ = 0;
  int cursor_[kExtraModes] = {};
  int visible_[5] = {};
  int mode_anim_ = 100, song_anim_ = 100;  // 100 at power on, never reset.
  int clock_ = 0;
  // Port (see draw_next): black while next.dat loads, NEXT until the selection's loading
  // starts the music (2 s), then NEXT while it plays (7.2 s, AUDIO\02.AUD's length).
  static constexpr int kNextBlackFrames = 40;
  static constexpr int kNextFrames = 120;
  static constexpr int kTitlesFrames = 430;
  int next_frames_ = 0;
  bool next_hold_ = false;
  bool marked_ = false;      // C stepped once (the preview plays).
  bool code_entered_ = false;
  int button_[5] = {};       // UL, UR, C, DL, DR.
  int level_[10] = {}, peak_[10] = {};
  std::uint16_t history_[2][13] = {};
  struct Flake {
    int x = 0, y = 0, size = 0;
  };
  std::array<Flake, 300> snow_{};
  int month_ = 0;
  int snow_frame_ = 0;
};

}  // namespace piu
