// EXTRA's song selection, as F2 System's program draws and runs it (states 0xa and 0xb).

#include "core/extra_select.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

// The C library's atoi: leading spaces, a sign, digits.
int atoi_c(const std::string& text) { return std::atoi(text.c_str()); }

// glColor4f clamps every part into 0..1.
void color(Gl2D& gl, float r, float g, float b, float a) {
  const auto clamp = [](float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };
  gl.color(clamp(r), clamp(g), clamp(b), clamp(a));
}

// The offsets of the side titles while the mode changes.
constexpr int kSideOffset[26] = {0, 1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 66, 78, 91, 105, 120, 135, 150, 170, 190, 190, 190, 190, 190, 190, 190};

// The songs with no RUSH version: with code 1 (RUSH) they keep their music, and the
// list shows icon 10 of arrow0.sp2 over them.
constexpr int kNoOtherVersion[21] = {1, 2, 3, 5, 21, 28, 29, 36, 52, 57, 59, 61, 62, 63, 64, 65, 80, 81, 51, 54, 66};

// The 20 codes: the last panels stepped, oldest first.
struct Code {
  int length;
  std::uint16_t panels[9];
};
constexpr Code kCodes[20] = {
    {8, {1, 2, 1, 2, 1, 2, 1, 2}},        {9, {8, 16, 1, 2, 8, 16, 1, 2, 4}},  {9, {2, 1, 16, 8, 2, 1, 16, 8, 4}},
    {9, {8, 16, 8, 16, 8, 16, 8, 16, 4}}, {9, {8, 16, 8, 16, 1, 2, 1, 2, 4}},  {9, {8, 8, 8, 8, 8, 8, 8, 8, 0}},
    {9, {2, 1, 16, 8, 16, 8, 2, 1, 4}},   {9, {2, 1, 2, 1, 16, 8, 16, 8, 4}},  {9, {16, 8, 16, 8, 2, 1, 2, 1, 4}},
    {9, {8, 16, 1, 2, 1, 2, 8, 16, 4}},   {5, {8, 16, 8, 16, 4}},              {5, {8, 16, 1, 2, 4}},
    {8, {1, 16, 1, 16, 1, 16, 8, 4}},     {8, {1, 16, 1, 16, 1, 16, 16, 4}},  {8, {1, 16, 1, 16, 1, 16, 1, 4}},
    {8, {1, 16, 1, 16, 1, 16, 2, 4}},     {8, {2, 8, 2, 8, 2, 8, 8, 4}},      {8, {2, 8, 2, 8, 2, 8, 16, 4}},
    {8, {2, 8, 2, 8, 2, 8, 1, 4}},        {8, {2, 8, 2, 8, 2, 8, 2, 4}}};
// Codes 12 to 19: the arrows' skin.
constexpr int kCodeSkin[8] = {1, 8, 6, 7, 2, 5, 4, 3};

}  // namespace

ExtraLists parse_game_cfg(std::string_view text) {
  // Tokens split by " \n\t"; a MODENAME line names the list the SONG lines
  // that follow go to (an unknown name stops them until the next MODENAME).
  ExtraLists lists;
  int mode = -1;
  std::istringstream in{std::string(text)};
  std::string line;
  while (std::getline(in, line)) {
    const std::vector<std::string> t = tokens(line);
    if (t.empty()) continue;
    if (t[0] == "MODENAME") {
      static const char* const kNames[kExtraModes] = {"NORMAL", "HARD", "XX", "DOUBLE", "REMIX", "BATTLE"};
      mode = -1;
      if (t.size() > 1) {
        std::string name = t[1];
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        for (int m = 0; m < kExtraModes; ++m) {
          if (name == kNames[m]) mode = m;
        }
      }
    } else if (t[0] == "SONG" && mode >= 0 && lists.count[mode] < kExtraListSize) {
      ExtraEntry& e = lists.entry[mode][lists.count[mode]++];
      e.song = t.size() > 1 ? atoi_c(t[1]) & 0xff : 0;
      e.level = t.size() > 2 ? atoi_c(t[2]) & 0xff : 0;
      e.type = t.size() > 3 ? atoi_c(t[3]) & 0xff : 0;
    }
  }
  return lists;
}

void ExtraSelect::power_on(Io& io, int month) {
  // 300 flakes, x = rand % 620, y = -100, size = rand % 5; then the month.
  for (Flake& f : snow_) {
    f.x = io.random() % 620;
    f.y = -100;
    f.size = io.random() % 5;
  }
  month_ = month;
}

void ExtraSelect::enter(ExtraPlayers& s) {
  // State 0xa.
  std::memset(history_, 0, sizeof history_);
  next_hold_ = false;
  if (s.stage == 0) {
    phase_ = 2;
    s.mods[0] = s.mods[1] = 0;
    mode_ = 0;
    s.arrow_skin = 0;
    s.players &= 3;
  } else {
    phase_ = 0;
  }
  marked_ = false;
  clock_ = 0;
}

int ExtraSelect::list_of(int mode, const ExtraPlayers& s) const {
  return (mode == kExtraDouble && (s.players & 1) != 0 && (s.players & 2) != 0) ? kExtraBattle : mode;
}

int ExtraSelect::song_at(int mode, int offset, const ExtraPlayers& s) const {
  const int list = list_of(mode, s);
  const int count = lists_.count[list];
  if (count <= 0) return 0;
  const int i = (cursor_[list] + offset + count) % count;
  return lists_.entry[list][i < 0 ? i + count : i].song;
}

void ExtraSelect::update_visible(const ExtraPlayers& s) {
  for (int k = 0; k < 5; ++k) visible_[k] = song_at(mode_, k - 2, s);
}

void ExtraSelect::remove_doubles() {
  // XX's and REMIX's lists lose their double entries (type 2) once two play.
  for (const int list : {kExtraCrazy, kExtraRemix}) {
    ExtraEntry* e = lists_.entry[list];
    const int count = lists_.count[list];
    for (int i = 0; i < count; ++i) {
      if (e[i].type != 2) continue;
      int j = i + 1;
      while (j < count && e[j].type == 2) ++j;
      if (j >= kExtraListSize) break;
      e[i] = e[j];
      e[j] = {0, 0, 2};
    }
    int n = 0;
    while (n < kExtraListSize && e[n].type != 2) ++n;
    lists_.count[list] = n;
  }
  cursor_[kExtraCrazy] = 0;
  cursor_[kExtraRemix] = 0;
}

void ExtraSelect::remove_played(int list, int cursor, int stage) {
  // The song played leaves its list (type 99 marks it while the rest moves up).
  ExtraEntry* e = lists_.entry[list];
  const int count = lists_.count[list];
  e[cursor].type = 99;
  for (int i = 0; i < count; ++i) {
    if (e[i].type != 99) continue;
    int j = i + 1;
    while (j < count && e[j].type == 99) ++j;
    if (j >= kExtraListSize) break;
    e[i] = e[j];
    e[j] = {0, 0, 99};
  }
  lists_.count[list] = count - 1;
  if (list == kExtraCrazy) {
    // XX adds a hidden song at the end, once single and once double: after the 1st stage 07,
    // after the 2nd 20, after the 3rd 21.
    const int at = lists_.count[list];
    int song = 0, level = 0;
    if (stage == 0) song = 7, level = 4;
    if (stage == 1) song = 20, level = 4;
    if (stage == 2) song = 21, level = 5;
    if (song != 0 && at + 1 < kExtraListSize) {
      lists_.count[list] = at + 2;
      e[at] = {song, level, 0};
      e[at + 1] = {song, level, 2};
    }
  }
  cursor_[list] = 0;
}

void ExtraSelect::load_sheet(Io& io, Sheet& into, const std::string& res, const std::string& name) {
  into = load_extra_sheet([&](const std::string& path) { return io.read_text(path); },
                          [&](const std::string& path) { return io.texture(path); }, res, name);
}

void ExtraSelect::load_arrow0(Io& io) {
  if (arrow0_.tiles.empty()) load_sheet(io, arrow0_, "arrow", "arrow0.sp2");
}

void ExtraSelect::load_phase(Io& io, ExtraPlayers& s) {
  for (int& c : cursor_) c = 0;
  clock_ = 0;
  previous_mode_ = mode_;
  s.players &= 0xfffffa0fu;
  load_sheet(io, se_, "select", "select.sp2");
  load_sheet(io, sel_, "select", "select1.sp2");
  io.stop_music();
  io.play_music(2);
  phase_ = 3;
  if (s.stage == 0) {
    if (const std::optional<std::string> cfg = io.read_text("game.cfg")) lists_ = parse_game_cfg(*cfg);
  }
  if ((s.players & 3) == 3) remove_doubles();
  load_sheet(io, st_, "stitle", "stitle.sp2");
  load_arrow0(io);
  update_visible(s);
}

void ExtraSelect::join(Io& io, ExtraPlayers& s, std::uint32_t pressed) {
  // C of a player not in yet, with a credit.
  if (!io.credit_available()) return;
  bool joined = false;
  for (int p = 0; p < 2; ++p) {
    if ((s.players & (1u << p)) != 0 || (pressed & (4u << (8 * p))) == 0) continue;
    io.sound(0, 3, 2);
    io.spend_credit();
    s.players |= 1u << p;
    if (io.event_mode()) s.players |= 0x1000;
    joined = true;
  }
  if (joined) {
    remove_doubles();
    update_visible(s);
  }
}

void ExtraSelect::codes(Io& io, ExtraPlayers& s, std::uint32_t pressed) {
  // Each panel stepped by a player who plays goes to that player's last 13.
  code_entered_ = false;
  for (int p = 0; p < 2; ++p) {
    if ((s.players & (1u << p)) == 0) continue;
    for (const std::uint16_t bit : {1, 2, 4, 8, 16}) {
      if ((pressed >> (8 * p) & bit) == 0) continue;
      std::memmove(history_[p], history_[p] + 1, 12 * sizeof(std::uint16_t));
      history_[p][12] = bit;
    }
  }
  for (int p = 0; p < 2; ++p) {
    if ((pressed >> (8 * p) & 0x1f) == 0) continue;
    match_code(io, s, p);
    io.sound(0, 3, 2);
  }
}

void ExtraSelect::match_code(Io& io, ExtraPlayers& s, int p) {
  // P1's and P2's copies of the program's code check.
  const int skin = s.arrow_skin;
  const std::uint32_t players = s.players, mods = s.mods[p];
  std::uint32_t& m = s.mods[p];
  for (int c = 0; c < 20; ++c) {
    const Code& code = kCodes[c];
    if (std::memcmp(history_[p] + (13 - code.length), code.panels, sizeof(std::uint16_t) * static_cast<std::size_t>(code.length)) != 0) continue;
    switch (c) {
      case 0: m = 0, s.arrow_skin = 0, s.players &= 0x7ff; break;
      case 1: s.players ^= 0x800; break;
      case 2: m ^= 0x20; break;
      case 3: m = (m & ~0x0eu) ^ 0x200; break;
      case 4: m = (m & ~0x100u) ^ 0x40; break;
      case 6: s.players ^= 0x1000; break;                            // SYNC
      case 7: s.players = (s.players & ~0x1000u) ^ 0x2000; break;    // COUPLE (only an icon)
      case 8: s.players ^= 0x4000; break;                            // UNION (DOUBLE only)
      case 9: m = (m & ~0x50u) ^ 0x100; break;
      case 10:
        if ((m & 8) != 0) m &= ~0x20eu;
        else if ((m & 4) != 0) m = (m & ~0x206u) ^ 8;
        else if ((m & 2) != 0) m = (m & ~0x20au) ^ 4;
        else m = (m & ~0x20cu) ^ 2;
        break;
      case 11:
        if ((m & 0x80) != 0) m &= ~0x80u;
        else if ((m & 0x10) != 0) m = (m & ~0x10u) ^ 0x80;
        else m = (m ^ 0x10) & ~0x100u;
        break;
      default:
        if (c >= 12) s.arrow_skin = kCodeSkin[c - 12];
        break;
    }
    // Both players' copies clear the history of P1: P2's is kept.
    std::memset(history_[0], 0, sizeof history_[0]);
    code_entered_ = true;
    break;
  }
  if (skin != s.arrow_skin || players != s.players || mods != s.mods[p]) io.sound(0, 2, 1);
}

void ExtraSelect::controls(Io& io, ExtraPlayers& s, std::uint32_t pressed, std::uint32_t held) {
  // The arrows act while held, only once the titles (> 20) and the modes (> 60) have
  // settled; C acts when stepped: the first time it plays the preview, the second starts.
  for (int p = 0; p < 2; ++p) {
    if ((s.players & (1u << p)) == 0) continue;
    const std::uint32_t h = held >> (8 * p), stepped = pressed >> (8 * p);
    // UL, UR: the mode. DL, DR: the song.
    struct Arrow {
      std::uint32_t bit;
      int button;
    };
    for (const Arrow a : {Arrow{8, 0}, Arrow{16, 1}, Arrow{1, 3}, Arrow{2, 4}}) {
      if ((h & a.bit) != 0) {
        if (song_anim_ > 20 && mode_anim_ > 60) {
          if (a.bit == 8 || a.bit == 16) {
            previous_mode_ = mode_;
            mode_anim_ = -1;
            direction_ = a.bit == 8 ? 1 : -1;
            mode_ += a.bit == 8 ? -1 : 1;
          } else {
            const int list = list_of(mode_, s);
            const int count = lists_.count[list];
            const int step = a.bit == 1 ? -1 : 1;
            if (count > 0) cursor_[list] = (cursor_[list] + step + count) % count;
            song_anim_ = -1;
            direction_ = step;
          }
        }
        if (button_[a.button] == 0) button_[a.button] = 1;
        marked_ = false;
        io.stop_music();
      } else if (button_[a.button] > 31) {
        button_[a.button] = 0;
      }
    }
    if ((stepped & 4) != 0) {
      if (button_[2] == 0) button_[2] = 1;
      if (marked_) phase_ = 4;
      if (!code_entered_) {
        marked_ = true;
        io.stop_music();
        io.play_preview(visible_[2]);
      }
    } else if (button_[2] > 31) {
      button_[2] = 0;
    }
  }
  mode_ = (mode_ + 10) % 5;
  for (int& b : button_) {
    if (b > 0) ++b;
  }
}

std::optional<ExtraStart> ExtraSelect::start(Io& io, ExtraPlayers& s) {
  // The chart by mode (and by type in XX and REMIX), then "run".
  io.stop_music();
  if (mode_ == kExtraDouble && (s.players & 3) == 3) mode_ = kExtraBattle;
  const int list = mode_;
  const ExtraEntry entry = lists_.count[list] > 0 ? lists_.entry[list][cursor_[list]] : ExtraEntry{};
  char base[16];
  const auto name = [&](const char* format) { std::snprintf(base, sizeof base, format, entry.song); };
  switch (mode_) {
    case kExtraNormal: name("%02d_n"), s.players |= 0x10; break;
    case kExtraHard: name("%02d_h"), s.players |= 0x20; break;
    case kExtraCrazy:
      if (entry.type == 2) name("%02d_xd"), s.players |= 0x80;
      else name("%02d_x"), s.players |= 0x400;
      break;
    case kExtraDouble: name("%02d_db"), s.players |= 0x80; break;
    case kExtraRemix:
      if (entry.type == 2) name("%02d_db"), s.players |= 0x80;
      else name("%02d_"), s.players |= 0x100;
      break;
    default: name("%02d_h"), s.players |= 0x40; break;
  }
  if ((s.players & 0x40) != 0) s.players = (s.players & ~0x3000u) | 0x1000;
  ExtraStart out;
  out.song = entry.song;
  char text[16];
  std::snprintf(text, sizeof text, "%02d", entry.song);
  out.bga = text;
  std::snprintf(text, sizeof text, "t%02d", entry.song);
  out.title = text;
  const bool both = (s.players & 3) == 3;
  if ((s.players & 0x280) != 0) {
    // A double chart: with two players in, P1 leaves (unreachable: DOUBLE with two is
    // BATTLE, and the double entries of XX and REMIX go away once two play).
    if (both) s.players ^= 1;
    out.chart = base;
    out.flag = "-D";
  } else {
    out.chart = std::string(base) + (both ? ((s.players & 0x1000) != 0 ? "1" : "2") : "1");
    out.flag = "-S";
  }
  out.other_version = (s.players & 0x800) != 0;
  if (mode_ == kExtraBattle) mode_ = kExtraDouble;
  remove_played(list_of(mode_, s), cursor_[list_of(mode_, s)], s.stage);
  phase_ = 5;  // Port: done; the machine runs the song.
  return out;
}

std::optional<ExtraStart> ExtraSelect::frame(Io& io, ExtraPlayers& s, std::uint32_t pressed, std::uint32_t held, Gl2D& gl) {
  if (next_hold_) {
    // Port: the selection's loading, with NEXT on screen (see draw_next).
    draw_next(gl);
    if (phase_ == 2) load_phase(io, s);
    return std::nullopt;
  }
  if (phase_ == 3) {
    join(io, s, pressed);
    codes(io, s, pressed);
  }
  switch (phase_) {
    case 0: {
      // The next stage's picture while the selection loads.
      io.stop_music();
      char name[16];
      std::snprintf(name, sizeof name, "%d.sp2", s.stage + 1);
      load_sheet(io, next_, "next", name);
      next_frames_ = 0;
      next_hold_ = true;
      phase_ = 1;
      draw_next(gl);
      break;
    }
    case 1: draw_next(gl); break;
    case 2: load_phase(io, s); break;
    case 3: draw(io, s, pressed, held, gl); break;
    case 4: return start(io, s);
    default: break;
  }
  return std::nullopt;
}

void ExtraSelect::draw_next(Gl2D& gl) {
  // Nine pieces, then after four frames the selection's own loading (phase 2), which
  // keeps the last of them on screen while it reads select.dat (0.4 MB), starts the music
  // (AUDIO\02.AUD, 7.2 s) and reads stitle.dat (2.1 MB), all from the CD. Before it,
  // next.dat is read with the screen black. Reading takes no time here, so the port follows
  // footage of the machine: black for 0.67 s (with the results' own fade, about a second),
  // NEXT for 2 seconds, then the music, and the selection when the music ends. Estimates of
  // the original's loading.
  ++next_frames_;
  if (next_frames_ <= kNextBlackFrames) return;
  gl.color(1, 1, 1, 1);
  static constexpr int kAt[9][3] = {{0, 128, 424}, {1, 384, 424}, {2, 576, 424}, {6, 128, 240}, {7, 384, 240},
                                    {8, 576, 240}, {3, 128, 56},  {4, 384, 56},  {5, 576, 56}};
  for (const auto& a : kAt) sprite(gl, next_, static_cast<std::size_t>(a[0]), a[1], a[2]);
  if (phase_ == 1 && next_frames_ >= kNextBlackFrames + kNextFrames) phase_ = 2;
  if (next_frames_ >= kNextBlackFrames + kNextFrames + kTitlesFrames) next_hold_ = false;
}

void ExtraSelect::sprite(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y) {
  sheet_at(gl, sheet, index, x, y);
}

void ExtraSelect::sprite_scaled(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y, float scale) {
  sheet_scaled(gl, sheet, index, x, y, scale);
}

void ExtraSelect::glow(Gl2D& gl, const Sheet& sheet, std::size_t index, int x, int y, int f, bool title) {
  // The buttons and the chosen title (with glow.tga): three echoes that grow and
  // fade. The program tests each echo with || where && was meant, so all three are drawn
  // whenever f != 0 (with a negative alpha, which OpenGL clamps to 0, for the late ones).
  if (f == 0) {
    if (title) color(gl, 1, 1, 1, 1);
    sprite_scaled(gl, sheet, index, x, y, title ? 1.1f : 1.0f);
    if (!title) color(gl, 1, 1, 1, 1);
    return;
  }
  if (!title) {
    color(gl, 1, 1, 1, 0.5f);
    sprite_scaled(gl, sheet, index, x, y, static_cast<float>(32 - f) * 0.005f + 1.0f);
  }
  const float fade = title ? 0.01f : 0.02f, grow = title ? 0.002f : 0.008f;
  const float base[3] = {1.2f, title ? 1.15f : 1.1f, title ? 1.1f : 1.0f};
  const int end[3] = {23, 29, 31}, from[3] = {7, 13, 19};
  for (int k = 0; k < 3; ++k) {
    color(gl, 1, 1, 1, static_cast<float>(end[k] - f) * fade);
    sprite_scaled(gl, sheet, index, x, y, static_cast<float>(f - from[k]) * grow + base[k]);
  }
  color(gl, 1, 1, 1, 1);
  if (title) sprite_scaled(gl, sheet, index, x, y, 1.1f);
}

void ExtraSelect::draw_titles_moving(Gl2D& gl, int s) {
  // The five titles slide by 117 px (s < 20), then the middle one grows to 1.5.
  static constexpr int kX[5] = {-150, 85, 320, 555, 790};
  if (s < 10) {
    const int o = s * 117 * direction_ / 10;
    for (int k = 0; k < 5; ++k) sprite(gl, st_, static_cast<std::size_t>(visible_[k]), kX[k] - o, 240);
  } else if (s < 20) {
    const int o = (19 - s) * 117 * direction_ / 10;
    for (int k = 0; k < 5; ++k) sprite(gl, st_, static_cast<std::size_t>(visible_[k]), o + kX[k], 240);
  } else {
    sprite(gl, st_, static_cast<std::size_t>(visible_[1]), 85, 240);
    sprite(gl, st_, static_cast<std::size_t>(visible_[2]), 320, 240);
    sprite(gl, st_, static_cast<std::size_t>(visible_[3]), 555, 240);
    sprite_scaled(gl, st_, static_cast<std::size_t>(visible_[2]), 320, 240, static_cast<float>(s - 20) * 0.025f + 1.0f);
  }
}

void ExtraSelect::draw_titles(Gl2D& gl, const ExtraPlayers& s, int t) {
  // While the mode changes the middle title shrinks and fades out, then the new
  // mode's grows in; the side ones move out by kSideOffset and back.
  const auto st = [&](int k) { return static_cast<std::size_t>(visible_[k]); };
  if (t < 25) {
    const float ft = static_cast<float>(t);
    color(gl, 1, 1, 1, 1.0f - ft * 0.04f);
    sprite_scaled(gl, st_, st(2), 320, t * 5 + 240, 1.5f - ft * 0.02f);
    color(gl, 1, 1, 1, 1);
    sprite(gl, st_, st(1), 85 - kSideOffset[t], 240);
    sprite(gl, st_, st(3), kSideOffset[t] + 554, 240);
    if (t == 24) update_visible(s);
  } else if (t < 50) {
    const int u = 50 - t;
    const float fu = static_cast<float>(u) * 0.04f;
    color(gl, 1, 1, 1, 1.0f - fu);
    sprite_scaled(gl, st_, st(2), 320, 240 - u * 8, fu + 1.5f);
    color(gl, 1, 1, 1, 1);
    sprite(gl, st_, st(1), 85 - kSideOffset[u], 240);
    sprite(gl, st_, st(3), kSideOffset[u] + 554, 240);
  } else {
    sprite_scaled(gl, st_, st(2), 320, 240, 1.5f);
    if (marked_) glow(gl, se_, 50, 320, 240, clock_ % 32, true);
    sprite(gl, st_, st(1), 85, 240);
    sprite(gl, st_, st(3), 554, 240);
    const int list = list_of(mode_, s);
    const int count = lists_.count[list];
    const ExtraEntry& e = lists_.entry[list][count > 0 ? cursor_[list] : 0];
    if (e.type == 2) sprite(gl, se_, 20, 320, 140);
    if ((s.players & 0x800) != 0) {
      for (const int song : kNoOtherVersion) {
        if (song == e.song) sprite(gl, arrow0_, 10, 400, 140);
      }
    }
  }
}

void ExtraSelect::draw_modes(Gl2D& gl, const ExtraPlayers& s) {
  // The bars of the mode fade in over the previous one's, the frame, the stage, and
  // the wheel of the three mode names.
  const int a = std::min(mode_anim_ - 5, 40);
  color(gl, 1, 1, 1, static_cast<float>(a) * 0.025f);
  sprite(gl, se_, static_cast<std::size_t>(2 * mode_ + 10), 215, 416);
  sprite(gl, se_, static_cast<std::size_t>(2 * mode_ + 11), 425, 416);
  color(gl, 1, 1, 1, static_cast<float>(40 - a) * 0.025f);
  sprite(gl, se_, static_cast<std::size_t>(2 * previous_mode_ + 10), 215, 416);
  sprite(gl, se_, static_cast<std::size_t>(2 * previous_mode_ + 11), 425, 416);
  color(gl, 1, 1, 1, 1);
  sprite(gl, se_, 28, 232, 465);
  sprite(gl, se_, 29, 406, 465);
  sprite(gl, se_, static_cast<std::size_t>(30 + s.stage), 321, 467);

  const auto name = [&](int m) { return static_cast<std::size_t>(36 + list_of(m, s)); };
  const int t = std::min(mode_anim_, 50);
  if (t < 25) {
    const int ox = (t << 7) * direction_ / 25, oy = 23 * t * direction_ / 25;
    const double ft = t;
    sprite_scaled(gl, se_, name(previous_mode_), ox + 322, t * 17 / 25 + 413, static_cast<float>(1.0 - ft * 0.01));
    sprite_scaled(gl, se_, name((previous_mode_ + 4) % 5), ox + 66, 454 - oy, static_cast<float>(ft * 0.01 + 0.5));
    sprite_scaled(gl, se_, name((previous_mode_ + 1) % 5), ox + 578, oy + 454, static_cast<float>(ft * 0.01 + 0.5));
  } else {
    const int u = 50 - t;
    const int ox = (u << 7) * direction_ / 25, oy = 23 * u * direction_ / 25;
    const double grow = (t - 25) * 0.01;
    sprite_scaled(gl, se_, name(mode_), 322 - ox, u * 17 / 25 + 413, static_cast<float>(grow + 0.75));
    sprite_scaled(gl, se_, name((mode_ + 4) % 5), 66 - ox, oy + 454, static_cast<float>(0.75 - grow));
    sprite_scaled(gl, se_, name((mode_ + 1) % 5), 578 - ox, 454 - oy, static_cast<float>(0.75 - grow));
  }
}

void ExtraSelect::draw_buttons(Gl2D& gl) {
  // The end of the controls: the four arrows' glows (UL, UR, DL, DR).
  glow(gl, se_, 6, 65, 384, button_[0] % 32, false);
  glow(gl, se_, 7, 576, 384, button_[1] % 32, false);
  glow(gl, se_, 8, 64, 96, button_[3] % 32, false);
  glow(gl, se_, 9, 576, 96, button_[4] % 32, false);
}

void ExtraSelect::draw_equalizer(Io& io, Gl2D& gl) {
  // A pretend equalizer, five rows of ten cells each side (0 to 4 to the right of
  // x 365, 5 to 9 to the left of 273), with peaks; then the center button.
  if (clock_ % 15 == 0) {
    for (int i = 0; i < 10; ++i) {
      const int r = io.random() % 10;
      if (r <= level_[i]) continue;
      level_[i] = r;
      if (r > peak_[i]) peak_[i] = r;
    }
    for (int i = 0; i < 4; ++i) {
      for (const int side : {0, 5}) {
        int& l = level_[side + i];
        const int next = level_[side + i + 1];
        if (l + 4 < next) l = peak_[side + i] = l + 4;
        else if (l + 2 < next) l = peak_[side + i] = l + 2;
      }
    }
  }
  if (clock_ % 3 == 0) {
    for (int& l : level_) {
      if (l > 0) --l;
    }
  }
  if (clock_ % 8 == 0) {
    for (int i = 0; i < 10; ++i) {
      if (peak_[i] > level_[i]) --peak_[i];
    }
  }
  for (int row = 0; row < 5; ++row) {
    const int y = 52 + 16 * row;
    for (int k = 0; k < 10; ++k) {
      sprite(gl, se_, k < level_[row] ? 42 : 43, 365 + 7 * k, y);
      sprite(gl, se_, k < level_[5 + row] ? 42 : 43, 273 - 7 * k, y);
    }
  }
  for (int row = 0; row < 5; ++row) {
    sprite(gl, se_, 42, peak_[row] * 7 + 365, 52 + 16 * row);
    sprite(gl, se_, 42, 273 - peak_[5 + row] * 7, 52 + 16 * row);
  }
  glow(gl, se_, 22, 319, 87, button_[2] % 32, false);
}

void ExtraSelect::draw_snow(Io& io, Gl2D& gl) {
  // From October to April. A flake falls 5 - size per frame and drifts now and then;
  // every fourth frame one is born at the top, rarely a big one in the middle.
  if (!(month_ <= 3 || (month_ >= 9 && month_ <= 11))) return;
  ++snow_frame_;
  for (Flake& f : snow_) {
    if (f.y <= -60) continue;
    sprite_scaled(gl, arrow0_, 9, f.x, f.y / 2, 1.0f - static_cast<float>(f.size) * 0.15f);
    f.y -= 5 - f.size;
    if (io.random() % 10 == 0) f.x += io.random() % 3 - 1;
  }
  if (snow_frame_ % 4 != 0) return;
  for (Flake& f : snow_) {
    if (f.y >= -50) continue;
    for (;;) {
      f.x = io.random() % 640;
      f.y = 1000;
      f.size = snow_frame_ / 4 % 5;
      if (f.size > 2 || f.x > 440 || f.x < 200) break;
      if (io.random() % 10 > 2 * (4 - f.size)) break;
    }
    break;
  }
}

void ExtraSelect::draw(Io& io, ExtraPlayers& s, std::uint32_t pressed, std::uint32_t held, Gl2D& gl) {
  // Once per frame in phase 3.
  ++clock_;
  ++mode_anim_;
  ++song_anim_;
  gl.color(1, 1, 1, 1);
  sprite(gl, sel_, 0, 128, 352);
  sprite(gl, sel_, 1, 384, 352);
  sprite(gl, sel_, 4, 576, 352);
  sprite(gl, sel_, 2, 128, 112);
  sprite(gl, sel_, 3, 384, 112);
  sprite(gl, sel_, 5, 576, 112);
  if (song_anim_ < 40) {
    draw_titles_moving(gl, song_anim_);
    if (song_anim_ == 9) update_visible(s);
  } else {
    draw_titles(gl, s, std::min(mode_anim_, 50));
  }
  draw_modes(gl, s);
  controls(io, s, pressed, held);
  draw_buttons(gl);
  draw_equalizer(io, gl);

  // The level: XX shows one word (se0 to se3), the rest one icon per level.
  const int list = list_of(mode_, s);
  const int level = lists_.count[list] > 0 ? lists_.entry[list][cursor_[list]].level : 0;
  if (mode_ == kExtraCrazy) {
    sprite(gl, se_, static_cast<std::size_t>(level), 320, 351);
  } else if (level > 0) {
    for (int x = 320 - 13 * (level - 1), end = x + 26 * level; x < end; x += 26) {
      sprite(gl, se_, static_cast<std::size_t>(mode_ + 23), x, 351);
    }
  }
  // The countdown, from 60, with time.tga at 0.6.
  int left = 60 - clock_ / 60;
  for (int x = 337, k = 0; k < 2; ++k, x -= 33) {
    sprite_scaled(gl, se_, static_cast<std::size_t>(51 + left % 10), x, 87, 0.6f);
    left /= 10;
  }
  draw_snow(io, gl);
  io.draw_overlays(gl);
  if (60 - clock_ / 60 <= 0) {
    if (mode_anim_ >= 60 && song_anim_ >= 20) {
      phase_ = 4;
    } else {
      clock_ = 3600;
    }
  }
}

}  // namespace piu
