// See user_renewal.h. Provenance: private-reference/t7/a7/notes.md (static reads, probes 51, 95, 96, 97), criteria doc 2026-12-08.
#include "ml/user_renewal.h"
#include "ml/calendar.h"

#include "ml/user_offer.h"
#include "ml/user_commands.h"

#include <algorithm>

#include "competition/club_ranking.h"
#include "ml/contract_offer.h"
#include "ml/finance.h"
#include "ml/messages.h"
#include "ml/squad_meter.h"
#include "team/rating.h"

// One rounding per float operation, as the game's single-precision code (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

std::array<int32_t, pes::team::kGetters> getters(const World& w, uint32_t idx) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return g;
}

int position_rating_of(const World& w, const DevelopmentTables& t, uint32_t idx) {
  return pes::team::position_rating(getters(w, idx), t.rating, 0xD, 2) & 0xFF;  // registered position (code 0xD), condition 2
}

// The creator's option base by option kind, as read: kinds 0 to 3 give 10 / 20 / 30 / 30 (criteria 1.4).
int option_base(int kind) { return kind == 0 ? 10 : kind == 1 ? 20 : kind == 2 ? 30 : kind == 3 ? 30 : 0; }

struct Item { uint32_t player; int v; };

// The player's 1-based place in `items` after the MSVC sort by `less`.
template <class Less>
int rank_of(std::vector<Item> items, uint32_t player, Less less) {
  pes::competition::msvc_sort(items, less);
  for (size_t i = 0; i < items.size(); ++i)
    if (items[i].player == player) return int(i) + 1;
  return int(items.size()) + 1;  // not reached: the player is always in the list
}

// Value A of an option kind for a squad member (the probability functions 0x14156BFD0 / 0x141571050 / 0x14156D1D0 / 0x14156C620).
int value_a(const World& w, int kind, uint32_t idx) {
  const auto& f = w.dev[idx].f;
  switch (kind) {
    case 0: case 1: return w.dev[idx].f[0x2D] & 0xFF;  // Player_GetField 0x2D, read as a byte
    case 2: return f[0x14];                          // Finishing
    default: return f[0] == 0 ? f[0x10] : f[0x0F];   // goalkeeper awareness for a goalkeeper, else defensive awareness
  }
}

bool holds_status(const UserDeals& d, uint32_t player, std::initializer_list<int> statuses) {
  // UserClub_Tracker_HasPlayerWithStatus(list 2): statuses 1, 3, 4 only (2 and the others are skipped by the function itself).
  for (const TrackerSlot& s : d.lists[2])
    for (const Negotiation& n : s.negotiations)
      for (const Round& r : n.rounds) {
        const Contract* c = find_contract(d.station, r.contract);
        if (!c || c->kind != kContractPlayer || c->subject != player) continue;
        if (c->status != 1 && c->status != 3 && c->status != 4) continue;
        if (std::find(statuses.begin(), statuses.end(), int(c->status)) != statuses.end()) return true;
      }
  return false;
}

int player_class_term(const World& w, const DevelopmentTables& t, uint32_t idx) {
  // 0x14156FC10 (clamp 0..9 of the class, club and position terms; 0 for a state-6 record).
  const Player& p = w.players[idx];
  const int nibble = int(p.w13c & 0xF);
  if (nibble == 6) return 0;
  const int cls = std::min<int>(w.dev[idx].f[0x30], 7);  // Player_ClassCapped
  int c;
  if (nibble == 2) c = 1;
  else if (nibble == 1) c = 5;
  else if (const Team* tm = w.team_of(p.team0)) c = pes::scout::ranking_byte(w, tm->handle);
  else c = 0;
  const int v = (cls + 1) / 2 + (c - 3) / 2 + (position_rating_of(w, t, idx) - 55) / 10;
  return std::clamp(v, 0, 9);
}

}  // namespace

int renewal_player_class_term(const World& w, const DevelopmentTables& t, uint32_t idx) { return player_class_term(w, t, idx); }

int renewal_term(int age, int nibble) {
  if (nibble == 3) return 2;
  if (age <= 23) return 3;
  if (age <= 31) return 5;
  if (age <= 34) return 2;
  return 1;
}

int renewal_hit_chance(int rank_a, int rank_b) { return std::max(0, 5 * (18 - rank_a - rank_b)); }

int32_t renewal_option_value(int kind, int extra, int32_t wage) {
  const int base = option_base(kind);
  if (base == 0) return 0;
  const float f = (float(base + extra) / 10000.0f) * float(wage);
  const int64_t v = int64_t(f);  // cvttss2si
  if (v == 0) return 0;
  return finance_clamp(std::clamp<int64_t>(v, -99999999, 99999999));
}

bool day_has_event(const World& w, uint32_t date, int type) { return calendar_has_event(w, type, date); }  // Calendar_DayHasEvent (dated)

namespace {
// Calendar_NextContractWindowEnd's scheme over the event types `ta` and `tb`.
std::optional<uint32_t> next_of_event_pair(const World& w, uint32_t date, int ta, int tb) {
  const std::optional<uint32_t> ea = calendar_event_date(w, ta), eb = calendar_event_date(w, tb);
  if (!ea || !eb) return std::nullopt;
  // Date_FromMonthDay: the day clamped to the month, 0 -> 1.
  auto in_year = [&](uint32_t ev, int year) {
    const int m = date_month(ev);
    return make_date(year, m, std::clamp(date_day(ev), 1, month_length(m)));
  };
  const int y = date_year(date);
  std::array<uint32_t, 2> c = {in_year(*ea, y), in_year(*eb, y)};
  if (date_before(c[1], c[0])) std::swap(c[0], c[1]);
  // guess: "after the date" is strict (a window end falling on the date itself gives the next one; unread at that boundary)
  for (uint32_t d : c) if (date_before(date, d)) return d;
  return in_year(c[0], y + 1);
}
}  // namespace

std::optional<uint32_t> next_contract_window_end(const World& w, uint32_t date) {
  return next_of_event_pair(w, date, kEventSummerWindowEnd, kEventWinterWindowEnd);
}

std::optional<bool> first_window_open(const World& w, uint32_t date) {
  if (w.contract_gate) return true;
  // Calendar_NextContractWindowEnd takes today for an invalid date (its first test)
  const std::optional<uint32_t> end = next_contract_window_end(w, w.season_start == kDateInvalid ? w.date : w.season_start);
  if (!end) return std::nullopt;
  return date_before(*end, date);  // the gate is false on and before the end date
}

std::optional<uint32_t> next_window_start(const World& w, uint32_t date) {
  return next_of_event_pair(w, date, kEventSummerWindowStart, kEventWinterWindowStart);
}

std::optional<uint32_t> event5_contract_end(const World& w, uint32_t today, int years) {
  const std::optional<uint32_t> anchor = season_event_date(w, kEventSummerWindowEnd, today);
  if (!anchor) return std::nullopt;
  // guess: Calendar_EventPassedThisSeason(5) is "the event date in this season is before today" (strict); the season placement of
  // season_event_date is the season-start year, exact for an event month at or after the season month (event 5 in an August start).
  const int passed = date_before(*anchor, today) ? 1 : 0;
  return make_date(date_year(*anchor) + years + passed, date_month(*anchor), date_day(*anchor));
}

std::optional<uint32_t> renewal_end_date(const World& w, uint32_t player, uint32_t today) {
  const Player& p = w.players[player];
  return event5_contract_end(w, today, renewal_term(p.age & 0xFF, int(p.w13c & 0xF)));
}

int renewal_score(const World& w, const MlTables& t, const pes::scout::ClubPlan& plan, uint32_t player, const Team& club) {
  const Player& p = w.players[player];
  int meter;
  if (const int* m = w.squad_meter.find(player)) {
    meter = *m;
  } else {
    std::vector<bool> icon(w.players.size());
    for (size_t i = 0; i < icon.size() && i < w.dev.size(); ++i) icon[i] = w.dev[i].phase == 0x12;
    meter = meter_value(w, t, icon, player, club, club.tactics.positions());
  }
  int score = p.morale - meter;  // 0x140F7C240
  // 0x140F7CC70: the plan flags of the player at the club (a valid club: the plan's flags, not the invalid-team fallback).
  score += pes::scout::plan_flag_weight(pes::scout::plan_flags_of(w, t, plan, player));
  score += -20 * int(w.renewal_setting);
  const int club_rank = pes::scout::ranking_byte(w, club.handle);
  score += 2 * ((p.age & 0xFF) + 5 * (club_rank - player_class_term(w, t.development, player) - 1));
  return score;
}

int renewal_option_chance(const World& w, const DevelopmentTables& t, const Team& club, uint32_t player, int kind) {
  // The squad (the club's roster, the player appended when absent), and the two orders it is ranked in.
  std::vector<uint32_t> squad;
  for (uint32_t i : club.roster) if (i < w.players.size()) squad.push_back(i);
  if (std::find(squad.begin(), squad.end(), player) == squad.end()) squad.push_back(player);
  std::vector<Item> by_rating;
  for (uint32_t i : squad) by_rating.push_back({i, position_rating_of(w, t, i)});
  const int rank_b = rank_of(by_rating, player, [](const Item& a, const Item& b) { return a.v > b.v; });  // 0x140B8C8C0: descending
  std::vector<Item> items;
  for (uint32_t i : squad) items.push_back({i, value_a(w, kind, i)});
  const int rank_a = kind == 1 ? rank_of(items, player, [](const Item& a, const Item& b) { return a.v > b.v; })   // 0x140B8C8C0: descending
                               : rank_of(items, player, [](const Item& a, const Item& b) { return a.v < b.v; });  // 0x140FA4C60: ascending
  int p = renewal_hit_chance(rank_a, rank_b);
  // Kind 2 (0x14156D1D0) is 0 unless the player's line (0x141513910 -> 0x141513880 over the registered position: 1-3 -> 0,
  // 4-8 -> 1, 9-12 -> 2, else 3) is 1 or 2. Session 101: pesemu run of the game's four probability functions on the probe 95 dump
  // (private-reference/t7/a7/oracle/optprob95.py) gives p296 0 / 0 / 50 / 0 in draw order.
  if (kind == 2) { const int pos = int(w.dev[player].f[0]); if (pos < 4 || pos > 12) p = 0; }
  if (kind == 3 && w.dev[player].f[0] > 3) p = 0;  // a goalkeeper-awareness option only for registered positions 0..3
  return p;
}

int32_t renewal_reference_wage(const World& w, const DevelopmentTables& t, uint32_t player, uint32_t club) {
  // 0x140EEDD80: a state-6 record keeps its stored wage, else MLSetup_PlayerWage at the club.
  return (w.players[player].w13c & 0xF) == 6 ? w.players[player].wage : setup_player_wage(w, t, player, club);
}

std::optional<RenewalOffer> create_renewal(const World& w, const DevelopmentTables& t, const Team& club, uint32_t player, uint32_t today,
                                           const std::array<bool, 4>* ui_options, pes::competition::Xorshift128& rng) {
  const std::optional<uint32_t> end = renewal_end_date(w, player, today);
  if (!end) return std::nullopt;
  RenewalOffer o;
  o.end = *end;
  o.wage = renewal_reference_wage(w, t, player, club.handle);

  for (int kind : kRenewalOptionOrder) {
    bool hit;
    int extra;
    if (ui_options) {
      hit = (*ui_options)[size_t(kind)];
      extra = 10;
    } else {
      hit = renewal_option_chance(w, t, club, player, kind) >= int(rng.below(100));  // the draw is taken for every kind, p 0 included
      extra = 0;
    }
    if (hit) {
      if (!ui_options) extra = 1 + int(rng.below(10));  // conditional on the hit
      o.options[size_t(kind)] = renewal_option_value(kind, extra, o.wage);
    }
    o.hit[size_t(kind)] = hit;
  }
  return o;
}

void renewal_prune_entries(World& w) {
  const Team* u = w.user_team();
  std::erase_if(w.deals.asked_better, [&](uint32_t p) { return !u || std::find(u->roster.begin(), u->roster.end(), p) == u->roster.end(); });
  std::erase_if(w.deals.offer_policy, [&](const auto& e) { return !u || std::find(u->roster.begin(), u->roster.end(), e.first) == u->roster.end(); });
  for (auto it = w.deals.entry_state.begin(); it != w.deals.entry_state.end();) {
    if (u && std::find(u->roster.begin(), u->roster.end(), it->first) != u->roster.end()) ++it;
    else it = w.deals.entry_state.erase(it);
  }
}

void renewal_daily_first(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
                         std::vector<std::string>* issues, RenewalStats* stats) {
  const Team* user = w.user_team();
  if (!user) return;
  std::optional<pes::scout::ClubPlan> plan;  // built when the first candidate needs a score
  int count_a = 0, count_b = 0;
  // The walk: the tracker's live entries in order (+0x68), each with its contract's end (payload +8; 0x140F05E60, read session 122). With
  // the entries unknown (a World loaded from a dump) the user squad in roster order with the record's end stands for it (guess).
  std::vector<std::pair<uint32_t, uint32_t>> walk;  // {player, end}
  if (w.deals.entries_known) {
    for (ContractRef ref : w.deals.entries)
      if (const Contract* e = live(w.deals.station, ref)) walk.push_back({uint32_t(e->subject), e->end});
  } else {
    for (uint32_t idx : user->roster)
      if (idx < w.players.size()) walk.push_back({idx, contract_date(w.players[idx])});
  }
  for (const auto& [idx, end] : walk) {
    if (idx >= w.players.size() || idx >= w.dev.size()) continue;
    Player& p = w.players[idx];
    // Date_DaysBetween(end, today) < 365, unsigned: an end before today is excluded (criteria 1.1). guess: an end on today counts.
    if (!has_date(end) || date_before(end, today) || days_between(end, today) >= 365) continue;
    if (stats) ++stats->candidates;
    const auto st = w.deals.entry_state.find(idx);
    const uint8_t state = st == w.deals.entry_state.end() ? 0 : st->second;  // an entry exists for every squad player (guess)
    if (state != 0) continue;
    if (p.w13c & 0x4000000u) continue;
    if (holds_status(w.deals, idx, {1, 2})) { ++count_b; continue; }
    if (holds_status(w.deals, idx, {3})) { ++count_a; continue; }
    const bool small = user->roster.size() <= kRenewalSmallSquad;
    // The game scores every candidate; the score is only read when the squad is above the small size, so a small squad skips the plan.
    std::optional<int> score;
    if (!small) {
      if (!plan) plan = pes::scout::club_plan(w, t, size_t(user - w.teams.data()));
      score = renewal_score(w, t, *plan, idx, *user);
      if (stats) stats->scores.push_back({idx, *score});
    }
    if (small || *score > kRenewalScoreOpen) {
      const std::optional<RenewalOffer> offer = create_renewal(w, t.development, *user, idx, today, nullptr, rng);
      if (!offer) {
        if (issues) issues->push_back("renewal creator: event 5 or the season month missing; the candidate was skipped");
        continue;
      }
      Contract c;
      c.kind = kContractPlayer;
      c.subject = idx;
      c.end = offer->end;
      c.wage = offer->wage;
      // The game submits the creator's draft through SubmitDraft, whose option prune (UserClubTracker_PruneDraftOptions 0x140F07DB0) removes
      // every never-registered option whose status byte +2 is clear; the creator never sets it, so the registered renewal contract holds no
      // option (static, U2e criteria 2.6; probe 102: four renewal contracts on 1 January 2023, 0 options each after the submit). The
      // creator's option draws stay (they consume the generator); only the registered contract loses the options.
      c.options = {};
      c.buyer = w.manager_club;  // the creator's team: the user club (EditData_FindTeamByKind 3), Offer_Buyer's field
      // Payload +0x10 (0x140EFFCD0 lines 197-218): when the player's entry holds an offer value above 0, the larger of it and
      // Finance_Player_OfferValue(player, user club); else the constructor's 0. Entries unknown: 0 (reported by offer_fee_cap's readers).
      if (const Contract* e = w.deals.entries_known ? find_entry(w.deals, idx) : nullptr; e && e->offer_value > 0)
        c.offer_value = std::max(offer_value(w, t, idx, user->handle), e->offer_value);
      // The player's answer on an event-6 day (criteria 1.6): status 3, no draw. Registered with that status.
      const uint16_t id = register_contract(w.deals.station, std::move(c), 3);
      if (id == kNoContract) {
        if (issues) issues->push_back("renewal request: the contract station has no free id; the candidate was skipped");
        continue;
      }
      const std::optional<uint32_t> window_end = next_contract_window_end(w, today);
      if (!window_end) {
        release_contract(w.deals, id);
        if (issues) issues->push_back("renewal request: events 5 and 8 missing; the candidate was skipped");
        continue;
      }
      w.deals.entry_state[idx] = kEntryRequested;
      Negotiation n;
      n.rounds.push_back({id, 1, today, today});
      n.rounds.push_back({id, 2, today, *window_end});
      w.deals.lists[2].push_back({{std::move(n)}});  // the commit's slot (0x140F0B060); AddNegotiation only replaces it afterwards
      ++count_a;
      w.deals.note_unseen(idx);
      if (r) { r->handle_set_adds.push_back(idx); }
      if (stats) {
        ++stats->requests;
        stats->requested.push_back(idx);
        for (size_t k = 0; k < 4; ++k) stats->option_hits[k] += offer->hit[k] ? 1 : 0;
      }
    } else {
      w.deals.entry_state[idx] = kEntryRefused;
      ++count_b;
      w.deals.note_unseen(idx);
      if (r) r->handle_set_adds.push_back(idx);
      if (stats) ++stats->marked;
    }
  }
  if (count_a == 0 && count_b == 0) return;
  if (r) r->renewal_counts.push_back({count_a, count_b});
  World::Message m = new_message(msg::kRenewalsDue);
  m.w28 = uint16_t(count_a);
  m.w2a = uint16_t(count_b);
  m.date = today;
  post_message(w, m);
}

bool renewal_acceptable(const World& w, uint16_t id) {
  const Contract* c = find_contract(w.deals.station, id);
  if (!c || c->kind != kContractPlayer || c->subject >= w.players.size()) return false;
  const uint32_t player = uint32_t(c->subject);
  if (w.deals.entries_known) return find_entry(w.deals, player) != nullptr;
  const Team* user = w.user_team();
  return user && std::find(user->roster.begin(), user->roster.end(), player) != user->roster.end();
}

bool accept_renewal_contract(World& w, uint16_t id, uint32_t today, DealsReport* r, std::vector<std::string>* issues) {
  if (!renewal_acceptable(w, id)) return false;
  Contract* c = nullptr;
  for (Contract& e : w.deals.station.contracts) if (e.id == id) c = &e;
  const uint32_t player = uint32_t(c->subject);
  // UserClub_AnswerNegotiation(id, 2): status 3 unless 4. SdComponent_PostDeal_B(2, slot, invalid): status 4, entry state 0.
  // guess: the activation date is today (PostDeal_B moves it a day on when sub_141571A90(today) == 0 and to the next window start
  // when the window is closed; neither read; the automatic acceptance day is a window-end day, so the window is open). The menu accept
  // (session 143) runs this the same way: probe 111 saw the record's end and wage change on the accept day, 29/6, outside the window.
  // UserFinance_CommitAnswer kind 0 (the answer's finance step; sessions 104/105): the player is ours, so the wage commitment moves
  // by old wage - new wage. Display state only (coach comment and UI readers); added session 105 as a separate correction.
  commit_answer(w, *c);
  c->status = 4;
  c->status_date = today;
  w.deals.entry_state.erase(player);
  std::vector<uint16_t> superseded;  // the negotiation's earlier rounds (offers before a counter): unregistered after the deal
  for (const TrackerSlot& slot : w.deals.lists[2])
    for (const Negotiation& n : slot.negotiations)
      if (!n.rounds.empty() && n.rounds.back().contract == id) superseded = superseded_contracts(w.deals, {n});
  // TransferManager_ExecuteDeal, the same day (probe 97): record end, wage, and +0x144 bit 30 = (offer value > 0), then message
  // 0x10C0016: the renewal PlayerContract becomes the player's entry, the old one status 7 (A7 I2a-0). Entries unknown (a World loaded
  // from a dump): the creator could not take the entry's value, so the bit keeps its value (session 108) and no entry is replaced.
  Player& p = w.players[player];
  if (w.deals.entries_known) set_offer_value_flag(p, c->offer_value);
  p.wage = c->wage;
  p.contract_year = date_year(c->end);
  p.contract_month = date_month(c->end);
  if (date_day(c->end) != month_length(date_month(c->end)) && issues)
    issues->push_back("renewal end date is not a month's last day: the World keeps year and month only");
  if (r) r->renewals_accepted.push_back({player, c->end, c->wage});
  if (w.deals.entries_known) on_deal_executed(w.deals, id);
  if (const Contract* c = find_contract(w.deals.station, id); c && c->subject < w.players.size())
    post_message(w, player_message(w, msg::kRenewalSigned, uint32_t(c->subject)));  // the end of the same handler (0x140EFAB50)
  for (uint16_t old : superseded) release_contract(w.deals, old, r);
  return true;
}

void renewal_accept_day(World& w, uint32_t today, DealsReport* r, std::vector<std::string>* issues) {
  if (w.deadline_hours != 0 || w.deadline_started != 0) return;
  if (!day_has_event(w, today, kEventSummerWindowEnd) && !day_has_event(w, today, kEventWinterWindowEnd)) return;
  std::vector<TrackerSlot>& slots = w.deals.lists[2];
  for (size_t i = slots.size(); i-- > 0;) {  // last slot to first
    std::vector<uint16_t> ids;
    for (const Negotiation& n : slots[i].negotiations) {
      if (n.rounds.empty() || n.rounds.back().kind == 1) continue;
      const Contract* c = find_contract(w.deals.station, n.rounds.back().contract);
      if (!c || c->status == 2 || c->status == 4 || c->status == 5) continue;
      ids.push_back(c->id);
    }
    if (ids.empty()) continue;
    for (uint16_t id : ids) accept_renewal_contract(w, id, today, r, issues);
  }
}

}  // namespace pes::ml
