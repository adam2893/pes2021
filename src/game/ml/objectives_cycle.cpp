#include "ml/objectives_cycle.h"

#include <algorithm>

#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml {

namespace {

constexpr int kIds = 89;  // the cycle's loops stop at id 0x58

// menuutility::OwnerSeasonTaskJudge::DummyJudge, slot 2 0x141863350: xor al, al; ret.
void judge_dummy(const ObjectiveContext&, JudgeResult& out) { out.fires = false; }

// OwnerObjective_NextMatch_GetRegulationKind (0x140ED6CE0): the kind (Competition_Regulation_KindOf) of the block's regulation; 0xFFFF
// when the block holds no match (u16 +8).
int block_kind(const ObjectiveContext& c) { return c.match.present ? regulation_kind_of(c.w, c.match.reg) : 0xFFFF; }

// The super-cup Judges (OwnerEventListTaskJudge): ScDomestic (0x140EDA920) fires for a national super cup (the block's kind is a
// period-3 regulation), ScUefa (0x140EDA990) for kind 7; both need block +0xC != 1 and take the block's regulation.
void judge_super_cup(const ObjectiveContext& c, JudgeResult& out, bool uefa) {
  const int kind = block_kind(c);
  if (!(uefa ? kind == 7 : is_super_cup(c.w, kind)) || c.match.state == 1) return;
  out.fires = true;
  out.reg = uint16_t(c.match.reg);
}
void judge_sc_domestic(const ObjectiveContext& c, JudgeResult& out) { judge_super_cup(c, out, false); }
void judge_sc_uefa(const ObjectiveContext& c, JudgeResult& out) { judge_super_cup(c, out, true); }

// The super-cup Requests (OwnerEventListTaskRequest): with block +0xC != 0, achieved when the managed club won the cup
// (Competition_Regulation_GetKnockoutWinnerTeam), else failed. LgScWin (0x140ED9940) asks about the block's regulation itself when it
// is a super cup; UefaScWin (0x140EDBF50) about kind 7. Neither touches the counter.
void request_super_cup(const ObjectiveContext& c, RequestResult& res, int reg) {
  if (c.match.state == 0) return;
  if (knockout_winner(c.w, reg) == c.club) res.achieved = true;
  else res.failed = true;
}
void request_lg_sc_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (is_super_cup(c.w, c.match.reg)) request_super_cup(c, res, c.match.reg);  // +0xA read without the +8 test
}
void request_uefa_sc_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (block_kind(c) == 7) request_super_cup(c, res, 7);
}

// OwnerEventListTaskJudge::ICCStart (0x140ED8490): the block's regulation is period 32 (Competition_Regulation_IsType32 0x1414CF0F0)
// and its match is the competition's first (block +0x10 == 0); takes the managed club and the regulation.
bool block_is_icc(const ObjectiveContext& c) {  // Competition_Regulation_IsPeriod32 (0x140ED7060) of block +0xA
  const World::RegWords* r = c.match.reg == 0xFFFF ? nullptr : reg_of(c.w, c.match.reg);
  return r && period_of(*r) == 32;
}
void judge_icc_start(const ObjectiveContext& c, JudgeResult& out) {
  if (!block_is_icc(c) || c.match.round != 0) return;
  out.fires = true;
  out.team = c.club;
  out.reg = uint16_t(c.match.reg);
}

// OwnerEventListTaskRequest::ICCWin (0x140ED8520): block +0xA (no +8 or +0xC test) is period 32 and complete
// (Competition_Regulation_IsCompleteChecked 0x140ED6EC0); then achieved when the managed club is its leader or winner
// (OwnerObjective_Cond_IsTeamCompetitionLeader 0x140ED7690, false for an invalid club), else failed. Not complete: nothing.
void request_icc_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (!block_is_icc(c)) return;
  const std::optional<bool> done = regulation_complete(c.w, c.match.reg);
  if (!done) res.unsupported = true;
  if (!done || !*done) return;
  if (c.club != pes::competition::kInvalidTeamHandle && leader_or_winner(c.w, c.match.reg) == c.club) res.achieved = true;
  else res.failed = true;
}

// Regulation period tests by id (live table, +0x308 bits 23-28; false for an id not in it).
bool reg_period_in(const World& w, int reg, uint32_t mask) {
  const World::RegWords* r = reg == 0xFFFF ? nullptr : reg_of(w, reg);
  const int p = r ? period_of(*r) : -1;
  return p >= 0 && p < 32 && (mask >> p & 1);
}
bool block_kind_is_league(const ObjectiveContext& c) {  // Competition_Regulation_IsLeagueTypeAt (0x140ED70C0) of the block's kind
  const int kind = block_kind(c);
  return kind != 0xFFFF && reg_of(c.w, kind) && is_league_type(period_of(*reg_of(c.w, kind)));
}

// OwnerObjective_NextMatch_IsHalfSeasonRound (0x14151CAB0): the block's match (+8, +0xA set) is in a type-1 regulation without a
// parent or under a type-5 one, not a link type A (periods 7, 9, 16; Competition_Regulation_IsLinkTypeA 0x1414CF460), and its index
// +0x10 is (rounds + 1) / 2 of +0x300 bits 19-24, or 0 for a link type B (periods 8, 10, 17; 0x1414CF6C0).
bool half_season_round(const ObjectiveContext& c) {
  if (!c.match.present || c.match.id == 0xFFFF) return false;
  const World::RegWords* r = reg_of(c.w, c.match.reg);
  if (!r || r->type != 1) return false;
  if (r->w76 != -1) {
    const World::RegWords* p = reg_of(c.w, r->w76);
    if (!p || p->type != 5) return false;
  }
  if (reg_period_in(c.w, c.match.reg, 0x10280)) return false;
  const uint32_t half = reg_period_in(c.w, c.match.reg, 0x20500) ? 0 : ((r->w300 >> 19 & 0x3F) + 1) >> 1;
  return half == c.match.round;
}

// OwnerEventListTaskJudge::Lg1stFixture (0x140ED8730): the block's kind is a league type and its match the competition's first
// (+0x10 == 0); then, when the managed club's league (Competition_Team_GetLeagueRegulation mode 0) is period 11, the kind must be
// period 12 (Competition_Regulation_IsPeriod11/12 0x140ED73F0/0x140ED7440), else the match must not be the half-season round. Takes
// the league. Object +0x16 (set to 1) is copied to the out block's +0xE, which the day step does not read.
void judge_lg_1st_fixture(const ObjectiveContext& c, JudgeResult& out) {
  if (!block_kind_is_league(c) || c.match.round != 0) return;
  const int league = first_league_regulation(c.w, c.club);
  const bool ok = reg_period_in(c.w, league, 1u << 11) ? reg_period_in(c.w, block_kind(c), 1u << 12) : !half_season_round(c);
  if (!ok) return;
  out.fires = true;
  out.reg = uint16_t(league);
}

// OwnerEventListTaskRequest::Lg1stFixtureWin (0x140ED8820): the same league-type and first-match tests; then achieved when the managed
// club won the block's match (OwnerObjective_Cond_TeamWonMatch 0x140ED75A0: Competition_Match_TeamOutcome == 0), else failed.
void request_lg_1st_fixture_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (!block_kind_is_league(c) || c.match.round != 0) return;
  const std::optional<int> o = team_match_outcome(c.w, c.match.id, c.club);
  if (!o) {
    res.unsupported = true;
    return;
  }
  if (*o == 0) res.achieved = true;
  else res.failed = true;
}

// Season Requests: a regulation complete (Competition_Regulation_IsComplete) decides; achieved when `winner` is the managed club (a raw
// handle compare, no invalid-club test), else failed. An undecidable completion reports unsupported.
void request_complete_winner(const ObjectiveContext& c, RequestResult& res, int reg, uint32_t (*winner)(const World&, int)) {
  const std::optional<bool> done = regulation_complete(c.w, reg);
  if (!done) res.unsupported = true;
  if (!done || !*done) return;
  if (winner(c.w, reg) == c.club) res.achieved = true;
  else res.failed = true;
}
// OwnerSeasonTaskRequest::LeagueWin (0x140EDE7C0): the managed club's league (Competition_Team_GetLeagueRegulation mode 0) and its
// leader or winner (0x14151B3E0).
void request_league_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = first_league_regulation(c.w, c.club);
  request_complete_winner(c, res, league < 0 ? 0xFFFF : league, leader_or_winner);
}
// OwnerSeasonTaskRequest::SSCompeChamp (0x140EDEC60): record 87's own regulation (EditData +0x18192F8 +0xC; nothing when 0xFFFF) and
// its knockout winner (Competition_Regulation_GetKnockoutWinnerTeam 0x14151B2E0).
void request_ss_compe_champ(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const uint16_t reg = c.w.objectives[87].reg;
  if (reg != 0xFFFF) request_complete_winner(c, res, reg, knockout_winner);
}

// Judge / Request class per id (probe 62b's objects, classification.tsv; ids 0, 2, 3, 35, 36, 37 have none, id 40 no Request).
constexpr std::array<std::array<const char*, 2>, kIds> kClassNames = {{
    {nullptr, nullptr}, {"Start1Week", "WeekLater"}, {nullptr, nullptr}, {nullptr, nullptr},  // 0-3
    {"ScDomestic", "LgScWin"}, {"ScUefa", "UefaScWin"}, {"Lg1stFixture", "Lg1stFixtureWin"}, {"LgPo1stFixture", "LgPoWin"},  // 4-7
    {"SsGl1stFixture", "SsQFinalToSemiFinal"}, {"SsSemiFinal", "SsSemiFinalToFinal"}, {"SsFinal", "SsFinalWin"}, {"LgCpSemiFinal", "LgCpSemiFinalToFinal"},  // 8-11
    {"LgCpFinal", "LgCpFinalWin"}, {"Cwc", "CwcWin"}, {"ICCStart", "ICCWin"}, {"DerbyUpper", "DerbyDraw"},  // 12-15
    {"DerbyMid", "DerbyWin"}, {"DerbyLower", "DerbyWin"}, {"RivalUpper", "RivalDraw"}, {"RivalMid", "OwnWin"},  // 16-19
    {"RivalLower", "OwnWin"}, {"Lg3LoseTop", "NextLgWin"}, {"Lg3LoseUpper", "NextLgWin"}, {"Lg3LoseMid", "NextLgWin"},  // 20-23
    {"Lg6LoseUpper", "NextLgWin"}, {"Lg6LoseLower", "NextLgWin"}, {"Lg4Wins", "NextLgWin"}, {"Lg9Wins", "NextLgWin"},  // 24-27
    {"Lg14Wins", "NextLgWin"}, {"Lg19Wins", "NextLgWin"}, {"Lg24Wins", "NextLgWin"}, {"Lg29Wins", "NextLgWin"},  // 28-31
    {"Lg34Wins", "NextLgWin"}, {"Lg39Wins", "NextLgWin"}, {"Lg44Wins", "NextLgWin"}, {nullptr, nullptr},  // 32-35
    {nullptr, nullptr}, {nullptr, nullptr}, {"OwnerWatchSSFinal", "SsFinalWin"}, {"OwnerWatchCpFinal", "LgCpFinalWin"},  // 36-39
    {"OwnerAwardYears", nullptr}, {"SsFinal", "SsFinalWin"}, {"SsSemiFinal", "SsSemiFinalToFinal"}, {"SsQFinal", "SsQFinalToSemiFinal"},  // 40-43
    {"SsGl1StFixture", "SsGl1stFixtureNextStage"}, {"LgCpFinal", "LgCpWin"}, {"S2FirstPoEntry", "S2FirstPoEntry"}, {"S2SecondPoEntry", "S2SecondPoEntry"},  // 44-47
    {"S2FirstWin", "S2FirstWin"}, {"S2SecondWin", "S2SecondWin"}, {"SplitToUpper", "SplitToUpper"}, {"SplitNonePoToUpper", "SplitNonePoToUpper"},  // 48-51
    {"Split1St", "Split1St"}, {"Split3StLange", "Split3StLange"}, {"SplitLowwer1st", "SplitLowwer1st"}, {"A_Div1Top", "LeagueWin"},  // 52-55
    {"A_Div1Upward", "ClOrReveOrAclEntry"}, {"A_Div1UpperRegulars", "ClOrReveOrAclEntry"}, {"A_Div1UpperRegulars2", "ClOrReveOrAclEntry"}, {"A_Div1UpperRank", "ClOrReveOrAclEntry"},  // 56-59
    {"A_Div1MidRankEuro", "ElEntryTicket"}, {"A_Div1MidRankUnEuro", "League6Rank"}, {"A_Div1LowerRank", "League9Rank"}, {"A_Div1BottomDemo", "DemotionTeam"},  // 60-63
    {"A_Div1BottomUnDemo", "Low4Rank"}, {"A_Div1Top", "LeagueWin"}, {"A_Div1Upward", "ClOrReveOrAclEntry"}, {"A_Div1UpperRegulars", "ClOrReveOrAclEntry"},  // 64-67
    {"A_Div1UpperRegulars2", "ClOrReveOrAclEntry"}, {"A_Div1UpperRank", "ClOrReveOrAclEntry"}, {"B_Div1MidRankEuro", "ElEntryTicket"}, {"B_Div1MidRankUnEuro", "League6Rank"},  // 68-71
    {"B_Div1LowerRank", "Low3Rank"}, {"C_Div1Top", "LeagueWin"}, {"C_Div1Upward", "ClEntryTicket"}, {"C_Div1UpperRegulars", "ClOrReveOrAclEntry"},  // 72-75
    {"C_Div1UpperRegulars2", "ClEntryTicket"}, {"C_Div1UpperRank", "ElEntryTicket"}, {"C_Div1MidRankEuro", "ClOrReveOrAclEntry"}, {"C_Div1MidRankUnEuro", "ElEntryTicket"},  // 76-79
    {"C_Div1LowerRank", "SplitLeague"}, {"C_Div1BottomDemo", "ElEntryToPlayoff"}, {"DummyJudge", "LeagueWin"}, {"D_Div2Promo", "StepUp"},  // 80-83
    {"D_Div2Youth", "LeagueUp3Rank"}, {"D_Div2LowerRank", "League9Rank"}, {"DummyJudge", "LeagueXXRank"}, {"DummyJudge", "SSCompeChamp"},  // 84-87
    {"DummyJudge", "ClOrReveOrAclEntry"},  // 88-88
}};

ObjectiveClasses build_classes() {
  ObjectiveClasses c;
  for (size_t id = 0; id < size_t(kIds); ++id) {
    c.judge[id].name = kClassNames[id][0];
    c.request[id].name = kClassNames[id][1];
    const std::string j = c.judge[id].name ? c.judge[id].name : "", q = c.request[id].name ? c.request[id].name : "";
    if (j == "DummyJudge") c.judge[id].judge = judge_dummy;
    if (j == "ScDomestic") c.judge[id].judge = judge_sc_domestic;
    if (j == "ScUefa") c.judge[id].judge = judge_sc_uefa;
    if (j == "ICCStart") c.judge[id].judge = judge_icc_start;
    if (q == "LgScWin") c.request[id].request = request_lg_sc_win;
    if (q == "UefaScWin") c.request[id].request = request_uefa_sc_win;
    if (q == "ICCWin") c.request[id].request = request_icc_win;
    if (q == "LeagueWin") c.request[id].request = request_league_win;
    if (q == "SSCompeChamp") c.request[id].request = request_ss_compe_champ;
    if (j == "Lg1stFixture") c.judge[id].judge = judge_lg_1st_fixture;
    if (q == "Lg1stFixtureWin") c.request[id].request = request_lg_1st_fixture_win;
  }
  return c;
}

}  // namespace

ObjectiveMatch objective_match_today(const World& w) {
  const Team* u = detail::club_job_team(w);  // the managed club, as OwnerObjective_Cond_GetMatchContext finds it
  if (!u) return {};
  const uint32_t club = u->handle;
  for (const Match& m : w.matches)
    if (m.date == w.date && (m.home == club || m.away == club)) return {true, m.reg, 2u, uint32_t(m.round), int(m.record)};
  return {};
}

namespace {

bool event_today(const World& w, uint16_t kind) {  // Calendar_DayHasEvent (0x141576950): today's row holds the kind with today's date
  if (w.day < 0 || size_t(w.day) >= w.events.size()) return false;
  const auto& row = w.events[size_t(w.day)];
  return std::find(row.begin(), row.end(), kind) != row.end();
}

uint32_t managed_club(const World& w) {
  const Team* u = detail::club_job_team(w);
  return u ? u->handle : 0xFFFFFFFFu;
}

// Competition_Team_GetLeagueRegulation mode 0 of OwnerObjective_Cond_GetMatchContext's team (the managed club). -1 when none.
int user_league(const World& w) { return first_league_regulation(w, managed_club(w)); }

void set_counter(OwnerObjective& r, uint32_t c) { r.bits = (r.bits & ~0x3FCu) | (c << 2 & 0x3FCu); }

bool finished(const OwnerObjective& r) { return r.state == 2 || r.state == 3 || r.state == 5; }

std::string tag(const char* what, const char* cls, int id) { return std::string(what) + " " + (cls ? cls : "?") + " id " + std::to_string(id); }

// OwnerObjective_Evaluate (0x140EC34B0). With both objects the Request's prep and condition run; without, the result keeps the prep
// value and the counter becomes 0. False when the Request's class is not ported (nothing decided).
bool evaluate(const ObjectiveContext& c, const ObjectiveClasses& cl, int id, RequestResult& res, uint32_t* counter,
              ObjectiveDayReport& rep) {
  const ObjectiveClass& j = cl.judge[size_t(id)];
  const ObjectiveClass& q = cl.request[size_t(id)];
  if (!j.name || !q.name) {
    if (counter) *counter = 0;
    return true;
  }
  if (!q.request) {
    rep.unsupported.push_back(tag("request", q.name, id));
    return false;
  }
  // shortcut: without a counter the game's object keeps the +0x14 of its last call; 0 is passed here, upgrade if a ported class reads it.
  uint32_t cnt = counter ? *counter : 0;
  res = RequestResult{};
  q.request(c, res, cnt);
  if (res.unsupported) {
    rep.unsupported.push_back(tag("request input", q.name, id));
    return false;
  }
  if (counter) *counter = cnt;
  return true;
}

// FUN_140EC26C0: the failed ids 41, 42, 43 and 45 keep their definition fields only at counter 3, 2, 1 and 5.
bool counter_settled(int id, const OwnerObjective& r) {
  const uint32_t c = r.bits & 0x3FC;
  switch (id) {
    case 41: return c == 0xC;
    case 42: return c == 8;
    case 43: return c == 4;
    case 45: return c == 0x14;
    default: return true;
  }
}

// The result branch shared by MLObjectives_EvaluateActive and MLObjectives_EvaluateFlagged.
void apply_result(World& w, int id, const RequestResult& res, ObjectiveDayReport& rep, bool rederive = true) {
  OwnerObjective& r = w.objectives[size_t(id)];
  if (res.achieved) {
    if (r.state == OwnerObjective::Active) {
      r.state = OwnerObjective::Achieved;
      r.decided = w.date;
      r.bits |= 1;
    }
    rep.achieved.push_back(id);
  } else if (res.failed) {
    if (r.state == OwnerObjective::Active) {
      r.state = OwnerObjective::Failed;
      r.decided = w.date;
      r.bits |= 1;
    }
    rep.failed.push_back(id);
    // FUN_140EC2880 re-derives +0x20 bits 0..5 and +0x1C bits 10..27 (not ported).
    if (rederive && !counter_settled(id, r)) rep.unsupported.push_back("rederive id " + std::to_string(id));
  }
}

// FUN_140EC27A0 and OwnerObjective_CanActivate (0x140EC35A0): the Judge's prep, then for a season task (definition flag 0) in league
// regulation 0x1E a one-shot latch (OwnerObjective_Cond_AlwaysTrueScan 0x140ED6540 always gives {1, 0}, so its tests never stop
// anything and never clear the latch), then the condition. False when the class is not ported.
bool can_activate(const ObjectiveContext& c, World& w, const ObjectiveClasses& cl, int id, int league, JudgeResult& out,
                  ObjectiveDayReport& rep) {
  const ObjectiveClass& j = cl.judge[size_t(id)];
  out = JudgeResult{};
  if (!j.name) return true;  // no object: false, outputs as the caller set them
  if (!j.judge) {
    rep.unsupported.push_back(tag("judge", j.name, id));
    return false;
  }
  if (w.objectives[size_t(id)].flag == 0 && league == 0x1E) {
    if (w.objective_latch[size_t(id)]) return true;
    w.objective_latch[size_t(id)] = 1;
  }
  j.judge(c, out);
  return true;
}

}  // namespace

const ObjectiveClasses& objective_classes() {
  static const ObjectiveClasses c = build_classes();
  return c;
}

void reset_objective(OwnerObjective& r) {
  if (r.state == 4) return;
  r.state = OwnerObjective::Idle;
  r.started = r.decided = kDateInvalid;
  r.reg = 0xFFFF;
  r.team = 0xFFFFFFFFu;
  r.squad_ref = 0xFFFF;
  r.id_bits &= ~0x201u;
  r.news &= ~0xFC0u;
  r.bits &= ~0x3FFu;
}

int objective_tier(const World& w) {
  const World::RegWords* r = reg_of(w, user_league(w));
  if (!r) return 0;  // Competition_RegulationTable_GetOrBlank: a blank row
  const uint32_t kind = r->w304 & 0xC0000000u;
  if (kind == 0x80000000u) return 4;
  if (kind != 0x40000000u) return 0;
  if (period_of(*r) == 11) {  // Competition_Regulation_IsPeriod11 and Competition_Country_HasPeriod23Regulation (any regulation of its area)
    const int area = area_of(*r);
    for (const auto& [id, n] : w.regs) {
      const World::RegWords* o = reg_of(w, id);
      if (o && area_of(*o) == area && period_of(*o) == 23) return 3;
    }
  }
  return (r->w30c & 0x7F) > 15 ? 1 : 2;  // FUN_140ED7B70: +0x30C & 0x7F (team count, guess)
}

std::vector<int> objective_tier_list(const World& w) {
  std::vector<int> ids;
  switch (objective_tier(w)) {
    case 1:
      ids.push_back(55);
      if (user_league(w) != 0x1E) for (int id = 56; id <= 59; ++id) ids.push_back(id);
      for (int id = 60; id <= 64; ++id) ids.push_back(id);
      break;
    case 2: for (int id = 65; id <= 72; ++id) ids.push_back(id); break;
    case 3: for (int id = 73; id <= 81; ++id) ids.push_back(id); break;
    case 4: for (int id = 82; id <= 85; ++id) ids.push_back(id); break;
    default: break;
  }
  for (int id : {86, 87, 88}) ids.push_back(id);
  return ids;
}

void objectives_event19(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                        const ObjectiveClasses& classes) {
  if (event_today(w, 0x19)) {
    for (int id = 0; id < kIds; ++id) {
      OwnerObjective& r = w.objectives[size_t(id)];
      const uint32_t own = r.id_bits >> 2 & 0x7F;  // OwnerObjective_HasEvaluator (0x140EC2860) of the record's own id
      if (own >= uint32_t(kIds)) {
        rep.unsupported.push_back("event19 id bits " + std::to_string(own) + " at " + std::to_string(id));
        continue;
      }
      if ((finished(r) || !classes.request[own].name) && r.state != 4) {
        reset_objective(r);
        rep.reset.push_back(id);
      }
    }
  }
  // MLObjectives_EvaluateFlagged: only with a match in the block; the flagged ids except 2, 6 and 15..34 (mask 0x7FFFF8044).
  if (!match.present) return;
  const ObjectiveContext c{w, t, match, w.date, managed_club(w)};
  for (int id = 0; id < kIds; ++id) {
    OwnerObjective& r = w.objectives[size_t(id)];
    if (r.state != OwnerObjective::Active) continue;
    RequestResult res;
    if (r.flag != 0 && (id > 0x22 || !(0x7FFFF8044ull >> id & 1))) {
      uint32_t cnt = r.bits >> 2 & 0xFF;
      if (!evaluate(c, classes, id, res, &cnt, rep)) continue;
      set_counter(r, cnt);
      if (res.reg != 0xFFFF) r.reg = res.reg;
    }
    apply_result(w, id, res, rep);
  }
}

void objectives_match_tasks(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                            const ObjectiveClasses& classes) {
  if (!match.present || match.id == 0xFFFF) return;
  const ObjectiveContext c{w, t, match, w.date, managed_club(w)};
  for (int id = 0; id <= 0x22; ++id) {
    OwnerObjective& r = w.objectives[size_t(id)];
    if (r.state != OwnerObjective::Active || !(0x7FFFF8044ull >> id & 1)) continue;
    RequestResult res;
    if (!evaluate(c, classes, id, res, nullptr, rep)) continue;
    if (res.reg != 0xFFFF) r.reg = res.reg;
    apply_result(w, id, res, rep, false);
  }
}

void objectives_day_step(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                         const ObjectiveClasses& classes) {
  const ObjectiveContext c{w, t, match, w.date, managed_club(w)};
  const std::vector<int> list = objective_tier_list(w);
  const auto listed = [&](int id) { return std::find(list.begin(), list.end(), id) != list.end(); };
  const int league = user_league(w);

  // MLObjectives_EvaluateActive (0x14132D180).
  for (int id = 0; id < kIds; ++id) {
    OwnerObjective& r = w.objectives[size_t(id)];
    if (r.state != OwnerObjective::Active) continue;
    RequestResult res;
    if (r.flag == 0) {
      if (listed(id)) {
        if (!evaluate(c, classes, id, res, nullptr, rep)) continue;
        if (res.reg != 0xFFFF) r.reg = res.reg;
      }
    } else if (id == 1 || id == 35 || id == 36 || id == 37 || id == 46 || id == 47 || id == 50 || id == 51) {
      uint32_t cnt = r.bits >> 2 & 0xFF;
      if (!evaluate(c, classes, id, res, &cnt, rep)) continue;
      set_counter(r, cnt);
      if (res.reg != 0xFFFF) r.reg = res.reg;
    }
    apply_result(w, id, res, rep);
  }

  // The activations: a season task (flag 0) needs calendar event 1 today or EditData +0x178947C clear, no listed season task out of
  // state 0 (OwnerObjective_TierList_AnyActive 0x14132DAE0) and its id listed; the other tasks go straight to CanActivate.
  const bool gate = event_today(w, 1) || !w.scene_active;
  for (int id = 0; id < kIds; ++id) {
    OwnerObjective& r = w.objectives[size_t(id)];
    if (r.state != OwnerObjective::Idle) continue;
    JudgeResult jr;
    bool ask = true;
    if (r.flag == 0) {
      const bool busy = std::any_of(list.begin(), list.end(), [&](int l) {
        const OwnerObjective& o = w.objectives[size_t(l)];
        return o.flag == 0 && o.state != OwnerObjective::Idle;
      });
      ask = gate && !busy && listed(id);
    }
    if (ask && !can_activate(c, w, classes, id, league, jr, rep)) continue;
    set_counter(r, jr.counter);  // written whether or not CanActivate ran (0 then)
    if (!jr.fires) continue;
    if (r.state != 4) {
      r.state = OwnerObjective::Active;
      r.started = w.date;
      r.reg = jr.reg;
      r.team = jr.team;
      r.squad_ref = jr.squad_ref;
      r.news = (r.news & ~0xFC0u) | (jr.news_param << 6 & 0xFC0u);
      r.bits |= 1;
    }
    rep.activated.push_back(id);
    if (jr.reset36) reset_objective(w.objectives[36]);
    for (int k = 0; k < kIds; ++k) {  // finished records more than 30 days old, unless kept (+0x1C bit 1)
      OwnerObjective& o = w.objectives[size_t(k)];
      if (finished(o) && !(o.id_bits >> 1 & 1) && days_between(w.date, o.decided) > 30) {
        reset_objective(o);
        rep.reset.push_back(k);
      }
    }
  }
}

}  // namespace pes::ml
