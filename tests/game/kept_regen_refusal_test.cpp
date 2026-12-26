// T7 A1-2 (session 136): a kept regen whose offer is refused is freed. Retirement_YouthPath (0x140FD1A30, IDA decompile session 136) keeps a
// retiree of a CPU club with Below(10) < 8 and has Retirement_SignKeptRegens (0x140F302D0) offer it a contract from that club; the offer
// goes through ComAgent_Offer_Check (0x140F2C750), which for a kept regen refuses exactly when ComAgent_Offer_SquadBlocked does (the club
// cannot take one more, or the user tracker holds the player: sign_kept_regen). Afterwards the path walks the kept records in key order and
// appends every one whose slot-0 team is not its club to the freed vector, which then takes one Below(2) per record (state 1 or 2).
// Acceptance criteria, written before the test, on the game's world of 30 June 2022 (probe 47 dump 11), the switch's pre part, then:
//  1. A CPU club padded to its 40-player limit after the departures: every regen of its retirees ends without a club, with no contract,
//     in state 1 or 2 (none in state 0, the port's result before A1-2). With at least 3 regens and the 8-in-10 keep draw, a refusal is
//     all but certain; the test does not see which records were kept.
//  2. A control club left as it is: its kept regens are signed (on its roster, contract set), the others are free in state 1 or 2, and
//     no regen of either club is left without a club in state 0.
// End state only; the draw order (the refused records after the freed ones) is the decompile's, not a capture.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/squad.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace ml = pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.development.regen.complete() || !t.development.season_dev.complete() || !t.development.rating.complete()) { std::printf("tables not loaded\n"); return 1; }
  const auto r11 = slurp(std::string(priv) + "/probe47/edit47_11.bin");
  if (r11.empty()) { std::printf("probe 47 dump 11 missing, skipped\n"); return 77; }
  ml::World w = pes::platform::load_ml_world(r11);
  const std::vector<int> age0 = [&] { std::vector<int> a; for (const ml::Player& p : w.players) a.push_back(p.age); return a; }();

  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  ml::SwitchReport rep = ml::run_season_switch_pre(w, t, rng, false);

  // The retirees the youth path will reset at a CPU club: state 4, countdown 0, +0x164 a CPU club (FUN_140FD1A30's keep test).
  std::map<size_t, std::vector<uint32_t>> by_club;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const ml::Player& p = w.players[i];
    if (!w.dev[i].present || (p.w13c & 0xF) != 4 || (p.w13c & 0x60000000u)) continue;
    const ml::Team* c = w.team_of(p.club164);
    if (c && ml::is_club_team(*c) && !c->user) by_club[size_t(c - w.teams.data())].push_back(i);
  }
  size_t full = SIZE_MAX, control = SIZE_MAX;
  for (const auto& [k, v] : by_club) {
    if (full == SIZE_MAX || v.size() > by_club[full].size()) { control = full; full = k; }
    else if (control == SIZE_MAX || v.size() > by_club[control].size()) control = k;
  }
  CHECK(full != SIZE_MAX && control != SIZE_MAX);
  if (fails) return 1;

  // Pad the first club to its limit with free records that are neither retirees nor youth.
  ml::Team& fc = w.teams[full];
  for (uint32_t i = 0; i < w.players.size() && ml::squad_change_allowed(w, &fc, 1); ++i) {
    const ml::Player& p = w.players[i];
    const uint32_t st = p.w13c & 0xF;
    if (w.dev[i].present && (st == 1 || st == 2) && p.team0 == ml::kNoTeamSlot && !(p.f14a & 1)) ml::roster_add(w, fc, i, t.development.rating);
  }
  CHECK(!ml::squad_change_allowed(w, &fc, 1));
  std::printf("full club %zu (%zu retirees, roster %zu), control club %zu (%zu retirees, roster %zu)\n", full, by_club[full].size(),
              fc.roster.size(), control, by_club[control].size(), w.teams[control].roster.size());

  ml::run_season_switch_post(w, t, rng, rep);

  auto on_roster = [&](size_t k, uint32_t i) {
    for (uint32_t r : w.teams[k].roster) if (r == i) return true;
    return false;
  };
  struct Count { size_t regens = 0, signed_on = 0, free12 = 0, other = 0; };
  auto count = [&](size_t k) {
    Count c;
    for (uint32_t i : by_club[k]) {
      const ml::Player& p = w.players[i];
      if (p.age >= age0[i]) continue;  // not reset
      ++c.regens;
      const uint32_t st = p.w13c & 0xF;
      if (on_roster(k, i) && p.contract_year != 0) ++c.signed_on;
      else if ((st == 1 || st == 2) && p.contract_year == 0 && p.team0 == ml::kNoTeamSlot) ++c.free12;
      else ++c.other;
    }
    return c;
  };
  const Count f = count(full), c = count(control);
  std::printf("full: %zu regens, %zu signed, %zu free (state 1/2), %zu other\n", f.regens, f.signed_on, f.free12, f.other);
  std::printf("control: %zu regens, %zu signed, %zu free (state 1/2), %zu other\n", c.regens, c.signed_on, c.free12, c.other);
  // 1. At 40 every kept regen is refused; with about 80% kept (Below(10) < 8), at least one refusal is expected among several regens.
  CHECK(f.regens >= 3 && f.signed_on == 0 && f.other == 0 && f.free12 == f.regens);
  // 2.
  CHECK(c.regens >= 3 && c.signed_on >= 1 && c.other == 0 && c.signed_on + c.free12 == c.regens);

  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
