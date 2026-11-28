#include "scout/club_pass.h"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "ml/career_values.h"
#include "ml/career_formations.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/finance.h"
#include "ml/regulation_queries.h"
#include "ml/squad.h"
#include "scout/club_plan.h"
#include "team/rating.h"

// Each float step rounds as the game's separate single-precision SSE instructions do.
#pragma STDC FP_CONTRACT OFF

namespace pes::scout {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
using ml::kDateInvalid;

// Exe tables (read 2026-11-28 from the ordinary image).
constexpr std::array<uint8_t, 10> kSellerMinStrength = {60, 60, 60, 65, 65, 70, 70, 75, 75, 80};  // DAT_1427F5A80, by seller rank byte
constexpr std::array<int32_t, 10> kFeeLimit = {40000, 40000, 40000, 40000, 120000, 360000, 600000, 840000, 1080000, 1440000};  // DAT_1427ED588
constexpr std::array<std::array<uint8_t, 2>, 3> kContractYears = {{{1, 3}, {3, 5}, {1, 2}}};  // DAT_1427ED580: [min, max] by age class
constexpr int32_t kFeeReject = 3200000;  // FUN_140F2D1D0: 0x30D400
constexpr int32_t kValueCap = 99999900;  // 0x5F5E09C

uint32_t add_days(uint32_t d, int n) { return ml::date_from_day_number(ml::day_number(d) + n); }
bool before(uint32_t a, uint32_t b) { return ml::date_before(a, b); }

class Pass {
 public:
  Pass(ml::World& w, const ClubPassInput& in, const ml::MlTables& t, ClubPassReport& rep) : w_(w), in_(in), t_(t), rep_(rep) {
    if (in.teams.size() != w.teams.size()) throw std::invalid_argument("run_creation_club_pass: one TeamSearchFields per team record");
    if (in.players.size() != w.players.size()) throw std::invalid_argument("run_creation_club_pass: one PassPlayer per player record");
    today_ = w.date;
    const ml::Team* u = w.user_team();
    user_ = u ? u->handle : kNoTeam;
    g_.resize(w.players.size());
    for (size_t i = 0; i < g_.size(); ++i) std::copy_n(w.dev[i].f.begin(), g_[i].size(), g_[i].begin());
    // The day table's slots (type, date) as the creation fill left them: row r holds the date today + (r - today's row) mod 365. The World
    // keeps the types of the current year only, so rows of the next year (an August start) are not known here.
    if (w.day != 0) issue("calendar rows of the next year are not held by the World (creation day is not day 0): calendar queries incomplete");
    for (int r = 0; r < int(w.events.size()) && r < 365; ++r)
      for (uint16_t ty : w.events[size_t(r)]) slots_.push_back({ty, add_days(today_, (r - w.day + 365) % 365)});
  }

  // ComAgent_SearchPassClubs's per-entry call (pass kind 1).
  void plan_transfer(const SearchResult& e, pes::competition::Xorshift128& rng) {
    ++rep_.planned;
    const uint32_t p = e.player, buyer = e.club;
    const uint32_t seller = seller_of(p);
    const int prob = sale_probability(p, buyer, seller);
    uint32_t date = kDateInvalid;
    if (int(rng.below(100)) < prob) date = pick_window(p, rng);
    const uint32_t state = w_.players[p].w13c & 0xF;
    const bool transfer = ((state - 2u) & 0xFFFFFFFDu) != 0;  // state not 2 or 4
    const bool contract = ml::is_invalid_date(date);
    PassDeal d;
    d.player = p;
    d.buyer = buyer;
    d.seller = seller;
    if (transfer) d.fee = fee(p, buyer, seller, !contract);  // FUN_140F2A2B0
    if (contract) {                                           // FUN_140F2A020
      d.contract_end = contract_length(p, buyer, rng);
      d.wage = player_wage(p, buyer);
    } else {
      d.loan = true;
      d.loan_end = date;
    }
    // Both offers are made before either is checked; either refusal cancels both.
    const bool refused_t = transfer && check(p, buyer, true, d.fee) != 0;
    const bool refused_c = contract && check(p, buyer, false, 0) != 0;
    if (refused_t || refused_c) return;
    rep_.deals.push_back(d);
  }

  // FUN_140F30BF0: every queued deal, in queue order, through TransferManager_ExecuteDeal_Mode0.
  void execute() {
    for (const PassDeal& d : rep_.deals) {
      if (d.buyer == user_ || d.seller == user_) { issue("a deal with the user club: MLTransfer_PostUserMove not ported"); continue; }
      ml::Player& pl = w_.players[d.player];
      const uint32_t state = pl.w13c & 0xF;
      // MLTransfer_Player_RemoveFromTeam: the move record's "from" (+0x10) is the transfer offer's seller (a loaned player's owner)
      if (d.seller != kNoTeam) {
        ml::Team* s = w_.team_of(d.seller);
        if (!s || !ml::remove_and_repair(w_, *s, d.player, t_.rating))
          issue("a deal whose seller's squad does not hold the player (a loaned player): Team_Squad_RemovePlayer finds no entry");
      }
      pl.loan_owner = d.seller;
      pl.f148 &= ~0x60000u;
      pl.f14a &= ~0x6u;
      pl.team0 = ml::kNoTeamSlot;
      // MLTransfer_Player_AddToTeam
      if (d.seller == kNoTeam && state == 3) issue("a state-3 player joins from no club: AddToTeam's user-club rule not ported");
      if (ml::Team* b = w_.team_of(d.buyer)) {
        ml::roster_add(*b, d.player);  // Team_Squad_AddPlayer: appended, then the lineup
        if (!b->user && b->roster.size() > 10) ml::rebuild_team_lineup(w_, *b, t_.rating, 0x17);
        pl.w13c &= ~0xFu;
        w_.dev[d.player].state = 0;
        if (!d.loan) {
          pl.wage = d.wage;
          pl.contract_year = ml::date_year(d.contract_end);
          pl.contract_month = ml::date_month(d.contract_end);
        }
        if (ml::is_club_team(*b)) pl.team0 = b->handle;
        pl.w13c |= 0x30u;
      }
      ml::phase_after_move(w_.dev[d.player]);  // MLTransfer_PhaseAfterMove
      if (d.loan) {                            // FUN_140F178D0 (move record kind 1)
        ml::set_loan_flag(pl, true);
        pl.loan_end = d.loan_end;
      }
    }
  }

  void issue(const std::string& s) {
    if (std::find(rep_.issues.begin(), rep_.issues.end(), s) == rep_.issues.end()) rep_.issues.push_back(s);
  }

 private:
  struct Slot { int type; uint32_t date; };
  ml::World& w_;
  const ClubPassInput& in_;
  const ml::MlTables& t_;
  ClubPassReport& rep_;
  uint32_t today_ = kDateInvalid, user_ = kNoTeam;
  std::vector<std::array<int32_t, pes::team::kGetters>> g_;
  std::vector<Slot> slots_;

  const TeamSearchFields* fields(uint32_t handle) const {
    const ml::Team* tm = w_.team_of(handle);
    return tm ? &in_.teams[size_t(tm - w_.teams.data())] : nullptr;
  }
  int age(uint32_t p) const { return w_.dev[p].f[0x2D] & 0xFF; }
  int rating(uint32_t p) const { return pes::team::position_rating(g_[p], t_.rating, 0xD, 2) & 0xFF; }  // code 0xD, condition 2

  // ---- calendar queries over the day table (FUN_141576A20, FUN_141576FA0, FUN_141571AE0, FUN_14156F080 / FUN_14156F330) ----
  // The ML season holding d: from the first of month M (+0x1789470) in y0 = d's year, less one when d's month is before M, to the day before
  // the next one.
  std::pair<uint32_t, uint32_t> season_of(uint32_t d) const {
    const int m = in_.season_month;
    const int y0 = ml::date_year(d) - (ml::date_month(d) < m ? 1 : 0);
    return {ml::make_date(y0, m, 1), add_days(ml::make_date(y0 + 1, m, 1), -1)};
  }
  // An event of type `type` in d's season dated before d (strict) / on or before d.
  bool event_by(int type, uint32_t d, bool inclusive) const {
    const auto [lo, hi] = season_of(d);
    for (const Slot& s : slots_) {
      if (s.type != type || before(hi, s.date) || before(s.date, lo)) continue;
      if (before(s.date, d) || (inclusive && s.date == d)) return true;
    }
    return false;
  }
  bool passed(int type, uint32_t d) const { return event_by(type, d, false); }   // FUN_141576A20
  bool started(int type, uint32_t d) const { return event_by(type, d, true); }   // FUN_141576FA0
  bool window_open(uint32_t d) const {                                            // FUN_141571AE0
    return (started(3, d) && !passed(5, d)) || (started(6, d) && !passed(8, d));
  }
  uint32_t event_date(int type) {  // Date_FromMonthDay: the first day-table date of the event (month and day used)
    const auto it = w_.event_first.find(type);
    if (it == w_.event_first.end()) { issue("calendar event " + std::to_string(type) + " missing: club-pass dates not valid"); return ml::make_date(2020, 1, 1); }
    return it->second;
  }
  // FUN_14156F080 (events 5 and 8) / FUN_14156F330 (events 3 and 6): the next of the two event dates in d's year (day clamped to the month,
  // 0 -> 1), else the earlier one's raw month and day a year on.
  uint32_t next_of(int ev_a, int ev_b, uint32_t d) {
    const uint32_t ra = event_date(ev_a), rb = event_date(ev_b);
    const int y = ml::date_year(d);
    auto clamp = [&](uint32_t r) {
      const int m = ml::date_month(r), len = ml::month_length(m);
      int day = ml::date_day(r);
      if (len < day) day = len;
      else if (day == 0) day = 1;
      return ml::make_date(y, m, day);
    };
    const uint32_t a = clamp(ra), b = clamp(rb);
    const bool a_first = !before(b, a);
    const uint32_t first = a_first ? a : b, second = a_first ? b : a;
    const uint32_t third = ml::make_date(y + 1, ml::date_month(a_first ? ra : rb), ml::date_day(a_first ? ra : rb));
    if (before(d, first)) return first;
    if (before(d, second)) return second;
    return third;
  }

  // ---- PlanTransfer's inputs ----
  // FUN_140F2BFD0: the club an offer is made to.
  uint32_t seller_of(uint32_t p) {
    const ml::Player& pl = w_.players[p];
    if (pl.f14a & 1) return pl.loan_owner;
    const uint32_t state = pl.w13c & 0xF;
    // FUN_14151F330: state 3, or a player of the user club's reserve side, is the user club's
    bool users = state == 3;
    for (const ml::Team& tm : w_.teams)
      if (user_ != kNoTeam && tm.parent == user_ && pl.team0 == tm.handle) users = true;
    if (users) { issue("an offer for a player of the user club (FUN_14151F330): the user branch of the offer check is not ported"); return user_; }
    if (state == 4) return kNoTeam;
    return pl.team0;
  }

  // ComAgent_SaleProbability (0x140F2C110): 0, 30, 50 or 100.
  int sale_probability(uint32_t p, uint32_t buyer, uint32_t seller) {
    if (seller == kNoTeam) return 0;
    const TeamSearchFields* fb = fields(buyer);
    const TeamSearchFields* fs = fields(seller);
    if (!fb || !fs) { issue("an offer between teams without records"); return 0; }
    if (ranking_byte(w_, buyer) < ranking_byte(w_, seller)) {
      if ((fs->w63c & 0x6000000u) == 0x4000000u && age(p) < 24) return 100;
      if (w_.players[p].f148 >> 18 & 1) return 100;
    }
    const uint32_t tier = fb->w63c >> 5 & 0xF;
    const bool open = window_open(today_);
    const bool e6 = open && passed(6, today_);
    if (tier > 7 && e6) return 50;
    const bool e3 = open && passed(3, today_);
    if ((tier < 8 || !e3) && (tier < 5 || !e6)) return 0;
    return 30;
  }

  // ComAgent_PickWindow (0x140F2BCE0): a loan end, one Below(100).
  uint32_t pick_window(uint32_t p, pes::competition::Xorshift128& rng) {
    const uint32_t base = next_of(5, 8, add_days(today_, -1));
    auto in_year = [&](int ev) {
      const uint32_t r = event_date(ev);
      uint32_t d = ml::make_date(ml::date_year(base), ml::date_month(r), ml::date_day(r));
      const bool earlier = ml::date_month(r) != ml::date_month(base) ? ml::date_month(r) < ml::date_month(base) : ml::date_day(r) < ml::date_day(base);
      if (earlier) d = ml::make_date(ml::date_year(base) + 1, ml::date_month(r), ml::date_day(r));
      return d;
    };
    const uint32_t w18 = in_year(0x18), w19 = in_year(0x19);
    const uint32_t c = ml::contract_date(w_.players[p]);
    const bool first19 = rng.below(100) < 50;
    for (uint32_t cand : first19 ? std::array<uint32_t, 2>{w19, w18} : std::array<uint32_t, 2>{w18, w19})
      if (before(cand, c)) return cand;
    return kDateInvalid;
  }

  // Finance_Player_Value(ref, 0) at the player's own club, the stored bytes being his current age and rating (as at creation).
  int32_t player_value(uint32_t p) const {
    const ml::Player& pl = w_.players[p];
    ml::ValueInput v;
    v.rating = rating(p);
    v.age = age(p);
    v.position = w_.dev[p].f[0];
    v.fame = pl.f13c;
    v.cls = w_.dev[p].f[0x30];
    v.value_bonus = pl.f149;
    if (const ml::Team* tm = w_.team_of(pl.team0)) {
      v.team_valid = true;
      const auto rb = w_.club_rank_byte.find(tm->handle);
      v.rank_byte = rb == w_.club_rank_byte.end() ? 0 : rb->second;
      v.tier = tm->tier;
    }
    v.stored_value = int32_t(in_.players[p].stored_value);
    v.stored_age = v.age;
    v.stored_rating = v.rating;
    return ml::finance_player_value(v);
  }

  // MLSetup_PlayerWage (Finance_Player_WageValue) at the buyer.
  int32_t player_wage(uint32_t p, uint32_t buyer) const {
    const ml::Player& pl = w_.players[p];
    ml::WageInput in;
    in.rating = rating(p);
    in.f13c = pl.f13c;
    in.f30 = w_.dev[p].f[0x30];
    in.f149 = pl.f149;
    if (const ml::Team* tm = w_.team_of(buyer)) {
      in.team_valid = true;
      const auto rb = w_.club_rank_byte.find(tm->handle);
      in.rank_byte = rb == w_.club_rank_byte.end() ? 0 : rb->second;
      in.tier = tm->tier;
    }
    return ml::creation_wage(in_.players[p].stored_wage, in);
  }

  // ComAgent_ContractLength (0x140F2BB30): the contract offer's end.
  uint32_t contract_length(uint32_t p, uint32_t buyer, pes::competition::Xorshift128& rng) {
    const bool same = user_ == kNoTeam || ml::icc_eligible(w_, t_, user_) == ml::icc_eligible(w_, t_, buyer);
    const uint32_t ev = event_date(same ? 5 : 8);
    const int y0 = ml::date_year(today_) - (ml::date_month(today_) < in_.season_month ? 1 : 0);  // FUN_141576360's year
    uint32_t d = ml::make_date(y0, ml::date_month(ev), ml::date_day(ev));
    if (before(d, today_)) d = ml::make_date(y0 + 1, ml::date_month(ev), ml::date_day(ev));
    const int a = age(p);
    const size_t cls = a > 0x17 ? (a > 0x1D ? 2 : 1) : 0;
    const auto [lo, hi] = kContractYears[cls];
    const int r = int(rng.below(uint32_t(uint8_t(hi - lo) + 1)));
    d = ml::make_date(ml::date_year(d) + lo + r, ml::date_month(d), ml::date_day(d));
    if (buyer == user_) issue("a contract offer from the user club: ContractLength's user rule (event 8) not applied");
    return d;
  }

  // ---- the fee (FUN_140EEC060 with the transfer-offer flag) ----
  uint32_t plan_flags(uint32_t seller, uint32_t p) {  // FUN_140EE1AC0: the player's entry in the seller's plan
    const ml::Team* tm = w_.team_of(seller);
    if (!tm) return 0;
    const ClubPlan plan = build_club_plan(w_, t_, size_t(tm - w_.teams.data()));
    for (const PlanEntry& e : plan.squad)
      if (e.player == p) return e.flags & 0xFF;
    issue("a fee for a player outside his seller's plan: FUN_140F5D270's default entry not read");
    return 0;
  }
  // FUN_141574E90: the fee is waived (0) when the player has no contract to sell or it ends within a year with fewer than two window
  // starts before its end.
  bool fee_waived(uint32_t p) {
    const ml::Player& pl = w_.players[p];
    const uint32_t state = pl.w13c & 0xF;
    if (state > 1 && state != 6) return true;
    const uint32_t c = ml::contract_date(pl);
    if (ml::is_invalid_date(c) || ml::days_between(c, today_) >= 0x16E) return false;
    int n = window_open(today_) ? 1 : 0;
    for (uint32_t d = next_of(3, 6, today_); before(d, c); d = next_of(3, 6, d)) ++n;
    return n < 2;
  }
  int32_t fee(uint32_t p, uint32_t buyer, uint32_t seller, bool loan) {
    if (buyer == kNoTeam || seller == kNoTeam) return 0;
    if (fee_waived(p)) return 0;
    const int32_t value = player_value(p);
    // FUN_140EEC3A0: the buyer's league regulation +0x310 ((bits 17-25) + (bits 8-16)) / 200. shortcut: both fields hold 100 in every
    // regulation of the vanilla data (199 of 199 in probes 62, 62b and 62c), so the factor is 1; the loader's source of +0x310 is not read.
    const float league = (100.0f + 100.0f) / 200.0f;
    // FUN_140EEE020
    const uint32_t fl = plan_flags(seller, p);
    float g = 0.0f;
    if (fl & 0x02) g = 0.5f;
    if (fl & 0x04) g = g + 0.2f;
    if (fl & 0x08) g = g + -0.1f;
    if (fl & 0x10) g = g + -0.2f;
    if (fl & 0x20) g = g + 0.2f;
    if (fl & 0x40) g = g + -0.1f;
    if (fl & 0x80) g = g + -0.2f;
    g = float(ranking_byte(w_, buyer) - ranking_byte(w_, seller)) / 10.0f + 1.0f + g;
    if (ml::days_between(ml::contract_date(w_.players[p]), today_) < 0x16D) g = g + -0.2f;
    g = 0.65f < g ? g : 0.65f;
    float v = float(value);
    v = v * league;
    int32_t f = int32_t(g * v);
    if (loan) f = int32_t(float(f) * 0.3f);
    if (const TeamSearchFields* fb = fields(buyer); fb && fb->w598 > 0 && f >= fb->w598 && f < int32_t(double(fb->w598) * 1.1))
      f = fb->w598;
    return std::min(f, kValueCap);
  }

  // ---- the offer check (FUN_140F2C750), game kind 9 with neither side the user club ----
  // FUN_140EE8380 through FUN_140EE2AA0 for a CPU club: the squad, less its loaned-in players (d < 0) or plus its loaned-out ones (d > 0).
  bool squad_ok(uint32_t handle, int d) const {
    const ml::Team* tm = w_.team_of(handle);
    if (!tm) return true;
    const uint32_t n = uint32_t(tm->roster.size());
    if ((d < 0 && n + uint32_t(d) < 11) || (d > 0 && n + uint32_t(d) > 40)) return false;
    if (d < 0) {
      uint32_t in = 0;
      for (uint32_t x : tm->roster) in += w_.players[x].f14a & 1;
      if (n - in + uint32_t(d) < 11) return false;
    }
    if (d > 0) {
      uint32_t out = 0;
      for (const ml::Player& x : w_.players) out += (x.f14a & 1) && x.loan_owner == handle;
      if (n + out + uint32_t(d) > 40) return false;
    }
    return true;
  }
  bool blocked(uint32_t p) const {  // FUN_140F2D520
    const uint32_t w13c = w_.players[p].w13c;
    return (w13c >> 26 & 1) || age(p) >= 45 || (w13c & 0xF) == 4;
  }
  int check(uint32_t p, uint32_t buyer, bool transfer, int32_t fee) {
    const uint32_t seller = seller_of(p);
    if (buyer == user_ || seller == user_) { issue("an offer the user club is party to: FUN_140F2C750's user branch not ported"); return 1; }
    // FUN_140F2CFA0 (FUN_140EE9BB0 reads the user club's tracker lists, empty at creation)
    const uint32_t state = w_.players[p].w13c & 0xF;
    if (!squad_ok(buyer, 1) || (state != 3 && !squad_ok(seller, -1)) || blocked(p)) return 1;
    // agent +0xAE8 (the pass kind of a deal being executed) is 0 during the pass
    if (seller == kNoTeam) return 0;
    const ml::Team* s = w_.team_of(seller);
    if (!s) return 0;
    std::vector<uint8_t> ratings;
    for (uint32_t x : s->roster) if (x != p) ratings.push_back(uint8_t(rating(x)));
    if (pes::team::team_rating(ratings) < kSellerMinStrength[size_t(std::clamp(ranking_byte(w_, seller), 0, 9))]) return 1;
    if (s->roster.size() < 20) return 1;
    if (!transfer) return 0;
    // FUN_140F2D1D0
    const TeamSearchFields* fb = fields(buyer);
    const TeamSearchFields* fs = fields(seller);
    for (size_t k = 0; k < 3 && fb && fs; ++k)
      if (fb->related[k] == seller || fs->related[k] == buyer) return 1;
    if (fee > kFeeReject) return 1;
    const int32_t limit = !fb || fb->w648 == 0 ? kFeeLimit[size_t(std::clamp(ranking_byte(w_, buyer), 0, 9))]
                                               : int32_t(float(fb->w648) * 1.1f);
    return fee <= limit ? 0 : 1;
  }
};

}  // namespace

int creation_window_status(const ml::World& w, const ClubPassInput& in, std::vector<std::string>* issues) {
  auto issue = [&](const std::string& s) { if (issues) issues->push_back(s); };
  if (w.day < 0 || size_t(w.day) >= w.events.size()) { issue("window status: today's row is not in the calendar"); return 0; }
  const int year = ml::date_year(w.date), month = ml::date_month(w.date);
  int status = 0;
  for (uint16_t ev : w.events[size_t(w.day)]) {
    if (status == 2) break;
    switch (ev) {
      case 1: case 0x20: case 3: case 5: case 6: case 8: case 0x12: case 0xD: case 0x1A:
      case 0x17: case 0x1C: case 0x1D: case 0x1E: case 0x2F:
        status = 2;
        break;
      case 0xC: status = year > 2020 ? 2 : 1; break;
      case 0x19: if (!in.august_start || year != 2020) status = 2; break;
      case 0x1B: if (year != 2020 || month != 1) status = 2; break;
      case 2: case 9:
        // +0x1789480 is 0 at creation; today equal to +0x1789474 gives 2 (the +0x1674D94 test also needs today on that date)
        status = 1;
        if (w.date == in.season_start) status = 2;
        else issue("window status: event " + std::to_string(ev) + " on a day other than +0x1789474 needs +0x1674D94 (not read)");
        break;
      case 0xE: case 0xF: case 0x10: case 0x11: case 0x13: case 0x1F: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D: case 0x2E:
      case 0x32: case 0x33: case 0x34: case 0x35: case 0x38: case 0x39: case 0x3A:
        status = 1;
        break;
      case 0x15: case 0x16: case 0x28: case 0x31: case 0x36: case 0x37:
        issue("window status: event " + std::to_string(ev) + " needs unread calls");
        break;
      default:
        break;
    }
  }
  // Competition_SeasonEvents_Load's dates can only turn a status other than 2 into 1; then the August-start flag
  if (status == 2 && in.august_start) status = 1;
  return status;
}

ClubPassReport run_creation_club_pass(ml::World& w, const ClubPassInput& in, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  ClubPassReport rep;
  rep.window_status = creation_window_status(w, in, &rep.issues);
  if (rep.window_status != 2) return rep;
  rep.ran = true;
  Pass pass(w, in, t, rep);
  rep.searches = search_pass_clubs(w, in.teams, t, rng, [&](const ClubSearch& cs, pes::competition::Xorshift128& g) {
    for (const SearchResult& e : cs.results) pass.plan_transfer(e, g);
  });
  pass.execute();
  return rep;
}

}  // namespace pes::scout
