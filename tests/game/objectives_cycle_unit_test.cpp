// B7a step 2: the owner-objective cycle (ml/objectives_cycle.h) on a synthetic World with stub condition classes: the reset record,
// the tier list, the season-task gate (event 1, +0x178947C, AnyActive, listing), the counter, the 30-day reset, Event19, the
// flagged evaluation's mask, the regulation-0x1E latch, the report of a condition without its input, the second-division play-off and the
// continental places (the other conditions: src/tools/oracle/spec_objectives.py); B7a 41..45: the counter rewrite,
// LgCpWin's stages and the two-leg tie outcome.
#include <algorithm>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/ml_day.h"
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
  w.calendar.assign(365, ml::CalendarRow{});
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

  // Every condition is ported but the Request of id 1. Id 40: on the day of event 27 the World's player of the year is in the club's squad.
  {
    const auto& classes = ml::objective_classes();
    for (size_t id = 0; id < 89; ++id) {
      CHECK(!classes.judge[id].name || classes.judge[id].judge);
      CHECK(!classes.request[id].name || classes.request[id].request || id == 1);
    }
    ml::World w = make_world(0x40000000u, 20);
    ml::calendar_add(w, 1, w.date);
    w.objectives[40].bits = 0x14;  // counter 5
    ml::ObjectiveDayReport rep;
    ml::objectives_day_step(w, t, none, rep);
    CHECK(rep.unsupported.empty() && (w.objectives[40].bits & 0x3FC) == 0);
    w.objectives[40].bits = 0x14;
    ml::calendar_add(w, 27, w.date);
    ml::objectives_day_step(w, t, none, rep);
    CHECK(rep.unsupported.empty() && w.objectives[40].state == 0 && (w.objectives[40].bits & 0x3FC) == 0);
    ml::ObjectiveMatch match;
    const ml::ObjectiveContext c{w, t, match, w.date, 0x4000};
    ml::JudgeResult out;
    w.players_of_year[size_t(ml::World::PlayerOfYear::Kind::World)].published[0] = {7, 0x4000, 100};
    classes.judge[40].judge(c, out);
    CHECK(!out.fires);
    w.teams[0].roster.push_back(7);
    classes.judge[40].judge(c, out);
    CHECK(out.fires && !out.unsupported);
  }

  // A second division with a play-off (ids 46, 48): asked for at the first match of the phase before it, decided once its entrants are stored.
  {
    ml::World w = make_world(0x80000000u, 20, 6);
    for (auto [id, period] : {std::pair{200, 7}, {201, 9}}) {
      ml::World::RegWords r;
      r.w308 = uint32_t(period) << 23;
      r.w30c = 5u << 7;
      r.type = period == 9 ? 3 : 1;
      w.regs.push_back({id, 0});
      w.reg_words[id] = r;
    }
    const auto& cl = ml::objective_classes();
    const ml::ObjectiveMatch first{true, 200, 2, 0, 1}, second{true, 200, 2, 1, 1};
    const auto judge = [&](size_t id, const ml::ObjectiveMatch& m) {
      ml::JudgeResult r;
      cl.judge[id].judge({w, t, m, w.date, 0x4000}, r);
      return r;
    };
    const auto request = [&](size_t id) {
      ml::RequestResult r;
      uint32_t counter = 0;
      cl.request[id].request({w, t, first, w.date, 0x4000}, r, counter);
      return std::tuple(r.achieved, r.failed, r.reg);
    };
    CHECK(judge(46, first).fires && judge(46, first).reg == 201 && !judge(46, second).fires && !judge(47, first).fires);
    CHECK(!judge(48, first).fires && request(46) == std::tuple(false, false, uint16_t(0xFFFF)));
    w.reg_words[201].w304 = 1u << 8;
    CHECK(request(46) == std::tuple(false, true, uint16_t(0xFFFF)));
    w.reg_teams[201] = {0x4000, 0x8000};
    CHECK(request(46) == std::tuple(true, false, uint16_t(201)) && judge(48, first).reg == 201);
  }

  // A continental place for next season (id 56): asked on the day of event 0x20, in December for a club outside the August-to-May zones.
  {
    ml::World w = make_world(0x40000000u, 20);
    w.date = ml::make_date(2022, 12, 28);
    const auto request = [&] {
      ml::RequestResult r;
      uint32_t counter = 0;
      ml::objective_classes().request[56].request({w, t, none, w.date, 0x4000}, r, counter);
      return std::tuple(r.achieved, r.failed, r.reg);
    };
    CHECK(request() == std::tuple(false, false, uint16_t(0xFFFF)));
    ml::calendar_add(w, 0x20, w.date);
    CHECK(request() == std::tuple(false, true, uint16_t(0xFFFF)));
    w.next_entrants[9] = {0x8000, 0x4000};
    CHECK(request() == std::tuple(true, false, uint16_t(9)));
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
    ml::calendar_add(w, 0x19, w.date);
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

  // OwnerObjective_CounterRewrite (0x140EC2880): a failed 41/42/43/45 short of its last stage gets its stage's row in +0x1C bits
  // 10..27 and +0x20 bits 0..5; at the last stage (41: 3) nothing; a stage without a row (45: 7) writes zeros.
  {
    ml::ObjectiveClasses cl;
    for (int id : {41, 45}) { cl.judge[size_t(id)] = {"stub", judge_never, nullptr}; cl.request[size_t(id)] = {"stub", nullptr, request_fail}; }
    ml::World w = make_world(0x40000000u, 20);
    OwnerObjective &a = w.objectives[41], &b = w.objectives[45];
    a.state = b.state = 1;
    a.bits = 1u << 2;   // stage 1: row {0, 1, 7, 2}
    b.bits = 7u << 2;   // no row
    a.id_bits = b.id_bits = 0xFFFFFFFFu;
    a.news = b.news = 0xFFFu;
    ml::ObjectiveDayReport rep;
    ml::objectives_event19(w, t, played, rep, cl);
    CHECK(rep.failed == (std::vector<int>{41, 45}) && rep.unsupported.empty());
    CHECK(a.id_bits == (0xF00003FFu | (0u | 1u << 6 | 7u << 12) << 10) && a.news == 0xFC2u);
    CHECK(b.id_bits == 0xF00003FFu && b.news == 0xFC0u);
    ml::World w2 = make_world(0x40000000u, 20);
    w2.objectives[41].state = 1;
    w2.objectives[41].bits = 3u << 2;
    w2.objectives[41].id_bits = 0xFFFFFFFFu;
    ml::ObjectiveDayReport rep2;
    ml::objectives_event19(w2, t, played, rep2, cl);
    CHECK(w2.objectives[41].state == 3 && w2.objectives[41].id_bits == 0xFFFFFFFFu);
  }

  // LgCpWin (id 45, real class) on a single-leg cup round: a won round 0x2E in a cup of 16 teams jumps to stage 3; of 32 it advances
  // to 1; a lost one fails; a first leg (block +0xC = 0) decides nothing.
  {
    const auto cup_world = [](uint32_t teams, int leg, int h, int a) {
      ml::World w = make_world(0x40000000u, 20);
      ml::World::RegWords cup;
      cup.w308 = 2u << 23 | teams << 16;  // period 2, +0x30A team count
      cup.type = 3;
      w.reg_words[50] = cup;
      ml::Match m;
      m.record = 0;
      m.reg = 50;
      m.round = 0x2E;
      m.date = w.date;
      m.home = 0x4000;
      m.away = 0x4001;
      m.rules.leg = leg;
      m.recorded = true;
      m.goals.home = h;
      m.goals.away = a;
      w.matches.push_back(m);
      w.objectives[45].state = 1;
      return w;
    };
    for (auto [teams, leg, h, want_state, want_stage] : {std::tuple{16u, 2, 2, 1, 3u}, {32u, 2, 2, 1, 1u}, {16u, 2, 0, 3, 0u}, {16u, 0, 0, 1, 0u}}) {
      ml::World w = cup_world(teams, leg, h, 1);
      const ml::ObjectiveMatch m = ml::objective_match_today(w);
      CHECK(m.present && m.state == uint32_t(leg) && m.round == 0x2E);
      ml::ObjectiveDayReport rep;
      ml::objectives_event19(w, t, m, rep);
      const OwnerObjective& r = w.objectives[45];
      CHECK(r.state == want_state && (r.bits >> 2 & 0xFF) == want_stage && rep.unsupported.empty());
      if (leg == 2) CHECK(r.reg == 50);
    }
  }

  // Competition_Match_TieOutcome, two legs (records 0 and 3, another tie's record between them; T1 = 0x4000, home in leg 1): aggregate, then away goals (rule on), then
  // the second leg's extra time, then its penalties; level penalties go to T1. Either leg unplayed: 3.
  {
    struct Case { int h1, a1, h2, a2, eh, ea, ph, pa; bool away; int t1; };
    for (const Case& c : {Case{1, 0, 0, 0, 0, 0, 0, 0, true, 0},    // aggregate 1-0 to T1
                          Case{2, 1, 1, 0, 0, 0, 0, 0, true, 1},    // 2-2, away goals: T2 1 (leg 1) vs T1 0 -> T2
                          Case{2, 1, 1, 0, 0, 0, 0, 0, false, 0},   // no away rule: ET and penalties level -> T1
                          Case{0, 0, 0, 0, 1, 0, 0, 0, true, 1},    // ET: T2 (home in leg 2) scores -> T2
                          Case{0, 0, 0, 0, 0, 0, 3, 4, true, 0},    // penalties 4-3 to T1 (away in leg 2)
                          Case{0, 0, 0, 0, 0, 0, 5, 5, true, 0}}) { // level penalties -> T1
      ml::World w = make_world(0x40000000u, 20);
      ml::World::RegWords ko;
      ko.type = 3;
      w.reg_words[60] = ko;
      ml::Match l1, l2;
      l1.record = 0; l2.record = 3;
      l1.reg = l2.reg = 60;
      l1.round = l2.round = 0x33;
      l1.home = l2.away = 0x4000;
      l1.away = l2.home = 0x4001;
      l1.rules.leg = 0; l2.rules.leg = 1;
      l2.rules.away_goals = c.away;
      l1.recorded = l2.recorded = true;
      l1.goals.home = c.h1; l1.goals.away = c.a1;
      l2.goals.home = c.h2; l2.goals.away = c.a2; l2.goals.et_home = c.eh; l2.goals.et_away = c.ea;
      l2.goals.pen_home = c.ph; l2.goals.pen_away = c.pa;
      ml::Match between = l2;
      between.record = 1;
      between.home = 0x4003;
      w.matches = {l1, between, l2};
      const int t1 = c.t1;
      for (uint32_t rec : {0u, 3u}) {
        CHECK(ml::team_match_outcome(w, int(rec), 0x4000) == t1);
        CHECK(ml::team_match_outcome(w, int(rec), 0x4001) == 1 - t1);
        CHECK(ml::team_match_outcome(w, int(rec), 0x4002) == 3);
      }
      w.matches[2].recorded = false;
      CHECK(ml::team_match_outcome(w, 0, 0x4000) == 3);
    }
    // The play-offs 0x41, 0x54 and 0x55: a level match is no draw. The league table decides (compared with the game in spec_day_rules.py); without one the
    // home club goes through.
    for (const int reg : {0x41, 0x54, 0x55, 60}) {
      ml::World w = make_world(0x40000000u, 20);
      w.reg_words[reg].type = 3;
      ml::Match m;
      m.reg = reg;
      m.home = 0x4000; m.away = 0x4001;
      m.rules.leg = 2;
      m.recorded = true;
      m.goals.home = m.goals.away = 1;
      w.matches = {m};
      CHECK(ml::team_match_outcome(w, 0, 0x4000) == (reg == 60 ? 2 : 0) && ml::team_match_outcome(w, 0, 0x4001) == (reg == 60 ? 2 : 1));
      w.matches[0].goals.away = 2;
      CHECK(ml::team_match_outcome(w, 0, 0x4000) == 1 && ml::team_match_outcome(w, 0, 0x4001) == 0);
    }
  }

  // The second generator (competition/xorshift_alt.h): seeding (values from an independent single-precision computation) and one step
  // by hand; OwnerWatchCpFinal (id 39) fires on a cup final when Below(2) is 0, and always without a generator.
  {
    using pes::competition::XorshiftAlt;
    CHECK((XorshiftAlt::from_seed(0).s == std::array<uint32_t, 4>{0, 19509, 19071, 2683}));
    CHECK((XorshiftAlt::from_seed(0x2F3D2).s == std::array<uint32_t, 4>{9206, 22228, 21073, 941}));
    XorshiftAlt a;
    a.s = {1, 2, 3, 4};
    CHECK(a.below(0) == 0 && a.s[0] == 1);  // n == 0: no step
    CHECK(a.below(2) == 1 && (a.s == std::array<uint32_t, 4>{2, 3, 4, 2061}));  // t = 2049, w' = (2049 >> 8) ^ 4 ^ 2049
    CHECK(pes::competition::global_alt_below(nullptr, 2) == 0);

    ml::World w = make_world(0x40000000u, 20);
    ml::World::RegWords cup;
    cup.w308 = 2u << 23;
    cup.type = 3;
    w.reg_words[50] = cup;
    ml::ObjectiveMatch fin{true, 50, 2u, 0x35u, 0};
    const auto fires = [&](XorshiftAlt* alt, const ml::ObjectiveMatch& m) {
      ml::JudgeResult out;
      ml::objective_classes().judge[39].judge(ml::ObjectiveContext{w, t, m, w.date, 0x4000, alt}, out);
      return out.fires;
    };
    CHECK(fires(nullptr, fin));
    XorshiftAlt odd;
    odd.s = {1, 2, 3, 4};  // next Below(2) = 1
    CHECK(!fires(&odd, fin) && odd.s[3] == 2061);
    ml::ObjectiveMatch semi = fin, second_leg = fin;
    semi.round = 0x34;
    second_leg.state = 1;
    CHECK(!fires(nullptr, semi) && !fires(nullptr, second_leg));
  }

  std::printf("%s\n", fails ? "objectives_cycle_unit FAIL" : "objectives_cycle_unit OK");
  return fails ? 1 : 0;
}
