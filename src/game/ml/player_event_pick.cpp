#include "ml/player_event_pick.h"

#include <algorithm>
#include <cmath>

#include "competition/club_ranking.h"
#include "ml/career_values.h"
#include "ml/regulation_queries.h"
#include "ml/user_offer.h"
#include "ml/date.h"
#include "ml/user_tracker.h"
#include "ml/user_answer.h"
#include "ml/contract_offer.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"

namespace pes::ml {
namespace {

constexpr size_t kInterestScene = 71;  // a club has shown interest in one of his players
constexpr uint32_t kNone = 0xFFFFFFFFu;  // Team_InvalidHandle as the World holds it

bool same_team(uint32_t a, uint32_t b) { return a == b; }                // index and id: the whole handle
bool same_id(uint32_t a, uint32_t b) { return ((a ^ b) & 0xFFFFC000u) == 0; }  // the handle's id bits only

void add_issue(std::vector<std::string>& issues, const std::string& s) {
  if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s);
}

PlanFacts plan_facts_of(PickContext& c, uint32_t team, uint32_t player) {
  if (c.plan_facts) return c.plan_facts(team, player);
  const Team* tm = c.w.team_of(team);
  if (!tm) return {};
  const scout::ClubPlan plan = scout::club_plan(c.w, c.t, size_t(tm - c.w.teams.data()));
  return {plan.tier, scout::plan_flags_of(c.w, c.t, plan, player)};
}

// Transfer_OfferFee 0x140EEC060 (ref, buyer, seller, loan, check), as scout/club_pass.cpp Pass::fee reads it (that copy is private to the
// CPU club pass, which always checks): 0 for an invalid player, buyer or seller, or when `check` and the fee is waived; else
// trunc(g * (value * league factor)) with g from the seller's plan flags, the ranking bytes and the contract end, x 0.3 for a loan, clamped
// to the buyer's +0x598 within 1.1 of it, capped at 99,999,900.
int32_t transfer_offer_fee(PickContext& c, uint32_t player, uint32_t buyer, uint32_t seller, bool loan, bool check) {
  return ml::transfer_offer_fee(c.w, c.t.development, c.cal, player, buyer, seller, loan, check, c.today, [&] { return plan_facts_of(c, seller, player).flags; }, c.issues);
}

// sub_1415394A0: 1.3f when the player's development phase is 1..22 and ConditionBoost_PhaseTraits' first five entries of that row hold
// trait 13, else 1.0f. nullopt when the trait table is not loaded.
std::optional<float> trait_factor(PickContext& c, uint32_t player) {
  if (!c.t.development.boost.complete()) { add_issue(c.issues, "player event valuation: the phase-trait table is not loaded"); return std::nullopt; }
  const int phase = c.w.dev[player].phase;
  if (phase <= 0 || phase >= 23) return 1.0f;
  const auto& tr = c.t.development.boost.traits[size_t(phase)];
  return std::find(tr.begin(), tr.end(), 13) != tr.end() ? 1.3f : 1.0f;  // value 16 (none) never equals 13
}

}  // namespace

// sub_140F65E70: the valuation's draw gate. Short-circuit order as the decompile: row float +0x14 first (no further work below 0.0001).
std::optional<bool> event_draw_gate(PickContext& c, const PickRecord& r) {
  const World& w = c.w;
  if (r.player >= w.players.size()) return false;
  const auto& row = c.t.transfers.pe.rows[size_t(r.type)];
  if (!(row.gate >= 0.0001f)) return false;
  const uint32_t mgr = w.manager_club;
  const int32_t fee = transfer_offer_fee(c, r.player, r.club0(), mgr, row.fee_arg, true);
  const int32_t v8 = int32_t(float(fee) * row.value_factor);
  const std::optional<int32_t> cap = offer_fee_cap(w, c.t, r.player, mgr);
  if (!cap) { add_issue(c.issues, "player event valuation: the fee cap is not decidable (the user entries are unknown)"); return std::nullopt; }
  if (*cap == 0 || v8 < *cap) return false;
  const int rank0 = scout::ranking_byte(w, r.club0());
  if (!(rank0 == 9 || scout::ranking_byte(w, mgr) < rank0)) return false;
  return w.renewal_setting > 2;  // EditData byte +0x1789486
}

void reset_manager_lists(PickManagerLists& l) { l = PickManagerLists{}; }

void append_excluded(PickManagerLists& l, const PickRecord& r) {
  for (const uint32_t h : r.clubs)
    if (h != kNone) l.excluded.push_back(h);
}

// sub_140F632E0.
const std::vector<uint32_t>& manager_all_clubs(PickContext& c) {
  PickManagerLists& l = c.lists;
  if (!l.all.empty()) return l.all;
  const World& w = c.w;
  const Team* mt = w.team_of(w.manager_club);
  l.all_built = true;
  if (!mt) return l.all;
  for (const Team& tm : w.teams) {
    const uint32_t h = tm.handle;
    if (h == kNone || tm.roster.empty() || tm.roster.size() > 30 || tm.non_club || same_team(h, w.manager_club)) continue;
    if ((h >> 14) == 0x136B || (h >> 14) == 0x1409) continue;
    const bool related = std::any_of(tm.search.related.begin(), tm.search.related.end(), [&](uint32_t r) { return (r >> 14) == (w.manager_club >> 14); });
    if (related || same_team(h, mt->parent)) continue;  // parent: Team_GetParentClub; the reserve link never matches (see the header)
    l.all.push_back(h);
  }
  return l.all;
}

// sub_140F62C00.
const std::vector<uint32_t>& manager_excluded_clubs(PickContext& c) {
  PickManagerLists& l = c.lists;
  if (!l.excluded.empty()) return l.excluded;
  const ContractStation& st = c.w.deals.station;
  l.excluded_built = true;
  for (const TrackerSlot& s : c.w.deals.lists[0])
    if (const Contract* tc = slot_round_contract(st, s, kContractTeam, 0)) l.excluded.push_back(uint32_t(tc->subject));  // 0x140F62D32: (1, 0); Offer_Seller
  for (const TrackerSlot& s : c.w.deals.lists[1])
    if (const Contract* tc = slot_round_contract(st, s, kContractAnyKind, 0)) l.excluded.push_back(tc->buyer);  // 0x140F62EAE: (4 = any kind, 0); Offer_Buyer
  for (const auto& rec : c.pending) l.excluded.insert(l.excluded.end(), rec.begin(), rec.end());  // invalid handles included
  return l.excluded;
}

std::optional<int32_t> event_valuation(PickContext& c, const PickRecord& r) {
  const World& w = c.w;
  if (r.player >= w.players.size()) return 0;
  if (r.type < 0 || size_t(r.type) >= c.t.transfers.pe.rows.size()) { add_issue(c.issues, "player event valuation: type outside the table"); return std::nullopt; }
  const auto& row = c.t.transfers.pe.rows[size_t(r.type)];
  const uint32_t mgr = w.manager_club;
  // The user tracker slot of the player: state +8 != 0 and (event 8 passed this season or event 5 not) -> 0.
  if (const auto st = w.deals.entry_state.find(r.player); st != w.deals.entry_state.end() && st->second != 0)
    if (c.cal.passed(kEventWinterWindowEnd, c.today) || !c.cal.passed(kEventSummerWindowEnd, c.today)) return 0;
  const int32_t base = r.club0() != kNone ? transfer_offer_fee(c, r.player, r.club0(), mgr, row.fee_arg, false)
                                          : record_value(w, c.t.development.rating, r.player);  // Finance_Player_Value(ref, 0)
  const int32_t v14 = int32_t(float(base) * row.value_factor);
  const std::optional<int32_t> cap = offer_fee_cap(w, c.t, r.player, mgr);  // sub_140EEBDC0
  if (!cap) { add_issue(c.issues, "player event valuation: the fee cap is not decidable (the user entries are unknown)"); return std::nullopt; }
  // Story scene 71 about this player has been shown this season (its record +0xC == 1, +0x1C the player): the manager knows, and the club pays.
  if (w.scenes.size() <= kInterestScene) {
    add_issue(c.issues, "player event valuation: no scene records (scene 71 read as not shown)");
  } else {
    const SceneRecord& s = w.scenes[kInterestScene];
    if (s.state == SceneRecord::Shown && s.player == (uint64_t(w.players[r.player].id30) << 32 | r.player)) return *cap > 0 && *cap < v14 ? *cap : v14;
  }
  const std::optional<bool> gate = event_draw_gate(c, r);
  if (!gate) return std::nullopt;
  if (*gate && int(c.rng.below(10000)) < int(row.gate * 10000.0f)) return std::min(r.value, *cap);
  const std::optional<float> f = trait_factor(c, r.player);
  if (!f) return std::nullopt;
  int32_t v = int32_t(float(v14) * *f);
  if (*cap > 0 && *cap <= v) v = int32_t(float(*cap) * 0.9f);
  return v;
}

std::optional<std::vector<uint32_t>> pick_candidates(PickContext& c, const PickRecord& r) {
  const World& w = c.w;
  if (r.player >= w.players.size() || r.type < 0 || size_t(r.type) >= c.t.transfers.pe.rows.size() || w.team_of(w.manager_club) == nullptr) {
    add_issue(c.issues, "player event club pick: no valid player, type or user club");
    return std::nullopt;
  }
  const auto& row = c.t.transfers.pe.rows[size_t(r.type)];
  const int u = scout::ranking_byte(w, w.manager_club);
  const int pt = renewal_player_class_term(w, c.t.development, r.player);  // sub_14156FC10
  const std::vector<uint32_t> excluded = manager_excluded_clubs(c);
  uint32_t mask = 0;
  for (int k = 0; k <= row.mask_width && k < 32; ++k) mask |= 1u << k;
  const bool window_end = day_has_event(w, c.today, kEventSummerWindowEnd) || day_has_event(w, c.today, kEventWinterWindowEnd);  // sub_141571A90
  const int tol = window_end || r.type == 10 || r.type == 13 || r.type == 18 ? 2 : 1;  // 0x42400: types 10, 13, 18
  const std::optional<int32_t> value = event_valuation(c, r);  // club0 is still invalid here; may draw
  if (!value) return std::nullopt;
  std::vector<uint32_t> out;
  for (const uint32_t h : manager_all_clubs(c)) {
    if (std::find(excluded.begin(), excluded.end(), h) != excluded.end()) continue;
    const PlanFacts pf = plan_facts_of(c, h, r.player);
    if ((pf.flags & mask) == 0) continue;
    if (std::abs(pf.tier - pt) > tol) continue;
    if (row.gate > 0.0f) {
      if (u == 9 ? pf.tier < 9 : !(pf.tier > u)) continue;
    }
    const Team* tm = w.team_of(h);
    const int32_t w648 = tm ? tm->search.w648 : 0;
    if (w648 <= 0 || w648 >= *value) out.push_back(h);
  }
  return out;
}

void finish_pick(std::vector<uint32_t> p, size_t need, PickRecord& r, competition::Xorshift128& rng) {
  competition::msvc_sort(p, [](uint32_t a, uint32_t b) { return (a & 0x3FFF) < (b & 0x3FFF); });
  p.erase(std::unique(p.begin(), p.end()), p.end());
  if (p.size() > need) competition::shuffle_msvc(p, rng);
  for (size_t i = 0; i < need && i < p.size() && i < kPickRecordClubs; ++i) r.clubs[i] = p[i];
}

bool pick_clubs(PickContext& c, PickRecord& r) {
  const World& w = c.w;
  const std::optional<std::vector<uint32_t>> cand = pick_candidates(c, r);
  if (!cand) return false;
  const std::vector<uint32_t>& C = *cand;
  if (C.empty()) return true;
  // (game kind 10 only: two extra filters on C, not Master League)
  const size_t need = size_t(c.t.transfers.pe.rows[size_t(r.type)].clubs);
  const uint32_t mgr = w.manager_club;
  const Team& mt = *w.team_of(mgr);
  std::vector<uint32_t> P;
  auto draw20 = [&] { return c.rng.below(100) < 20; };  // unk_1427F6778 = 100; < 0x14
  auto done = [&] {
    if (P.size() < need) return false;
    finish_pick(std::move(P), need, r, c.rng);
    return true;
  };
  // Pass A: the candidate's league handle slot k holds the user club's id.
  for (size_t k = 0; k < 3; ++k) {
    for (const uint32_t h : C) {
      const Team* tm = w.team_of(h);
      if (tm && same_id(mgr, tm->search.league_slot[k]) && draw20()) P.push_back(h);
    }
    if (done()) return true;
  }
  // Pass B: the user club's link slot k (+0x658) holds the candidate.
  for (size_t k = 0; k < 3; ++k) {
    for (const uint32_t h : C)
      if (same_id(mt.search.link_a[k], h) && draw20()) P.push_back(h);
    if (done()) return true;
  }
  // Pass C: the candidate's league value k (+0x66C) equals the competition kind of the user club's league regulation (none: 0xFFFFFFFF,
  // as the search reads it, guess).
  const World::RegWords* rw = reg_of(w, first_league_regulation(w, mgr));
  const uint32_t kind = rw ? uint32_t(rw->kind) : kNone;
  for (size_t k = 0; k < 3; ++k) {
    for (const uint32_t h : C) {
      const Team* tm = w.team_of(h);
      if (tm && tm->search.league_value[k] == kind && draw20()) P.push_back(h);
    }
    if (done()) return true;
  }
  // Pass D: the candidate's squad-mix region k (+0x64C) equals the player's region (+0x144, u16).
  const uint16_t region = uint16_t(w.players[r.player].f144);
  for (size_t k = 0; k < 3; ++k) {
    for (const uint32_t h : C) {
      const Team* tm = w.team_of(h);
      if (tm && tm->mix_region[k] == region && draw20()) P.push_back(h);
    }
    if (done()) return true;
  }
  while (P.size() < need) P.push_back(C[c.rng.below(uint32_t(C.size()))]);  // the fill, |C| > 0
  finish_pick(std::move(P), need, r, c.rng);
  return true;
}

std::optional<bool> event_valid(PickContext& c, const PickRecord& r, bool tracker_flag12) {
  if (!tracker_flag12) return true;  // no slot, or byte +12 == 0 (the port holds no writer of it)
  const World& w = c.w;
  if (r.player >= w.players.size()) return std::nullopt;
  const int32_t v = record_value(w, c.t.development.rating, r.player);
  const std::optional<int32_t> o = event_valuation(c, r);
  const std::optional<int32_t> cap = offer_fee_cap(w, c.t, r.player, w.manager_club);
  if (!o || !cap) return std::nullopt;
  if (*o == *cap || *o == 0) return true;
  return v < *o;
}

namespace {
// One day back / forward on the no-leap month table (month_length: February 28) the game's date helpers use.
uint32_t prev_day_noleap(uint32_t d) {
  int y = date_year(d), m = date_month(d), dd = date_day(d);
  if (dd > 1) return make_date(y, m, dd - 1);
  if (--m < 1) { m = 12; --y; }
  return make_date(y, m, month_length(m));
}
uint32_t next_day_noleap(uint32_t d) {
  int y = date_year(d), m = date_month(d), dd = date_day(d);
  if (dd < month_length(m)) return make_date(y, m, dd + 1);
  if (++m > 12) { m = 1; ++y; }
  return make_date(y, m, 1);
}
}  // namespace

std::optional<uint32_t> short_loan_offer_end(const World& w, uint32_t today) {
  const std::optional<uint32_t> end = next_contract_window_end(w, prev_day_noleap(today));
  const std::optional<uint32_t> start = end ? next_window_start(w, *end) : std::nullopt;
  return start ? std::optional(prev_day_noleap(*start)) : std::nullopt;
}

std::optional<bool> club_tempts(const World& w, const MlTables& t, uint32_t today, const PendingEvent& e) {
  static constexpr int kTypes[] = {7, 9, 11, 12, 14, 15, 17};
  if (std::find(std::begin(kTypes), std::end(kTypes), e.type) == std::end(kTypes)) return false;
  const auto rank = [&](uint32_t team) {  // the club-ranking entry's +4, -1 without one, compared unsigned
    const auto& all = w.club_ranking;
    const auto it = std::find(all.begin(), all.end(), team);
    return it == all.end() ? kNone : uint32_t(it - all.begin()) + 1;
  };
  if (rank(e.club0()) >= 10 && rank(e.club0()) >= rank(w.manager_club)) return false;
  std::vector<std::string> issues;
  const scout::DayCalendar calendar(w, false, issues);
  PickManagerLists lists;
  const std::vector<std::array<uint32_t, kPickRecordClubs>> none;
  pes::competition::Xorshift128 no_draws;
  PickContext pick{w, t, calendar, no_draws, lists, none, issues, nullptr, today};
  PickRecord r;
  r.player = e.player, r.type = e.type, r.clubs = e.clubs, r.value = e.value;
  return event_draw_gate(pick, r);
}

std::optional<uint32_t> event_offer_date(PickContext& c, const PickRecord& r) {
  const World& w = c.w;
  if (r.type < 0 || size_t(r.type) >= c.t.transfers.pe.rows.size() || !c.t.transfers.pe.rows[size_t(r.type)].fee_arg) return kDateInvalid;
  const std::optional<uint32_t> first = short_loan_offer_end(w, c.today);
  if (!first) { add_issue(c.issues, "player event offer: the window dates (events 3 / 5 / 6 / 8) are not held"); return std::nullopt; }
  const uint32_t v12 = *first;
  const std::optional<uint32_t> start2 = next_window_start(w, next_day_noleap(v12));
  if (!start2) { add_issue(c.issues, "player event offer: the window dates (events 3 / 6) are not held"); return std::nullopt; }
  const uint32_t v23 = prev_day_noleap(*start2);
  if (!w.deals.entries_known) { add_issue(c.issues, "player event offer: the tracker entries are unknown (the loan end is not decidable)"); return std::nullopt; }
  const Contract* e = find_entry(w.deals, r.player);
  const uint32_t end = e ? e->end : kDateInvalid;
  if (has_date(end)) {
    if (date_before(end, v12)) return kDateInvalid;
    if (date_before(end, v23)) return v12;
  }
  return int(c.rng.below(100)) < 70 ? v23 : v12;
}

std::optional<std::optional<PassDeal>> build_event_offer(PickContext& c, const PickRecord& r) {
  const World& w = c.w;
  const uint32_t user = w.manager_club, club = r.club0();
  if (r.player >= w.players.size() || user == kNone || club == kNone) {
    add_issue(c.issues, "player event offer: no player, user club or buyer");
    return std::nullopt;
  }
  const std::optional<uint32_t> date = event_offer_date(c, r);
  if (!date) return std::nullopt;
  const std::optional<int32_t> value = event_valuation(c, r);
  if (!value) return std::nullopt;
  const int flag = c.t.transfers.pe.rows[size_t(r.type)].offer_flag;
  const bool loan = !is_invalid_date(*date);
  PassDeal d;
  d.player = r.player;
  d.buyer = club;
  d.seller = user;
  d.transfer = true;
  d.loan = loan;
  d.plan_kind = flag;
  d.fee = *value != 0 ? *value : transfer_offer_fee(c, r.player, club, user, loan, true);
  const Player& p = w.players[r.player];
  const bool refused_t = user_offer_check_refuses(p, false);  // the generator's TeamContract carries no option
  bool refused_c = false;
  if (loan) {
    d.loan_end = *date;
  } else {  // ComAgent_BuildContractOffer(agent, player, club0, Date_Invalid, 0), built even when the TeamContract was refused
    const std::optional<uint32_t> end = contract_offer_end(w, c.t.competitions, r.player, club, c.today, c.rng);
    if (!end) { add_issue(c.issues, "player event offer: calendar event 5 or 8, or the season month, missing: contract end not valid"); return std::nullopt; }
    d.contract_end = *end;
    d.wage = setup_player_wage(w, c.t.development, r.player, club);
    d.offer_value = offer_value(w, c.t, r.player, club);
    refused_c = user_offer_check_refuses(p, false);
  }
  if (refused_t || refused_c) return std::optional<PassDeal>{};
  return std::optional<PassDeal>{d};
}

}  // namespace pes::ml
