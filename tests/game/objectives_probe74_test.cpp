// B7a: the ported owner-objective condition classes against probe 74 (private-reference/probe74; FINDINGS "Probe 74", "B7a step 2").
// Each case loads the EditData dump taken at a CanActivate return (ca) or an Evaluate epilogue (ev), rebuilds the presentation block
// from that day's P lines of run74.log (u16 +0xA regulation, u32 +0xC state), and runs the class: the game's CA / EV results.
// Skips (77) without PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/objectives_cycle.h"
#include "pc/editdata.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("PES_PRIVATE needed, skipped\n"); return 77; }
  MlTables t;
  const ObjectiveClasses& cl = objective_classes();
  // dump, block regulation (+0xA), id, Judge (true) or Request, the game's answer (CA result; EV result byte 0 = achieved), block
  // +0x10, EV result byte 1 (failed), block +8 (the match record).
  struct Case { int dump, reg, id; bool judge, expect; uint32_t round = 0; bool fail = false; int match = 0xFFFF; };
  const Case cases[] = {
      {2, 0x6B, 4, true, false}, {2, 0x6B, 5, true, false},   // 2 Aug, ICC match: CA 4 0, CA 5 0
      {4, 0x07, 4, true, false}, {4, 0x07, 5, true, true},    // 11 Aug, UEFA super cup: CA 4 0, CA 5 1
      {5, 0x07, 5, false, true},                              // EV 5 1 ffff0001
      {6, 0x56, 4, true, true},                               // 16 Aug, domestic super cup: CA 4 1
      {7, 0x56, 4, false, true},                              // EV 4 1 ffff0001
      {8, 0x11, 4, true, false},                              // 22 Aug, league: CA 4 0 (5 is no longer idle)
      {2, 0x6B, 14, true, true},                              // 2 Aug, the ICC's first match (+0x10 = 0): CA 14 1
      {1, 0xFFFF, 14, true, false},                           // 1 July, empty block: CA 14 0
      {2, 0x6B, 14, false, false},  // 2 Aug before the ICC's first match: not complete, nothing (EV 14 0 ffff0000 after it)
      {8, 0x11, 6, true, true, 0, false, 0},   // 22 Aug, league fixture 1 (match record 0): CA 6 1, record reg 0x11
      {9, 0x11, 6, false, true, 0, false, 0},  // EV 6 1 ffff0001
      {3, 0x6B, 14, false, true, 2},  // 8 Aug, the ICC's third match played: EV 14 1 ffff0001 (won by the managed club)
  };
  int run = 0;
  for (const Case& k : cases) {
    std::ifstream f(std::string(priv) + "/probe74/out/edit74_" + std::to_string(k.dump) + ".bin", std::ios::binary);
    const std::vector<uint8_t> raw{std::istreambuf_iterator<char>(f), {}};
    if (raw.empty()) { std::printf("missing dump %d, skipped\n", k.dump); return 77; }
    const World w = pes::platform::load_ml_world(raw);
    CHECK(w.club_job == 0x0019C00Au);
    const ObjectiveMatch m{k.reg != 0xFFFF, k.reg, k.reg != 0xFFFF ? 2u : 3u, k.round, k.match};
    const ObjectiveContext c{w, t, m, w.date, w.club_job};
    if (k.judge) {
      JudgeResult out;
      CHECK(cl.judge[size_t(k.id)].judge != nullptr);
      cl.judge[size_t(k.id)].judge(c, out);
      if (out.fires != k.expect) std::printf("dump %d id %d: judge %d, game %d\n", k.dump, k.id, out.fires, k.expect);
      CHECK(out.fires == k.expect);
      if (k.expect) CHECK(out.reg == k.reg && (k.id != 14 || out.team == w.club_job));  // the record's +0x0C after the step (run74.log O lines: 5 -> 0007, 4 -> 0056)
    } else {
      RequestResult res;
      uint32_t counter = 0;
      CHECK(cl.request[size_t(k.id)].request != nullptr);
      cl.request[size_t(k.id)].request(c, res, counter);
      if (res.achieved != k.expect || res.failed != k.fail) std::printf("dump %d id %d: achieved %d failed %d, game %d\n", k.dump, k.id, res.achieved, res.failed, k.expect);
      CHECK(res.achieved == k.expect && res.failed == k.fail && !res.unsupported && res.reg == 0xFFFF);
    }
    ++run;
  }
  {  // ICCWin's other branches on dump 3: another club is failed, an invalid club too (IsTeamCompetitionLeader false)
    std::ifstream f(std::string(priv) + "/probe74/out/edit74_3.bin", std::ios::binary);
    const World w = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
    const ObjectiveMatch m{true, 0x6B, 2u, 2u};
    CHECK(leader_or_winner(w, 0x6B) == w.club_job);
    for (uint32_t club : {w.club_job ^ 1u, 0xFFFFFFFFu}) {
      const ObjectiveContext c{w, t, m, w.date, club};
      RequestResult res;
      uint32_t counter = 0;
      cl.request[14].request(c, res, counter);
      CHECK(!res.achieved && res.failed && !res.unsupported);
    }
    ++run;
  }
  {  // Lg1stFixtureWin on dump 9 for the opponent: lost, failed; Lg1stFixture at match index 1: not the first fixture
    std::ifstream f(std::string(priv) + "/probe74/out/edit74_9.bin", std::ios::binary);
    const World w = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
    const auto it = std::find_if(w.matches.begin(), w.matches.end(), [](const Match& x) { return x.record == 0; });
    CHECK(it != w.matches.end() && (it->home == w.club_job || it->away == w.club_job));
    if (it != w.matches.end()) {
      const uint32_t other = it->home == w.club_job ? it->away : it->home;
      CHECK(team_match_outcome(w, 0, w.club_job) == 0 && team_match_outcome(w, 0, other) == 1);
      const ObjectiveMatch m{true, 0x11, 2u, 0u, 0};
      const ObjectiveContext c{w, t, m, w.date, other};
      RequestResult res;
      uint32_t counter = 0;
      cl.request[6].request(c, res, counter);
      CHECK(!res.achieved && res.failed && !res.unsupported);
      const ObjectiveMatch m1{true, 0x11, 2u, 1u, 0};
      JudgeResult out;
      cl.judge[6].judge(ObjectiveContext{w, t, m1, w.date, w.club_job}, out);
      CHECK(!out.fires);
    }
    ++run;
  }
  {  // objective_match_today against the logged block of each dump's day (run74.log P lines: +8, +0xA, +0x10; empty on day 181)
    struct Block { int dump, id, reg; uint32_t round; };
    const Block blocks[] = {{1, 0xFFFF, 0xFFFF, 0}, {2, 0x1782, 0x6B, 0}, {3, 0x1786, 0x6B, 2}, {4, 0x176A, 0x07, 0x35},
                            {5, 0x176A, 0x07, 0x35}, {6, 0x175F, 0x56, 0x35}, {7, 0x175F, 0x56, 0x35}, {8, 0, 0x11, 0},
                            {9, 0, 0x11, 0}};
    for (const Block& b : blocks) {
      std::ifstream f(std::string(priv) + "/probe74/out/edit74_" + std::to_string(b.dump) + ".bin", std::ios::binary);
      const World w = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
      const ObjectiveMatch m = objective_match_today(w);
      const bool ok = m.present == (b.id != 0xFFFF) && m.id == b.id && m.reg == b.reg && (!m.present || m.round == b.round) &&
                      m.state == (m.present ? 2u : 3u);
      if (!ok) std::printf("dump %d block: present %d id %x reg %x round %x, game %x %x %x\n", b.dump, m.present, m.id, m.reg, m.round, b.id, b.reg, b.round);
      CHECK(ok);
    }
    ++run;
  }
  {  // every logged day (b7/blocks74.tsv from run74.log: day, date, +8, +0xA, +0xC, +0x10) against dump 9's fixtures
    std::ifstream f(std::string(priv) + "/probe74/out/edit74_9.bin", std::ios::binary);
    World w = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
    std::ifstream tsv(std::string(priv) + "/b7/blocks74.tsv");
    int days = 0, bad = 0, gone = 0;
    for (std::string line; std::getline(tsv, line);) {
      unsigned day, date, id, reg, state, round;
      if (std::sscanf(line.c_str(), "%u %x %x %x %x %x", &day, &date, &id, &reg, &state, &round) != 6) continue;
      // A block record the dump no longer holds cannot be checked (day 179: friendly record 0x2808 freed by day 181, id 0xFFFF).
      if (id != 0xFFFF && std::none_of(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.record == id; })) {
        ++gone;
        continue;
      }
      w.date = date;
      const ObjectiveMatch m = objective_match_today(w);
      const bool game = id != 0xFFFF;
      if (m.present != game || (game && (unsigned(m.id) != id || unsigned(m.reg) != reg || m.round != round))) {
        std::printf("day %u: present %d id %x reg %x round %x, game %x %x %x\n", day, m.present, m.id, m.reg, m.round, id, reg, round);
        ++bad;
      }
      ++days;
    }
    std::printf("logged days %d checked, %d record freed (not checked), differing %d\n", days, gone, bad);
    CHECK(days > 60 && gone <= 1 && bad == 0);
    ++run;
  }
  std::printf("objectives_probe74: %d cases, %s\n", run, fails ? "FAIL" : "OK");
  return fails ? 1 : 0;
}
