// See user_offer.h. Provenance per function: FINDINGS "session 107", private-reference/t7/a7/notes.md "Session 107" (Windows asm and PS4
// twins named in db/seeds/a7s107.tsv and db/seeds/ps4/functions.tsv).
#include "ml/user_offer.h"
#include "ml/calendar.h"
#include "ml/accept_chance.h"

#include <algorithm>
#include <array>

#include "ml/career_values.h"
#include "ml/contract_offer.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "ml/user_answer.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"
#include "team/rating.h"

// Each float step rounds as the game's separate single-precision SSE instructions do (no fused multiply-add). Probe 100: morale 100 in
// Finance_Player_OfferValueBonus, 100 * 0.7f - 50 = 20 with mulss / subss, 19 when fused (offer value 6,155 instead of the game's 6,211).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
constexpr int32_t kFeeCeiling = 99999900;  // 0x5F5E09C, unsigned compare (cmova)

uint32_t add_days(uint32_t d, int n) { return date_from_day_number(day_number(d) + n); }
uint64_t ref_of(const World& w, uint32_t idx) { return uint64_t(idx) | uint64_t(w.players[idx].id30) << 32; }

// UserClubTracker_OfferTableFind (0x140F02600) for a valid ref: the first entry with that ref.
const OfferEntry* find_offer(const UserDeals& d, uint64_t ref) {
  for (const OfferEntry& e : d.offers)
    if (!e.empty() && uint16_t(e.ref) == uint16_t(ref) && (e.ref >> 32) == (ref >> 32)) return &e;
  return nullptr;
}

// UserClubTracker_PruneDraftOptions (0x140F07DB0, PS4 0x1273F70), called by both submits before anything is registered: an option that was
// never registered is removed when its status byte +2 (set only by the UI editor, or copied from an option that had it) is clear, a bonus
// option's value is 0, or a ResellOption's payload byte +0xC is 0. In the port a bonus value != 0 comes only from the user's terms or a
// copy of a kept option, so value 0 = removed; the default ResellOption (byte_c 0) is always removed (probe 101: none committed).
// A BuyOutOption (byte +2 = the command's buy-out choice, value 0 also removes it, its held PlayerContract erased from the draft) is
// pruned where the first-offer draft is built (run_user_offer), since its enable byte is the command's; a re-offer copy keeps a kept one.
void prune_draft_options(Contract& c) {
  for (size_t k = 0; k < c.options.size(); ++k)
    if (c.options[k] == 0) c.option_fixed[k] = false;
  if (c.resell && c.resell->byte_c == 0) c.resell.reset();
}

}  // namespace

int offer_rating13(const World& w, const DevelopmentTables& t, uint32_t p) {
  std::array<int32_t, pes::team::kGetters> g{};
  std::copy_n(w.dev[p].f.begin(), g.size(), g.begin());
  return pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF;
}

float league_fee_factor(const World&, uint32_t) { return (100.0f + 100.0f) / 200.0f; }

int32_t transfer_offer_fee(const World& w, const DevelopmentTables& t, const pes::scout::DayCalendar& cal, uint32_t player, uint32_t buyer, uint32_t seller,
                           bool loan, bool check, uint32_t today, const std::function<uint32_t()>& plan_flags, std::vector<std::string>& issues) {
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  constexpr int32_t kFeeCap = 99999900;  // 0x5F5E09C
  if (player >= w.players.size() || buyer == kNone || seller == kNone) return 0;
  if (check && pes::scout::transfer_fee_waived(w, cal, player, today, issues)) return 0;
  const float league = league_fee_factor(w, buyer);
  const uint32_t fl = plan_flags() & 0xFF;  // FUN_140EE1AC0 then FUN_140EEE020
  float g = 0.0f;
  if (fl & 0x02) g = 0.5f;
  if (fl & 0x04) g = g + 0.2f;
  if (fl & 0x08) g = g + -0.1f;
  if (fl & 0x10) g = g + -0.2f;
  if (fl & 0x20) g = g + 0.2f;
  if (fl & 0x40) g = g + -0.1f;
  if (fl & 0x80) g = g + -0.2f;
  g = float(pes::scout::ranking_byte(w, buyer) - pes::scout::ranking_byte(w, seller)) / 10.0f + 1.0f + g;
  if (days_between(contract_date(w.players[player]), today) < 0x16D) g = g + -0.2f;
  g = 0.65f < g ? g : 0.65f;
  float v = float(record_value(w, t.rating, player));  // Finance_Player_Value(ref, 0) at the player's own club
  v = v * league;
  int32_t f = int32_t(g * v);
  if (loan) f = int32_t(float(f) * 0.3f);
  if (const Team* bt = w.team_of(buyer); bt && bt->search.w598 > 0 && f >= bt->search.w598 && f < int32_t(double(bt->search.w598) * 1.1))
    f = bt->search.w598;
  return std::min(f, kFeeCap);
}

int offer_term_years(int age, int nibble) {
  if (nibble == 3) return 2;
  if (age <= 23) return 1;
  if (age <= 29) return 2;
  return 1;
}

std::optional<uint32_t> loan_end_date(const World& w, int n, uint32_t date) {
  if (n == 0) return kDateInvalid;
  const std::optional<uint32_t> e24 = calendar_event_date(w, 24), e25 = calendar_event_date(w, 25);
  if (!e24 || !e25) return std::nullopt;
  const int y = date_year(date);
  auto place = [&](uint32_t ev) {  // the event's month and day in the date's year, a year on when before the date
    const uint32_t d = make_date(y, date_month(ev), date_day(ev));
    return date_before(d, date) ? make_date(y + 1, date_month(ev), date_day(ev)) : d;
  };
  const uint32_t a = place(*e24), b = place(*e25);
  const bool a_first = date_before(a, b);
  uint32_t r;
  if (n & 1) r = a_first ? a : b;
  else { const uint32_t later = a_first ? b : a; r = make_date(date_year(later) - 1, date_month(later), date_day(later)); }
  return make_date(date_year(r) + (n >> 1), date_month(r), date_day(r));
}

std::optional<uint32_t> offer_round_deadline(const World& w, const scout::DayCalendar& cal, uint32_t date, std::vector<std::string>& issues) {
  if (is_invalid_date(date)) date = w.date;
  uint32_t d = add_days(date, 3);
  if (date_before(cal.season_end(date), d)) return d;
  if (cal.window_open(date)) {
    // With +0x1789480 (World::transfer_stops) > 1: from date + 3, up to 365 steps of a day until the date reaches +0x1789474 + that
    // many days (the function's own no-leap month walk; none when +0x1789474 is invalid) or a status-2 day (settings audit S131-2).
    if (w.transfer_stops > 1) {
      const std::optional<uint32_t> target =
          is_invalid_date(w.duty_from) ? std::nullopt : std::optional<uint32_t>(add_days(w.duty_from, int(w.transfer_stops)));
      for (int i = 0; i < 365; ++i, d = add_days(d, 1)) {
        if (target && d == *target) break;
        if (stops_for_manager(w, d)) break;
      }
    }
    const std::optional<uint32_t> end = next_contract_window_end(w, add_days(date, -1));
    if (!end) { issues.push_back("offer round deadline: events 5 and 8 missing (Calendar_NextContractWindowEnd)"); return std::nullopt; }
    if (!date_before(d, *end)) d = *end;  // end before d, or equal
    return d;
  }
  for (int k = 0; k <= 366; ++k, d = add_days(d, 1))
    if (stops_for_manager(w, d)) return d;
  issues.push_back("offer round deadline: no transfer-window status-2 day within 366 days (the game loops without a bound)");
  return std::nullopt;
}

bool offer_scouted(const World& w, uint32_t player) {
  const uint64_t ref = ref_of(w, player);
  if (w.scout)
    for (const auto& rec : w.scout->records)
      for (const auto& s : rec.slots)
        if ((s.ref >> 32) != 0 && uint16_t(s.ref) == uint16_t(ref) && (s.ref >> 32) == (ref >> 32)) return true;
  const OfferEntry* e = find_offer(w.deals, ref);
  return e && e->scouted != 0;
}

int offer_value_bonus(const World& w, const MlTables& t, uint32_t player, uint32_t team) {
  const Player& pl = w.players[player];
  const int c = 30 - (pl.age & 0xFF);
  const int a = int(float(int(pl.w13c >> 18 & 0x7F)) * 0.7f - 50.0f);
  int b = 0;
  if (team != kNoTeam) {
    const Team* tm = w.team_of(team);
    const float imp = tm ? team_importance(w, t.development, player, *tm, tm->tactics.positions()) : 5.0f;  // 5.0 for an invalid team (Player_TeamImportance)
    b = 35 - int(float(int(imp)) * 15.0f);
  }
  int s = 50;
  if (detail::squad_holds(w, player) && !on_loan(pl)) {
    if (const int* meter = w.squad_meter.find(player)) {
      s = *meter;
    } else if (const Team* u = detail::manager_team(w)) {
      std::vector<bool> icon(w.players.size());
      for (size_t i = 0; i < icon.size() && i < w.dev.size(); ++i) icon[i] = w.dev[i].phase == 0x12;
      s = meter_value(w, t, icon, player, *u, u->tactics.positions());  // MLSquadMeter_Value(player, kind-3 team)
    }
  }
  const int r = a + b - 4 * s / 10 + c + 20;
  return std::clamp(r, -50, 100);
}

int32_t offer_value(const World& w, const MlTables& t, uint32_t player, uint32_t team) {
  const int32_t v = record_value(w, t.development.rating, player);
  const int d = offer_value_bonus(w, t, player, team);
  const float f = float(d) / 100.0f + 1.0f;
  float m = 1.0f;
  if (float(d) > 0.0f && !detail::squad_holds(w, player)) {
    const Player& pl = w.players[player];
    const float A = float(int(pl.w13c >> 18 & 0x7F)) * 0.001f - 1.0f;
    const float B = float(int(uint8_t(w.dev[player].f[0x30]))) * 0.5f - 2.0f;
    const float C = float(offer_rating13(w, t.development, player)) * 0.1f - 7.5f;
    const float x = A + (B + C);  // the asm's order: (B + C), then A + that
    m = x > 2.0f ? 2.0f : (1.0f > x ? 1.0f : x);  // comiss / maxss: NaN keeps x
  }
  return int32_t(float(v) * f * m);
}

int32_t offer_wage(const World& w, const DevelopmentTables& t, uint32_t player, uint32_t buyer) {
  const Player& pl = w.players[player];
  if ((pl.w13c & 0xF) == 6) return pl.wage;
  return setup_player_wage(w, t, player, buyer);
}

std::optional<int32_t> offer_fee_cap(const World& w, const MlTables& t, uint32_t player, uint32_t team) {
  const Player& pl = w.players[player];
  if (detail::squad_holds(w, player) && !on_loan(pl)) {
    // The tracker entry's PlayerContract: its offer value (payload +0x10); no live entry -> the value branch, skipping the five-entry
    // table (A7 I2a-0). Entries unknown (a World loaded from a dump): not decidable (nullopt; the callers report it).
    if (!w.deals.entries_known) return std::nullopt;
    if (const Contract* e = find_entry(w.deals, player)) return e->offer_value;
  } else if (const OfferEntry* e = find_offer(w.deals, ref_of(w, player))) {
    return e->cap;
  }
  if ((pl.w13c & 0xF) != 3 && (has_offer_value_flag(pl) || player_young_or_regulated(w, player))) return offer_value(w, t, player, team);
  return 0;
}

std::optional<int32_t> offer_transfer_fee(const World& w, const MlTables& t, const scout::DayCalendar& cal, uint32_t player, uint32_t buyer,
                                          uint32_t seller, bool loan, bool short_loan, uint32_t today, std::vector<std::string>& issues) {
  if (player >= w.players.size() || buyer == kNoTeam || seller == kNoTeam) return 0;
  if (scout::transfer_fee_waived(w, cal, player, today, issues)) return 0;
  int32_t v = int32_t(float(record_value(w, t.development.rating, player)) * league_fee_factor(w, buyer));
  const std::optional<int32_t> cap = offer_fee_cap(w, t, player, seller);
  if (!cap) return std::nullopt;
  const int32_t c = *cap;
  if (c > 0 && v > c) v = int32_t(float(c) * 0.9f);
  if (loan) v = int32_t(double(v) * (short_loan ? 0.2 : 0.3));
  if (offer_scouted(w, player)) v = int32_t(double(v) * 0.7);
  if (day_has_event(w, today, kEventSummerWindowEnd) || day_has_event(w, today, kEventWinterWindowEnd)) v = int32_t(double(v) * 1.3);
  if (c > 0 && v > c) v = int32_t(float(c) * 0.9f);
  if (uint32_t(v) > uint32_t(kFeeCeiling)) v = kFeeCeiling;
  return v;
}

namespace {

// The builders' offer value: three conditions, then Finance_Player_OfferValue(player, buyer), else 0.
int32_t gated_offer_value(const World& w, const MlTables& t, uint32_t p, uint32_t buyer) {
  const Player& pl = w.players[p];
  if (has_offer_value_flag(pl) || (pl.age & 0xFF) <= 24 || league_regulation_19_or_80(w, buyer)) return offer_value(w, t, p, buyer);
  return 0;
}

// The BuyOutOption a loan draft starts with, in both builders (0x140EFEDB0 and 0x140F006C0): value = fee(no loan) - fee(loan) as u32
// (UserOffer_BuyOutValue 0x140EEDD30); its PlayerContract: event 5's month and day, today's year + 2 (+ 3 once today is past them), the
// wage and the offer value. nullopt + `why`: an input the World does not hold.
std::optional<Contract::BuyOut> default_buy_out(const World& w, const MlTables& t, const scout::DayCalendar& cal, uint32_t p, uint32_t buyer,
                                                uint32_t seller, bool short_loan, uint32_t today, std::vector<std::string>& issues,
                                                const char*& why) {
  const auto f0 = offer_transfer_fee(w, t, cal, p, buyer, seller, false, false, today, issues);
  const auto f1 = offer_transfer_fee(w, t, cal, p, buyer, seller, true, short_loan, today, issues);
  if (!f0 || !f1) { why = "offer: the buy-out value needs an asking price (not held)"; return std::nullopt; }
  const std::optional<uint32_t> e5 = calendar_event_date(w, kEventSummerWindowEnd);
  if (!e5) { why = "offer: event 5 missing (the buy-out contract's end)"; return std::nullopt; }
  const int em = date_month(*e5), ed = date_day(*e5), tm = date_month(today), td = date_day(today);
  const bool on_or_before = tm < em || (tm == em && td <= ed);
  Contract::BuyOut b;
  b.value = int32_t(uint32_t(*f0) - uint32_t(*f1));
  b.end = make_date(date_year(today) + (on_or_before ? 2 : 3), em, ed);
  b.wage = offer_wage(w, t.development, p, buyer);
  b.offer_value = gated_offer_value(w, t, p, buyer);
  return b;
}

// The offer screen's commit on the TeamContract (0x140B9DA20, 0x140BA07B0): see ReOffer. False: the release fee is not held.
bool set_team_fees(const World& w, const MlTables& t, Contract& tc, int32_t gross) {
  const std::optional<int32_t> cap = is_invalid_date(tc.loan_date) ? offer_fee_cap(w, t, tc.player, uint32_t(tc.subject)) : 0;
  if (!cap) return false;
  tc.fee_first = gross;
  tc.fee = *cap > 0 ? std::min(gross, *cap) : gross;
  if (!tc.members.empty()) tc.fee = std::max(0, tc.fee - record_value(w, t.development.rating, uint32_t(tc.members.back())));
  return true;
}

bool set_club_terms(const World& w, const MlTables& t, Contract& tc, const OfferTerms& o) {
  if (o.loan_end) tc.loan_date = *o.loan_end;
  if (o.exchange) {   // UserClubTracker 0x140F0C6C0: the ref vector replaced, an invalid ref skipped
    tc.members.clear();
    if (*o.exchange != kNoExchange) tc.members.push_back(*o.exchange);
  }
  if (tc.resell && o.resale) tc.resell = Contract::Resell{tc.resell->value, uint8_t(*o.resale), tc.buyer, uint32_t(tc.subject)};
  return !(o.fee || o.exchange) || set_team_fees(w, t, tc, o.fee.value_or(tc.fee_first));
}
// The option to buy of a loan with the user's terms; whether it stays (`on`: it was in the round before). The prune takes one switched off or of value 0.
bool set_buyout(Contract& tc, bool on, const OfferTerms& o) {
  if (o.buyout_value) tc.buyout->value = *o.buyout_value;
  if (o.buyout_wage) tc.buyout->wage = *o.buyout_wage;
  if (o.buyout.value_or(on) && tc.buyout->value != 0) return true;
  tc.buyout.reset();
  return false;
}
const char* unusable_terms(const OfferTerms& o) {
  const auto negative = [](const std::optional<int32_t>& v) { return v && *v < 0; };
  if (negative(o.fee) || negative(o.buyout_value) || negative(o.buyout_wage) || negative(o.wage) || negative(o.offer_value) ||
      (o.options && std::any_of(o.options->begin(), o.options->end(), [](int32_t v) { return v < 0; })))
    return "offer: a sum below nothing";
  if (o.resale && (*o.resale < 0 || *o.resale > 100)) return "offer: the share of the next sale is 0 to 100 per cent";
  return nullptr;
}

// The exchange player of an offer: nullptr when the port can take him, else why not. State 2..4: ComAgent_EvaluateNegotiation 0x140F96630
// counts his contract alone as a complete deal, which is not covered.
// Whom the exchange list (0x140C7AFD0, kind 11) turns down: retiring, no renewal wanted, in an offer of the last two rounds as an exchange player, moving,
// in talks with another club, or with a contract about to run out or in dispute.
ExchangeRefusal exchange_refused(const World& w, const scout::DayCalendar& cal, uint32_t player, std::vector<std::string>& issues) {
  if (!detail::squad_holds(w, player) || on_loan(w.players[player])) return {"offer: the exchange player is not a player of the user club", {}};
  const Player& p = w.players[player];
  if (const uint32_t state = p.w13c & 0xF; state >= 2 && state <= 4) return {"offer: an exchange player with a signed contract or about to leave (states 2 to 4) is not covered", {}};
  const auto entry = w.deals.entry_state.find(player);
  const int stance = entry == w.deals.entry_state.end() ? 0 : entry->second;
  constexpr uint32_t kRetires = 17891423, kLeavesInSummer = 18154045, kInTalks = 17891616, kMoving = 17891422, kNotAllowed = 2031698, kContractOpen = 17891615;
  if (ends_career(p)) return {"offer: the exchange player ends his career", {kRetires}};
  if (stance == kEntryNoRenewal) return {"offer: the exchange player leaves when his contract ends", {kLeavesInSummer}};
  if (tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) return {"offer: the exchange player is offered in other talks already", {kInTalks}};
  if ((p.w13c & 0x30) == 0x30) return {"offer: the exchange player has only just moved or is about to move", {kMoving}};
  if (in_open_talks(w, 1, player)) return {"offer: another club is in talks about the exchange player", {kInTalks}};
  if (stance == 2 || scout::transfer_fee_waived(w, cal, player, w.date, issues)) return {"offer: the exchange player's own contract is not settled", {kNotAllowed, kContractOpen}};
  return {};
}

// The option's PlayerContract, a contract of its own in the draft (registered and answered beside the TeamContract).
void set_held_terms(Contract& pc, const Contract::BuyOut& b) {
  pc.end = b.end;
  pc.wage = b.wage;
  pc.offer_value = b.offer_value;
}
Contract held_contract(uint32_t buyer, uint32_t p, const Contract::BuyOut& b) {
  Contract pc;
  pc.kind = kContractPlayer;
  pc.buyer = buyer;
  pc.subject = p;
  set_held_terms(pc, b);
  return pc;
}

}  // namespace

ExchangeRefusal exchange_refusal(const World& w, uint32_t player) {
  std::vector<std::string> issues;
  return exchange_refused(w, scout::DayCalendar(w, false, issues), player, issues);
}

void set_player_terms(Contract& pc, const OfferTerms& o) {
  if (o.wage) pc.wage = *o.wage;
  if (o.end) pc.end = *o.end;
  if (o.options) pc.options = *o.options;
  if (o.offer_value) pc.offer_value = *o.offer_value;
}

std::optional<OfferDraft> offer_draft(const World& w, const MlTables& t, const scout::DayCalendar& cal, const OfferCommand& cmd, std::vector<std::string>& issues, const char*& why) {
  const int loan_kind = cmd.id == kCmdOfferLoan ? 2 : cmd.id == kCmdOfferShortLoan ? 1 : 0;   // the builder's a5
  const uint32_t p = cmd.player, today = w.date;
  const Player& pl = w.players[p];
  OfferDraft out;
  if (!scout::transfer_fee_waived(w, cal, p, today, issues)) {
    Contract& c = out.club.emplace();
    if (loan_kind != 0) {
      const std::optional<uint32_t> end = next_contract_window_end(w, add_days(today, -1));
      if (!end) { why = "offer: events 5 and 8 missing (Calendar_NextContractWindowEnd)"; return std::nullopt; }
      const std::optional<uint32_t> le = loan_end_date(w, loan_kind, *end);
      if (!le) { why = "offer: events 24 and 25 missing (Calendar_LoanEndDate)"; return std::nullopt; }
      c.loan_date = *le;
    }
    const std::optional<int32_t> fee = offer_transfer_fee(w, t, cal, p, cmd.buyer, cmd.seller, loan_kind != 0, loan_kind == 1, today, issues);
    if (!fee) { why = "offer: the fee cap needs a user-squad player's asking price (tracker entry +0x10, not held)"; return std::nullopt; }
    c.kind = kContractTeam;
    c.buyer = cmd.buyer;
    c.subject = cmd.seller;
    c.player = p;
    c.fee = c.fee_first = *fee;
    if (loan_kind == 0) c.resell = Contract::Resell{0, 0, cmd.buyer, cmd.seller};
    else if (!(c.buyout = default_buy_out(w, t, cal, p, cmd.buyer, cmd.seller, loan_kind == 1, today, issues, why))) return std::nullopt;
  }
  if (loan_kind == 0) {
    const std::optional<uint32_t> end = event5_contract_end(w, today, offer_term_years(pl.age & 0xFF, int(pl.w13c & 0xF)));
    if (!end) { why = "offer: event 5 or the season month missing (the contract's end)"; return std::nullopt; }
    Contract& pc = out.player.emplace();   // its four bonus options have the value 0
    pc.kind = kContractPlayer;
    pc.buyer = cmd.buyer;
    pc.subject = p;
    pc.end = *end;
    pc.wage = offer_wage(w, t.development, p, cmd.buyer);
    pc.offer_value = gated_offer_value(w, t, p, cmd.buyer);
  }
  return out;
}

std::optional<OfferDraft> reoffer_draft(const World& w, const MlTables& t, const scout::DayCalendar& cal, size_t list, size_t slot, std::vector<std::string>& issues, const char*& why) {
  OfferDraft out;
  for (const Negotiation& n : w.deals.lists.at(list).at(slot).negotiations) {
    const Contract* last = n.rounds.empty() ? nullptr : find_contract(w.deals.station, n.rounds.back().contract);
    if (!last || last->kind > kContractTeam) { why = "re-offer: a last-round contract is not registered or not a player / team contract (the draft is aborted)"; return std::nullopt; }
    if (last->kind == kContractPlayer) { out.player = *last; continue; }
    out.club = *last;
    if (is_invalid_date(last->loan_date)) continue;
    std::optional<Contract::BuyOut>& b = out.club->buyout;
    out.buyout_on = b.has_value();
    for (auto it = n.rounds.rbegin(); it != n.rounds.rend() && !b; ++it)
      if (const Contract* c = find_contract(w.deals.station, it->contract)) b = c->buyout;
    if (b) continue;
    const std::optional<uint32_t> end = next_contract_window_end(w, add_days(w.date, -1));
    const std::optional<uint32_t> short_end = end ? loan_end_date(w, 1, *end) : std::nullopt;
    if (!short_end) { why = "re-offer: the short loan's end date is not computable (the buy-out value)"; return std::nullopt; }
    b = default_buy_out(w, t, cal, last->player, last->buyer, uint32_t(last->subject), last->loan_date == *short_end, w.date, issues, why);
    if (!b) return std::nullopt;
  }
  if (out.club && !is_invalid_date(out.club->loan_date)) out.player.reset();   // the option's own, not the user's to set
  return out;
}

OfferReport run_user_offer(World& w, const MlTables& t, const OfferCommand& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  OfferReport rep;
  using R = OfferReport::Result;
  auto refuse = [&](R res, const std::string& why) { rep.result = res; rep.issues.push_back(why); return rep; };
  if (cmd.id != kCmdOfferTransfer && cmd.id != kCmdOfferTransferB && cmd.id != kCmdOfferShortLoan && cmd.id != kCmdOfferLoan) return refuse(R::Invalid, "offer: not an offer command");
  const bool loan = cmd.id == kCmdOfferShortLoan || cmd.id == kCmdOfferLoan;
  const uint32_t p = cmd.player;
  if (p >= w.players.size() || p > 0xFFFF || w.players[p].id30 != cmd.player_id || cmd.player_id == 0)
    return refuse(R::Invalid, "offer: the player ref does not name a record");
  if (!loan && (cmd.of_buyout() || cmd.loan_end)) return refuse(R::Invalid, "offer: a loan's terms on a transfer command (only loan drafts hold a BuyOutOption)");
  if (loan && (cmd.of_player() || cmd.resale || cmd.loan_end)) return refuse(R::Invalid, "offer: a transfer's terms on a loan offer");
  if (const char* wrong = unusable_terms(cmd)) return refuse(R::Invalid, wrong);
  if (cmd.exchange && loan)
    return refuse(R::Invalid, "offer: an exchange player on a loan offer (the offer screen has no such item, UI_OfferEditor_BuildItems)");
  if (w.manager_club == kNoTeam || cmd.buyer != w.manager_club)
    return refuse(R::Unsupported, "offer: the buyer is not the user club (the CPU-buyer draft and list 1 are not covered by U1)");
  if (!w.scout && !cmd.emergency) return refuse(R::Unsupported, "offer: the scout records (World::scout) are not held: UserOffer_IsScoutedPlayer cannot run");
  const uint32_t today = w.date;
  scout::DayCalendar cal(w, false, rep.issues);
  if (cmd.exchange && *cmd.exchange != kNoExchange)
    if (const ExchangeRefusal no = exchange_refused(w, cal, *cmd.exchange, rep.issues); no.why) return refuse(R::Invalid, no.why);
  const Player& pl = w.players[p];

  // ---- 1. The draft with the user's terms (no change yet). ----
  const char* why = "";
  std::optional<OfferDraft> made = offer_draft(w, t, cal, cmd, rep.issues, why);
  if (!made) return refuse(R::Unsupported, why);
  std::vector<Contract> draft;
  if (made->club) {
    if (!set_club_terms(w, t, *made->club, cmd)) return refuse(R::Unsupported, "offer: the fee cap is not decidable (tracker entries unknown)");
    // A loan's option to buy: its PlayerContract stands in the draft ahead of the TeamContract (sub_140F0F040; probe 102: PC 0x20, TC 0x21, negotiations in
    // that order); the prune removes both when it is not enabled or of value 0 (probe 100: one id per loan).
    if (made->club->buyout && set_buyout(*made->club, false, cmd)) draft.push_back(held_contract(cmd.buyer, p, *made->club->buyout));
    draft.push_back(*made->club);
  } else if (cmd.fee || cmd.exchange || cmd.resale) {
    return refuse(R::Invalid, "offer: he costs no fee; his old club has no part in the talks");
  }
  if (made->player) {
    set_player_terms(*made->player, cmd);
    draft.push_back(*made->player);
  }

  for (Contract& c : draft) prune_draft_options(c);  // SubmitDraft: 0x140F07DB0 before the list choice (0x140F01D20)

  // ---- 2. The list (UserClubTracker_SubmitListChoice): the first contract with a verdict decides. ----
  const Team* job = detail::club_job_team(w);  // EditData_FindTeamByKind(kind 0)
  const uint32_t team0 = job ? job->handle : kNoTeam;
  int list = 3;
  for (const Contract& c : draft) {
    if (c.kind == kContractTeam) { list = c.buyer == team0 ? 0 : 1; break; }
    if (c.buyer != team0) { if (c.buyer == kNoTeam) { list = 1; break; } continue; }
    if (detail::squad_holds(w, p)) return refuse(R::Unsupported, "offer: a tracker entry exists for the player (list 2 from a transfer command, not read)");
    if (scout::transfer_fee_waived(w, cal, p, today, rep.issues)) { list = 0; break; }
  }
  rep.list = list;
  if (list == 3) {  // nothing to submit (a waived fee on a loan): the draft is popped, nothing else changes
    rep.result = R::Done;
    rep.issues.push_back("offer: the draft holds no contract (waived fee on a loan): nothing submitted");
    return rep;
  }
  if (list != 0) return refuse(R::Unsupported, "offer: list " + std::to_string(list) + " submit (not the user buying) not covered by U1");
  const std::optional<uint32_t> deadline = cmd.emergency ? today : offer_round_deadline(w, cal, today, rep.issues);
  if (!deadline) return refuse(R::Unsupported, "offer: the round deadline is not computable");
  // The offer-table entry's values (UserClubTracker_OfferTableAdd): cap for the player's own club (loan club when on loan), the flag.
  const uint32_t own = on_loan(pl) ? pl.loan_owner : pl.team0;
  const std::optional<int32_t> entry_cap = cmd.emergency ? 0 : offer_fee_cap(w, t, p, own);
  if (!entry_cap) return refuse(R::Unsupported, "offer: the offer-table cap needs an asking price (not held)");
  const bool entry_flag = !cmd.emergency && offer_scouted(w, p);

  // ---- 3. Commit: register in draft order, one negotiation per contract, one slot appended to list 0. ----
  TrackerSlot slot;
  uint16_t held_id = kNoContract;  // the BuyOutOption's PlayerContract, registered just before its TeamContract
  for (Contract& c : draft) {
    if (c.buyout) c.buyout->held = held_id;
    const uint16_t id = register_contract(w.deals.station, c, 1);
    if (c.kind == kContractPlayer && loan) held_id = id;
    if (id == kNoContract) {  // ids exhausted: the contracts registered so far stay (the game would not reach this; reported)
      rep.issues.push_back("offer: the station's u16 ids are exhausted");
      break;
    }
    c.id = id;
    rep.contracts.push_back(id);
    // Round kind 2 only for a PlayerContract whose player the draft's TeamContract lists among its exchange members: none here, the seller's
    // agent makes the exchange player's contract (ml/user_answer.cpp).
    slot.negotiations.push_back(Negotiation{{Round{id, 1, today, *deadline}}});
    if (r) r->station_messages.push_back({kMsgOfferRound, id});
  }
  const std::vector<Negotiation> posted = slot.negotiations;
  w.deals.lists[0].push_back(std::move(slot));
  if (!cmd.emergency) for (OfferEntry& e : w.deals.offers)
    if (e.empty()) { e = OfferEntry{ref_of(w, p), *entry_cap, uint8_t(entry_flag ? 1 : 0)}; break; }
  rep.deadline = *deadline;
  rep.result = R::Done;
  // ---- 4. Delivery to the CPU agent (U2a, ml/user_answer.h), in post order once the submit is complete. ----
  for (const Negotiation& n : posted) deliver_negotiation(w, t, n, today, rng, r, &rep.issues, nullptr, cmd.emergency);
  return rep;
}

OfferReport run_user_reoffer(World& w, const MlTables& t, const ReOffer& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  OfferReport rep;
  using R = OfferReport::Result;
  auto refuse = [&](R res, const std::string& why) { rep.result = res; rep.issues.push_back(why); return rep; };
  if (w.manager_club == kNoTeam) return refuse(R::Unsupported, "re-offer: no user club");
  if (cmd.list < 0 || cmd.list > 2) return refuse(R::Invalid, "re-offer: the list is 0, 1 or 2");
  const size_t L = size_t(cmd.list);
  if (cmd.slot >= w.deals.lists[L].size() || w.deals.lists[L][cmd.slot].negotiations.empty())
    return refuse(R::Invalid, "re-offer: no such list-" + std::to_string(L) + " slot");
  const uint32_t today = w.date;
  scout::DayCalendar cal(w, false, rep.issues);
  if (cmd.exchange && *cmd.exchange != kNoExchange) {
    if (L == 1) return refuse(R::Unsupported, "re-offer: asking the buyer for a player in exchange is not covered");
    if (L == 2) return refuse(R::Invalid, "re-offer: a renewal takes no exchange player");
    if (const ExchangeRefusal no = exchange_refused(w, cal, *cmd.exchange, rep.issues); no.why) return refuse(R::Invalid, no.why);
  }

  if (const char* wrong = unusable_terms(cmd)) return refuse(R::Invalid, wrong);

  // ---- 1. The draft (0x140F006C0): a copy of each negotiation's last-round contract, the user's terms applied. Nothing changes yet. ----
  TrackerSlot& slot = w.deals.lists[L][cmd.slot];
  struct Draft { Contract c; std::optional<size_t> negotiation; };  // no negotiation: a contract new in this round
  std::vector<Draft> draft;
  bool loan = false;
  for (size_t ni = 0; ni < slot.negotiations.size(); ++ni) {
    const Negotiation& n = slot.negotiations[ni];
    if (n.rounds.empty()) return refuse(R::Unsupported, "re-offer: a negotiation without rounds (the draft is aborted)");
    // shortcut: the menus' own gating is not read (UI milestone); the rounds decide. List 0: a kind-1 round still waits for the CPU (two copies on the agent list). List 1 (A7 I4b,
    // criteria 1.5): kind 1 is the CPU's offer / counter / refusal (allowed); the user's own round is kind 2 and waits for the CPU. List 2
    // (the user's renewal, session 144): as list 0, the user's round is kind 1.
    if (n.rounds.back().kind == (L == 1 ? 2 : 1)) return refuse(R::Unsupported, "re-offer: a round still waits for the CPU's answer");
    const Contract* last = find_contract(w.deals.station, n.rounds.back().contract);
    if (!last || last->kind > kContractTeam) return refuse(R::Unsupported, "re-offer: a last-round contract is not registered or not a player / team contract (the draft is aborted)");
    if (L == 0 && last->buyer != w.manager_club) return refuse(R::Unsupported, "re-offer: the user club is not the buyer (path I)");
    if (L == 1 && (uint32_t(last->subject) != w.manager_club || last->buyer == w.manager_club || last->kind != kContractTeam))
      return refuse(R::Unsupported, "re-offer: a list-1 slot needs a TeamContract with the user club as seller and a CPU club as buyer");
    if (L == 2) {
      // The renewal (session 144): the draft and the submit have list-2 cases (session 114 reading: SubmitReOffer appends kind 1 for list
      // 2). After the player's refusal the menu offers no new renewal (probe 110: Gomez, the user's own contract at status 2). After his yes it
      // offers one (0x140B52770), and neither the draft (0x140F006C0) nor the submit (0x140F0B960) asks for the status (static, probable).
      if (last->kind != kContractPlayer || !is_user_renewal(w, *last))
        return refuse(R::Unsupported, "re-offer: a list-2 slot needs the user club's PlayerContract for its own player");
      if (last->status == 2) return refuse(R::Invalid, "re-offer: the player refused the renewal (talks broken off: no new offer, probe 110)");
      if (last->status != 1 && last->status != 3) return refuse(R::Invalid, "re-offer: the renewal is not open (it is signed already)");
    }
    if (L == 1 && !last->members.empty()) return refuse(R::Unsupported, "re-offer: exchange players in an incoming offer are not covered");
    Contract d = *last;
    d.id = kNoContract;
    if (d.kind == kContractTeam) {
      if (!is_invalid_date(d.loan_date)) {
        // The BuyOutOption (0x140F006C0): of the latest round that has one, switched on only when that is the last round (byte +2 is cleared
        // otherwise, 0x140F006C0's `i == 0` flag); its copy (BuyOutOption_CopyFrom 0x140F78EA0) writes the held PlayerContract's terms into
        // the draft's PlayerContract of the same player. None in any round: a new option as in a first offer, switched off, its
        // PlayerContract ahead of the TeamContract. The command's buy-out terms are the UI's edits; an option left off or of value 0 is
        // pruned with its PlayerContract (UserClubTracker_PruneDraftOptions). Static, probable (session 146); no capture.
        loan = true;
        std::optional<Contract::BuyOut> b;
        bool on = false;
        for (auto it = n.rounds.rbegin(); it != n.rounds.rend() && !b; ++it)
          if (const Contract* c = find_contract(w.deals.station, it->contract); c && c->buyout) { b = c->buyout; on = it == n.rounds.rbegin(); }
        auto held = draft.end();
        if (b) {
          held = std::find_if(draft.begin(), draft.end(), [&](const Draft& x) { return x.c.kind == kContractPlayer && uint32_t(x.c.subject) == d.player; });
          if (held == draft.end()) return refuse(R::Unsupported, "re-offer: the slot does not hold the buy-out's PlayerContract ahead of the loan");
        } else if (cmd.buyout.value_or(false)) {
          const std::optional<uint32_t> end = next_contract_window_end(w, add_days(today, -1));
          const std::optional<uint32_t> short_end = end ? loan_end_date(w, 1, *end) : std::nullopt;
          if (!short_end) return refuse(R::Unsupported, "re-offer: the short loan's end date is not computable (the buy-out value)");
          const char* why = "";
          b = default_buy_out(w, t, cal, d.player, d.buyer, uint32_t(d.subject), d.loan_date == *short_end, today, rep.issues, why);
          if (!b) return refuse(R::Unsupported, why);
          draft.push_back({held_contract(d.buyer, d.player, *b), std::nullopt});
          held = draft.end() - 1;
        }
        d.buyout.reset();
        if (b) {
          d.buyout = b;
          if (set_buyout(d, on, cmd)) set_held_terms(held->c, *d.buyout);
          else draft.erase(held);
        }
      } else if (!d.resell) {
        d.resell = Contract::Resell{};  // a new ResellOption with its defaults (sub_140F7A800); its +4 takes the contract's player
      }
      if (!set_club_terms(w, t, d, cmd)) return refuse(R::Unsupported, "re-offer: the fee cap is not decidable (tracker entries unknown)");
    } else {
      set_player_terms(d, cmd);
    }
    draft.push_back({d, ni});
  }
  if (loan ? cmd.of_player() || cmd.resale : cmd.of_buyout() || cmd.loan_end)
    return refuse(R::Invalid, "re-offer: a loan takes a fee and buy-out terms, every other offer the contract terms");
  const std::optional<uint32_t> deadline = offer_round_deadline(w, cal, today, rep.issues);
  if (!deadline) return refuse(R::Unsupported, "re-offer: the round deadline is not computable");

  // ---- 2. Submit (0x140F0B960): the option prune (0x140F07DB0), then register, append the round in place, post in draft order. ----
  for (Draft& x : draft) prune_draft_options(x.c);
  rep.list = cmd.list;
  std::vector<Negotiation> posted;
  uint16_t held_id = kNoContract;  // a loan's PlayerContract, registered just before its TeamContract
  for (Draft& x : draft) {
    if (x.c.buyout) x.c.buyout->held = held_id;
    const uint16_t id = register_contract(w.deals.station, x.c, 1);
    if (id == kNoContract) { rep.issues.push_back("re-offer: the station's u16 ids are exhausted"); break; }
    if (loan && x.c.kind == kContractPlayer) held_id = id;
    rep.contracts.push_back(id);
    if (!x.negotiation) slot.negotiations.emplace_back();  // a contract of no earlier round: a new negotiation at the slot's end
    Negotiation& n = x.negotiation ? slot.negotiations[*x.negotiation] : slot.negotiations.back();
    // List 0: kind 1, or 2 for a PlayerContract whose player the slot's TeamContract lists among its exchange members (none here: the
    // seller's agent makes the exchange player's contract).
    // List 1: kind 2, the seller's round (A7 I4b reading 1.1: SubmitReOffer v14 = 2, decompile line 191; PS4 0x1277620 v26 = 2). List 2: kind 1.
    n.rounds.push_back(Round{id, uint8_t(L == 1 ? 2 : 1), today, *deadline});
    posted.push_back(n);
    if (r) r->station_messages.push_back({kMsgOfferRound, id});
  }
  rep.deadline = *deadline;
  rep.result = R::Done;
  for (const Negotiation& n : posted) deliver_negotiation(w, t, n, today, rng, r, &rep.issues);
  return rep;
}

}  // namespace pes::ml
