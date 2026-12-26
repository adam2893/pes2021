// CL / EL knockout stages (regs 4 and 6) created from the group tables. From probe 38 dump 1 (season 1, day 74: groups
// finished, both knockout stages in the table) the stage's records are blanked and rebuilt by
// create_continental_knockout; the game's pairing list, record indices, round codes, dates, leg tags, tie rules and
// day-table filing must come back exactly (the pairing has no random draws, so the whole list is compared, not only
// its constraints). Also: reg 4 = 16 group winners and runners-up, reg 6 = 24 EL top-two + the 8 CL thirds.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

using pes::ml::Match;
using pes::ml::World;

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto dump = slurp(std::string(priv) + "/probe38/edit38_1.bin");
  if (dump.empty()) { std::printf("probe 38 dump 1 missing: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());
  const World G = pes::platform::load_ml_world(dump);
  CHECK(G.day == 74);

  World w = G;
  size_t removed = 0;
  for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int rec) {
    for (const Match& m : G.matches) if (int(m.record) == rec && (m.reg == 4 || m.reg == 6)) return true;
    return false; }), day.end());
  w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return (removed += m.reg == 4 || m.reg == 6, m.reg == 4 || m.reg == 6); }), w.matches.end());
  w.reg_teams.erase(4);
  w.reg_teams.erase(6);
  CHECK(removed == 29 + 61);

  // The EL needs the CL groups, and a stage that exists is not built twice.
  // T7-A8-1: the knockout targets come from the group regulations' +0x78 in the dump (vanilla: 3 -> 4, 9 -> 10, 15 -> 16, 34 -> 35);
  // the EL's 5 -> 6 is fixed (unread). A modded target with no ported drawer fails closed and leaves the world untouched.
  CHECK(pes::ml::knockout_target(w, 3) == 4 && pes::ml::knockout_target(w, 5) == 6 && pes::ml::knockout_target(w, 9) == 10);
  CHECK(pes::ml::knockout_target(w, 15) == 16 && pes::ml::knockout_target(w, 34) == 35 && pes::ml::knockout_target(w, 4) == -1);
  {
    World m = w;
    m.reg_words.at(3).next = 7;
    CHECK(pes::ml::knockout_target(m, 3) == 7);
    CHECK(!pes::ml::create_continental_knockout(m, tab.competitions, 3));
    CHECK(m.matches.size() == w.matches.size() && m.reg_teams == w.reg_teams);
  }
  CHECK(!pes::ml::create_continental_knockout(w, tab.competitions, 7));
  CHECK(pes::ml::create_continental_knockout(w, tab.competitions, 3));
  CHECK(!pes::ml::create_continental_knockout(w, tab.competitions, 3));
  CHECK(pes::ml::create_continental_knockout(w, tab.competitions, 5));

  for (int reg : {4, 6}) {
    CHECK(w.reg_teams.at(reg) == G.reg_teams.at(reg));  // exact pairing list, first leg home = even entries
    std::vector<const Match*> got, want;
    for (const Match& m : w.matches) if (m.reg == reg) got.push_back(&m);
    for (const Match& m : G.matches) if (m.reg == reg) want.push_back(&m);
    CHECK(got.size() == want.size() && got.size() == (reg == 4 ? 29u : 61u));
    size_t bad = 0, side_bad = 0;
    for (size_t i = 0; i < got.size() && i < want.size(); ++i) {
      const Match &a = *got[i], &b = *want[i];
      bad += !(a.record == b.record && a.round == b.round && a.date == b.date && a.rules.leg == b.rules.leg &&
               a.rules.penalties == b.rules.penalties && a.rules.extra_time == b.rules.extra_time &&
               a.rules.away_goals == b.rules.away_goals);
      // first round: sides; later rounds are still empty in the dump only where not yet drawn/filled
      if (b.round == 0x2E && reg == 4) side_bad += !(a.home == b.home && a.away == b.away);
      if (b.round == 0x2E && reg == 6) side_bad += !(a.home == b.home && a.away == b.away);
      if (b.round != 0x2E && a.round != 0x2E) side_bad += !(a.home == pes::competition::kInvalidTeamHandle && a.away == a.home);
    }
    std::printf("reg %d: %zu records, layout mismatches %zu, side mismatches %zu\n", reg, got.size(), bad, side_bad);
    CHECK(bad == 0 && side_bad == 0);
  }
  // Day-table filing: the game appends (0x141350290; 716 of 716 changed rows between consecutive captures). This world already holds the matches
  // filed after the two stages (the 31 December builds), so a row is the game's without the stages' records, then those records in the game's order.
  std::set<int> stage;
  for (const Match& m : G.matches) if (m.reg == 4 || m.reg == 6) stage.insert(int(m.record));
  size_t day_bad = 0;
  for (size_t d = 0; d < w.day_matches.size(); ++d) {
    auto a = w.day_matches[d], b = G.day_matches[d];
    std::stable_partition(b.begin(), b.end(), [&](int r) { return !stage.count(r); });
    if (a != b) {
      ++day_bad;
      std::printf("  day %zu: ours", d);
      for (int r : a) std::printf(" %d", r);
      std::printf(" | game");
      for (int r : b) std::printf(" %d", r);
      std::printf("\n");
    }
  }
  std::printf("day-table days differing in order or content: %zu\n", day_bad);
  CHECK(day_bad == 0);

  // Entrants: reg 4 = the 16 group winners and runners-up; reg 6 = 24 EL group top two + the 8 CL thirds.
  std::set<uint32_t> cl(w.reg_teams.at(4).begin(), w.reg_teams.at(4).end()), el(w.reg_teams.at(6).begin(), w.reg_teams.at(6).end());
  CHECK(cl.size() == 16 && el.size() == 32);
  size_t cl_thirds_in_el = 0;
  for (uint32_t h : el) cl_thirds_in_el += w.reg_teams.at(3).end() != std::find(w.reg_teams.at(3).begin(), w.reg_teams.at(3).end(), h);
  CHECK(cl_thirds_in_el == 8);

  // ML_CompetitionFinishCheck's draw table (0x141348470, read): which finished rounds draw the next one. The CL/EL semi-final
  // -> final step does not draw: probe 40 dump 1 holds both finals (CL 6949, EL 7010) with a side of semi-final tie 0 at
  // home and a side of tie 1 away, as the fixed bracket puts them.
  using pes::ml::detail::knockout_round_drawn;
  CHECK(knockout_round_drawn(4, 0x2E) && knockout_round_drawn(4, 0x33) && !knockout_round_drawn(4, 0x34));
  CHECK(!knockout_round_drawn(6, 0x2E) && knockout_round_drawn(6, 0x2F) && knockout_round_drawn(6, 0x33) && !knockout_round_drawn(6, 0x34));
  CHECK(knockout_round_drawn(10, 0x34) && knockout_round_drawn(0x4E, 0x2E) && knockout_round_drawn(0x10, 0x2E) && !knockout_round_drawn(0x10, 0x33));
  CHECK(!knockout_round_drawn(84, 0x2E) && !knockout_round_drawn(126, 0x33));
  if (const auto d40 = slurp(std::string(priv) + "/probe40/edit40_1.bin"); !d40.empty()) {
    const World P = pes::platform::load_ml_world(d40);
    for (int reg : {4, 6}) {
      std::vector<const Match*> semi, fin;
      for (const Match& m : P.matches)
        if (m.reg == reg && m.round == 0x34 && m.rules.leg == 0) semi.push_back(&m);
        else if (m.reg == reg && m.round == 0x35) fin.push_back(&m);
      CHECK(semi.size() == 2 && fin.size() == 1);
      if (semi.size() != 2 || fin.size() != 1) continue;
      auto in = [](const Match* t, uint32_t h) { return t->home == h || t->away == h; };
      CHECK(in(semi[0], fin[0]->home) && in(semi[1], fin[0]->away));
    }
  }
  std::printf(fails ? "FAILED\n" : "ml_knockouts ok\n");
  return fails ? 1 : 0;
}
