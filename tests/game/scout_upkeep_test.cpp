// B3 BA30 (session 89): scout::scout_upkeep, FUN_140F1BA30. Acceptance (private-reference/b3/notes.md "session 89", written first):
//  U1 (probe 81 leg A, 16-18 March 2021): on edit81a_n, the upkeep of recs81a_n gives recs81a_n_ba30 byte for byte (leg A's three days
//     change nothing, which is all leg A exercises).
//  U2 (constructed on edit81a_3's players; the paths are read, not captured): (a) a slot whose player's slot-0 team differs is wiped with
//     exactly the wipe pattern (pad bytes kept) and the record ref equal to it becomes invalid; (b) +0x13C bit 26 wipes; (c) a ref in the
//     negotiation set wipes; (d) 9 valid slots: the 3 oldest are wiped, and at a date tie in third place the earlier slot goes; (e) 8 valid:
//     3 wiped, 7 valid: none; (f) a ref twice among the oldest: its two slots and the third oldest go, the fourth stays.
//  U3 (probe 90, 2026-12-05, manipulated inputs): per day, the upkeep of recs90_n_pre on edit90_n gives recs90_n_post byte for byte (9 cases:
//     club change incl. high bits only, bit 26, clear before count, 7 / 8 / 9 / 16 slots, tie, duplicate ref, empty record).
// Skips (77) without PES_DATA / PES_PRIVATE or the probe 81 files; U3 is skipped (reported) without probe 90's files.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "pc/editdata.h"
#include "scout/scout_step.h"

using namespace pes;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static bool wiped(const scout::ScoutEntry& e) {
  return e.ref == scout::kInvalidRef && e.code == 0xD && e.grade == 0 && e.date == ml::kDateInvalid && e.club == 0xFFFFFFFFu && e.flag == 0;
}
static size_t valid_count(const scout::ScoutRecord& r) {
  size_t n = 0;
  for (const auto& e : r.slots) n += scout::ref_valid(e.ref);
  return n;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe81/out/";

  // U1.
  for (int d = 1; d <= 3; ++d) {
    const auto edit = slurp(dir + "edit81a_" + std::to_string(d) + ".bin");
    const auto in = slurp(dir + "recs81a_" + std::to_string(d) + ".bin"), want = slurp(dir + "recs81a_" + std::to_string(d) + "_ba30.bin");
    if (edit.empty() || in.size() != 0x5AC || want.size() != 0x5AC) { std::printf("probe 81 files missing: skipped\n"); return 77; }
    const ml::World w = platform::load_ml_world(edit);
    scout::ScoutBlock b;
    for (size_t r = 0; r < 3; ++r) b.records[r] = platform::load_scout_record(&in[r * 0x1E4]);
    scout::scout_upkeep(w, b, {});
    std::vector<uint8_t> got(0x5AC);
    for (size_t r = 0; r < 3; ++r) platform::store_scout_record(b.records[r], &got[r * 0x1E4]);
    CHECK(got == want, "U1 day %d: records after the upkeep differ from recs81a_%d_ba30", d, d);
  }

  // U3.
  for (int d = 1; d <= 3; ++d) {
    const std::string p90 = std::string(priv) + "/probe90/out/", n = std::to_string(d);
    const auto edit = slurp(p90 + "edit90_" + n + ".bin"), pre = slurp(p90 + "recs90_" + n + "_pre.bin"), post = slurp(p90 + "recs90_" + n + "_post.bin");
    if (edit.empty() || pre.size() != 0x5AC || post.size() != 0x5AC) { std::printf("U3: probe 90 files missing, not checked\n"); break; }
    const ml::World w = platform::load_ml_world(edit);
    scout::ScoutBlock b;
    for (size_t r = 0; r < 3; ++r) b.records[r] = platform::load_scout_record(&pre[r * 0x1E4]);
    scout::scout_upkeep(w, b, {});
    std::vector<uint8_t> got(0x5AC);
    for (size_t r = 0; r < 3; ++r) platform::store_scout_record(b.records[r], &got[r * 0x1E4]);
    CHECK(got == post && pre != post, "U3 day %d: the port differs from the game after BA30 (or the game changed nothing)", d);
  }

  // U2 on edit81a_3's players: candidates with a club and no bit 26.
  ml::World w = platform::load_ml_world(slurp(dir + "edit81a_3.bin"));
  std::vector<uint32_t> pl;
  for (uint32_t i = 0; i < w.players.size() && pl.size() < 16; ++i)
    if (w.players[i].team0 != 0xFFFFFFFFu && !(w.players[i].w13c >> 26 & 1) && scout::ref_valid(scout::native_ref(w, i))) pl.push_back(i);
  if (pl.size() < 16) { CHECK(false, "U2: fewer than 16 candidate players"); return 1; }
  auto slot = [&](uint32_t i, uint32_t date) {
    scout::ScoutEntry e;
    e.ref = scout::native_ref(w, i);
    e.code = 3;
    e.date = date;
    e.club = w.players[i].team0;
    e.flag = 1;
    e.pad = {7, 8, 9};
    return e;
  };
  const uint32_t base = ml::make_date(2021, 3, 1);
  auto day = [&](int k) { return ml::date_from_day_number(ml::day_number(base) + k); };

  {  // (a), (b), (c), one record each.
    scout::ScoutBlock b;
    b.records[0].slots[0] = slot(pl[0], day(0));
    b.records[0].slots[0].club ^= 1;  // the player has moved since
    b.records[0].slots[1] = slot(pl[1], day(1));
    b.records[0].ref = scout::native_ref(w, pl[0]);
    b.records[1].slots[2] = slot(pl[2], day(2));
    b.records[2].slots[3] = slot(pl[3], day(3));
    b.records[2].ref = scout::native_ref(w, pl[1]);  // another record's chosen player stays
    ml::World w2 = w;
    w2.players[pl[2]].w13c |= 1u << 26;
    scout::scout_upkeep(w2, b, {scout::native_ref(w, pl[3])});
    const auto& s0 = b.records[0].slots[0];
    CHECK(wiped(s0) && s0.pad == (std::array<uint8_t, 3>{7, 8, 9}), "U2a: team change not wiped with the pattern (pad kept)");
    CHECK(b.records[0].ref == scout::kInvalidRef, "U2a: the record ref was not cleared");
    CHECK(!wiped(b.records[0].slots[1]), "U2a: an unchanged slot was wiped");
    CHECK(wiped(b.records[1].slots[2]), "U2b: bit 26 did not wipe");
    CHECK(wiped(b.records[2].slots[3]), "U2c: an open negotiation did not wipe");
    CHECK(b.records[2].ref == scout::native_ref(w, pl[1]), "U2c: a record ref not wiped in its record was cleared");
  }
  {  // (d) 9 slots, dates in scrambled slot order; then a tie at third place.
    scout::ScoutBlock b;
    const int dates[9] = {5, 2, 8, 0, 7, 1, 6, 4, 3};  // oldest: slot 3 (0), slot 5 (1), slot 1 (2)
    for (int j = 0; j < 9; ++j) b.records[0].slots[size_t(j)] = slot(pl[size_t(j)], day(dates[j]));
    scout::scout_upkeep(w, b, {});
    CHECK(valid_count(b.records[0]) == 6 && wiped(b.records[0].slots[3]) && wiped(b.records[0].slots[5]) && wiped(b.records[0].slots[1]),
          "U2d: the 3 oldest of 9 were not the ones wiped");
    scout::ScoutBlock t;
    const int td[9] = {5, 2, 8, 0, 7, 1, 2, 4, 3};  // slots 1 and 6 tie at third place: slot 1 goes
    for (int j = 0; j < 9; ++j) t.records[0].slots[size_t(j)] = slot(pl[size_t(j)], day(td[j]));
    scout::scout_upkeep(w, t, {});
    CHECK(wiped(t.records[0].slots[1]) && !wiped(t.records[0].slots[6]) && valid_count(t.records[0]) == 6, "U2d: the tie is not stable");
  }
  {  // (e) 8 and 7.
    scout::ScoutBlock b8, b7;
    for (size_t j = 0; j < 8; ++j) b8.records[0].slots[j] = slot(pl[j], day(int(j)));
    for (size_t j = 0; j < 7; ++j) b7.records[0].slots[j] = slot(pl[j], day(int(j)));
    scout::scout_upkeep(w, b8, {});
    scout::scout_upkeep(w, b7, {});
    CHECK(valid_count(b8.records[0]) == 5 && wiped(b8.records[0].slots[0]) && wiped(b8.records[0].slots[2]), "U2e: 8 slots");
    CHECK(valid_count(b7.records[0]) == 7, "U2e: 7 slots were thinned");
  }
  {  // (f) a duplicated ref among the oldest.
    scout::ScoutBlock b;
    for (size_t j = 0; j < 8; ++j) b.records[0].slots[j] = slot(pl[j], day(int(j) + 10));
    b.records[0].slots[5] = slot(pl[0], day(0));  // pl[0] twice: slots 0 (day 10) and 5 (day 0); order: 5, 0, 1, 2, ...
    scout::scout_upkeep(w, b, {});
    CHECK(wiped(b.records[0].slots[5]) && wiped(b.records[0].slots[0]) && wiped(b.records[0].slots[1]) && !wiped(b.records[0].slots[2]) &&
              valid_count(b.records[0]) == 5,
          "U2f: duplicate ref");
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
