// B7a step 5: the objective cycle against probe 43's near-daily dumps (private-reference/probe43, season 2021-22; FINDINGS "B7a step 5").
// Each dump is taken at the DAY breakpoint, after that day's MLObjectives_DayStep and before its evaluation (dump 10, 11 Aug: id 5 active
// from 11 Aug, decided in dump 11). So:
//  - activation on day N: dump N's World with the records of the dump before, objectives_day_step -> dump N's records;
//  - result on day N: the day's match is not yet played in dump N (it is recorded in the next dump), so the next dump's World with
//    dump N's date, day and records, objectives_event19 (EvaluateFlagged) and objectives_match_tasks -> the next dump's records;
//  - 30-day reset on an activation day: as activation, with a stub Judge firing for the id the game activated that day (41, 26: their
//    classes are not ported), so only the reset rule is under test there.
// Only the ported ids (4, 5, 6, 14) are compared. Skips (77) without PES_PRIVATE.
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

static std::string priv;

static bool load(int n, World& w) {
  std::ifstream f(priv + "/probe43/edit43_" + std::to_string(n) + ".bin", std::ios::binary);
  const std::vector<uint8_t> raw{std::istreambuf_iterator<char>(f), {}};
  if (raw.empty()) return false;
  w = pes::platform::load_ml_world(raw);
  return true;
}

static bool same(const OwnerObjective& a, const OwnerObjective& b) {
  return a.state == b.state && a.started == b.started && a.decided == b.decided && a.reg == b.reg;
}

static void compare(const char* what, int dump, const World& got, const World& want) {
  for (int id : {4, 5, 6, 14}) {
    const OwnerObjective &g = got.objectives[size_t(id)], &e = want.objectives[size_t(id)];
    if (!same(g, e))
      std::printf("%s dump %d id %d: state %d start %08x decided %08x reg %04x, game %d %08x %08x %04x\n", what, dump, id, g.state,
                  g.started, g.decided, g.reg, e.state, e.started, e.decided, e.reg);
    CHECK(same(g, e));
  }
}

int main() {
  const char* p = std::getenv("PES_PRIVATE");
  if (!p) { std::printf("PES_PRIVATE needed, skipped\n"); return 77; }
  priv = p;
  MlTables t;
  int run = 0;

  // Activations: (dump of the day, dump before it). 11 Aug id 5 (UEFA super cup), 16 Aug id 4 (domestic super cup), 22 Aug id 6.
  for (auto [n, before] : {std::pair{10, 9}, {15, 14}, {21, 20}}) {
    World w, b, want;
    if (!load(n, w) || !load(before, b) || !load(n, want)) { std::printf("missing dumps, skipped\n"); return 77; }
    w.objectives = b.objectives;
    ObjectiveDayReport rep;
    objectives_day_step(w, t, objective_match_today(w), rep);
    compare("activation", n, w, want);
    ++run;
  }

  // Results: the day's dump, then the next. 8 Aug id 14 failed (ICC not won), 11 Aug id 5 failed, 16 Aug id 4 and 22 Aug id 6
  // achieved.
  for (auto [n, next] : {std::pair{7, 8}, {10, 11}, {15, 16}, {21, 22}}) {
    World w, cur, want;
    if (!load(n, cur) || !load(next, w) || !load(next, want)) { std::printf("missing dumps, skipped\n"); return 77; }
    w.date = cur.date;
    w.day = cur.day;
    w.objectives = cur.objectives;
    ObjectiveDayReport rep;
    // EvaluateFlagged (day driver) and EvaluateMatchTasks (after the user's match): disjoint id sets, so their order does not matter here.
    objectives_event19(w, t, objective_match_today(w), rep);
    objectives_match_tasks(w, t, objective_match_today(w), rep);
    for (const auto& u : rep.unsupported) if (u.find(" id 4") != std::string::npos || u.find(" id 5") != std::string::npos ||
        u.find(" id 6") != std::string::npos || u.find(" id 14") != std::string::npos) std::printf("dump %d: %s\n", n, u.c_str());
    compare("result", n, w, want);
    ++run;
  }

  // 30-day resets: 15 Sep (dump 34, id 41 activated: 5 and 14 reset, 4 kept at exactly 30 days) and 26 Sep (dump 40, id 26
  // activated: 4 and 6 reset).
  struct Reset { int n, before, id; uint16_t reg; };
  for (const Reset& r : {Reset{34, 33, 41, 0x0C03}, Reset{40, 39, 26, 0x0011}}) {
    World w, b, want;
    if (!load(r.n, w) || !load(r.before, b) || !load(r.n, want)) { std::printf("missing dumps, skipped\n"); return 77; }
    w.objectives = b.objectives;
    static uint16_t stub_reg;
    stub_reg = r.reg;
    ObjectiveClasses cl = objective_classes();
    cl.judge[size_t(r.id)].judge = [](const ObjectiveContext&, JudgeResult& out) { out.fires = true; out.reg = stub_reg; };
    ObjectiveDayReport rep;
    objectives_day_step(w, t, objective_match_today(w), rep, cl);
    bool fired = false;
    for (int a : rep.activated) fired |= a == r.id;
    CHECK(fired);
    compare("reset", r.n, w, want);
    ++run;
  }

  // Season Requests (probe 40, 2020-21 season end): dump 1 (30 May) 55 achieved on 26 May (league won) and 87 active (UCL final not
  // played): LeagueWin achieved, SSCompeChamp nothing; dump 2 (1 June) 87 achieved that day: SSCompeChamp achieved. Probe 43 dump 1
  // (2 Aug): both active, nothing. (All 284 dumps with 55 or 87 active or decided: private-reference/b7/season_diag.txt, 0 mismatches.)
  {
    struct Season { const char* path; bool ach55, ach87; };
    for (const Season& s : {Season{"/probe40/edit40_1.bin", true, false}, Season{"/probe40/edit40_2.bin", true, true},
                            Season{"/probe43/edit43_1.bin", false, false}}) {
      std::ifstream f(priv + s.path, std::ios::binary);
      const std::vector<uint8_t> raw{std::istreambuf_iterator<char>(f), {}};
      if (raw.empty()) { std::printf("missing %s, skipped\n", s.path); return 77; }
      const World w = pes::platform::load_ml_world(raw);
      const ObjectiveMatch m = objective_match_today(w);
      const ObjectiveContext c{w, t, m, w.date, w.club_job};
      for (auto [id, ach] : {std::pair{55, s.ach55}, {87, s.ach87}}) {
        RequestResult res;
        uint32_t cnt = 0;
        objective_classes().request[size_t(id)].request(c, res, cnt);
        if (res.achieved != ach || res.failed || res.unsupported)
          std::printf("%s id %d: achieved %d failed %d unsupported %d, game %d\n", s.path, id, res.achieved, res.failed, res.unsupported, ach);
        CHECK(res.achieved == ach && !res.failed && !res.unsupported);
      }
      ++run;
    }
  }

  std::printf("objectives_probe43: %d cases, %s\n", run, fails ? "FAIL" : "OK");
  return fails ? 1 : 0;
}
