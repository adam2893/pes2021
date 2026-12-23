// Owner-objective conditions of the league phases and play-offs (event-list ids 46..54), the season tasks (ids 55..88) and four single
// ones (1, 7, 38, 40). Read 2026-12-24 (IDA); every class is compared with the original program by src/tools/oracle/spec_objectives.py.
//
// Shared inputs: the managed club's league is Competition_Team_GetLeagueRegulation mode 0 of OwnerObjective_Cond_GetMatchContext's team;
// `rank` is OwnerObjective_Cond_GetOwnerRatingRank in it, unsigned, 0 when the club is not listed, which passes "rank <= 2".
// OwnerObjective_Cond_AlwaysTrueScan (0x140ED6540) always gives {1, 0}: branches that need its second byte never run and are left out.
#include <algorithm>
#include <initializer_list>

#include "competition/xorshift_alt.h"
#include "ml/calendar.h"
#include "ml/career_contracts.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/objectives_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml::detail {

namespace {

constexpr uint32_t period_bit(int p) { return 1u << p; }
constexpr uint32_t kPeriods6To10 = 0x7C0;  // Competition_Regulation_IsPeriod6To10 (0x140ED7120)

int league_of(const ObjectiveContext& c) {
  const int l = first_league_regulation(c.w, c.club);
  return l < 0 ? 0xFFFF : l;
}

// Competition_Country_FindRegulationByPeriod9 / 10 / 13 / 23 (0x140ED7810, 0x140ED7930, 0x140ED7A50, 0x140ED66A0): the first regulation
// of the regulation's country (+0x30C bits 7-12; 0 when it is not in the table) with that period; 0xFFFF when none.
int country_regulation(const World& w, int reg, int period) {
  const World::RegWords* own = reg_of(w, reg);
  const int area = own ? area_of(*own) : 0;
  for (const auto& [id, teams] : w.regs)
    if (const World::RegWords* o = reg_of(w, id); o && area_of(*o) == area && period_of(*o) == period) return id;
  return 0xFFFF;
}

// 0x141547490 on the regulation's live list (Competition_Regulation_GetTeams).
bool lists_club(const ObjectiveContext& c, int reg) {
  if (reg == 0xFFFF || c.club == pes::competition::kInvalidTeamHandle) return false;
  const auto it = c.w.reg_teams.find(reg);
  return it != c.w.reg_teams.end() && std::find(it->second.begin(), it->second.end(), c.club) != it->second.end();
}

// Competition_Regulation_Get304b8 (0x140ED7040): the regulation's entrants are stored (+0x304 bit 8). False for 0xFFFF: the game's out
// value is 0xFF00 there, whose low byte is 0.
bool entrants_stored(const World& w, int reg) {
  const World::RegWords* r = reg == 0xFFFF ? nullptr : reg_of(w, reg);
  return r && (r->w304 >> 8 & 1);
}

// Competition_Team_IsInCategory (0x14151D440): a regulation of one of the kinds (+0x80) whose parent, or itself, lists the club.
bool in_category(const ObjectiveContext& c, std::initializer_list<int> kinds) {
  for (const auto& [id, r] : c.w.reg_words)
    if (std::find(kinds.begin(), kinds.end(), r.kind) != kinds.end() && lists_club(c, regulation_parent_or_self(c.w, id))) return true;
  return false;
}

// Competition_Team_Confederation (0x1415111C0) of a club: the confederation group of its league. shortcut: a club without a league is
// looked up by nation in the game; a managed club has a league.
int confederation(const ObjectiveContext& c) { return confederation_group(c.w, league_of(c)); }
int confederation_cup(const ObjectiveContext& c) {
  const int conf = confederation(c);
  return conf == 0 ? 4 : conf == 2 ? 16 : 10;
}

// The position (standings +4) of the club in a regulation's table, 0 when it is not in it.
uint32_t position_of(const ObjectiveContext& c, int reg) {
  const auto table = reg_table(c.w, reg);
  for (size_t i = 0; i < table.size(); ++i)
    if (table[i].team == c.club) return uint32_t(i + 1);
  return 0;
}

// 0x14151DD70: a knockout regulation (type 3) lists the club and it has lost no tie of it. nullopt when a tie is not modelled.
std::optional<bool> alive_in_cup(const ObjectiveContext& c, int reg) {
  const World::RegWords* r = reg_of(c.w, reg);
  if (!r || r->type != 3 || !lists_club(c, reg)) return false;
  for (const Match& m : c.w.matches) {
    if (m.reg != reg || (m.home != c.club && m.away != c.club)) continue;
    const std::optional<int> o = team_match_outcome(c.w, int(m.record), c.club);
    if (!o) return std::nullopt;
    if (*o == 1) return false;
  }
  return true;
}

void decide(RequestResult& res, bool achieved) { (achieved ? res.achieved : res.failed) = true; }

// The knockout Requests: `winner` is the club -> achieved, else failed once it is out of the regulation.
void decide_cup(const ObjectiveContext& c, RequestResult& res, int reg, uint32_t winner) {
  if (winner == c.club) {
    res.achieved = true;
    return;
  }
  const std::optional<bool> alive = alive_in_cup(c, reg);
  if (!alive) res.unsupported = true;
  else if (!*alive) res.failed = true;
}

// ---- Single tasks ----

// OwnerEventListTaskJudge::Start1Week (0x140EDBEB0, id 1): EditData +0x1795D24, set when the manager takes over another club.
// shortcut: the port has no club change (S1e) and the byte is 0 in all 533 captures: never fires.
void judge_start_1_week(const ObjectiveContext&, JudgeResult& out) { out.fires = false; }

// OwnerEventListTaskJudge::LgPo1stFixture (0x140ED9810, id 7) and OwnerEventListTaskRequest::LgPoWin (0x140ED9870): the block's kind is a
// period-4 regulation, the play-off for promotion.
void judge_lg_po_1st_fixture(const ObjectiveContext& c, JudgeResult& out) {
  if (!reg_period_in(c.w, block_kind(c), period_bit(4))) return;
  out.fires = true;
  out.reg = uint16_t(c.match.reg);
}
void request_lg_po_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int reg = c.w.objectives[7].reg;
  if (reg_period_in(c.w, reg, period_bit(4))) decide_cup(c, res, reg, knockout_winner(c.w, reg));
}

// OwnerEventListTaskJudge::OwnerWatchSSFinal (0x140ED9C90, id 38): the final (round 0x35) of a continental competition, block +0xC != 1,
// then Random_GlobalAlt_Below(2) == 0. fidelity: behavioural, as OwnerWatchCpFinal.
void judge_owner_watch_ss_final(const ObjectiveContext& c, JudgeResult& out) {
  if (!kind_in_set(c, block_kind(c)) || c.match.round != 0x35 || c.match.state == 1) return;
  out.fires = pes::competition::global_alt_below(c.alt, 2) == 0;
}

// OwnerEventListTaskJudge::OwnerAwardYears (0x140ED9B80, id 40): on the day of calendar event 27 the player of the year (EditData
// +0x1824480) is in the club's squad. The season awards are not modelled (S1d / S1e, obligation D2): reported on that day only.
void judge_owner_award_years(const ObjectiveContext& c, JudgeResult& out) { out.unsupported = calendar_has_event(c.w, 27, c.w.date); }

// ---- Second-division play-offs (leagues of periods 6..10) ----

// Judge S2FirstPoEntry / S2SecondPoEntry (0x140EDA2C0 / 0x140EDA600, ids 46, 47): the first match of the period 7 / 8 phase in a country
// with a period 9 / 10 play-off. Takes the play-off.
template <int playoff>
void judge_s2_po_entry(const ObjectiveContext& c, JudgeResult& out) {
  const int league = league_of(c), po = country_regulation(c.w, league, playoff);
  if (!reg_period_in(c.w, league, kPeriods6To10) || po == 0xFFFF) return;
  if (!reg_period_in(c.w, c.match.reg, period_bit(playoff - 2)) || c.match.round != 0) return;
  out.fires = true;
  out.reg = uint16_t(po);
}
// Request S2FirstPoEntry / S2SecondPoEntry (0x140EDA3A0 / 0x140EDA6E0): decided once the play-off's entrants are stored.
template <int playoff>
void request_s2_po_entry(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c), po = country_regulation(c.w, league, playoff);
  if (!reg_period_in(c.w, league, kPeriods6To10) || !entrants_stored(c.w, po)) return;
  decide(res, lists_club(c, po));
  if (res.achieved) res.reg = uint16_t(po);
}
// Judge S2FirstWin / S2SecondWin (0x140EDA470 / 0x140EDA790, ids 48, 49): the play-off is not complete and lists the club.
template <int playoff>
void judge_s2_win(const ObjectiveContext& c, JudgeResult& out) {
  const int league = league_of(c), po = country_regulation(c.w, league, playoff);
  if (!reg_period_in(c.w, league, kPeriods6To10) || po == 0xFFFF || regulation_complete(c.w, po) || !lists_club(c, po)) return;
  out.fires = true;
  out.reg = uint16_t(po);
}
// Request S2FirstWin / S2SecondWin (0x140EDA540 / 0x140EDA860): the block's kind is the play-off's period.
template <int playoff>
void request_s2_win(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c), po = country_regulation(c.w, league, playoff);
  if (!reg_period_in(c.w, league, kPeriods6To10) || !reg_period_in(c.w, block_kind(c), period_bit(playoff))) return;
  decide_cup(c, res, po, leader_or_winner(c.w, po));
}

// ---- Split leagues (period 11; phase 12, then 13 the upper half, 14 and 15 the lower) ----

// Judge SplitToUpper / SplitNonePoToUpper (0x140EDB040 / 0x140EDAED0, ids 50, 51): the first match of the first phase, for a club rated
// 1st to 6th / 7th or lower (in a country without a period-23 play-off). Takes the upper half's regulation, else the league.
template <bool none_po>
void judge_split_to_upper(const ObjectiveContext& c, JudgeResult& out) {
  const int league = league_of(c);
  if (!reg_period_in(c.w, league, period_bit(11)) || !reg_period_in(c.w, block_kind(c), period_bit(12)) || c.match.round != 0) return;
  if (none_po && country_regulation(c.w, league, 23) != 0xFFFF) return;
  const uint32_t rank = owner_rating_rank(c, league);
  if (none_po ? rank < 7 : rank - 1u > 5) return;
  const int upper = country_regulation(c.w, league, 13);
  out.fires = true;
  out.reg = uint16_t(upper != 0xFFFF ? upper : league);
}
// Request SplitToUpper (0x140EDB130; with_reg false: SplitNonePoToUpper 0x140EDAFD0 and SplitLeague 0x140EDED20, which drop the
// regulation): decided once the upper half's entrants are stored.
template <bool with_reg>
void request_split_to_upper(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c), upper = country_regulation(c.w, league, 13);
  if (!reg_period_in(c.w, league, period_bit(11)) || !entrants_stored(c.w, upper)) return;
  decide(res, lists_club(c, upper));
  if (with_reg && res.achieved) res.reg = uint16_t(upper);
}

// Split1St / Split3StLange / SplitLowwer1st (Judges 0x140EDAA00 / 0x140EDABA0 / 0x140EDAD40, ids 52..54): the first match of the upper
// half for a club rated 1st to 3rd / 4th or lower, or of a lower half. Requests (0x140EDAAD0 / 0x140EDAC70 / 0x140EDAE00): that half
// complete, position 1 / up to 3 / 1.
constexpr uint32_t kUpperHalf = period_bit(13), kLowerHalf = period_bit(14) | period_bit(15);
template <int id>
void judge_split_half(const ObjectiveContext& c, JudgeResult& out) {
  const int league = league_of(c);
  if (!reg_period_in(c.w, league, period_bit(11)) || c.match.round != 0) return;
  if (!reg_period_in(c.w, block_kind(c), id == 54 ? kLowerHalf : kUpperHalf)) return;
  const uint32_t rank = id == 54 ? 0 : owner_rating_rank(c, league);
  if (id == 52 && rank - 1u > 2) return;
  if (id == 53 && rank <= 3) return;
  out.fires = true;
  out.reg = uint16_t(c.match.reg);
  if (id == 53) out.news_param = 3;
}
template <int id>
void request_split_half(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int kind = block_kind(c);
  if (!reg_period_in(c.w, league_of(c), period_bit(11)) || !reg_period_in(c.w, kind, id == 54 ? kLowerHalf : kUpperHalf)) return;
  if (!regulation_complete(c.w, kind)) return;
  const uint32_t position = position_of(c, kind);
  decide(res, id == 53 ? position <= 3 : position == 1);
  if (res.achieved) res.reg = uint16_t(kind);
}

// ---- Season tasks: Judges ----

struct Season {
  int league = 0xFFFF;
  uint32_t rank = 0;   // 1 the best rated club of the league, 0 not listed
  uint32_t clubs = 0;  // +0x308 bits 16-22
  uint32_t tier = 0;   // +0x304 bits 30-31: 1 a first division, 2 a second
  bool europe = false;  // +0x300 bits 25-28 are 1
  int below = -1;
};
Season season_of(const ObjectiveContext& c) {
  Season s;
  s.league = league_of(c);
  s.rank = owner_rating_rank(c, s.league);
  if (const World::RegWords* r = reg_of(c.w, s.league)) {
    s.clubs = r->w308 >> 16 & 0x7F;
    s.tier = r->w304 >> 30;
    s.europe = conf_of(*r) == 1;
    s.below = r->below;
  }
  return s;
}
// The setup's calendar type (EditData +0x1795D20). It is stored once, from the club's league; the club keeps its country, so the type of
// its league today is the same value.
int setup_calendar(const ObjectiveContext& c) { return user_calendar_type(c.w, c.t, c.club); }

void fire(JudgeResult& out, int reg, uint32_t news = 0) {
  out.fires = true;
  out.reg = uint16_t(reg);
  out.news_param = news;
}

// The place a club in a continental competition should reach again, by the first kind that lists it (0x140EDC7C0, 0x140EDC960).
int same_cup_again(const ObjectiveContext& c) { return in_category(c, {2, 3}) ? 4 : in_category(c, {5}) ? 10 : 16; }

// A_Div1Top 0x140EDC590 (55, 65), A_Div1Upward 0x140EDCB00 (56, 66), A_Div1UpperRegulars 0x140EDC960 (57, 67), A_Div1UpperRegulars2
// 0x140EDC7C0 (58, 68), A_Div1UpperRank 0x140EDC6B0 (59, 69).
void judge_a_top(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank <= 2 && s.tier == 1 && in_category(c, {2, 3, 5, 8})) fire(out, s.league);
}
void judge_a_upward(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank <= 2 && s.tier == 1 && !in_category(c, {2, 3, 5, 8})) fire(out, confederation_cup(c));
}
template <bool late>  // calendar types 0 and 1, or 2 and 3
void judge_a_upper_regulars(const ObjectiveContext& c, JudgeResult& out) {
  const int calendar = setup_calendar(c);
  if (late ? calendar < 2 || calendar > 3 : calendar < 0 || calendar > 1) return;
  const Season s = season_of(c);
  if (s.rank - 3u <= 2 && s.tier == 1 && in_category(c, {2, 3, 5, 8})) fire(out, same_cup_again(c));
}
void judge_a_upper_rank(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank - 3u <= 2 && s.tier == 1 && !in_category(c, {2, 3, 5, 8})) fire(out, confederation_cup(c));
}
// A_Div1MidRankEuro 0x140EDC3B0 (60), A_Div1MidRankUnEuro 0x140EDC4A0 (61), A_Div1LowerRank 0x140EDC2C0 (62), A_Div1BottomDemo
// 0x140EDC080 (63), A_Div1BottomUnDemo 0x140EDC190 (64).
template <bool europe>
void judge_a_mid(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank - 6u <= 2 && s.tier == 1 && s.europe == europe) fire(out, europe ? 6 : s.league, europe ? 0 : 6);
}
void judge_a_lower(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= 9 && s.rank < s.clubs - 3 && s.tier == 1) fire(out, s.league, 9);
}
template <bool relegation>
void judge_a_bottom(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= s.clubs - 3 && s.tier == 1 && (s.below != -1) == relegation) fire(out, s.league, relegation ? 0 : s.clubs - 4);
}
// B_Div1MidRankEuro 0x140EDCDD0 (70), B_Div1MidRankUnEuro 0x140EDCEF0 (71), B_Div1LowerRank 0x140EDCCF0 (72).
template <bool europe>
void judge_b_mid(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= 6 && s.rank < s.clubs - 2 && s.tier == 1 && s.europe == europe) fire(out, europe ? 6 : s.league, europe ? 0 : 6);
}
void judge_b_lower(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= s.clubs - 2 && s.tier == 1) fire(out, s.league, s.clubs - 3);
}
// C_Div1Top 0x140EDD580 (73), C_Div1Upward 0x140EDDA10 (74), C_Div1UpperRegulars 0x140EDD960 (75), C_Div1UpperRegulars2 0x140EDD7E0 (76),
// C_Div1UpperRank 0x140EDD6B0 (77), C_Div1MidRankEuro 0x140EDD240 (78), C_Div1MidRankUnEuro 0x140EDD400 (79), C_Div1LowerRank
// 0x140EDD120 (80), C_Div1BottomDemo 0x140EDD010 (81): split leagues with a period-23 play-off.
void judge_c_top(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.tier == 1 && s.rank <= 2 && in_category(c, {2, 3})) fire(out, s.league);
}
void judge_c_upward(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.tier == 1 && s.rank <= 2 && !in_category(c, {2, 3})) fire(out, 4);
}
bool calendar_is(const ObjectiveContext& c, bool august) {  // types 0 and 3, or 1 and 2
  const int type = setup_calendar(c);
  return august ? type == 0 || type == 3 : type == 1 || type == 2;
}
template <bool august>
void judge_c_upper_regulars(const ObjectiveContext& c, JudgeResult& out) {
  if (calendar_is(c, august) && season_of(c).rank - 3u <= 3 && in_category(c, {2, 3})) fire(out, 4);
}
void judge_c_upper_rank(const ObjectiveContext& c, JudgeResult& out) {
  if (season_of(c).rank - 3u <= 3 && !in_category(c, {2, 3})) fire(out, 6);
}
template <bool august>
void judge_c_mid(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (calendar_is(c, august) && s.rank >= 7 && s.rank <= s.clubs - 2 && s.tier == 1 && in_category(c, {2, 3})) fire(out, august ? 4 : 6);
}
void judge_c_lower(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= 7 && s.rank < s.clubs - 2 && s.tier == 1 && !in_category(c, {2, 3})) fire(out, country_regulation(c.w, s.league, 13));
}
void judge_c_bottom(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank < s.clubs - 2 || s.tier != 1) return;
  const int playoff = country_regulation(c.w, s.league, 23);
  fire(out, playoff != 0xFFFF ? playoff : s.league, s.clubs - 3);
}
// D_Div2Promo 0x140EDDE00 (83), D_Div2Youth 0x140EDDE80 (84), D_Div2LowerRank 0x140EDDD90 (85). Team_IsParentPairInLeague19or80
// (0x1415719D0): a reserve side in league 19 or 80 whose parent club plays in one of them too.
bool reserve_pair(const ObjectiveContext& c) {
  const Team* t = c.w.team_of(c.club);
  return t && t->parent != pes::competition::kInvalidTeamHandle && league_regulation_19_or_80(c.w, c.club) && league_regulation_19_or_80(c.w, t->parent);
}
template <bool reserve>
void judge_d_upper(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank <= 10 && reserve_pair(c) == reserve) fire(out, s.league, reserve ? 3 : 0);
}
void judge_d_lower(const ObjectiveContext& c, JudgeResult& out) {
  const Season s = season_of(c);
  if (s.rank >= 11) fire(out, s.league, 9);
}

// ---- Season tasks: Requests (the object's +0xC flag is 0 in OwnerObjective_Evaluate; its other branch belongs to another use) ----

// OwnerObjective_Cond_MonthGateIcc6Else12 (0x140ED6630): the day of calendar event 0x20 in June for an August-to-May club
// (Competition_Team_IccEligible), in December for the others.
bool month_gate(const ObjectiveContext& c) {
  return calendar_has_event(c.w, 0x20, c.w.date) && int(c.w.date >> 16 & 0xFF) == (icc_eligible(c.w, c.t, c.club) ? 6 : 12);
}
// The club is stored as an entrant of a regulation for next season. The game reads the club's four entries (team +0x428), which hold
// the regulations whose stored list has the club (547 captures, all clubs: equal but during the 1 January build).
bool enters_next_season(const ObjectiveContext& c, std::initializer_list<int> regs, int* found = nullptr) {
  for (int reg : regs) {
    const auto it = c.w.next_entrants.find(reg);
    if (it == c.w.next_entrants.end() || std::find(it->second.begin(), it->second.end(), c.club) == it->second.end()) continue;
    if (found) *found = reg;  // no capture has a club in two of the regulations asked for
    return true;
  }
  return false;
}
// ClOrReveOrAclEntry 0x140EDDC20, ElEntryTicket 0x140EDE010, ClEntryTicket 0x140EDDB40.
void request_cl_libertadores_acl(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (!month_gate(c)) return;
  int reg = 0xFFFF;
  decide(res, enters_next_season(c, {3, 2, 9, 8, 15}, &reg));
  res.reg = uint16_t(reg);
}
void request_el_ticket(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (month_gate(c)) decide(res, enters_next_season(c, {3, 2, 5}));
}
void request_cl_ticket(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  if (month_gate(c)) decide(res, enters_next_season(c, {3, 2}));
}
// LeagueUp3Rank 0x140EDE6B0, League6Rank 0x140EDE3D0, League9Rank 0x140EDE540: the league complete, position up to N.
template <uint32_t last>
void request_league_position(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c);
  if (regulation_complete(c.w, league)) decide(res, position_of(c, league) <= last);
}
// Low4Rank 0x140EDEB10, Low3Rank 0x140EDE9C0: not among the last N places.
template <int last>
void request_not_last(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c);
  if (!regulation_complete(c.w, league)) return;
  decide(res, int(position_of(c, league)) <= int(reg_of(c.w, league)->w308 >> 16 & 0x7F) - last);
}
// LeagueXXRank 0x140EDE860 (id 86): while record 86 is active, the position it asks for (+0x20 bits 6-11).
void request_league_xx(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const OwnerObjective& r = c.w.objectives[86];
  const int league = league_of(c);
  if (r.state == OwnerObjective::Active && regulation_complete(c.w, league)) decide(res, position_of(c, league) <= (r.news >> 6 & 0x3F));
}
// DemotionTeam 0x140EDDF00: the league complete; failed in the relegation zone (Competition_Standings_IsTeamInRelegationZone 0x141546F40:
// a league with a division below, the last N of the table, N the kick-off row's +0x34).
void request_demotion(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c);
  if (!regulation_complete(c.w, league)) return;
  const auto* row = c.t.kickoff.find(league);
  const size_t clubs = reg_table(c.w, league).size(), position = position_of(c, league);
  const bool zone = reg_of(c.w, league)->below != -1 && row && position != 0 && position + size_t(row->relegated) > clubs;
  decide(res, !zone);
}
// Competition_Standings_IsTeamPromoted (0x141547B60) of the club in its second-division league: the play-off winner, then the table from
// the top without reserve sides, up to the kick-off row's +0x30 clubs in all.
bool promoted(const ObjectiveContext& c, int league, int playoff) {
  const World::RegWords* r = reg_of(c.w, league);
  if (!r || r->w304 >> 30 != 2) return false;
  int up = 0;
  uint32_t winner = pes::competition::kInvalidTeamHandle;
  if (playoff != 0xFFFF && (winner = knockout_winner(c.w, playoff)) != pes::competition::kInvalidTeamHandle) {
    if (winner == c.club) return true;
    up = 1;
  }
  const auto* row = c.t.kickoff.find(league);
  for (const auto& place : reg_table(c.w, league)) {
    if (!row || up >= row->promoted) break;
    const Team* t = place.team == winner ? nullptr : c.w.team_of(place.team);
    if (!t || t->parent != pes::competition::kInvalidTeamHandle) continue;
    if (place.team == c.club) return true;
    ++up;
  }
  return false;
}
// StepUp 0x140EDEDC0: the league's promotion play-off (Competition_Regulation_FindPromotionPlayoff 0x1415437A0: period 4, same country, for a
// second division) is complete, or the league itself when it has none.
void request_step_up(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c);
  const World::RegWords* r = reg_of(c.w, league);
  const int playoff = r && r->w304 >> 30 == 2 ? country_regulation(c.w, league, 4) : 0xFFFF;
  if (regulation_complete(c.w, playoff != 0xFFFF ? playoff : league)) decide(res, promoted(c, league, playoff));
}
// ElEntryToPlayoff 0x140EDE0F0: a place in the country's period-23 play-off achieves it; on the month gate's day the continental places
// decide alone (a play-off place without one then fails).
void request_el_playoff(const ObjectiveContext& c, RequestResult& res, uint32_t&) {
  const int league = league_of(c), playoff = country_regulation(c.w, league, 23);
  if (month_gate(c)) decide(res, enters_next_season(c, {3, 2, 5}));
  else if (reg_period_in(c.w, league, period_bit(11)) && entrants_stored(c.w, playoff) && lists_club(c, playoff)) res.achieved = true;
}

}  // namespace

void add_season_classes(ObjectiveClasses& c) {
  const auto set = [&](std::initializer_list<int> ids, JudgeFn j, RequestFn q) {
    for (int id : ids) {
      if (j) c.judge[size_t(id)].judge = j;
      if (q) c.request[size_t(id)].request = q;
    }
  };
  set({1}, judge_start_1_week, nullptr);  // Request WeekLater needs the manager's start date at the club: never asked for without the Judge
  set({7}, judge_lg_po_1st_fixture, request_lg_po_win);
  set({38}, judge_owner_watch_ss_final, nullptr);
  set({40}, judge_owner_award_years, nullptr);
  set({46}, judge_s2_po_entry<9>, request_s2_po_entry<9>);
  set({47}, judge_s2_po_entry<10>, request_s2_po_entry<10>);
  set({48}, judge_s2_win<9>, request_s2_win<9>);
  set({49}, judge_s2_win<10>, request_s2_win<10>);
  set({50}, judge_split_to_upper<false>, request_split_to_upper<true>);
  set({51}, judge_split_to_upper<true>, request_split_to_upper<false>);
  set({52}, judge_split_half<52>, request_split_half<52>);
  set({53}, judge_split_half<53>, request_split_half<53>);
  set({54}, judge_split_half<54>, request_split_half<54>);
  set({55, 65}, judge_a_top, nullptr);
  set({56, 66}, judge_a_upward, request_cl_libertadores_acl);
  set({57, 67}, judge_a_upper_regulars<false>, request_cl_libertadores_acl);
  set({58, 68}, judge_a_upper_regulars<true>, request_cl_libertadores_acl);
  set({59, 69}, judge_a_upper_rank, request_cl_libertadores_acl);
  set({60}, judge_a_mid<true>, request_el_ticket);
  set({61}, judge_a_mid<false>, request_league_position<6>);
  set({62}, judge_a_lower, request_league_position<9>);
  set({63}, judge_a_bottom<true>, request_demotion);
  set({64}, judge_a_bottom<false>, request_not_last<4>);
  set({70}, judge_b_mid<true>, request_el_ticket);
  set({71}, judge_b_mid<false>, request_league_position<6>);
  set({72}, judge_b_lower, request_not_last<3>);
  set({73}, judge_c_top, nullptr);
  set({74}, judge_c_upward, request_cl_ticket);
  set({75}, judge_c_upper_regulars<true>, request_cl_libertadores_acl);
  set({76}, judge_c_upper_regulars<false>, request_cl_ticket);
  set({77}, judge_c_upper_rank, request_el_ticket);
  set({78}, judge_c_mid<true>, request_cl_libertadores_acl);
  set({79}, judge_c_mid<false>, request_el_ticket);
  set({80}, judge_c_lower, request_split_to_upper<false>);
  set({81}, judge_c_bottom, request_el_playoff);
  set({83}, judge_d_upper<false>, request_step_up);
  set({84}, judge_d_upper<true>, request_league_position<3>);
  set({85}, judge_d_lower, request_league_position<9>);
  set({86}, nullptr, request_league_xx);
  set({88}, nullptr, request_cl_libertadores_acl);
}

}  // namespace pes::ml::detail
