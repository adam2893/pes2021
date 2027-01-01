// See accept_chance.h. Provenance per function in the comments (Windows addresses; PS4 twins in db/seeds/ps4/functions.tsv).
#include "ml/accept_chance.h"
#include "ml/career_values.h"

#include <algorithm>
#include <array>

#include "competition/club_ranking.h"
#include "ml/dev_phase.h"
#include "ml/ml_day_internal.h"
#include "ml/player_event_pick.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

// Every float step is a separate single-precision SSE instruction in the game (asm of 0x140F7C030, 0x140F7BE70, 0x140F7C450, 0x140F7D8A0,
// 0x140F7CD30, 0x140F7D190): no fused multiply-add (guide 18.14; the project builds with -ffp-contract=off as well).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
// ComAgent_ClubBaseBySetting (0x1427F8430, .rdata) by World::renewal_setting.
constexpr std::array<int, 5> kClubBaseBySetting{70, 60, 50, 40, 30};
// ComAgent_PlayerWageBonusTerm's tables (.rdata 0x1427F88F0 .. 0x1427F8940; session 110): by plan tier, then by league class.
constexpr std::array<int, 8> kBonusByTier{0, 40, 30, 20, 10, 10, 5, 5};
constexpr std::array<int, 4> kBonusK1{25, 15, 10, 5};
constexpr std::array<int, 4> kBonusK2Late{25, 15, 10, 5};  // registered position >= 9
constexpr std::array<int, 4> kBonusK2Early{10, 7, 5, 3};   // registered position < 9
constexpr std::array<int, 4> kBonusK3{20, 10, 7, 5};

bool valid(uint32_t team) { return team != kNoTeam; }
bool same_id(uint32_t a, uint32_t b) { return (a >> 14) == (b >> 14); }
int reg_position(const World& w, uint32_t p) { return int(w.dev[p].f[0]); }  // Player_GetField(record, 0)
int field48_capped(const World& w, uint32_t p) { return std::min<int>(uint8_t(w.dev[p].f[0x30]), 7); }  // sub_141517C30 (valid refs)
int age_of(const World& w, uint32_t p) { return w.players[p].age & 0xFF; }
uint32_t club_of(const Player& pl) { return on_loan(pl) ? pl.loan_owner : pl.team0; }  // record +0x160 when on loan, else the team slot
bool event_5_or_8(const World& w, uint32_t d) {  // Date_HasCalendarEvent (0x141577AA0)
  return day_has_event(w, d, kEventSummerWindowEnd) || day_has_event(w, d, kEventWinterWindowEnd);
}
int32_t wrap_add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t wrap_mul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }

std::optional<pes::scout::ClubPlan> plan_of(const World& w, const MlTables& t, uint32_t team) {
  const Team* tm = w.team_of(team);
  if (!tm) return std::nullopt;
  return pes::scout::club_plan(w, t, size_t(tm - w.teams.data()));
}
// ComAgent_PlanFlagsOfPlayer (0x140EE1AC0) for a team handle; 0 for a team the World does not hold.
uint32_t plan_flags(const World& w, const MlTables& t, uint32_t player, uint32_t team) {
  const auto plan = plan_of(w, t, team);
  return plan ? pes::scout::plan_flags_of(w, t, *plan, player) : 0;
}
const TeamSearchFields* fields_of(const World& w, uint32_t team) {
  const Team* tm = w.team_of(team);
  return tm ? &tm->search : nullptr;
}
// ComAgent_ClubPlanByteTerm (0x140F7D4D0): (ranking byte of a - of b) x (half ? 10 : 20); an invalid side counts 0.
int plan_byte_term(const World& w, uint32_t a, uint32_t b, bool half) {
  const int ra = valid(a) ? pes::scout::ranking_byte(w, a) : 0;
  const int rb = valid(b) ? pes::scout::ranking_byte(w, b) : 0;
  return (ra - rb) * (half ? 10 : 20);
}
// ComAgent_LeagueSlotTerm (0x140F7C100): b's team id among a's three league-handle slots (+0x678), then among a's +0x658 trio.
int league_slot_term(const World& w, uint32_t a, uint32_t b, bool half) {
  const TeamSearchFields* f = valid(a) && valid(b) ? fields_of(w, a) : nullptr;
  if (!f) return 0;
  int s = 0;
  if (std::any_of(f->league_slot.begin(), f->league_slot.end(), [&](uint32_t h) { return same_id(h, b); })) s += half ? 10 : 20;
  if (std::any_of(f->link_a.begin(), f->link_a.end(), [&](uint32_t h) { return same_id(h, b); })) s += half ? 10 : 20;
  return s;
}
// ComAgent_RelatedClubTerm (0x140F7C310): b among a's three related clubs (+0x684).
int related_club_term(const World& w, uint32_t a, uint32_t b, bool half) {
  const TeamSearchFields* f = valid(a) && valid(b) ? fields_of(w, a) : nullptr;
  if (!f) return 0;
  return std::any_of(f->related.begin(), f->related.end(), [&](uint32_t h) { return same_id(h, b); }) ? (half ? -50 : -30) : 0;
}
// Player_ContractYearsLong / Short (0x140EE77D0 / 0x140EE7870), kind 0.
int years_long(int age) { return age <= 23 ? 3 : age <= 29 ? 5 : 2; }
int years_short(int age) { return age <= 23 ? 1 : age <= 29 ? 2 : 1; }

// MLSquadMeter_Value for the manager's club.
std::optional<int> meter_of(const ChanceContext& c, uint32_t player) {
  const World& w = c.w;
  const Team* user = detail::manager_team(w);  // EditData_ManagerTeam(index 0)
  if (!user) { c.issues.push_back("acceptance terms: no user club for MLSquadMeter_Value"); return std::nullopt; }
  std::vector<bool> icon(w.players.size());
  for (size_t i = 0; i < icon.size() && i < w.dev.size(); ++i) icon[i] = w.dev[i].phase == 0x12;
  return meter_value(w, c.t, icon, player, *user, user->tactics.positions());
}

int phase_term(int phase) { return phase == 19 ? -20 : phase == 18 ? -30 : 0; }

// The term that speaks against the offer most: the first of the lowest below 0.
class WorstTerm {
 public:
  void add(Refusal reason, int score) { if (score < lowest_) { lowest_ = score; reason_ = reason; } }
  Refusal reason() const { return reason_; }
 private:
  int lowest_ = 0;
  Refusal reason_ = Refusal::none;
};

}  // namespace

int scouted_floor(int rating13, int v) {
  const int r = 160 - rating13;  // ComAgent_RatingCeiling160 (0x1434C67D0): 160, no writer (session 111)
  const int ceiling = std::min(v + 20, 100);
  const int floor = r > 100 ? 100 : std::max(r, ceiling);
  return std::max(v, floor);
}

int plan_flag_weight_term(const World& w, const MlTables& t, uint32_t player, uint32_t buyer, uint32_t club) {
  const uint32_t fb = valid(buyer) ? plan_flags(w, t, player, buyer) : 0;
  const uint32_t fc = valid(club) ? plan_flags(w, t, player, club) : ((w.players[player].w13c & 0xF) == 1 ? 8u : 128u);
  return 3 * (pes::scout::plan_flag_weight(fb) - pes::scout::plan_flag_weight(fc));
}

std::optional<int> player_accept_base(const ChanceContext& c, uint32_t player, uint32_t buyer) {
  const World& w = c.w;
  const Player& pl = w.players[player];
  const uint32_t club = club_of(pl);
  if (w.renewal_setting >= kClubBaseBySetting.size()) { c.issues.push_back("player base: renewal setting outside the table"); return std::nullopt; }
  int v = kClubBaseBySetting[w.renewal_setting] + plan_byte_term(w, buyer, club, false) + plan_flag_weight_term(w, c.t, player, buyer, club);
  const int phase = w.dev[player].phase;
  v += phase == 19 ? -20 : phase == 18 ? -30 : phase == 1 ? -10 : 0;
  const std::optional<uint32_t> window_end = next_contract_window_end(w, c.today);
  if (!window_end) { c.issues.push_back("player base: events 5 and 8 missing (Calendar_NextContractWindowEnd)"); return std::nullopt; }
  if (days_between(contract_date(pl), *window_end) <= 0x16D) v += 10;
  if (event_5_or_8(w, c.today)) v += 10;
  v += (pl.w13c >> 18 & 0x7F) >= 70 ? -10 : 10;  // +0x13C bits 18..24 (morale)
  if (on_loan(pl)) v += int(pl.w13c >> 19 & 0x3F);
  const int rank = pes::scout::ranking_byte(w, buyer);
  if (rank < 0 || size_t(rank) >= c.t.transfers.search.tier_field_max.size()) { c.issues.push_back("player base: ranking byte outside PlayerSearch_TierFieldMax"); return std::nullopt; }
  if (c.t.transfers.search.tier_field_max[size_t(rank)] < field48_capped(w, player)) v -= 30;
  // sub_140F80920: the PlayerSearch sale object holds the player (sub_140F56450 = the fee-waived test; the object assumed present, see
  // user_answer.h sale_object_present).
  if (pes::scout::transfer_fee_waived(w, c.cal, player, c.today, c.issues) && (pl.w13c & 0xF) != 1) v += 10;
  v += league_slot_term(w, buyer, club, false) + related_club_term(w, buyer, club, false);
  v = std::clamp(v, 0, 100);
  if (offer_scouted(w, player)) v = scouted_floor(offer_rating13(w, c.t.development, player), v);
  return v;
}

int league_class(const World& w, uint32_t team) {
  const int reg = first_league_regulation(w, team);  // Competition_Team_GetLeagueRegulation(team, 0); none -> a blank row, count 0
  const auto lt = reg < 0 ? w.reg_teams.end() : w.reg_teams.find(reg);
  if (lt == w.reg_teams.end() || lt->second.empty()) return 0;
  struct Entry { uint32_t handle; int32_t rank; };
  std::vector<Entry> e;
  for (uint32_t h : lt->second) {
    // The club-ranking entry's dword +4 (the rank, table position + 1: probable), -1 for a club without an entry.
    const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
    e.push_back({h, it == w.club_ranking.end() ? -1 : int32_t(it - w.club_ranking.begin()) + 1});
  }
  pes::competition::msvc_sort(e, [](const Entry& a, const Entry& b) { return a.rank < b.rank; });  // sub_140F7BA70 / 0x140F7B170
  const size_t n = e.size();
  for (size_t i = 0; i < n; ++i) {
    if (e[i].handle != team) continue;
    if (i < 3) return 0;
    if (i < 7) return 1;
    return i >= n - 3 ? 3 : 2;  // the game compares i >= n - 3 in unsigned arithmetic
  }
  return 0;
}

std::optional<int> wage_bonus_term(const ChanceContext& c, const Contract& pc) {
  const World& w = c.w;
  const uint32_t player = pc.subject < w.players.size() ? uint32_t(pc.subject) : 0;
  const int32_t ref = offer_wage(w, c.t.development, player, pc.buyer);  // 0x140EEDD80
  if (ref == 0) return 0;
  int32_t b = 0;
  if (pc.options[0] > 0) {
    const auto plan = plan_of(w, c.t, pc.buyer);
    const int tier = plan ? pes::scout::tier_of(w, c.t, *plan, player) : 0;
    b = wrap_mul(pc.options[0], kBonusByTier[size_t(std::clamp(tier, 0, 7))]);
  }
  if (pc.options[1] > 0 || pc.options[2] > 0 || pc.options[3] > 0) {
    const size_t k = size_t(league_class(w, pc.buyer));
    const int k2 = reg_position(w, player) < 9 ? kBonusK2Early[k] : kBonusK2Late[k];
    b = wrap_add(b, wrap_mul(pc.options[1], kBonusK1[k]));
    b = wrap_add(b, wrap_add(wrap_mul(pc.options[2], k2), wrap_mul(pc.options[3], kBonusK3[k])));
  }
  const float x = float(wrap_add(b, pc.wage)) / float(ref);
  return int((x - 1.0f) * 100.0f);
}

int contract_years_term(const World& w, uint32_t player, uint32_t end, uint32_t today) {
  const int age = age_of(w, player);
  const int y = int(uint32_t(days_between(end, today)) / 365u);  // sub_14156CD90(end, Date_Invalid = today)
  if (y > years_long(age) || y < years_short(age)) return kRefusalTerm;
  const float factor = age <= 23 ? -1.0f : age <= 28 ? 1.0f : 1.5f;  // Player_AgeClass3 (0x141512F90)
  const int preferred = offer_term_years(age, int(w.players[player].w13c & 0xF));  // Player_PreferredContractYears(player, 0)
  return int(float(int(wrap_mul(y - preferred, field48_capped(w, player)))) * factor);
}

bool is_user_renewal(const World& w, const Contract& pc) {
  if (pc.kind != kContractPlayer || w.manager_club == kNoTeam || pc.buyer != w.manager_club) return false;
  const uint32_t player = uint32_t(pc.subject);
  return player < w.players.size() && w.players[player].team0 == w.manager_club;
}

std::optional<int> negotiation_renewal_score(const World& w, const MlTables& t, const Contract& pc) {
  const Team* club = w.team_of(pc.buyer);
  const uint32_t player = uint32_t(pc.subject);
  if (!club || player >= w.players.size() || player >= w.dev.size()) return std::nullopt;
  const pes::scout::ClubPlan plan = pes::scout::club_plan(w, t, size_t(club - w.teams.data()));
  return renewal_score(w, t, plan, player, *club);
}

std::optional<int> renewal_accept_base(const ChanceContext& c, const Contract& pc, const Contract* prev) {
  if (prev && prev->id != kNoContract && prev->id != pc.id) return 100;
  const std::optional<int> s = negotiation_renewal_score(c.w, c.t, pc);
  if (!s) { c.issues.push_back("renewal base: the buyer or the player's record is not held (UserClub_RenewalScore)"); return std::nullopt; }
  return *s > 20 ? 100 : *s > -20 ? 80 : 50;
}

std::optional<int> renewal_wage_term(const ChanceContext& c, const Contract& pc) {
  const int32_t ref = renewal_reference_wage(c.w, c.t.development, uint32_t(pc.subject), pc.buyer);
  if (ref == 0) return 0;
  if (pc.wage >= ref / 2) return wage_bonus_term(c, pc);
  return kRefusalTerm;
}

int renewal_years_term(const World& w, uint32_t player, uint32_t end, uint32_t today) {
  const int age = age_of(w, player);
  const int y = int(uint32_t(days_between(end, today)) / 365u);  // sub_14156CD90(end, Date_Invalid = today)
  // Player_ContractYearsLong / Short with kind 2: at most renewal_term without the nibble-3 case, at least 1.
  if (y > renewal_term(age, 0) || y < 1) return kRefusalTerm;
  const float factor = age <= 23 ? -1.0f : age <= 28 ? 1.0f : 1.5f;  // Player_AgeClass3 (0x141512F90)
  const int preferred = renewal_term(age, int(w.players[player].w13c & 0xF));  // Player_PreferredContractYears(player, 2)
  return int(float(int(wrap_mul(y - preferred, field48_capped(w, player)))) * factor);
}

int option_term(const World& w, int base, const Contract& pc, int k, const Contract* prev) {
  const uint32_t player = uint32_t(pc.subject);
  int f = 1;
  if (k == 2 && reg_position(w, player) >= 9) f = 2;
  if (k == 3 && reg_position(w, player) == 0) f = 2;
  const int32_t v = pc.options[size_t(k)];
  const int32_t u = prev ? prev->options[size_t(k)] : 0;  // no previous contract: value 0
  if (v > 0 && u == 0) return f * (base + 10) / 10;
  if (v == 0) {
    // Contract_OptionIsFixed (0x140EE9560, PS4 0x12E5730): prev's option k present with payload byte +12 != 0 (the counter's added option).
    if (prev && u != 0 && prev->option_fixed[size_t(k)]) return kRefusalTerm;
    if (u > 0) return -10;
  }
  return 0;
}

int offer_value_body(int base, int32_t a, int32_t cap, int m, int32_t ov) {
  const int q = ov > 0 ? int(float(wrap_add(a, -ov)) / float(ov) * 100.0f) : 0;
  if (cap != 0) {
    if (a == 0) return base - (2 * m + 60);
    if (a < cap) return wrap_mul(wrap_mul(base + 60, q - 1), 10 - m) / 10000;
    return wrap_mul(wrap_mul(q, 130 - base), 14 - m) / 1400;
  }
  if (a <= 0) return 0;
  return base / 7 + wrap_mul(wrap_mul(150 - base, q + 30), 15 - m) / 3000;
}

std::optional<int> offer_value_term(const ChanceContext& c, int base, const Contract& pc) {
  const World& w = c.w;
  const uint32_t player = uint32_t(pc.subject);
  const int32_t a = pc.offer_value;  // PlayerContract payload +0x10
  if (a == 0 && (age_of(w, player) <= 24 || league_regulation_19_or_80(w, pc.buyer))) return kRefusalTerm;
  const std::optional<int32_t> cap = offer_fee_cap(w, c.t, player, pc.buyer);
  if (!cap) { c.issues.push_back("offer-value term: the fee cap needs an asking price (not held)"); return std::nullopt; }
  const std::optional<int> m = meter_of(c, player);
  if (!m) return std::nullopt;
  return offer_value_body(base, a, *cap, *m, offer_value(w, c.t, player, pc.buyer));
}

std::optional<int> squad_trait12_term(const World& w, const DevelopmentTables& t, uint32_t player) {
  if (!t.boost.complete()) return std::nullopt;
  const Team* job = detail::club_job_team(w);  // EditData_FindTeamByKind(kind 0)
  if (!job) return 0;
  int s = 0;
  for (uint32_t m : job->roster) {
    const int phase = w.dev[m].phase;
    if (phase == 0 || phase == 23) continue;
    if (phase < 0 || phase >= 23) return std::nullopt;  // outside ConditionBoost_PhaseTraits' 23 rows: not modelled
    const auto& tr = t.boost.traits[size_t(phase)];
    if (std::find(tr.begin(), tr.end(), 12) == tr.end()) continue;  // value 16 (none) never equals 12
    if (m == player) continue;
    s += reg_position(w, m) == reg_position(w, player) ? -5 : 20;
  }
  return s;
}

std::optional<int> player_accept_chance(const ChanceContext& c, const Contract& pc, const Contract* prev) {
  const uint32_t player = uint32_t(pc.subject);
  // ComAgent_IsUserRenewal selects the renewal variant (session 143): its base, wage term, years kind 2, and no trait-12 term.
  const bool renewal = is_user_renewal(c.w, pc);
  const std::optional<int> base = renewal ? renewal_accept_base(c, pc, prev) : player_accept_base(c, player, pc.buyer);
  if (!base) return std::nullopt;
  const std::optional<int> wb = renewal ? renewal_wage_term(c, pc) : wage_bonus_term(c, pc);
  if (!wb) return std::nullopt;
  int32_t s = wrap_add(*wb, renewal ? renewal_years_term(c.w, player, pc.end, c.today) : contract_years_term(c.w, player, pc.end, c.today));
  for (int k = 0; k < 4; ++k) s = wrap_add(s, option_term(c.w, *base, pc, k, prev));
  const std::optional<int> ov = offer_value_term(c, *base, pc);
  if (!ov) return std::nullopt;
  s = wrap_add(s, *ov);
  if (renewal) return std::clamp<int32_t>(wrap_add(s, *base), 0, 100);
  const std::optional<int> tr = squad_trait12_term(c.w, c.t.development, player);
  if (!tr) { c.issues.push_back("player chance: the phase-trait table is not loaded or a phase is outside it"); return std::nullopt; }
  s = wrap_add(s, *tr);
  return std::clamp<int32_t>(wrap_add(s, *base), 0, 100);
}

std::optional<int> club_accept_base(const ChanceContext& c, uint32_t player, uint32_t buyer, bool loan) {
  const World& w = c.w;
  const Player& pl = w.players[player];
  // sub_140F80A10: state nibble 2 or 6, or the sale object holds the player (fee waived) and he is not on loan -> 100.
  const uint32_t nib = pl.w13c & 0xF;
  if (nib == 2 || nib == 6) return 100;
  if (pes::scout::transfer_fee_waived(w, c.cal, player, c.today, c.issues) && !on_loan(pl)) return 100;
  if (buyer != w.manager_club) return 100;  // EditData_FindTeamByKind(kind 3)
  const uint32_t club = club_of(pl);
  if (w.renewal_setting >= kClubBaseBySetting.size()) { c.issues.push_back("club base: renewal setting outside the table"); return std::nullopt; }
  uint32_t flags = nib == 1 ? 8u : 128u;  // a player without a club, whose offer is answered in the same way (0x140F7CC70)
  if (valid(club)) {
    const auto seller_plan = plan_of(w, c.t, club);
    if (!seller_plan) { c.issues.push_back("club base: the seller's plan is not computable"); return std::nullopt; }
    flags = pes::scout::plan_flags_of(w, c.t, *seller_plan, player);
  }
  int v = kClubBaseBySetting[w.renewal_setting] + plan_byte_term(w, buyer, club, true) - pes::scout::plan_flag_weight(flags);
  const int phase = w.dev[player].phase;
  v += phase == 19 ? -20 : phase == 18 ? -30 : phase == 1 ? -10 : 0;
  switch (phase_category(c.t.development.dev, phase)) {  // PlayerDev_PhaseCategory (0x14153AF40)
    case 1: v -= 5; break;
    case 3: v -= 10; break;
    case 5: v -= 15; break;
    default: break;
  }
  const std::optional<uint32_t> window_end = next_contract_window_end(w, c.today);
  if (!window_end) { c.issues.push_back("club base: events 5 and 8 missing (Calendar_NextContractWindowEnd)"); return std::nullopt; }
  if (days_between(contract_date(pl), *window_end) <= 0x16D) v += 10;
  if (event_5_or_8(w, c.today)) v += 15;
  if (offer_scouted(w, player)) v += 15;
  const int age = age_of(w, player);
  if (age >= 30) v += 5;
  if (age >= 35) v += 5;
  if (pl.f14a & 2) v += 10;  // record +0x148 bit 17 = +0x14A bit 1 (transfer listed)
  v += league_slot_term(w, buyer, club, true) + related_club_term(w, buyer, club, true);
  if (const Team* s = w.team_of(club)) {
    const uint32_t k = s->search.w63c >> 25 & 3;  // seller team +0x63C bits 25..26
    if (k == 2 && loan && age <= 24) v += 20;
    else if (k == 1 && !loan) v -= 10;
  }
  v = std::clamp(v, 0, 100);
  if (offer_scouted(w, player)) v = scouted_floor(offer_rating13(w, c.t.development, player), v);  // buyer is the user club here
  return v;
}

std::optional<int> fee_term(const ChanceContext& c, const Contract& tc) {
  const World& w = c.w;
  const bool loan = !is_invalid_date(tc.loan_date);
  const bool short_loan = loan && days_between(tc.loan_date, c.today) < 300;
  const std::optional<int32_t> cap = offer_fee_cap(w, c.t, tc.player, uint32_t(tc.subject));
  if (!cap) { c.issues.push_back("fee term: the fee cap needs an asking price (not held)"); return std::nullopt; }
  if (*cap > 0 && *cap <= tc.fee) return 10000;
  // 0x140F7D640 passes one exchange ref on, the last of the vector; 0x140F7D8A0 adds his value to the cash fee (PlayerSearch_SaleObject_Score).
  const int32_t total = tc.members.empty() ? tc.fee : tc.fee + record_value(w, c.t.development.rating, uint32_t(tc.members.back()));
  const std::optional<int32_t> ref = offer_transfer_fee(w, c.t, c.cal, tc.player, tc.buyer, uint32_t(tc.subject), loan, short_loan, c.today, c.issues);
  if (!ref) { c.issues.push_back("fee term: the reference fee needs an asking price (not held)"); return std::nullopt; }
  if (*ref == 0) return 0;
  return int(((float(total) / float(*ref) - 1.0f) * 1.0f) * 100.0f);  // sign 1: the user club buying
}

std::optional<int> buy_out_term(const ChanceContext& c, const Contract& tc) {
  if (!tc.buyout) return 0;
  const bool loan = !is_invalid_date(tc.loan_date);
  const bool short_loan = loan && days_between(tc.loan_date, c.today) < 300;
  const uint32_t seller = uint32_t(tc.subject);
  const auto f0 = offer_transfer_fee(c.w, c.t, c.cal, tc.player, tc.buyer, seller, false, false, c.today, c.issues);
  const auto f1 = offer_transfer_fee(c.w, c.t, c.cal, tc.player, tc.buyer, seller, loan, short_loan, c.today, c.issues);
  if (!f0 || !f1) { c.issues.push_back("buy-out term: UserOffer_BuyOutValue needs an asking price (not held)"); return std::nullopt; }
  const int32_t bv = int32_t(uint32_t(*f0) - uint32_t(*f1));  // UserOffer_BuyOutValue (0x140EEDD30)
  if (bv <= 0) return 0;
  return int((float(tc.buyout->value) / float(bv) - 1.0f) * 100.0f);
}

int resell_term(int t1, const Contract& tc, float sign) {
  if (!tc.resell) return 0;
  int r = int(float(t1) * sign / 10.0f + 0.0f);
  if (tc.fee_first > 0) r = int(float(int(tc.resell->byte_c)) * sign / 500.0f * 100.0f + float(r));
  return r;
}

std::optional<int> seller_fee_term(const ChanceContext& c, const Contract& tc) {
  // sub_140F7D8A0, seller-is-user branch: no cap short-circuit; sign -1. Float order (asm): (total / ref - 1) x sign x 100, truncated.
  if (!tc.members.empty()) { c.issues.push_back("fee term: exchange players (PlayerSearch_SaleObject_Score) not covered"); return std::nullopt; }
  const World& w = c.w;
  const uint32_t buyer = tc.buyer, seller = uint32_t(tc.subject);
  const bool loan = !is_invalid_date(tc.loan_date);
  int32_t ref;
  const PendingEvent* pe = w.player_events.pending.empty() ? nullptr : [&]() -> const PendingEvent* {
    for (const PendingEvent& e : w.player_events.pending) if (e.player == tc.player) return &e;
    return nullptr;
  }();
  if (pe) {
    // The player's pending record: ResetStep, the valuation (PlayerEvent_OfferValue, may draw), ResetStep.
    if (!c.rng) { c.issues.push_back("fee term: the pending record's valuation may draw and no generator was given"); return std::nullopt; }
    PickManagerLists lists;
    std::vector<std::array<uint32_t, kPickRecordClubs>> pending;
    for (const PendingEvent& e : w.player_events.pending) pending.push_back(e.clubs);
    PickRecord r;
    r.player = pe->player;
    r.type = pe->type;
    r.clubs = pe->clubs;
    r.value = pe->value;
    PickContext pc{w, c.t, c.cal, *c.rng, lists, pending, c.issues, nullptr, c.today};
    const std::optional<int32_t> v = event_valuation(pc, r);
    if (!v) return std::nullopt;
    ref = *v;
  } else {
    ref = transfer_offer_fee(w, c.t.development, c.cal, tc.player, buyer, seller, loan, false, c.today, [&]() -> uint32_t {
      const Team* tm = w.team_of(seller);
      if (!tm) return 0;
      return pes::scout::plan_flags_of(w, c.t, pes::scout::club_plan(w, c.t, size_t(tm - w.teams.data())), tc.player);
    }, c.issues);
  }
  if (ref == 0) return 0;
  return int(((float(tc.fee) / float(ref) - 1.0f) * -1.0f) * 100.0f);
}

int loan_term(const ChanceContext& c, const Contract& tc) {
  // sub_140F7CD30 with a2 != 0: the buyer's team record +0x63C bits 25..26 == 1 and a loan date.
  if (is_invalid_date(tc.loan_date)) return 0;
  const Team* b = c.w.team_of(tc.buyer);
  if (!b || (b->search.w63c >> 25 & 3) != 1) return 0;
  return days_between(tc.loan_date, c.today) < 300 ? -10 : 10;
}

std::optional<int> club_accept_chance(const ChanceContext& c, const Contract& tc) {
  if (tc.player >= c.w.players.size()) { c.issues.push_back("club chance: the contract's player is not held"); return std::nullopt; }
  const bool loan = !is_invalid_date(tc.loan_date);
  if (tc.buyer != c.w.manager_club && uint32_t(tc.subject) == c.w.manager_club) {  // seller-is-user (A7 I4)
    const std::optional<int> t1 = club_accept_base(c, tc.player, tc.buyer, loan);
    if (!t1) return std::nullopt;
    const std::optional<int> t2 = seller_fee_term(c, tc);
    if (!t2) return std::nullopt;
    return std::clamp(*t1 + *t2 + loan_term(c, tc) + resell_term(*t1, tc, -1.0f), 0, 100);
  }
  if (uint32_t(tc.subject) == c.w.manager_club || tc.buyer != c.w.manager_club) {
    c.issues.push_back("club chance: only the user club as buyer or as seller is covered (T7 is not)");
    return std::nullopt;
  }
  const std::optional<int> t1 = club_accept_base(c, tc.player, tc.buyer, loan);
  if (!t1) return std::nullopt;
  const std::optional<int> t2 = fee_term(c, tc);
  if (!t2) return std::nullopt;
  if (*t2 >= 10000) return 100;
  const std::optional<int> bo = buy_out_term(c, tc);
  if (!bo) return std::nullopt;
  return std::clamp(*t1 + *t2 + *bo + resell_term(*t1, tc), 0, 100);
}

std::optional<Refusal> club_refusal(const ChanceContext& c, const Contract& tc) {
  const World& w = c.w;
  const uint32_t player = tc.player, seller = uint32_t(tc.subject);
  if (player >= w.players.size()) { c.issues.push_back("club refusal: the contract's player is not held"); return std::nullopt; }
  const std::optional<pes::scout::ClubPlan> plan = valid(seller) ? plan_of(w, c.t, seller) : std::nullopt;
  if (valid(seller) && !plan) { c.issues.push_back("club refusal: the seller's plan is not computable"); return std::nullopt; }
  const int phase = w.dev[player].phase, category = phase_category(c.t.development.dev, phase);
  const std::optional<int> fee = fee_term(c, tc);
  if (!fee) return std::nullopt;
  WorstTerm worst;
  worst.add(Refusal::standing, plan_byte_term(w, tc.buyer, seller, true));
  // As the original has it: the weights themselves, which the chance subtracts. So this reason is given for a player the club has no plans with.
  worst.add(Refusal::plans, pes::scout::plan_flag_weight(plan ? pes::scout::plan_flags_of(w, c.t, *plan, player) : (w.players[player].w13c & 0xF) == 1 ? 8u : 128u));
  worst.add(phase == 19 ? Refusal::phase_19 : Refusal::phase_18, phase_term(phase));
  worst.add(Refusal::role, category == 1 ? -5 : category == 3 ? -10 : category == 5 ? -15 : 0);
  worst.add(Refusal::rivals, related_club_term(w, tc.buyer, seller, true));
  worst.add(Refusal::fee, *fee);
  return worst.reason();
}

std::optional<Refusal> player_refusal(const ChanceContext& c, const Contract& pc, const Contract* prev, bool loan) {
  const World& w = c.w;
  const uint32_t player = uint32_t(pc.subject);
  if (player >= w.players.size()) { c.issues.push_back("player refusal: the contract's player is not held"); return std::nullopt; }
  const uint32_t club = club_of(w.players[player]);
  const int rank = pes::scout::ranking_byte(w, pc.buyer), phase = w.dev[player].phase;
  const auto& highest = c.t.transfers.search.tier_field_max;
  if (rank < 0 || size_t(rank) >= highest.size()) { c.issues.push_back("player refusal: ranking byte outside PlayerSearch_TierFieldMax"); return std::nullopt; }
  WorstTerm worst;
  worst.add(Refusal::standing, plan_byte_term(w, pc.buyer, club, false));
  worst.add(Refusal::plans, plan_flag_weight_term(w, c.t, player, pc.buyer, club));
  worst.add(phase == 19 ? Refusal::phase_19 : Refusal::phase_18, phase_term(phase));
  worst.add(Refusal::level, highest[size_t(rank)] < field48_capped(w, player) ? -30 : 0);
  worst.add(Refusal::rivals, related_club_term(w, pc.buyer, club, false));
  if (loan) return worst.reason();
  const std::optional<int> base = is_user_renewal(w, pc) ? renewal_accept_base(c, pc, prev) : player_accept_base(c, player, pc.buyer);
  const std::optional<int> wage = base ? wage_bonus_term(c, pc) : std::nullopt, value = base ? offer_value_term(c, *base, pc) : std::nullopt;
  if (!wage || !value) return std::nullopt;
  worst.add(Refusal::wage, *wage);
  worst.add(Refusal::years, contract_years_term(w, player, pc.end, c.today));
  int32_t options = 0;
  for (int k = 0; k < 4; ++k) options = wrap_add(options, option_term(w, *base, pc, k, prev));
  worst.add(Refusal::options, options);
  worst.add(Refusal::offer_value, *value);
  return worst.reason();
}

std::optional<Refusal> renewal_refusal(const ChanceContext& c, const Contract& pc) {
  const World& w = c.w;
  const uint32_t player = uint32_t(pc.subject);
  if (player >= w.players.size()) { c.issues.push_back("renewal refusal: the contract's player is not held"); return std::nullopt; }
  const int* row = w.squad_meter.find(player);
  const std::optional<int> meter = row ? std::optional<int>(*row) : meter_of(c, player), wage = renewal_wage_term(c, pc);
  if (!meter || !wage) return std::nullopt;
  WorstTerm worst;
  worst.add(Refusal::years, renewal_years_term(w, player, pc.end, c.today));
  worst.add(Refusal::morale, int(w.players[player].w13c >> 18 & 0x7F) - *meter);
  worst.add(Refusal::renewal_wage, *wage);
  worst.add(Refusal::plans, plan_flag_weight_term(w, c.t, player, pc.buyer, kNoTeam));
  worst.add(Refusal::loyalty, 2 * int(uint8_t(w.dev[player].f[45])) - 50);
  worst.add(Refusal::standing, 10 * (pes::scout::ranking_byte(w, pc.buyer) - renewal_player_class_term(w, c.t.development, player)));
  return worst.reason();
}

}  // namespace pes::ml
