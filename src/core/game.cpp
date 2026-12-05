// EXTRA's song: "run", the game (state 2), its judgment and scoring, the held notes, the
// arrows' skins, and the results (states 4 and 5). The lamps are left out.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "core/json.h"
#include "core/machine.h"

namespace piu {
namespace {

constexpr int kStateChoice = 0;
constexpr int kStateSelectEnter = 10;
constexpr int kStateServiceEnter = 0x1c;
constexpr int kRows = 2048;

// Columns of a pad: 0 down-left, 1 up-left, 2 center, 3 up-right, 4 down-right; their bits.
constexpr std::uint32_t kColumnBits[5] = {input::kDownLeft, input::kUpLeft, input::kCenter, input::kUpRight,
                                          input::kDownRight};
constexpr float kReceptorScale[8] = {1.0f, 0.97f, 0.94f, 0.91f, 0.88f, 0.85f, 0.72f, 0.85f};
constexpr float kJudgeScale[15] = {1.52f, 1.43f, 1.35f, 1.28f, 1.21f, 1.15f, 1.1f, 1.06f,
                                   1.03f, 1.01f, 0.99f, 0.98f, 0.97f, 0.98f, 0.99f};
constexpr int kJudgeX[3] = {160, 480, 320};

// What each column of draw_arrows uses: its pad bit, x, how far above the receptors a held
// note is cut, the pieces of arrow0.sp2 for a held note (start, the last part, body) and
// the height of their top.
struct ColumnDraw {
  std::uint32_t bit;
  int x, cut;
  int start, end, body, top;
};
constexpr ColumnDraw kColumn[5] = {{1, 0, -7, 3, 4, 5, 44},
                                   {8, 48, -14, 0, 1, 2, 26},
                                   {4, 96, -14, 6, 7, 8, 30},
                                   {0x10, 144, -14, 0, 1, 2, 26},
                                   {2, 192, -7, 3, 4, 5, 43}};
// The skins' tables.
constexpr int kT980[4] = {0, 1, 2, 1};
constexpr int kT9b0[8] = {0, 1, 2, 1, 0, 3, 4, 3};
constexpr int kT9d0[4] = {0, 1, 0, 2};
constexpr int kT9e0[6] = {0, 1, 2, 3, 2, 1};
// Code 1 (RUSH)'s bpm per song: the chart's first bpm x 1.2, as the RNN.AUD
// recordings are 20% faster; 0 when the song keeps its music.
constexpr float kOtherBpm[80] = {0,     0,     0,     0,     145.8f, 0,     171.6f, 209.5f, 235.4f, 140.3f,
                                 127.2f, 161.9f, 228.1f, 131.9f, 165.8f, 132.0f, 132.0f, 117.6f, 240.0f, 226.8f,
                                 228.2f, 0,     124.8f, 180.0f, 141.6f, 104.4f, 163.2f, 182.2f, 0,     0,
                                 131.8f, 221.0f, 176.4f, 150.0f, 165.6f, 126.0f, 144.0f, 103.2f, 117.6f, 186.0f,
                                 182.2f, 138.0f, 115.2f, 171.4f, 102.0f, 162.0f, 189.6f, 120.0f, 132.0f, 122.4f,
                                 144.0f, 0,     0,     139.8f, 144.0f, 163.2f, 110.4f, 0,     158.4f, 0,
                                 194.4f, 0,     0,     0,     0,     0,     91.0f,  157.2f, 141.6f, 162.6f,
                                 118.8f, 127.2f, 118.8f, 0,     0,     0,     0,     0,     0,     0};

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string stem(const std::string& name) {
  const std::size_t dot = name.rfind('.');
  return lower(dot == std::string::npos ? name : name.substr(0, dot));
}

}  // namespace

std::optional<ChartEx> parse_chart_ex(const std::string& json) {
  const std::optional<Json> root = Json::parse(json);
  if (!root) return std::nullopt;
  ChartEx c;
  const auto list = [&](const char* key, auto* out, int n) {
    if (const Json* a = root->find(key)) {
      for (int i = 0; i < n && i < static_cast<int>(a->items().size()); ++i) {
        out[i] = static_cast<std::remove_reference_t<decltype(out[0])>>(a->items()[static_cast<std::size_t>(i)].number());
      }
    }
  };
  list("bpm", c.bpm, 10);
  list("start", c.start, 10);
  list("change", c.change, 10);
  if (const Json* v = root->find("rows_per_beat")) c.rows_per_beat = static_cast<int>(v->number(2));
  if (c.rows_per_beat <= 0) return std::nullopt;
  c.cells.assign(kRows, std::string(14, '0'));
  c.holds.assign(kRows, {});
  const Json* format = root->find("format");
  const Json* steps = root->find("steps");
  if (format != nullptr && format->number() == 5) {
    // Per row and column (bit 9 - c): a tap is '9'; under a held note the cell is 3
    // and the arrow '0'; a start makes it 1 (and '0'), an end 2. Its rows end the song.
    const Json* rows = root->find("rows");
    const int count = rows != nullptr ? static_cast<int>(rows->number()) : 0;
    std::vector<std::array<unsigned, 3>> bits(static_cast<std::size_t>(std::max(count, 0)));
    if (steps != nullptr) {
      for (const Json& s : steps->items()) {
        const Json* row = s.find("row");
        if (row == nullptr) continue;
        const int r = static_cast<int>(row->number());
        if (r < 0 || r >= count) continue;
        const auto get = [&](const char* k) {
          const Json* v = s.find(k);
          return v != nullptr ? static_cast<unsigned>(v->number()) : 0u;
        };
        bits[static_cast<std::size_t>(r)] = {get("a"), get("b"), get("c")};
      }
    }
    bool holding[10] = {};
    for (int r = 0; r < count && r < kRows; ++r) {
      const auto& b = bits[static_cast<std::size_t>(r)];
      for (int col = 0; col < 10; ++col) {
        const unsigned bit = 1u << (9 - col);
        char& ch = c.cells[static_cast<std::size_t>(r)][static_cast<std::size_t>(col)];
        std::uint8_t& cell = c.holds[static_cast<std::size_t>(r)][static_cast<std::size_t>(col)];
        if ((b[0] & bit) != 0) ch = '9';
        if (holding[col]) {
          cell = 3;
          ch = '0';
        } else {
          cell = 0;
        }
        if ((b[1] & bit) != 0) {
          cell = 1;
          holding[col] = true;
          ch = '0';
        }
        if ((b[2] & bit) != 0) {
          cell = 2;
          holding[col] = false;
        }
      }
    }
    c.end_row = count;
  } else if (steps != nullptr) {
    // The older format: marked cells are '1', then the arrows (0 to 9) become '9';
    // the song ends 4 rows after the last record.
    for (const Json& s : steps->items()) {
      const Json* row = s.find("row");
      const Json* cells = s.find("cells");
      if (row == nullptr || cells == nullptr) continue;
      const int r = static_cast<int>(row->number());
      if (r < 0 || r >= kRows) continue;
      const std::string& line = cells->string();
      bool any = false;
      for (std::size_t k = 0; k < line.size() && k < 13; ++k) {
        if (line[k] == '1') {
          c.cells[static_cast<std::size_t>(r)][k] = k < 10 ? '9' : '1';
          any = true;
        }
      }
      if (any) c.end_row = r + 4;
    }
  }
  // A change time not after the one before it never comes (9999999).
  for (int k = 1; k < 10; ++k) {
    if (c.change[k - 1] >= c.change[k]) c.change[k] = 9999999;
  }
  return c;
}

bool Machine::run(const std::string& chart, const std::string& flag, const std::string& bga) {
  // "run <chart> <flag> <bga>".
  state_ = kStateChoice;
  phase_count_ = 0;
  segment_ = 0;
  clock_ = clock_max_ = 0;
  game_begun_ = false;
  last_scored_[0] = last_scored_[1] = 0;
  last_row_ = 0;
  scored_ = 0;
  item_[0] = item_[1] = 0;
  game_frames_ = 0;
  host_.stop_track();
  for (int& h : hit_) h = 0;
  const std::optional<std::string> json = host_.read_text("charts/" + stem(chart));
  std::optional<ChartEx> parsed = json ? parse_chart_ex(*json) : std::nullopt;
  if (!parsed) return false;  // "%-12s - file not found"
  chart_ = std::move(*parsed);
  chart_name_ = stem(chart);
  // -D and -S (stricmp, so -d too) keep the selection's players; the rest set them.
  const std::string f = lower(flag);
  if (f != "-d" && f != "-s") {
    if (flag == "-s1") players_ = 0x531;
    else if (flag == "-s2") players_ = 0x532;
    else if (flag == "-demo") players_ = 0x100533;
    else if (flag == "-demo2") players_ = 0x100281;
    else players_ = 0x533;
  }
  // Code 1: the song's own bpm for the other version, from the first segment's
  // start; the BGA keeps the chart's bpm. Without one, code 1 is off.
  if (other_version_) {
    const float other = song_ >= 0 && song_ < 80 ? kOtherBpm[song_] : 0.0f;
    if (other != 0.0f) {
      bga_bpm_ = chart_.bpm[0];
      const auto scaled = static_cast<double>(static_cast<long long>(static_cast<double>(chart_.start[0]) * chart_.bpm[0]));
      chart_.start[0] = static_cast<int>(scaled / other);
      chart_.bpm[0] = other;
    } else {
      other_version_ = false;
    }
  }
  load_bga(screen_, stem(bga));
  bga_color(1, 1);
  skin_ = arrow_skin_ != 0 ? sheet("arrow", "arrow" + std::to_string(arrow_skin_) + ".sp2") : ExtraSheet{};
  apply_modifiers();
  if ((players_ & 0x40) == 0 || stage_ == 0) p_[0] = p_[1] = PlayerEx{};
  if ((players_ & 0x280) != 0) {
    p_[1].life = 0;
    p_[0].life = 500;
  } else {
    if ((players_ & 1) != 0) p_[0].life = 500;
    if ((players_ & 2) != 0) p_[1].life = 500;
  }
  // LEVEL: the gain of life, its bounds and the loss of a MISS.
  gain_loss_ = -700;
  if (config_.level == 0) {
    gain_max_ = 1000, gain_min_ = 200, p_[0].gain = p_[1].gain = 500;
  } else if (config_.level == 2) {
    gain_max_ = 800, gain_min_ = 0, p_[0].gain = p_[1].gain = 100;
  } else {
    gain_max_ = 900, gain_min_ = 100, p_[0].gain = p_[1].gain = 300;
  }
  // The windows from the first bpm, as Perfect Collection: (b 8 / 120) / 2, (b 16 / 120 + 4)
  // / 2, (b 24 / 120 + 6) / 2, truncated (a 4th, (b 32 / 120 + 8) / 2, is never read).
  const double b = chart_.bpm[0];
  constexpr double kOver120 = static_cast<double>(0.008333333f);
  window_perfect_ = static_cast<int>(b * 8.0 * kOver120 * 0.5);
  window_great_ = static_cast<int>((b * 16.0 * kOver120 + 4.0) * 0.5);
  window_good_ = static_cast<int>((b * 24.0 * kOver120 + 6.0) * 0.5);
  // The music starts with the game's first frame (here the game only opens the file).
  since_reset_ = 0;
  bga_frames_ = 0;
  game_phase_ = 0;
  state_ = 2;
  return true;
}

void Machine::shuffle_rows(int base, int first, int count) {
  // In each row, the arrows still to step move to columns drawn at random.
  for (int row = first; row < first + count && row < kRows; ++row) {
    if (row < 0) continue;
    std::string& line = chart_.cells[static_cast<std::size_t>(row)];
    int n = 0;
    for (int col = base; col < base + 5; ++col) {
      if (line[static_cast<std::size_t>(col)] == '9') {
        ++n;
        line[static_cast<std::size_t>(col)] = '0';
      }
    }
    for (int placed = 0; placed < n;) {
      const int col = random_.next() / 3 % 5 + base;
      if (line[static_cast<std::size_t>(col)] == '0') {
        line[static_cast<std::size_t>(col)] = '9';
        ++placed;
      }
    }
  }
}

void Machine::apply_modifiers() {
  // On the arrows only; the held notes stay where the chart has them.
  auto& cells = chart_.cells;
  const auto mirror = [&](int base) {  // 0 <-> 3, 1 <-> 4.
    for (std::string& line : cells) {
      const std::string old = line.substr(static_cast<std::size_t>(base), 5);
      line[static_cast<std::size_t>(base + 0)] = old[3];
      line[static_cast<std::size_t>(base + 1)] = old[4];
      line[static_cast<std::size_t>(base + 3)] = old[0];
      line[static_cast<std::size_t>(base + 4)] = old[1];
    }
  };
  if ((players_ & 0x280) != 0) {
    // DOUBLE: one set of modifiers, the joined player's.
    if ((players_ & 1) != 0) mods_[1] = mods_[0];
    else mods_[0] = mods_[1];
    if ((mods_[0] & 0x40) != 0) {
      shuffle_rows(0, 0, kRows);
      shuffle_rows(5, 0, kRows);
    }
    if ((mods_[0] & 0x20) != 0) {
      // The ten columns turned around.
      constexpr int kFrom[10] = {8, 9, 7, 5, 6, 3, 4, 2, 0, 1};
      for (std::string& line : cells) {
        const std::string old = line.substr(0, 10);
        for (int c = 0; c < 10; ++c) line[static_cast<std::size_t>(c)] = old[static_cast<std::size_t>(kFrom[c])];
      }
    }
    if ((players_ & 0x4000) != 0) {
      // Every arrow also on its mirror column.
      constexpr int kPair[10] = {8, 9, 7, 5, 6, 3, 4, 2, 0, 1};
      for (std::string& line : cells) {
        for (int c = 0; c < 10; ++c) {
          if (line[static_cast<std::size_t>(c)] == '9') line[static_cast<std::size_t>(kPair[c])] = '9';
        }
      }
    }
  } else {
    const auto copy_p1 = [&]() {
      for (std::string& line : cells) {
        for (int c = 0; c < 5; ++c) line[static_cast<std::size_t>(c + 5)] = line[static_cast<std::size_t>(c)];
      }
    };
    if ((players_ & 3) != 3) copy_p1();
    if ((players_ & 0x1000) != 0) copy_p1();
    if ((mods_[0] & 0x40) != 0) shuffle_rows(0, 0, kRows);
    if ((mods_[1] & 0x40) != 0) shuffle_rows(5, 0, kRows);
    if ((mods_[0] & 0x20) != 0) mirror(0);
    if ((mods_[1] & 0x20) != 0) mirror(5);
  }
  // The rows with any arrow (P1, P2, all ten), for EVENT's rating.
  arrow_rows_[0] = arrow_rows_[1] = arrow_rows_[2] = 0;
  for (const std::string& line : cells) {
    const auto any = [&](int from, int n) {
      for (int k = from; k < from + n; ++k) {
        if (line[static_cast<std::size_t>(k)] != '0') return true;
      }
      return false;
    };
    if (any(0, 5)) ++arrow_rows_[0];
    if (any(5, 5)) ++arrow_rows_[1];
    if (any(0, 10)) ++arrow_rows_[2];
  }
}

char Machine::row_state(int row, int first, int count) const {
  char worst = '0';
  if (row < 0 || row >= kRows) return worst;
  const std::string& line = chart_.cells[static_cast<std::size_t>(row)];
  for (int k = first; k < first + count; ++k) {
    if (line[static_cast<std::size_t>(k)] > worst) worst = line[static_cast<std::size_t>(k)];
  }
  return worst;
}

void Machine::judge(std::uint32_t pressed) {
  // From the timer at 120 Hz.
  const ChartEx& c = chart_;
  const bool demo = (players_ & 0x100000) != 0;
  const bool doubles = (players_ & 0x280) != 0;
  std::uint32_t held = held_;
  // The segment by the clock in 1/100 s, unless the chart has no changes.
  if (c.change[0] != 0) {
    const auto t100 = static_cast<int>(static_cast<unsigned>(clock_ * 100) / 240u);
    int seg = 9;
    for (int k = 0; k < 9; ++k) {
      if (t100 < c.change[k]) {
        seg = k;
        break;
      }
    }
    segment_ = seg;
  }
  // (clock - start x 240 / 100) x bpm x (1/240), chopped, in the x87's precision.
  const double since = static_cast<double>(clock_ - c.start[segment_] * 240 / 100);
  int p = static_cast<int>(since * static_cast<double>(c.bpm[segment_]) * static_cast<double>(0.004166666883975267f));
  if (!demo) p -= 13;
  int row = p * c.rows_per_beat / 60 + 1;
  if (row < 0 || row >= 0x800) row = 0;
  if (row < last_row_) row = last_row_;
  row_ = row;
  int target[2] = {row, row};
  if (c.rows_per_beat > 2) {
    if (doubles) {
      if (row_state(row, 0, 10) < '9') target[0] = row + 1;
    } else {
      if (row_state(row, 0, 5) < '9') target[0] = row + 1;
      if (row_state(row, 5, 5) < '9') target[1] = row + 1;
      for (int k = 0; k < 2; ++k) {
        if (target[k] < last_scored_[k]) target[k] = last_scored_[k];
      }
    }
  }
  char verdict[2];
  for (int k = 0; k < 2; ++k) {
    p_[k].target = target[k];
    offset_ = target[k] * 60 / c.rows_per_beat - beat60_;
    const int d = std::abs(offset_);
    verdict[k] = d <= window_perfect_ ? '5' : d <= window_great_ ? '6' : d <= window_good_ ? '7' : '8';
  }
  // AUTO PLAY (port): the arrows and held notes of each joined pad, on their rows.
  if (auto_play_ && !demo) {
    pressed = 0;
    for (int pad = 0; pad < 2; ++pad) {
      const int k = doubles ? 0 : pad;
      const bool plays = doubles ? (players_ & 3) != 0 : (players_ & (1u << pad)) != 0;
      const int r = target[k];
      if (!plays || r >= kRows) continue;
      for (int col = 0; col < 5; ++col) {
        const std::size_t cc = static_cast<std::size_t>(pad * 5 + col);
        const std::uint32_t bit = kColumnBits[col] << (pad * input::kPlayer2Shift);
        if (c.holds[static_cast<std::size_t>(r)][cc] > 1) held |= bit;
        if (last_scored_[k] >= r || beat60_ < r * 60 / c.rows_per_beat) continue;
        if (c.cells[static_cast<std::size_t>(r)][cc] == '9' || c.holds[static_cast<std::size_t>(r)][cc] == 1) pressed |= bit;
        // Port: the pads and the held notes are drawn as stepped; a held note stays held
        // until its end goes past the receptor (see draw_arrows).
        if ((pressed & bit) != 0 && c.holds[static_cast<std::size_t>(r)][cc] == 1) auto_held_ |= bit;
      }
    }
    auto_pressed_ |= pressed;
    auto_held_ |= held & ~held_;
  }
  // The steps of a pad on a row: taps still '9' that are pressed, the start of a held
  // note pressed (whatever its arrow), and its body and end: '5' while held, else '9'.
  const auto step = [&](int pad, int r, char v) {
    if (r < 0 || r >= kRows) return;
    std::string& line = chart_.cells[static_cast<std::size_t>(r)];
    const auto& hold = chart_.holds[static_cast<std::size_t>(r)];
    const int shift = pad * input::kPlayer2Shift;
    for (int col = 0; col < 5; ++col) {
      const std::size_t cc = static_cast<std::size_t>(pad * 5 + col);
      if ((pressed & kColumnBits[col] << shift) != 0 && line[cc] == '9') line[cc] = v;
    }
    for (int col = 0; col < 5; ++col) {
      const std::size_t cc = static_cast<std::size_t>(pad * 5 + col);
      if ((pressed & kColumnBits[col] << shift) != 0 && hold[cc] == 1) line[cc] = v;
    }
    for (int col = 0; col < 5; ++col) {
      const std::size_t cc = static_cast<std::size_t>(pad * 5 + col);
      if (hold[cc] > 1) line[cc] = (held & kColumnBits[col] << shift) != 0 ? '5' : '9';
    }
  };
  const auto random_verdict = [&]() {
    const int r = random_.next() % 10;
    return r < 7 ? '5' : r < 9 ? '6' : '7';
  };
  if (!demo && last_scored_[0] < target[0] && (doubles || (players_ & 1) != 0)) step(0, target[0], verdict[0]);
  if (doubles) {
    if (!demo && last_scored_[0] < target[0]) step(1, target[0], verdict[0]);
    if (last_scored_[0] < target[0]) {
      const char s = row_state(target[0], 0, 10);
      if (s > '4' && s < '9') {
        score(0, s);
        scored_ |= 1;
        last_scored_[0] = target[0];
      }
    }
    if (row != last_row_ && row >= 1) {
      if ((scored_ & 1) == 0) {
        const char s = row_state(row - 1, 0, 10);
        if (!demo && s != '0') score(0, '9');
        if (demo && s == '9') score(0, random_verdict());
      }
      if (last_scored_[0] < row) scored_ &= ~1;
      last_row_ = row;
      if (p_[0].effect_timer > 0) --p_[0].effect_timer;
      if (p_[1].effect_timer > 0) --p_[1].effect_timer;
    }
  } else {
    if (!demo && last_scored_[1] < target[1] && (players_ & 2) != 0) step(1, target[1], verdict[1]);
    for (int k = 0; k < 2; ++k) {
      if (last_scored_[k] >= target[k]) continue;
      const char s = row_state(target[k], k * 5, 5);
      if (s > '4' && s < '9') {
        score(k, s);
        scored_ |= 1 << k;
        last_scored_[k] = target[k];
      }
    }
    if (row != last_row_ && row >= 1) {
      for (int k = 0; k < 2; ++k) {
        if ((scored_ & (1 << k)) != 0) continue;
        const char s = row_state(row - 1, k * 5, 5);
        if (!demo && s != '0') score(k, '9');
        if (demo && s == '9') score(k, random_verdict());
      }
      for (int k = 0; k < 2; ++k) {
        if (last_scored_[k] < row) scored_ &= ~(1 << k);
      }
      last_row_ = row;
      if (p_[0].effect_timer > 0) --p_[0].effect_timer;
      if (p_[1].effect_timer > 0) --p_[1].effect_timer;
    }
  }
  // In BATTLE a speed whose time is over goes (elsewhere it stays until the next draw).
  if ((players_ & 0x40) != 0) {
    if (p_[0].effect_timer == 0) item_[0] = 0;
    if (p_[1].effect_timer == 0) item_[1] = 0;
  }
}

void Machine::score(int player, char judgment) {
  // As Perfect Collection's, but a GOOD keeps the combo, and BATTLE gives no items
  // (its 'A' flags start at 1 and nothing clears them).
  PlayerEx& p = p_[player];
  const bool battle = (players_ & 0x40) != 0;
  const bool doubles = (players_ & 0x280) != 0;
  const int fpb = chart_.rows_per_beat;
  if ((mods_[player] & 0x200) != 0 && p.effect_timer == 0) {
    // RANDOM speed: 2 or 4 (or the same) for 4 to 7 beats; in DOUBLE P1's draw is both.
    const bool both = player == 0 && doubles;
    const int r = random_.next();
    if (r % 3 == 0) {
      item_[player] = 2;
      if (both) item_[1] = 2;
    } else if (r % 3 == 1) {
      item_[player] = 4;
      if (both) item_[1] = 4;
    }
    p.effect_timer = fpb * 4 * (random_.next() % 4 + 4);
    if (both) p_[1].effect_timer = p.effect_timer;
  }
  switch (judgment) {
    case '5':
      ++p.combo, ++p.counts[0], p.miss_combo = 0, p.score += 1000;
      p.life += p.gain * 12 / 1000;
      p.gain += 20;
      if (p.combo > 3) p.score += 1000;
      break;
    case '6':
      ++p.counts[1], ++p.combo, p.score += 500, p.miss_combo = 0;
      p.life += p.gain * 10 / 1000;
      p.gain += 16;
      if (p.combo > 3) p.score += 1000;
      break;
    case '7': p.miss_combo = 0, ++p.counts[2], ++flawed_; break;
    case '8':
      p.combo = 0, p.miss_combo = 0, ++p.counts[3], ++flawed_;
      p.life -= 50;
      p.gain += gain_loss_ / 2;
      break;
    case '9':
      ++p.counts[4], p.combo = 0, ++p.miss_combo, ++flawed_;
      p.life += p.life * -500 / 2000 - 20;
      p.gain += gain_loss_;
      break;
    default: break;
  }
  if (judgment > '4' && judgment < ':') {
    p.judge = judgment;
    p.judge_timer = 0x19;
    if (judgment != '9') last_offset_ = offset_;
  }
  if (judgment == '5' || judgment == '6') {
    // The row's arrows are gone and their columns flash. The demo clears the row just passed.
    const bool demo = (players_ & 0x100000) != 0;
    const int row = demo ? last_row_ : (doubles ? p_[0].target : p.target);
    if (row >= 0 && row < kRows) {
      std::string& line = chart_.cells[static_cast<std::size_t>(row)];
      const int first = doubles ? 0 : player * 5;
      for (int col = first; col < first + (doubles ? 10 : 5); ++col) {
        if (line[static_cast<std::size_t>(col)] != '0') {
          line[static_cast<std::size_t>(col)] = '1';
          hit_[col] = 0;
        }
      }
    }
  }
  if (p.gain < gain_min_) {
    p.gain = gain_min_;
  } else if (p.gain > gain_max_) {
    p.gain = gain_max_;
  }
  if (p.life > 1000) {
    p.life = 1000;
  } else if (config_.stage_break == 0 || stage_ < config_.stage_break - 1) {
    // STAGE BREAK: before its stage the life stops at 190.
    if (p.life < 0xbe) p.life = 0xbe;
  } else if (p.life < 0) {
    p.life = 0;
  }
  if (p.max_combo < p.combo) p.max_combo = p.combo;
  const int total = p.counts[0] + p.counts[1] + p.counts[2] + p.counts[3] + p.counts[4];
  // The rating, in the x87's order and precision (exact here in double), stored as a float.
  const auto n = [&](int i) { return static_cast<double>(p.counts[i]); };
  const auto f = [](float v) { return static_cast<double>(v); };
  if (total == 0) {
    p.ratio = 0;
  } else if (config_.game_mode == 1) {
    // EVENT: over the rows with arrows of the whole chart, without the combo.
    const int rows = doubles ? arrow_rows_[2] : arrow_rows_[player & 1];
    if (rows > 0) {
      p.ratio = static_cast<float>((n(1) * f(0.9f) + n(0) + n(2) * f(0.6f) + n(3) * -0.5 + n(4) * -1.0) / rows);
    }
    if (p.ratio < 0) p.ratio = 0;
    p.score = static_cast<int>(static_cast<double>(p.ratio) * 500.0);
  } else {
    double sum = n(1) * f(0.9f) + n(0) + n(2) * f(0.6f);
    // BATTLE: a BAD adds 0.1 and a MISS nothing.
    sum = battle ? sum + n(3) * f(0.1f) : sum + n(3) * -0.5 + n(4) * -1.0;
    sum += static_cast<double>(p.max_combo) * f(0.03f);
    p.ratio = static_cast<float>(sum / total);
    if (p.ratio < 0) p.ratio = 0;
  }
}

void Machine::game_reset_song() {
  // What every way out of the song does: the music off, the clocks cleared, the lamps (left
  // out) and the BGA freed.
  host_.stop_track();
  clock_ = clock_max_ = 0;
  game_begun_ = false;
  unload_bga();
}

void Machine::game_over_reset() {
  players_ = 0;
  mods_[0] = mods_[1] = 0;
  stage_ = 0;
  state_ = kStateChoice;
  phase_count_ = 0;
}

void Machine::draw_grid(Gl2D& gl, const ExtraSheet& s) {
  // fail, clear and gameover.sp2: nine tiles of 256x... in three rows.
  gl.color(1, 1, 1, 1);
  sheet_at(gl, s, 0, 128, 424);
  sheet_at(gl, s, 1, 384, 424);
  sheet_at(gl, s, 2, 576, 424);
  sheet_at(gl, s, 6, 128, 240);
  sheet_at(gl, s, 7, 384, 240);
  sheet_at(gl, s, 8, 576, 240);
  sheet_at(gl, s, 3, 128, 56);
  sheet_at(gl, s, 4, 384, 56);
  sheet_at(gl, s, 5, 576, 56);
}

void Machine::game_play(Gl2D& gl) {
  // From the timer: TEST goes to phase 5 and CLEAR to 6 (CLEAR wins).
  if ((pressed_ & input::kTest) != 0) game_phase_ = 5;
  if ((pressed_ & input::kClear) != 0) game_phase_ = 6;
  switch (game_phase_) {
    case 0: game_step(gl); return;
    case 1:
    case 2: {
      // FAILED or CLEARED: 41 frames of fail.sp2 or clear.sp2. The song's BGA is freed and
      // fail.dat or clear.dat read from the CD first, with the screen black; after CLEARED the
      // results read grade.dat with it still on screen. Reading takes no time here, so the
      // port shows black for 1.75 seconds and keeps CLEARED for 3.5, as footage of the
      // machine shows (1.5 to 2, and 3 to 4). Estimates of the original's loading.
      if (phase_count_ == 0) ending_ = sheet(game_phase_ == 1 ? "fail" : "clear", game_phase_ == 1 ? "fail.sp2" : "clear.sp2");
      ++phase_count_;
      if (phase_count_ <= kSongEndBlackFrames) return;
      draw_grid(gl, ending_);
      if (phase_count_ > kSongEndBlackFrames + (game_phase_ == 2 ? kClearedFrames : 0x28)) {
        phase_count_ = 0;
        ending_ = ExtraSheet{};
        if (game_phase_ == 1) {
          game_phase_ = 3;
        } else {
          state_ = 4;
        }
      }
      return;
    }
    case 3:
      // GAME OVER. In NORMAL with no GOOD, BAD or MISS since the last game over, none: back
      // to the attract loop at once (a pad that did not join misses all its arrows, so only
      // two players can pass the test; kept on purpose). EVENT leaves at once too.
      if (phase_count_ == 0) gameover_ = sheet("gameover", "gameover.sp2");
      if (flawed_ == 0 && config_.game_mode == 0) {
        gameover_ = ExtraSheet{};
        game_over_reset();
        return;
      }
      if (phase_count_ > 0x78 || config_.game_mode != 0) {
        flawed_ = 0;
        gameover_ = ExtraSheet{};
        game_over_reset();
        return;
      }
      ++phase_count_;
      draw_grid(gl, gameover_);
      return;
    case 4: {
      // HEY MAN (life gone or 51 misses): the two halves of heyman.sp2 close in for 240
      // frames, then GAME OVER.
      if (phase_count_ == 0) heyman_ = sheet("heyman", "heyman.sp2");
      ++phase_count_;
      int y = -120;
      if (phase_count_ >= 0x19) {
        y = 120;
      } else {
        for (int k = 0; k < phase_count_ * 4; k += 4) y += k;
      }
      if (y > 120) y = 120;
      sheet_at(gl, heyman_, 0, 128, 480 - y);
      sheet_at(gl, heyman_, 1, 384, 480 - y);
      sheet_at(gl, heyman_, 4, 576, 480 - y);
      sheet_at(gl, heyman_, 2, 128, y);
      sheet_at(gl, heyman_, 3, 384, y);
      sheet_at(gl, heyman_, 5, 576, y);
      if (phase_count_ > 0xf0) {
        heyman_ = ExtraSheet{};
        game_phase_ = 3;
        phase_count_ = 0;
      }
      return;
    }
    case 5:
      state_ = kStateChoice;
      game_reset_song();
      state_ = kStateServiceEnter;
      return;
    case 6:
      state_ = kStateChoice;
      game_reset_song();
      return;
    case 7:
      // Port: BATTLE goes from the song to the results, which read grade.dat from the CD
      // after the song's BGA is freed; the port shows black for as long as after any other
      // song (see phases 1 and 2), an estimate of that loading.
      if (++phase_count_ > kSongEndBlackFrames) {
        phase_count_ = 0;
        game_phase_ = 0;
        state_ = 4;
      }
      return;
    default: return;
  }
}

void Machine::game_step(Gl2D& gl) {
  // The game, phase 0.
  const bool demo = (players_ & 0x100000) != 0;
  const bool battle = (players_ & 0x40) != 0;
  gl.color(1, 1, 1, 1);
  ++game_frames_;
  if (!game_begun_) {
    // The first frame starts the music (the demo's only with DEMO SOUND) and the clock.
    host_.stop_track();
    if (!demo || config_.demo_sound != 0) play_music(song_);
    game_begun_ = true;
    clock_ = clock_max_ = 0;
    since_reset_ = 0;
    song_clock_running_ = false;
    pending_pressed_ = 0;
    auto_held_ = 0;
  }
  auto_pressed_ = 0;
  // The clock and the judgment: the 3rd's port's FixedClock when timed, 4 ticks a frame
  // otherwise; the pads are judged at 120 Hz.
  if (timed_) {
    if (!song_clock_running_) {
      song_clock_.start(now_ms_, has_music_ ? song_ms_ : 0.0);
      song_clock_running_ = true;
    } else if (has_music_) {
      song_clock_.resync(now_ms_, song_ms_);
    }
    const int due = song_clock_.advance(now_ms_, has_music_ ? FixedClock::kNoCatchUpLimit : FixedClock::kMaxCatchUp);
    if (pressed_ != 0) {
      if (pending_pressed_ == 0) pending_tick_ = song_clock_.tick_at(input_ms_);
      pending_pressed_ |= pressed_;
    }
    const std::int64_t first = song_clock_.ticks() - due + 1;
    for (std::int64_t tick = first; tick <= song_clock_.ticks(); ++tick) {
      clock_ = static_cast<int>(tick);
      if (tick % 2 != 0) continue;
      const bool give = pending_pressed_ != 0 && tick >= pending_tick_;
      judge(give ? pending_pressed_ : 0);
      if (give) pending_pressed_ = 0;
    }
  } else {
    for (int half = 0; half < 2; ++half) {
      clock_ += 2;
      judge(half == 0 ? pressed_ : 0);
    }
  }
  // The program's own test, F12 on a PC keyboard (both records perfect and the song
  // ends), is left out like the rest of that keyboard's keys: the cabinet has none.
  if (demo && (coins_or_free() != 0 || clock_ >= 0x20d0)) {
    // The demo ends with a coin or after 0x20d0 ticks.
    mods_[0] = mods_[1] = 0;
    state_ = kStateChoice;
    game_reset_song();
    return;
  }
  if ((players_ & 0x280) != 0) {
    p_[1].miss_combo = p_[0].miss_combo;
    p_[1].score = p_[0].score;
    p_[1].life = p_[0].life;
  }
  const bool dead = p_[0].life < 1 && p_[1].life < 1;
  const bool missed = p_[0].miss_combo > 0x32 && p_[1].miss_combo > 0x32;
  if ((dead || missed) && !battle) {
    host_.stop_track();
    host_.play_sound(7, 7, false);
    game_phase_ = 4;
    phase_count_ = 0;
    since_reset_ = 0;
    game_reset_song();
    return;
  }
  // The song ends once the row passed is beyond the chart's last.
  // Checked against footage of the machine: Monkey Magic's ends about 0.2 s after the
  // flying monkey of its BGA leaves the screen, as here.
  if (chart_.end_row < last_row_) {
    if (battle) {
      // Straight to the results, with no CLEARED or FAILED (the port waits first, phase 7).
      game_phase_ = 7;
    } else if (!demo) {
      if (config_.game_mode != 0) {
        state_ = 4;
      } else {
        game_phase_ = p_[0].ratio >= 0.6f || p_[1].ratio >= 0.6f ? 2 : 1;
      }
    }
    // The demo that reaches its end starts over (its time runs out first).
    phase_count_ = 0;
    since_reset_ = 0;
    game_reset_song();
    return;
  }
  // The clock never goes back.
  if (clock_ < clock_max_) clock_ = clock_max_;
  else clock_max_ = clock_;
  if (clock_ < 0) clock_ = 0;
  int bga_frame = clock_ / 4;
  const ChartEx& c = chart_;
  position_ = static_cast<int>(static_cast<double>(clock_ - c.start[segment_] * 240 / 100) * static_cast<double>(c.bpm[segment_]));
  beat60_ = position_ / 0xf0;
  flash_ = ((beat60_ + 6000) % 0x3c) / 0x2d;
  if (flash_ < 0) flash_ = 0;
  phase_count_ = ++bga_frames_;
  // Code 1: the BGA keeps the chart's own tempo.
  if (other_version_ && bga_bpm_ != 0.0f) {
    bga_frame = static_cast<int>(static_cast<double>(bga_frame) * c.bpm[segment_] / bga_bpm_);
  }
  const bool flash = battle && ((p_[0].judge == 'A' && p_[0].judge_timer > 10) || (p_[1].judge == 'A' && p_[1].judge_timer > 10));
  if (flash) {
    // An item's flash (never in EXTRA: its 'A' is never shown).
    gl.color(1, (game_frames_ / 3) % 2 != 0 ? 0.0f : 1.0f, 0, 1);
    gl.fill(white_.id, 0, 0, 640, 480);
  } else {
    draw_bga(gl, screen_, bga_frame);
  }
  // The receptors' counters: pressed 0, held or under 16 counting up, else -1; the scale's
  // the same until 8 when not held.
  const std::uint32_t raw_pressed = pressed_ | auto_pressed_, raw_held = held_ | auto_held_;
  for (int k = 0; k < 10; ++k) {
    const std::uint32_t bit = kColumnBits[k % 5] << (k / 5 * input::kPlayer2Shift);
    if ((raw_pressed & bit) != 0) receptor_[k] = 0;
  }
  for (int k = 0; k < 10; ++k) {
    const std::uint32_t bit = kColumnBits[k % 5] << (k / 5 * input::kPlayer2Shift);
    int& n = receptor_[k];
    if ((raw_held & bit) != 0 || (n >= 0 && n < 0x10)) ++n;
    else n = -1;
  }
  for (int k = 0; k < 10; ++k) {
    const std::uint32_t bit = kColumnBits[k % 5] << (k / 5 * input::kPlayer2Shift);
    receptor_scale_[k] = (raw_held & bit) == 0 && receptor_[k] >= 8 ? -1 : receptor_[k];
  }
  const auto field = [&](float x, int base, int pad, bool arrows) {
    gl.push();
    gl.translate(x, 378);
    draw_receptors(gl, base);
    draw_step_flash(gl, base);
    gl.pop();
    if (arrows) {
      gl.push();
      gl.translate(x, 378);
      draw_arrows(gl, base, pad);
      gl.pop();
    }
    gl.push();
    gl.translate(x, 378);
    draw_hit_flash(gl, base);
    gl.pop();
  };
  if ((players_ & 0x280) != 0) {
    field(66, 0, 0, (mods_[0] & 0x80) == 0);
    field(311, 5, 1, (mods_[0] & 0x80) == 0);
    draw_judgment(gl, 2);
  } else {
    if ((players_ & 1) != 0) field(28, 0, 0, (mods_[0] & 0x80) == 0);
    if ((players_ & 2) != 0) field(348, 5, 1, (mods_[1] & 0x80) == 0);
    if ((players_ & 1) != 0) draw_judgment(gl, 0);
    if ((players_ & 2) != 0) draw_judgment(gl, 1);
  }
  if (!battle && !demo) {
    gl.color(1, 1, 1, 1);
    for (int k = 0; k < 2; ++k) {
      if ((players_ & (1u << k)) == 0) continue;
      gl.push();
      gl.translate(k == 0 ? 176.0f : 573.0f, 16);
      draw_score(gl, p_[k].score);
      gl.pop();
      ui_.piece(gl, k == 0 ? 0xe : 0x230, 0x34, 0x28);
    }
  }
  for (int k = 0; k < 2; ++k) {
    if ((players_ & (1u << k)) != 0) draw_life(gl, k);
  }
  draw_icons(gl);
  draw_hud(gl);
  gl.color(1, 1, 1, 1);
}

void Machine::draw_receptors(Gl2D& gl, int base) {
  // DL, C, DR, UR, UL at (35 + x, 35), pressed ones shrink back by kReceptorScale.
  gl.color(1, 1, 1, 0.95f);
  for (const int col : {0, 2, 4, 3, 1}) {
    gl.push();
    gl.translate(static_cast<float>(35 + kColumn[col].x), 35);
    const int n = receptor_scale_[base + col];
    if (n >= 0) {
      const float s = n < 8 ? kReceptorScale[n] : 0.88f;
      gl.scale(s, s);
    }
    sheet_origin(gl, column_sheet(col), static_cast<std::size_t>(flash_));
    gl.pop();
  }
}

void Machine::draw_step_flash(Gl2D& gl, int base) {
  // A stepped panel flashes (pieces 16 to 23) for as long as it is held.
  gl.push();
  int x = 0;
  for (const int col : {0, 2, 4, 3, 1}) {
    gl.translate(static_cast<float>(kColumn[col].x - x), 0);
    x = kColumn[col].x;
    const int n = receptor_[base + col];
    if (n >= 0) sheet_origin(gl, column_sheet(col), static_cast<std::size_t>(n < 0x10 ? n / 2 + 0x10 : n / 3 % 8 + 0x10));
  }
  gl.pop();
}

void Machine::draw_hit_flash(Gl2D& gl, int base) {
  // A hit column's piece 5 swells and fades, with piece 8 turning over it. The
  // second, stronger fade follows the counter of DL for every column (original bug).
  gl.push();
  int x = 0;
  for (const int col : {0, 2, 4, 3, 1}) {
    gl.translate(static_cast<float>(kColumn[col].x - x), 0);
    x = kColumn[col].x;
    int& n = hit_[base + col];
    if (n >= 0x20) continue;
    float s = 1.0f;
    if (n < 12) s = static_cast<float>(n) * 0.015f + 1.0f;
    else if (n < 24) s = 1.12f - static_cast<float>(n - 12) * 0.015f;
    gl.color(1, 1, 1, static_cast<float>(32 - n) * 0.4f * 0.03125f + 0.6f);
    if (hit_[base] > 0x17) gl.color(1, 1, 1, std::min(1.0f, static_cast<float>(32 - n) * 0.7f * 0.125f));
    const int dx = col == 0 ? 0 : -5, dy = col == 0 ? 0 : -3;
    sheet_rotated(gl, column_sheet(col), 5, dx, dy, 0, s);
    gl.color(1, 1, 1, 0.8f);
    const int dx2 = col == 0 ? 0 : (col == 2 ? -2 : -5), dy2 = col == 0 || col == 2 ? 0 : -3;
    const int piece = static_cast<int>(s * 0.02f) + 8;
    sheet_rotated(gl, column_sheet(col), static_cast<std::size_t>(piece), dx2, dy2, static_cast<float>(-n) * 15.0f, 1.0f);
    ++n;
  }
  gl.pop();
}

void Machine::draw_column_arrow(Gl2D& gl, int column, int frame) {
  // The column's arrow in the skin of codes 12 to 19.
  // Skin 0 draws the column's own frame (a held note's head and end: piece 5); the rest
  // animate a piece of arrow<n>.sp2 with the clock, whatever the arrow.
  const int t = clock_;
  if (arrow_skin_ == 0) {
    sheet_origin(gl, column_sheet(column), static_cast<std::size_t>(frame == 0x63 ? 5 : frame));
    return;
  }
  const int a = (t >> 5), b6 = (t >> 6), d48 = t / 48;
  int piece = 0, x = 35;
  const ExtraSheet* s = &skin_;
  switch (arrow_skin_ * 8 + column) {
    // DL
    case 8: piece = a % 8 + 8; break;
    case 16: piece = kT980[a % 4] + 3; break;
    case 24: piece = 0; break;
    case 32: piece = kT980[a % 4] + 3; break;
    case 40: piece = a % 3 + 3; break;
    case 48: piece = kT9d0[d48 % 4] + 3, x = 33; break;
    case 56: piece = kT9b0[a % 8] + 5; break;
    case 64: piece = kT9d0[b6 % 4] + 3; break;
    // UL
    case 9: piece = a % 8; break;
    case 17: piece = kT980[a % 4]; break;
    case 25: piece = 1; break;
    case 33: piece = kT980[a % 4]; break;
    case 41: piece = a % 3; break;
    case 49: piece = kT9d0[d48 % 4], x = 33; break;
    case 57: piece = kT9b0[a % 8]; break;
    case 65: piece = kT9d0[b6 % 4]; break;
    // C (skin 1 draws arrow0.sp2's 12 to 15)
    case 10: piece = a % 4 + 12, s = &arrow0_; break;
    case 18: piece = a % 8 + 6; break;
    case 26: piece = 2; break;
    case 34: piece = kT980[a % 4] + 6; break;
    case 42: piece = a % 9 + 6; break;
    case 50: piece = kT9e0[d48 % 6] + 6; break;
    case 58: piece = kT9b0[a % 8] + 10; break;
    case 66: piece = b6 % 6 + 6; break;
    // UR
    case 11: piece = a % 8; break;
    case 19: piece = kT980[a % 4] + 14; break;
    case 27: piece = 3; break;
    case 35: piece = kT980[a % 4]; break;
    case 43: piece = a % 3; break;
    case 51: piece = kT9d0[d48 % 4], x = 37; break;
    case 59: piece = kT9b0[a % 8]; break;
    case 67: piece = kT9d0[b6 % 4]; break;
    // DR
    case 12: piece = a % 8 + 8; break;
    case 20: piece = kT980[a % 4] + 17; break;
    case 28: piece = 4; break;
    case 36: piece = kT980[a % 4] + 3; break;
    case 44: piece = a % 3 + 3; break;
    case 52: piece = kT9d0[d48 % 4] + 3, x = 37; break;
    case 60: piece = kT9b0[a % 8] + 5; break;
    case 68: piece = kT9d0[b6 % 4] + 3; break;
    default: return;
  }
  sheet_at(gl, *s, static_cast<std::size_t>(piece), x, 35);
}

void Machine::draw_arrows(Gl2D& gl, int base, int pad) {
  // Per column the held notes (strips of arrow0.sp2), then the arrows. A held column
  // hides its rows above `cut` and draws the body from the receptor down instead; once its
  // end reaches there the last three rows are cleared.
  const ChartEx& c = chart_;
  std::uint32_t bits = mods_[base == 0 ? 0 : 1];
  if ((bits & 0x200) != 0) bits |= item_[base == 0 ? 0 : 1];
  if ((players_ & 0x40) != 0) bits |= item_[base == 0 ? 1 : 0];
  const int speed = (bits & 8) != 0 ? 8 : (bits & 4) != 0 ? 4 : (bits & 2) != 0 ? 2 : 1;
  gl.color(1, 1, 1, 1);
  int frame = ((beat60_ + 24000) % 0x3c) / 10 + 2;
  if (frame < 0) frame = 0;
  const int rpb = c.rows_per_beat;
  int first = beat60_ * rpb / 0x3c - rpb * 2;
  if (first < 0) first = 0;
  const int last = first + rpb * 10;
  const int gap = 0x3c / rpb * speed;
  const std::uint32_t pad_held = (held_ | auto_held_) >> (pad * input::kPlayer2Shift);
  // The cut row and its height live on from column to column (the program never sets them
  // before the first held column; 0 here, unconfirmed).
  int cut_row = 0;
  cut_ = 0;
  const auto y_of = [&](int row) { return position_ * speed / 0xf0 - row * 0x3c / rpb * speed; };
  const auto fade = [&](int row, int y) {
    if ((bits & 0x10) != 0) {
      // VANISH.
      float a = 1.0f;
      if (static_cast<float>(y) > -90.0f) a = 0.0f;
      else if (static_cast<float>(y) > -330.0f) a = (static_cast<float>(y) + 90.0f) * -0.004166666883975267f;
      gl.color(1, 1, 1, a);
    } else if ((bits & 0x100) != 0) {
      // APPEAR.
      const auto fy = static_cast<float>(y);
      float a = 1.0f;
      if (fy > -30.0f) {
        a = 1.0f;
      } else if (fy > -120.0f) {
        a = (fy + 120.0f) * 0.011111111f;
      } else if (fy > -330.0f) {
        gl.color(1, 1, 1, 0);
        shuffle_rows(base, row, 1);
        return;
      } else if (fy > -420.0f) {
        a = (fy + 330.0f) * -0.011111111f;
      }
      gl.color(1, 1, 1, a);
    }
  };
  for (int col = 0; col < 5; ++col) {
    const ColumnDraw& d = kColumn[col];
    const std::size_t cc = static_cast<std::size_t>(base + col);
    const bool held = (pad_held & d.bit) != 0;
    gl.push();
    gl.translate(static_cast<float>(d.x), 0);
    for (int row = first; row < last && row < kRows; ++row) {
      const int y = y_of(row);
      if (held && y > d.cut) {
        cut_ = y;
        cut_row = row;
        continue;
      }
      fade(row, y);
      gl.translate(11, static_cast<float>(y));
      const std::uint8_t cell = c.holds[static_cast<std::size_t>(row)][cc];
      if (cell == 3) {
        const std::uint8_t next = row + 1 < kRows ? c.holds[static_cast<std::size_t>(row + 1)][cc] : 0;
        sheet_strip(gl, arrow0_, static_cast<std::size_t>(next == 2 ? d.end : d.body), d.top, d.top - gap);
      }
      if (cell == 1) sheet_strip(gl, arrow0_, static_cast<std::size_t>(d.start), d.top, d.top - gap);
      gl.translate(-11, static_cast<float>(-y));
    }
    if (held && cut_row >= 0 && cut_row < kRows) {
      const std::uint8_t cell = c.holds[static_cast<std::size_t>(cut_row)][cc];
      int& hit = hit_[pad * 5 + col];
      if (cell == 3 || cell == 1) {
        gl.translate(11, 0);
        sheet_strip(gl, arrow0_, static_cast<std::size_t>(d.body), cut_ - gap + d.top, 35);
        gl.translate(-11, 0);
        if (hit > 0x1e) hit = 0;
      }
      if (cell == 2) {
        // The end passed the receptor: its last three rows go (cells and arrows to 0).
        for (int r = cut_row - 2; r <= cut_row; ++r) {
          if (r < 0) continue;
          chart_.holds[static_cast<std::size_t>(r)][cc] = 0;
          chart_.cells[static_cast<std::size_t>(r)][cc] = '\0';
        }
        auto_held_ &= ~(d.bit << (pad * input::kPlayer2Shift));
        if (hit > 0x1e) hit = 0;
      }
    }
    for (int row = first; row < last && row < kRows; ++row) {
      const int y = y_of(row);
      fade(row, y);
      gl.translate(0, static_cast<float>(y));
      const std::uint8_t cell = c.holds[static_cast<std::size_t>(row)][cc];
      const auto ch = static_cast<unsigned char>(c.cells[static_cast<std::size_t>(row)][cc]);
      if (ch > '2' && cell == 0) draw_column_arrow(gl, col, frame);
      if (cut_ > y ? cell == 1 : (!held && cell == 1)) draw_column_arrow(gl, col, 0x63);
      if (cell == 2) draw_column_arrow(gl, col, 0x63);
      gl.translate(0, static_cast<float>(-y));
    }
    gl.pop();
  }
}

void Machine::draw_judgment(Gl2D& gl, int slot) {
  // As Perfect Collection's. Slot 2 is DOUBLE's, with P1's record.
  PlayerEx& p = p_[slot == 2 ? 0 : slot];
  if (p.judge_timer < 1) return;
  --p.judge_timer;
  gl.push();
  gl.translate(static_cast<float>(kJudgeX[slot]), 240);
  if (p.judge_timer > 10) {
    const float s = kJudgeScale[0x19 - p.judge_timer];
    gl.scale(s, s);
  }
  gl.color(1, 1, 1, 1);
  if (p.judge >= '5' && p.judge <= '9') sheet_origin(gl, columns_[0], static_cast<std::size_t>(24 + p.judge - '5'));
  if (p.judge == 'A') sheet_origin(gl, columns_[0], 44);
  gl.translate(0, -70);
  const auto number = [&](int value) {
    gl.translate(10, 0);
    for (int i = 0; i < 3; ++i) {
      const int digit = value % 10;
      const float u0 = static_cast<float>(digit % 8) * 0.125f, v0 = static_cast<float>(digit / 8) * 0.1875f + 0.375f;
      gl.tile(ui_.event.id, ui_.event.width, ui_.event.height, {0, 48, u0, v0}, {0, 0, u0, v0 + 0.1875f}, {32, 0, u0 + 0.125f, v0 + 0.1875f}, {32, 48, u0 + 0.125f, v0});
      value /= 10;
      gl.translate(-26, 0);
    }
  };
  if (p.combo >= 4) number(p.combo);
  if (p.miss_combo >= 4) {
    gl.color(1, 0.2f, 0.2f, 1);
    number(p.miss_combo);
  }
  gl.pop();
}

void Machine::draw_score(Gl2D& gl, int value) {
  // Seven digits of font.tga.
  for (int i = 0; i < 7; ++i) {
    const int digit = value % 10;
    const float u0 = static_cast<float>(digit % 8) * 0.125f, v0 = static_cast<float>(digit / 8) * 0.15234375f + 0.53125f;
    gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {0, 39, u0, v0}, {0, 0, u0, v0 + 0.15234375f}, {32, 0, u0 + 0.125f, v0 + 0.15234375f},
            {32, 39, u0 + 0.125f, v0});
    value /= 10;
    gl.translate(-24, 0);
  }
}

void Machine::draw_life(Gl2D& gl, int player) {
  // As Perfect Collection's (DOUBLE, 0x280, shows P1's life; BATTLE who leads).
  const PlayerEx& p = p_[player];
  gl.color(1, 1, 1, 1);
  gl.push();
  float part = static_cast<float>((players_ & 0x280) != 0 ? p_[0].life : p.life) * 0.001f;
  if ((players_ & 0x40) != 0) {
    part = ((p.ratio - p_[player ^ 1].ratio) + 0.25f) * 2.0f;
    if (part < 0) part = 0;
    if (part > 1) part = 1;
  }
  const float fill = part * 256.0f;
  const int n = static_cast<int>(fill) / 6 * 6;
  const int k = 0xfd - n;
  const float u = static_cast<float>(k) * 0.00390625f;
  gl.translate(player == 0 ? 32.0f : 352.0f, 445);
  sheet_origin(gl, columns_[0], 36);
  const bool warning = config_.stage_break != 0 && config_.stage_break - 1 <= stage_ && (players_ & 0x40) == 0 &&
                       p_[0].life < 0xb4 && p_[1].life < 0xb4 && (steady_hud_ || phase_count_ % 2 == 0);
  const float lit = steady_hud_ ? 0.5f : 1.0f;
  if (warning) {
    gl.color(1, 1, 0, lit);
    if (player == 1) gl.translate(42, 0);
    sheet_origin(gl, columns_[0], 41);
    if (player == 1) gl.translate(-42, 0);
  }
  gl.color(1, 1, 1, lit);
  if ((steady_hud_ || phase_count_ % 2 != 0) && columns_[0].has(37)) {
    const Texture& texture = columns_[0].textures[37];
    const TextureId bar = texture.id;
    if (player == 0) {
      const auto x = static_cast<float>(k);
      gl.tile(bar, texture.width, texture.height, {x, 32, u, 0.125f}, {x, 0, u, 0.25f}, {256, 0, 1, 0.25f}, {256, 32, 1, 0.125f});
    } else {
      const auto x = static_cast<float>(n + 2);
      gl.tile(bar, texture.width, texture.height, {x, 32, u, 0.125f}, {x, 0, u, 0.25f}, {-1, 0, 1, 0.25f}, {-1, 32, 1, 0.125f});
    }
  }
  gl.color(1, 1, 1, 1);
  gl.pop();
}

void Machine::results_play(Gl2D& gl) {
  // States 4 and 5: grade.sp2's picture, the scores, the counts from the
  // 30th frame, the grade from the 100th; 400 frames, or C after 250.
  if (state_ == 4) {
    if ((players_ & 0x280) != 0) p_[1] = p_[0];
    phase_count_ = 0;
    state_ = 5;
    grade_ = sheet("grade", "grade.sp2");
  }
  if ((pressed_ & input::kTest) != 0) {
    next_stage();
    state_ = kStateServiceEnter;
    return;
  }
  const float fade = phase_count_ > 0x17c ? static_cast<float>(0x190 - phase_count_) * 0.05f : 1.0f;
  bga_color(1, fade);
  const int f = ++phase_count_;
  // The picture takes the color of the moment (the last player's, from the frame before).
  sheet_at(gl, grade_, 6, 128, 352);
  sheet_at(gl, grade_, 7, 384, 352);
  sheet_at(gl, grade_, 8, 128, 112);
  sheet_at(gl, grade_, 9, 384, 112);
  sheet_at(gl, grade_, 10, 576, 352);
  sheet_at(gl, grade_, 11, 576, 112);
  sheet_at(gl, grade_, 12, 122, 440);
  sheet_at(gl, grade_, 13, 378, 428);
  sheet_at(gl, grade_, 14, 566, 415);
  const auto digits = [&](int value, int x, int y, int n) {
    for (int i = 0; i < n; ++i, x -= 25) {
      sheet_at(gl, grade_, static_cast<std::size_t>(value % 10 + 15), x, y);
      value /= 10;
    }
  };
  for (int k = 0; k < 2; ++k) {
    if ((players_ & (1u << k)) == 0) continue;
    const PlayerEx& p = p_[k];
    const PlayerEx& other = p_[k ^ 1];
    gl.color(1, 1, 1, fade);
    if (f > 10) {
      const int shown = (players_ & 0x40) != 0 ? static_cast<int>(static_cast<double>(p.ratio) * 100000.0) : p.score;
      digits(shown, k == 0 ? 180 : 608, 26, 7);
    }
    if (f > 100) {
      int piece;
      if ((players_ & 0x40) != 0) {
        piece = p.ratio > other.ratio ? 25 : 26;
      } else if (p.ratio >= 1.0f && p.counts[4] == 0) {
        piece = 0;
      } else {
        piece = p.ratio >= 0.9f ? 1 : p.ratio >= 0.8f ? 2 : p.ratio >= 0.7f ? 3 : p.ratio >= 0.6f ? 4 : 5;
      }
      sheet_at(gl, grade_, static_cast<std::size_t>(piece), k == 0 ? 160 : 480, 240);
    }
    const int x = k == 0 ? 176 : 510;
    constexpr int kRowY[6] = {345, 297, 249, 201, 153, 105};
    const int values[6] = {p.counts[0], p.counts[1], p.counts[2], p.counts[3], p.counts[4], p.max_combo};
    for (int i = 0; i < 6; ++i) {
      if (f > 30 + 5 * i) digits(values[i], x, kRowY[i], 3);
    }
  }
  // The count, effect 8 on channel 1; the grade, 9 on channel 2; at 110 the voice by the
  // best rating (not in BATTLE), on channel 6.
  if (f >= 30 && f <= 55 && f % 5 == 0) host_.play_sound(8, 1, false);
  if (f == 100) host_.play_sound(9, 2, false);
  if (f == 110 && (players_ & 0x40) == 0) {
    const auto at_least = [&](float r) { return p_[0].ratio >= r || p_[1].ratio >= r; };
    const int voice = at_least(0.9f) ? 0x17 : at_least(0.8f) ? 0x18 : at_least(0.7f) ? 0x19 : at_least(0.6f) ? 0x1a : 0x1b;
    host_.play_sound(voice, 6, false);
  }
  if (f > 400 || (f > 250 && (pressed_ & (input::kCenter | input::kCenter << input::kPlayer2Shift)) != 0)) {
    next_stage();
    bga_color(1, 1);
  }
}

void Machine::next_stage() {
  grade_ = ExtraSheet{};
  phase_count_ = 0;
  if (stage_ >= 0 && stage_ <= 3) stage_ratio_[stage_] = p_[0].ratio > p_[1].ratio ? p_[0].ratio : p_[1].ratio;
  int next = stage_ + 1;
  // STAGE COUNT "Stage 2 + 1": the first stage counts as two, the second's rating as 1.0.
  if (next == 1 && config_.stage_count == 1) {
    stage_ratio_[1] = 1.0f;
    next = 2;
  }
  // REMIX takes three of the credit's four stages.
  ++stage_count_;
  if ((players_ & 0x100) != 0) stage_count_ += 2;
  const auto over = [&]() {
    game_phase_ = 3;
    state_ = 2;
    stage_ = next;
  };
  if (stage_count_ >= 4) {
    stage_count_ = 0;
    over();
    return;
  }
  const auto more = [&]() {
    state_ = kStateSelectEnter;
    stage_ = next;
  };
  const auto fourth = [&]() {
    // The 4th stage with the first three rated 0.9 or more (as integers, 0x3f666666).
    return stage_ratio_[0] >= 0.9f && stage_ratio_[1] >= 0.9f && stage_ratio_[2] >= 0.9f;
  };
  switch (players_ & 0x7f0) {
    case 0x10:
    case 0x20:
    case 0x400:
    case 0x80:
      if (next < 3 || (next == 3 && fourth())) more();
      else over();
      return;
    case 0x40:
      if (next < 3) more();
      else over();
      return;
    case 0x100:
    case 0x200:
    case 0x500:
      if (next < 2) more();
      else over();
      return;
    default: over(); return;
  }
}

}  // namespace piu
