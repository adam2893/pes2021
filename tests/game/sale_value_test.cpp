// Process 23's sale map (T7, FINDINGS 2026-12-05 session 87): ml::record_value against the game's PlayerSearch_SaleObject_Score calls
// logged by probe 81 leg B (SC lines of run81b.log). The game fills the map with Finance_Player_Value(ref, 0) after each day step; the
// closest world we have for days 183 and 200 is our summer switch applied to the 29 June dump (edit81b_4_out) with a fixed generator, so
// our development draws are not the game's. The stored bytes +0x178/+0x179 come from the dump through the World.
// Needs PES_DATA and PES_PRIVATE (skips with 77 otherwise).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "ml/career_values.h"
#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA / PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe81/out/";
  std::ifstream f(dir + "edit81b_4_out.bin", std::ios::binary);
  std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
  std::ifstream log(dir + "run81b.log");
  if (raw.empty() || !log) { std::printf("probe 81 leg B files missing: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  pes::ml::World w = pes::platform::load_ml_world(raw);
  const pes::ml::World pre = w;
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  (void)pes::ml::run_season_switch(w, t, rng);

  size_t lines = 0, unchanged = 0, equal_unchanged = 0, equal_all = 0, miss_moved = 0;
  for (std::string l; std::getline(log, l);) {
    if (l.rfind("SC p=", 0) != 0) continue;
    if (l.find(" day=183") == std::string::npos && l.find(" day=200") == std::string::npos) continue;
    const uint64_t ref = std::stoull(l.substr(l.find("ref=") + 4, 16), nullptr, 16);
    const long score = std::stol(l.substr(l.find("score=") + 6));
    const uint32_t idx = uint32_t(ref & 0xFFFF);
    if (idx >= w.players.size()) { CHECK(false); continue; }
    ++lines;
    const long v = pes::ml::record_value(w, t.rating, idx);
    equal_all += v == score;
    // Our development draws (not the game's) move the value's inputs rating (code 0xD, condition 2) and class (0x30); the age moves
    // deterministically. A line whose rating or class our switch moved is not comparable.
    auto rating = [&](const pes::ml::World& x) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(x.dev[idx].f.begin(), g.size(), g.begin());
      return pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF;
    };
    if (rating(w) != rating(pre) || w.dev[idx].f[0x30] != pre.dev[idx].f[0x30]) { miss_moved += v != score; continue; }
    ++unchanged;
    if (v != score && std::getenv("SALE_VALUE_MISSES")) std::printf("miss %s idx %u age %d rating %d stored %u/%u/%u score %ld value %ld ratio %.3f\n", l.substr(l.find("day=")).c_str(), idx, int(w.players[idx].age), rating(w), w.players[idx].stored_value, w.players[idx].stored_age, w.players[idx].stored_rating, score, v, double(score) / double(v));
    equal_unchanged += v == score;
  }
  std::printf("days 183 and 200: %zu SC lines, %zu equal; rating and class unmoved by our switch %zu, of them equal %zu; misses where "
              "our switch moved them %zu\n", lines, equal_all, unchanged, equal_unchanged, miss_moved);
  // Measured 2026-12-05 (session 87), a regression guard, not a target: the game's post-switch world is not captured, so the misses
  // mix the game's own development draws, the window deals we do not replay and the formula branch's provisional exponent (career_values.h).
  // With the stored bytes taken as the current age / rating (the old club-pass shortcut) the equal count drops (sc23_value: 67 of 144 on
  // day 183). A change in these counts needs attribution.
  // C26b (session 96): 302 -> 303 equal, 228 / 184 -> 233 / 185 unmoved. Attribution: the switch's draw sequence changed (the fitted
  // Below(1000) leave draws removed, club-less flagged records now leave), so our development draws, which this comparison cannot match
  // to the game's anyway, fall on other players. No value-rule change.
  CHECK(lines == 413);
  CHECK(equal_all == 303);
  CHECK(unchanged == 233 && equal_unchanged == 185);
  if (fails) { std::printf("FAILED\n"); return 1; }
  std::printf("ok\n");
  return 0;
}
