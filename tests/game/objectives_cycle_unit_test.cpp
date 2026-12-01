// B7a step 2: the owner-objective cycle (ml/objectives_cycle.h) on a synthetic World with stub condition classes: the reset record,
// the tier list, the season-task gate (event 1, +0x178947C, AnyActive, listing), the counter, the 30-day reset, Event19, the
// flagged evaluation's mask, the regulation-0x1E latch, and the unsupported report of unported classes.
#include <algorithm>
#include <cstdio>

#include "ml/date.h"
#include "ml/objectives_cycle.h"

using namespace pes;
using ml::OwnerObjective;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static int judge_calls = 0;
static void judge_fire(const ml::ObjectiveContext&, ml::JudgeResult& o) {
  ++judge_calls;
  o.fires = true;
  o.team = 0x4000;
  o.reg = 9;
  o.news_param = 0x45;  // 6 bits kept: 5
  o.counter = 3;
}
static void judge_never(const ml::ObjectiveContext&, ml::JudgeResult& o) { ++judge_calls; o.counter = 7; }
static int request_calls = 0;
static void request_count(const ml::ObjectiveContext&, ml::RequestResult& r, uint32_t& counter) {  // achieved on the second call
  ++request_calls;
  r.achieved = ++counter >= 2;
  r.reg = 0x66;
}
static void request_fail(const ml::ObjectiveContext&, ml::RequestResult& r, uint32_t&) { ++request_calls; r.failed = true; }

static bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }

static ml::World make_world(uint32_t w304, uint32_t teams_in_league, int period = 1, int reg = 17) {
  ml::World w;
  ml::Team t;
  t.handle = 0x4000;
  t.user = true;
  w.teams.push_back(t);
  w.regs.push_back({reg, 0});
  ml::World::RegWords rw;
  rw.w304 = w304;
  rw.w308 = uint32_t(period) << 23;
  rw.w30c = 5u << 7 | teams_in_league;  // area 5
  w.reg_words[reg] = rw;
  w.reg_teams[reg] = {0x4000};
  w.date = ml::make_date(2022, 8, 22);
  w.day = ml::day_of_year(w.date);
  w.events.assign(366, {});
  for (size_t id = 0; id < 89; ++id) w.objectives[id].flag = id == 0 ? 0 : id <= 40 ? 1 : id <= 54 ? 2 : 0;
  return w;
}

int main() {
  ml::MlTables t;
  const ml::ObjectiveMatch none, played{true};

  // ResetRecord: state 4 untouched; the rest cleared except +0x1C bit 1 and the other definition bits.
  {
    OwnerObjective r;
    r.state = 3; r.started = 1; r.decided = 2; r.reg = 4; r.team = 5; r.squad_ref = 6; r.id_bits = 0x2207 | 55 << 2; r.news = 0xFFF; r.bits = 0x7FF;
    OwnerObjective four = r;
    four.state = 4;
    ml::reset_objective(r);
    ml::reset_objective(four);
    CHECK(r.state == 0 && r.started == ml::kDateInvalid && r.decided == ml::kDateInvalid && r.reg == 0xFFFF && r.team == 0xFFFFFFFFu);
    CHECK(r.squad_ref == 0xFFFF && r.id_bits == ((0x2207u | 55u << 2) & ~0x201u) && r.news == 0x03F && r.bits == 0x400);
    CHECK(four.state == 4 && four.decided == 2 && four.bits == 0x7FF);
  }

  // Tiers: a top division with more than 15 teams -> 1; 15 or fewer -> 2; period 11 with a period-23 regulation of its area -> 3;
  // +0x304 top bits 0x80000000 -> 4; none -> 0 (only 86..88). Regulation 0x1E drops 56..59.
  {
    ml::World w = make_world(0x40000000u, 20);
    CHECK(ml::objective_tier(w) == 1);
    const auto l = ml::objective_tier_list(w);
    CHECK(l.size() == 13 && l.front() == 55 && has(l, 57) && has(l, 64) && l.back() == 88 && !has(l, 65));
    CHECK(ml::objective_tier(make_world(0x40000000u, 15)) == 2 && ml::objective_tier_list(make_world(0x40000000u, 15)).size() == 11);
    CHECK(ml::objective_tier(make_world(0x80000000u, 20)) == 4);
    CHECK(ml::objective_tier(make_world(0, 20)) == 0 && ml::objective_tier_list(make_world(0, 20)).size() == 3);
    ml::World w11 = make_world(0x40000000u, 20, 11);
    CHECK(ml::objective_tier(w11) == 1);
    w11.regs.push_back({300, 0});
    ml::World::RegWords p23;
    p23.w308 = 23u << 23;
    p23.w30c = 5u << 7;
    w11.reg_words[300] = p23;
    CHECK(ml::objective_tier(w11) == 3 && ml::objective_tier_list(w11).front() == 73);
    // The managed club is the club job (EditData +0x1798AB0) when set: a job at a club outside the league gives no tier.
    ml::World wj = make_world(0x40000000u, 20);
    ml::Team other;
    other.handle = 0x8001;
    wj.teams.push_back(other);
    wj.club_job = 0x8001;
    CHECK(ml::objective_tier(wj) == 0);
    wj.club_job = 0x4000;
    CHECK(ml::objective_tier(wj) == 1);
    const auto l1e = ml::objective_tier_list(make_world(0x40000000u, 20, 1, 0x1E));
    CHECK(l1e.size() == 9 && !has(l1e, 56) && !has(l1e, 59) && has(l1e, 60));
  }

  // Unported classes are reported and leave the record as it was; DummyJudge (82, 86..88) is ported and never fires.
  {
    ml::World w = make_world(0x40000000u, 20);
    w.events[size_t(w.day)].push_back(1);
    w.objectives[7].bits = 0x14;  // counter 5: an unported Judge must not clear it
    ml::ObjectiveDayReport rep;
    ml::objectives_day_step(w, t, none, rep);
    CHECK(has(rep.activated, 0) == false && rep.activated.empty());
    CHECK(std::find(rep.unsupported.begin(), rep.unsupported.end(), "judge LgPo1stFixture id 7") != rep.unsupported.end());
    CHECK(std::find(rep.unsupported.begin(), rep.unsupported.end(), "judge A_Div1Top id 55") != rep.unsupported.end());
    CHECK(w.objectives[7].bits == 0x14 && w.objectives[7].state == 0);
    for (const auto& u : rep.unsupported) CHECK(u.find("DummyJudge") == std::string::npos);
  }

  // Season-task gate and activation with stub classes.
  {
    ml::ObjectiveClasses cl;
    for (int id : {5, 55, 56, 60}) { cl.judge[size_t(id)] = {"stub", judge_fire, nullptr}; cl.request[size_t(id)] = {"stub", nullptr, request_fail}; }
    cl.judge[61] = {"never", judge_never, nullptr};
    ml::World w = make_world(0x40000000u, 20);
    w.objectives[61].bits = 0x3FC;
    // No event 1 and +0x178947C set: only the event-list task 5 activates; the season tasks wait, and their counters are written 0
    // (CanActivate does not run).
    judge_calls = 0;
    ml::ObjectiveDayReport rep;
    ml::objectives_day_step(w, t, none, rep, cl);
    CHECK(rep.activated == std::vector<int>{5} && judge_calls == 1 && w.objectives[61].bits == 0);
    const OwnerObjective& r5 = w.objectives[5];
    CHECK(r5.state == 1 && r5.started == w.date && r5.team == 0x4000 && r5.reg == 9 && (r5.news >> 6 & 0x3F) == 5 && (r5.bits & 1));
    CHECK((r5.bits >> 2 & 0xFF) == 3);
    // +0x178947C clear opens the gate: 55 activates, then 56 and 60 are blocked by an active listed season task; 61 is asked (busy).
    w.scene_active = false;
    judge_calls = 0;
    ml::ObjectiveDayReport rep2;
    ml::objectives_day_step(w, t, none, rep2, cl);
    CHECK(rep2.activated == std::vector<int>{55} && w.objectives[56].state == 0 && w.objectives[60].state == 0);
    // 5 was evaluated (flag 1, id 5 is not one of EvaluateActive's flagged ids, so not here): still active. 55 (listed) failed.
    CHECK(w.objectives[5].state == 1 && rep2.failed.empty());
    ml::ObjectiveDayReport rep3;
    ml::objectives_day_step(w, t, none, rep3, cl);
    CHECK(rep3.failed == std::vector<int>{55} && w.objectives[55].state == 3 && w.objectives[55].decided == w.date);
    // A failed listed season task still blocks the others (AnyActive tests state != 0).
    CHECK(rep3.activated.empty());
  }

  // EvaluateActive's counter ids (1, 35-37, 46, 47, 50, 51) and the 30-day reset on an activation day.
  {
    ml::ObjectiveClasses cl;
    cl.judge[1] = {"stub", judge_never, nullptr};
    cl.request[1] = {"stub", nullptr, request_count};
    cl.judge[5] = {"stub", judge_fire, nullptr};
    ml::World w = make_world(0x40000000u, 20);
    w.objectives[1].state = 1;
    OwnerObjective& old = w.objectives[14];
    old.state = 3;
    old.decided = ml::make_date(2022, 7, 22);  // 31 days before 22 August
    OwnerObjective& kept = w.objectives[13];
    kept.state = 2;
    kept.decided = ml::make_date(2022, 6, 1);
    kept.id_bits = 2;  // bit 1: kept past 30 days
    OwnerObjective& recent = w.objectives[12];
    recent.state = 2;
    recent.decided = ml::make_date(2022, 7, 23);  // 30 days
    request_calls = 0;
    ml::ObjectiveDayReport rep;
    ml::objectives_day_step(w, t, none, rep, cl);
    CHECK(request_calls == 1 && w.objectives[1].state == 1 && (w.objectives[1].bits >> 2 & 0xFF) == 1 && w.objectives[1].reg == 0x66);
    CHECK(rep.activated == std::vector<int>{5} && rep.reset == std::vector<int>{14});
    CHECK(old.state == 0 && kept.state == 2 && recent.state == 2);
    ml::ObjectiveDayReport rep2;
    ml::objectives_day_step(w, t, none, rep2, cl);
    CHECK(rep2.achieved == std::vector<int>{1} && w.objectives[1].state == 2 && (w.objectives[1].bits >> 2 & 0xFF) == 2);
    CHECK(rep2.reset.empty());  // no activation day: no 30-day reset
  }

  // Event19: on an event-0x19 day the finished records and those whose own id has no Request are reset (not state 4); EvaluateFlagged
  // runs every day with a match in the block and skips ids 2, 6 and 15..34.
  {
    ml::ObjectiveClasses cl;
    for (int id : {4, 6, 38}) { cl.judge[size_t(id)] = {"stub", judge_never, nullptr}; cl.request[size_t(id)] = {"stub", nullptr, request_fail}; }
    ml::World w = make_world(0x40000000u, 20);
    for (int id : {4, 6, 38}) { w.objectives[size_t(id)].state = 1; w.objectives[size_t(id)].id_bits = uint32_t(id) << 2; }
    request_calls = 0;
    ml::ObjectiveDayReport rep;
    ml::objectives_event19(w, t, none, rep, cl);  // no match: nothing evaluated; no event 0x19: nothing reset
    CHECK(request_calls == 0 && rep.reset.empty() && rep.failed.empty());
    ml::objectives_event19(w, t, played, rep, cl);
    CHECK(request_calls == 2 && rep.failed == (std::vector<int>{4, 38}) && w.objectives[6].state == 1);
    w.events[size_t(w.day)].push_back(0x19);
    w.objectives[7].state = 4;  // id bits 0: id 0 has no Request, but state 4 is never reset
    w.objectives[8].id_bits = 8u << 2;
    w.objectives[8].state = 0;
    w.objectives[8].started = 5;
    ml::ObjectiveDayReport rep2;
    ml::objectives_event19(w, t, none, rep2, cl);
    CHECK(has(rep2.reset, 4) && has(rep2.reset, 38) && has(rep2.reset, 8) && !has(rep2.reset, 6) && !has(rep2.reset, 7));
    CHECK(w.objectives[4].state == 0 && w.objectives[6].state == 1 && w.objectives[7].state == 4 && w.objectives[8].started == ml::kDateInvalid);
  }

  // League regulation 0x1E: a season task's Judge runs once per process (the definition's latch), whatever it answered.
  {
    ml::ObjectiveClasses cl;
    cl.judge[60] = {"never", judge_never, nullptr};
    ml::World w = make_world(0x40000000u, 20, 1, 0x1E);
    w.scene_active = false;
    judge_calls = 0;
    ml::ObjectiveDayReport rep;
    ml::objectives_day_step(w, t, none, rep, cl);
    ml::objectives_day_step(w, t, none, rep, cl);
    CHECK(judge_calls == 1 && w.objective_latch[60] == 1 && (w.objectives[60].bits >> 2 & 0xFF) == 0);
  }

  std::printf("%s\n", fails ? "objectives_cycle_unit FAIL" : "objectives_cycle_unit OK");
  return fails ? 1 : 0;
}
