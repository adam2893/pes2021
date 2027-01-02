#include "ml/director_comments.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "ml/accept_chance.h"
#include "ml/deadline_day.h"
#include "ml/general_settings.h"
#include "ml/messages.h"
#include "ml/negotiation_news.h"
#include "ml/player_event.h"
#include "ml/player_event_pick.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

namespace pes::ml {
namespace {

using Kind = TextValue::Kind;
enum Status { kOpen = 1 };   // Contract::status
enum CommentKind { kAboutPlayer, kOtherClub, kRenewal, kTerms, kRenewalTerms, kWarning, kOffer };
constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
constexpr int kLikely = 70, kUnlikely = 50, kYear = 365;
constexpr size_t kBuys = 0, kSells = 1, kRenews = 2;   // the tracker's lists, the page's mode

// The texts of the options a contract can have, by their kind (0x140F84030).
constexpr std::array<uint32_t, 4> kOptionNames{1901152, 1901197, 1901153, 1901310};
constexpr std::array<uint32_t, 5> kYears{1639075, 1639077, 1639079, 1639081, 1639083};   // "1 year" and on (0x140F8AA00)

TextValue money(int64_t v) { return {Kind::Money, uint64_t(v)}; }
TextValue salary(int64_t v) { return {Kind::Salary, uint64_t(v)}; }
TextValue named(uint32_t text) { return {Kind::Text, text}; }
TextValue team(uint32_t t) { return {Kind::Team, t}; }
TextValue option_name(size_t k) { return named(kOptionNames[k]); }
TextValue years_text(unsigned years) { return years >= 1 && years <= kYears.size() ? named(kYears[years - 1]) : TextValue{}; }
unsigned years_until(uint32_t end, uint32_t today) { return unsigned(days_between(end, today)) / kYear; }

class Collector {
 public:
  Collector(const ChanceContext& c, std::vector<Comment>& out) : c_(c), out_(out) {}
  void say(int kind, uint32_t text, std::vector<TextValue> values = {}, uint32_t order = ~0u, bool alone = false) { out_.push_back({kind, {{text, std::move(values)}}, order, alone}); }

 protected:
  const World& w() const { return c_.w; }
  TextValue salary_word() const { return named(salary_text(w())); }
  // What went up or down since the last time (0x140F8A670, 0x140F85560).
  void changed(int kind, int32_t by, uint32_t up, uint32_t down, uint32_t order) { if (by) say(kind, by > 0 ? up : down, {money(std::abs(int64_t(by)))}, order); }
  void salary_changed(int kind, int32_t by, uint32_t up, uint32_t down, uint32_t order) { if (by) say(kind, by > 0 ? up : down, {salary_word(), salary(std::abs(int64_t(by)))}, order); }

  const ChanceContext& c_;
  std::vector<Comment>& out_;
};

const PendingEvent* pending_of(const World& w, uint32_t player) {
  const auto& all = w.player_events.pending;
  const auto e = std::find_if(all.begin(), all.end(), [&](const PendingEvent& x) { return x.player == player; });
  return e == all.end() ? nullptr : &*e;
}

bool last_hours(const World& w) { return w.deadline_hours > 0 && w.deadline_hours <= 2; }   // of the transfer deadline day

// Whether the club used the player in six of ten matches this season or, before its tenth, the last one (0x14156FA70).
bool used_regularly(const World& w, uint32_t player) {
  const auto u = std::ranges::find(w.squad_use, player, &World::SquadUse::player);
  if (u == w.squad_use.end()) return false;
  const size_t season = u->matches[0] >= 10 ? 0 : 1;
  return u->matches[season] && int(float(u->played[season]) / float(u->matches[season]) * 100.0f) >= 60;
}

// The rules over the talks of one list. Their numbers in the comments are their places in the original's table.
class TalksRules : public Collector {
 public:
  TalksRules(const ChanceContext& c, std::vector<Comment>& out, size_t list, uint32_t player) : Collector(c, out), list_(list), player_(player), p_(c.w.players[player]) {
    static const TrackerSlot kNone;
    const ContractStation& s = w().deals.station;
    slot_ = &kNone;
    for (const TrackerSlot& slot : w().deals.lists[list]) {
      const auto k = talks_of(w(), list, slot);
      if (k && k->player == player) { slot_ = &slot; talks_.emplace(*k); break; }
    }
    if (!talks_) {
      talks_.emplace(Talks{.list = list, .slot = *slot_, .player = player, .state = talks_state(w(), list, player)});
    }
    rounds_ = counter_rounds(*slot_, list);
    club_then_ = slot_round_contract(s, *slot_, kContractTeam, 2);
    own_then_ = slot_round_contract(s, *slot_, kContractPlayer, 2);
    club_ = talks_->club, own_ = talks_->own, state_ = talks_->state;
    terms_ = list == kRenews ? kRenewalTerms : kTerms;
  }

  void run() {
    if (list_ == kRenews && player_not_loan_bound(w(), player_)) return;
    if (state_ == TalksState::none) {
      if (p_.team0 == w().manager_club) contract();                                                        // 18
      if ((p_.w13c & 0xF) == 3) youth();                                                                   // 19
    }
    if (on_loan(p_) && (p_.team0 == w().manager_club || p_.loan_owner == w().manager_club)) loaned();      // 20
    if (list_ == kRenews) renewal(); else with_club();                                                     // 21, 22
    if (state_ == TalksState::sent || state_ == TalksState::sent_again) say(terms_, 17891430);             // 23
    const bool asked = state_ == TalksState::offered || state_ == TalksState::offered_again;
    if (asked && last_hours(w())) say(terms_, 17891519, {}, 0);                                            // 24
    if (state_ == TalksState::accepted) accepted();                                                        // 25, 26, 29 to 43
    if (asked && club_) release_fee_paid();                                                                // 27
    if (list_ == kRenews && state_ == TalksState::agreed) say(kRenewalTerms, 17891451, {{Kind::Date, next_window_start(w(), w().date).value_or(kDateInvalid)}});   // 28
    if (state_ == TalksState::offered_again) offered_again();                                              // 44, 45, 47
    if (list_ == kSells && state_ == TalksState::offered) bid();                                           // 46
  }

 private:
  std::optional<int> club_chance() const { return club_ ? club_accept_chance(c_, *club_) : std::nullopt; }
  std::optional<int> own_chance() const { return own_ ? player_accept_chance(c_, *own_, talks_->own_before) : std::nullopt; }

  void contract() {
    if (p_.w13c & 1u << 26) { out_.push_back({kAboutPlayer, {{2031671, {}}, {17891459, {}}}}); return; }   // he retires
    if (tracker_holds_player(w(), player_, 0)) { say(kAboutPlayer, 17891460); return; }
    if (age_curve_class(c_.t.transfers.pe, w().dev[player_].f[0], p_.age, p_.age_adj) <= 1 && used_regularly(w(), player_) &&
        offer_precheck(w(), c_.t, kCmdRenewalOffer, player_, *slot_).kind == PrecheckResult::Kind::Allowed) {
      say(kAboutPlayer, 17891547, {salary_word()});
      return;
    }
    if (const PendingEvent* e = pending_of(w(), player_); e && e->club0() != kNoTeam)
      if (const auto tempted = club_tempts(w(), c_.t, c_.today, *e); tempted && *tempted) { say(kAboutPlayer, 17891748, {team(e->club0())}); return; }
    if (deserves_better_terms(w(), c_.t, player_, c_.today)) { say(kAboutPlayer, 17891731); return; }
    const Contract* held = find_entry(w().deals, player_);
    const uint32_t end = held ? held->end : contract_date(p_);
    const int by = date_year(end) - date_year(c_.today);
    // "Ends in August next year" is written for a contract that ended the year before: the original compares the wrong way round, and one of the next year gets its day.
    if (by == 0 || by == -1) say(kAboutPlayer, by ? 17891462 : 17891461, {{Kind::Month, end}});
    else say(kAboutPlayer, 17891463, {{Kind::Date, end}});
  }

  void youth() {
    const int promise = std::min<int>(uint8_t(w().dev[player_].f[0x30]), 7);
    say(kAboutPlayer, promise == 6 ? 17891619 : promise == 7 ? 17891620 : loan_listed(p_) ? 17891621 : 18153634);
  }

  void loaned() {
    const Contract* loan = nullptr;
    for (const auto* all : {&w().deals.loaned_in, &w().deals.loaned_out})
      for (const ContractRef ref : *all) if (const Contract* c = live(w().deals.station, ref); !loan && c && c->player == player_) loan = c;
    if (!loan || (club_ && club_->id != loan->id)) return;
    std::optional<TextLine> what;
    const int by = date_year(loan->loan_date) - date_year(c_.today);
    if (loan->buyout) {
      if (!loan->buyout->byte_10) what = {17891522, {}};
      else if (list_ == kSells) say(kOtherClub, 17891528);
    } else if (by == 0 || by == 1) {
      what = {by ? 17891612u : 17891611u, {{Kind::Month, loan->loan_date}}};
    }
    if (what) out_.push_back({kOtherClub, {{17891412, {}}, *what}});
  }

  void renewal() {
    const auto s = w().deals.entry_state.find(player_);
    const int plan = s == w().deals.entry_state.end() ? 0 : s->second;
    switch (state_) {
      case TalksState::none:
        if (plan == 2) say(kRenewal, 17891458);
        else if (plan == 3) say(kRenewal, 18154045, {}, ~0u, true);
        break;
      case TalksState::sent: say(kRenewal, 17891533); break;
      case TalksState::offered: break;
      case TalksState::sent_again: say(kRenewal, 17891534); break;
      case TalksState::accepted: say(kRenewal, rounds_ ? 17891536 : plan == 1 ? 17891447 : 17891535); break;
      case TalksState::refused: say(kRenewal, rounds_ ? 17891554 : 17891453); break;
      case TalksState::offered_again: say(kRenewal, 17891770); break;
      case TalksState::ended: say(kRenewal, 17891539); break;
      case TalksState::agreed: say(kRenewal, 17891450); break;
    }
  }

  void with_club() {
    switch (state_) {
      case TalksState::none: break;
      case TalksState::sent: say(kOtherClub, 17957756); break;
      case TalksState::offered:
        if (!club_) break;
        if (pays_fee_cap(w(), c_.t, club_).value_or(false)) say(kOtherClub, 17891646, {team(talks_->buyer)}, ~0u, true);
        else if (leaves_for_nothing(w(), club_)) say(kOtherClub, 17891813, {team(talks_->buyer)}, ~0u, true);
        else say(kOtherClub, talks_->loan() ? 17891511 : 17891510);
        break;
      case TalksState::sent_again: say(kOtherClub, 17957753); break;
      case TalksState::accepted: say(kOtherClub, !rounds_ ? 17891431 : list_ == kSells ? 17891537 : 17891438); break;
      case TalksState::refused: say(kOtherClub, rounds_ ? 17891439 : 2031658); break;
      case TalksState::offered_again: {
        const bool club = club_ && club_->status == kOpen, own = own_ && own_->status == kOpen;
        if (club || own) say(kOtherClub, club && own ? 17891773 : club ? 17891771 : 17891770);
        break;
      }
      case TalksState::ended: {
        const bool deadline = std::any_of(w().messages.begin(), w().messages.end(), [&](const World::Message& m) { return m.id == msg::kTalksClosed && uint32_t(uint16_t(m.a)) == player_; });
        say(kOtherClub, deadline ? 17891704 : list_ == kSells ? 17891538 : 18219619);
        break;
      }
      case TalksState::agreed: {
        const Contract* c = club_ ? club_ : own_;
        if (!c || (list_ == kBuys && (p_.w13c & 0xF) == 3 && negotiation_agreed(w(), kSells, player_))) break;
        constexpr int kRefused = 2;
        const bool taken = list_ == kSells && club_ && club_->status != kRefused && pays_fee_cap(w(), c_.t, club_).value_or(false);
        say(kOtherClub, taken ? 18219736 : 18219610, {{Kind::Number, uint64_t(date_month(c->status_date))}, {Kind::Number, uint64_t(date_day(c->status_date))}}, ~0u, true);
        break;
      }
    }
  }

  void accepted() {
    const bool ours = list_ != kSells;
    if (ours && own_ && !talks_->loan() && player_young_or_regulated(w(), player_)) list_ == kRenews ? say(terms_, 17891678, {}, 1) : say(terms_, 17891652, {}, 2);   // 25
    if (ours && own_) {   // 26
      const auto fixed = std::count(own_->option_fixed.begin(), own_->option_fixed.end(), true);
      size_t last = 0;
      for (size_t k = 0; k < own_->option_fixed.size(); ++k) if (own_->option_fixed[k]) last = k;
      if (fixed == 1) say(terms_, list_ == kRenews ? 17891628 : 17891654, {option_name(last)}, list_ == kRenews ? 3 : 4);
      else if (fixed > 1) say(terms_, list_ == kRenews ? 17891627 : 17891653, {}, 3);
    }
    if (!rounds_) {
      if (list_ == kRenews) renewal_terms();                      // 29
      else if (list_ == kBuys) purchase_terms();                  // 30
      return;
    }
    // 31 compares the newest round with itself, by the assembly, so it never applies.
    if (rounds_ >= 3) list_ == kRenews ? say(terms_, 17891645, {}, 25) : say(terms_, 17891520, {}, 1);   // 32
    if (own_ && own_then_) since_last_terms();
    if (club_ && club_then_ && list_ != kRenews) since_last_fee();
    if (list_ == kBuys) {
      over_budget();                                              // 42
      go_on();                                                    // 43
    }
  }

  void renewal_terms() {
    const auto chance = own_chance();
    if (!chance) return;
    const PendingEvent* e = pending_of(w(), player_);
    const auto clubs = e ? std::count_if(e->clubs.begin(), e->clubs.end(), [](uint32_t t) { return t != kNoTeam; }) : 0;
    const int* const held = w().squad_meter.find(player_);
    const int meter = held ? *held : 0, loyalty = int(p_.w13c >> 18 & 0x7F);
    if (*chance >= kLikely) say(terms_, loyalty >= 90 ? 17891629 : meter >= 30 ? 17891475 : 17891630);
    else if (clubs >= 3) say(terms_, 17891631, {salary_word()});
    else if (*chance >= kUnlikely) say(terms_, 17891632);
    else if (meter >= kLikely) say(terms_, 17891633);
    else if (loyalty >= 30) say(terms_, 17891635, {salary_word()});
    else say(terms_, 17891634);
  }

  void purchase_terms() {
    if (last_hours(w()) || (!club_ && talks_->seller == kNoTeam)) return;
    const auto club = club_chance(), own = own_chance();
    if ((club_ && !club) || (own_ && !own)) return;
    const bool hard_club = club && *club < kLikely, hard_player = own && *own < kLikely;
    say(terms_, hard_club ? hard_player ? 17891659 : 17891658 : hard_player ? 17891657 : 17891656);
  }

  // What the other side's answer changed in the player's terms (33 to 36).
  void since_last_terms() {
    if (own_->wage && own_then_->wage) salary_changed(terms_, own_->wage - own_then_->wage, 17891636, 17891440, 11);
    const int32_t fee = own_->offer_value, before = own_then_->offer_value;
    if (fee != before) {
      if (fee == 0 && before > 0) say(terms_, 17891637, {}, 13);
      else if (fee > 0 && before == 0) say(terms_, 17891638, {}, 13);
      else if (fee > 0 && before > 0) changed(terms_, fee - before, 17891640, 17891639, 13);
    }
    if (list_ == kSells) return;
    for (size_t k = 0; k < 3; ++k) {   // the first option there is or was; not the clean sheets
      const int32_t now = own_->options[k], then = own_then_->options[k];
      if (!now && !then) continue;
      if (!now) say(terms_, 17891443, {option_name(k)}, 17);
      else if (!then) say(terms_, 17891641, {option_name(k)}, 18);
      else if (now != then) say(terms_, now > then ? 17891643 : 17891642, {option_name(k), money(std::abs(int64_t(now) - then))}, 19);
      break;
    }
    const int by = days_between(own_->end, own_then_->end);
    unsigned years = years_until(own_->end, c_.today);
    if (c_.cal.passed(5, c_.today) && !c_.cal.passed(8, c_.today)) ++years;   // between the two windows
    if (by > 0) say(terms_, 17891446, {years_text(years)}, 24);
    else if (by < 0 && years >= 2) say(terms_, 17891644, {years_text(years)}, 24);
    else if (by < 0 && years == 1) say(terms_, 17891697, {}, 24);
  }

  // And in the club's (37 to 41).
  void since_last_fee() {
    const bool sells = list_ == kSells;
    if (club_->resell && !club_then_->resell) {
      say(terms_, 17891722, {}, 21);
    } else if (club_->resell) {
      const int by = int(club_->resell->byte_c) - int(club_then_->resell->byte_c);   // the change, with its sign also where the text says "down to"
      if (by) say(terms_, by > 0 ? 17891723 : 17891724, {{Kind::Text, uint64_t(uint32_t(by)) << 32 | 36831271}}, 22);
    }
    if (club_->members.size() > club_then_->members.size()) say(terms_, 17891444, {}, sells ? 6 : 2);
    if (!is_invalid_date(club_->loan_date) && !is_invalid_date(club_then_->loan_date) && club_->loan_date != club_then_->loan_date) {
      const bool shorter = date_before(club_->loan_date, club_then_->loan_date);
      say(terms_, shorter ? 17891613 : 17891614, {}, (shorter ? 3 : 4) + (sells ? 4 : 0));
    }
    if (club_->buyout && !club_then_->buyout) {
      say(terms_, 17891445, {}, sells ? 10 : 5);
    } else if (club_->buyout) {
      const int32_t by = club_->buyout->value - club_then_->buyout->value;
      if (by) changed(terms_, by, 17891649, 17891650, sells ? 11 : 6);
      else if (!sells) salary_changed(terms_, club_->buyout->wage - club_then_->buyout->wage, 17891660, 17891661, 7);
    }
    changed(terms_, club_->fee_first - club_then_->fee_first, 17891441, 17891442, sells ? 9 : 10);
  }

  void over_budget() {
    if (!club_ || !own_) return;
    const bool fee = club_->fee_first > w().finance.transfer, wage = own_->wage > wage_headroom(w());
    if (fee) say(terms_, wage ? 17891517 : 17891542);
    else if (wage) say(terms_, 17891543, {salary_word()});
  }

  void go_on() {
    const auto club = club_chance(), own = own_chance();
    if ((club_ && !club) || (own_ && !own)) return;
    const auto below = [&](int limit) { return std::pair{club && *club < limit, own && *own < limit}; };
    const auto [club_doubts, own_doubts] = below(kLikely);
    const bool hopeless = (!club || *club < kUnlikely) && (!own || *own < kUnlikely);
    say(terms_, rounds_ >= 3 ? 17891665 : !club_doubts && !own_doubts ? 17891663 : hopeless ? 17891664 : 17891665);
  }

  void release_fee_paid() {
    if (list_ == kRenews || !pays_fee_cap(w(), c_.t, club_).value_or(false)) return;
    if (list_ == kSells) say(kOtherClub, 17891646, {team(club_->buyer)}, 0);
    else say(kTerms, 17891705, {}, 2);
  }

  void offered_again() {
    if (own_ && own_->status == kOpen && talks_->own_before) {
      for (size_t k = kOptionNames.size(); k-- > 0;)
        if (own_->option_fixed[k] && !talks_->own_before->option_fixed[k]) { say(terms_, 17891772, {option_name(k)}, 0); break; }   // the last one that is new
    }
    if (own_ && own_->status == kOpen && own_->wage > (talks_->own_before ? talks_->own_before->wage : 0)) say(terms_, 17891775, {salary_word()}, 1);
    if (club_ && club_->status == kOpen)
      if (const int32_t by = club_->fee - (talks_->club_before ? talks_->club_before->fee : 0)) say(terms_, by > 0 ? 17891774 : 17891779);
  }

  // Another club's bid: why it comes, or whether more can be had.
  void bid() {
    if (!club_ || pays_fee_cap(w(), c_.t, club_).value_or(false) || last_hours(w())) return;
    if (talks_->loan()) {
      const auto half = short_loan_offer_end(w(), c_.today);
      say(kTerms, half && *half == club_->loan_date ? 17891541 : 17891540);
      return;
    }
    if (const PendingEvent* e = pending_of(w(), player_))
      if (const uint32_t why = reason(*e)) { say(kTerms, why); return; }
    const Team* const own = w().team_of(w().manager_club);
    if (!own) return;
    const scout::ClubPlan plan = scout::club_plan(w(), c_.t, size_t(own - w().teams.data()));
    if (scout::tier_of(w(), c_.t, plan, player_) <= 3 && age_curve_class(c_.t.transfers.pe, w().dev[player_].f[0], p_.age, p_.age_adj) == 0) { say(kTerms, 17891472); return; }
    // The original notes for a player open to high offers that the fee is high, and then writes one of these over it.
    if (const auto chance = club_chance()) say(kTerms, *chance >= 75 ? 17891475 : *chance >= 55 ? 17891480 : 17891648);
  }
  uint32_t reason(const PendingEvent& e) const {   // 0x140F82870
    switch (e.type) {
      case 7: return 17891545;
      case 9: case 14: return 17891469;
      case 11: return 17891467;
      case 12: return 17891468;
      case 16: {
        const bool renewed = std::any_of(w().messages.begin(), w().messages.end(), [&](const World::Message& m) { return m.id == msg::kRenewalAccepted && uint32_t(uint16_t(m.a)) == player_; });
        return renewed || days_between(contract_date(p_), c_.today) > kYear ? 0 : 17891471;
      }
      case 17: return 17891470;
      default: return 0;
    }
  }

  size_t list_;
  uint32_t player_;
  const Player& p_;
  const TrackerSlot* slot_ = nullptr;
  std::optional<Talks> talks_;
  TalksState state_ = TalksState::none;
  const Contract *club_ = nullptr, *own_ = nullptr, *club_then_ = nullptr, *own_then_ = nullptr;   // now, and the same side's round before
  unsigned rounds_ = 0;
  int terms_ = kTerms;
};

// The rules over an offer being written. The chances are those of the offer as the page opened with it; the warnings look at the rows as they stand.
class OfferRules : public Collector {
 public:
  OfferRules(const ChanceContext& c, std::vector<Comment>& out, const OfferSheet& sheet) : Collector(c, out), sheet_(sheet), terms_(offer_terms(c.w, c.t, sheet)) {
    list_ = sheet.mode == OfferSheet::Mode::buy ? kBuys : sheet.mode == OfferSheet::Mode::sell ? kSells : kRenews;
    for (const TrackerSlot& slot : w().deals.lists[list_])
      if (auto k = talks_of(w(), list_, slot); k && k->player == sheet.player) { talks_.emplace(*k); break; }
    state_ = talks_state(w(), list_, sheet.player);
  }

  void run(bool with_player) {
    const Contract* const club = !with_player && sheet_.draft.club ? &*sheet_.draft.club : nullptr;
    const Contract* const own = with_player && sheet_.draft.player ? &*sheet_.draft.player : nullptr;
    if (list_ == kRenews && own) {
      if (!talks_) satisfied(*own);
      if (state_ == TalksState::accepted) say(kOffer, 17891786);
      if (state_ == TalksState::offered_again) demands();
    }
    if (own) player_warnings(*own);
    if (club) fee_warning(*club);
    if (list_ == kBuys && !talks_) {
      if (club) opening_with_club(*club);
      if (own) opening_with_player(*own);
    }
    if (list_ == kSells && state_ == TalksState::offered && club) {
      const PendingEvent* e = pending_of(w(), sheet_.player);
      const int type = e ? e->type : 0;
      say(kOffer, type == 1 || type == 2 || type == 5 ? 17891802 : type == 3 || type == 6 ? 17891803 : 17891804);
    }
    if (list_ == kRenews) return;
    if (state_ == TalksState::accepted && (club || own)) say(kOffer, 17891805);
    if (state_ == TalksState::offered_again) {
      if (club) say(kOffer, fee_first(talks_ ? talks_->club : nullptr) != fee_first(talks_ ? talks_->club_before : nullptr) ? 17891806 : 17891805);
      if (own) counter_terms();
    }
  }

 private:
  static int32_t fee_first(const Contract* c) { return c ? c->fee_first : 0; }
  static int32_t wage(const Contract* c) { return c ? c->wage : 0; }
  std::optional<int> own_chance(const Contract& own) const { return player_accept_chance(c_, own, talks_ ? talks_->own : nullptr); }
  // The first option the player's answer made a condition.
  std::optional<size_t> new_condition() const {
    if (!talks_ || !talks_->own) return std::nullopt;
    for (size_t k = 0; k < kOptionNames.size(); ++k) if (talks_->own->option_fixed[k] && !(talks_->own_before && talks_->own_before->option_fixed[k])) return k;
    return std::nullopt;
  }

  void satisfied(const Contract& own) {
    const auto chance = own_chance(own);
    if (!chance) return;
    if (*chance > 80) { say(kOffer, 17891780); return; }
    const auto why = renewal_refusal(c_, own);
    if (!why) return;
    say(kOffer, *why == Refusal::standing ? 17891784 : *why == Refusal::plans ? 17891783 : *why == Refusal::morale ? 17891781 : *why == Refusal::loyalty ? 17891782 : 17891785);
  }

  void demands() {
    if (const auto k = new_condition()) say(kOffer, 17891788, {option_name(*k)});
    else if (talks_ && wage(talks_->own) > wage(talks_->own_before)) say(kOffer, 17891787, {salary_word()});
  }

  void counter_terms() {
    const auto k = new_condition();
    const bool salary_moved = talks_ && wage(talks_->own) != wage(talks_->own_before);
    if (k && salary_moved) say(kOffer, 17891808, {option_name(*k), salary_word()});
    else if (k) say(kOffer, 17891807, {option_name(*k)});
    else say(kOffer, salary_moved ? 17891806 : 17891805);
  }

  void player_warnings(const Contract& own) {
    std::vector<TextLine> lines;
    const Player& p = w().players[sheet_.player];
    const int age = p.age & 0xFF;
    const unsigned most = unsigned(list_ == kRenews ? renewal_term(age, 0) : longest_contract(age));
    if (terms_.end && years_until(*terms_.end, c_.today) > most) lines.push_back({17891677, {years_text(most + 1)}});
    if (terms_.options)
      for (size_t k = 0; k < kOptionNames.size(); ++k) if ((*terms_.options)[k] <= 0 && own.option_fixed[k]) { lines.push_back({17891679, {option_name(k)}}); break; }
    const int32_t release = terms_.offer_value.value_or(0);
    if (release == 0) {
      if (league_regulation_19_or_80(w(), own.buyer)) lines.push_back({17891689, {}});
      else if (age <= 24) lines.push_back({17891678, {}});
    }
    if (own.offer_value > 0 && own.offer_value < release) {
      Contract asked = own;
      asked.offer_value = release;
      const auto base = player_accept_base(c_, sheet_.player, own.buyer);
      const auto term = base ? offer_value_term(c_, *base, asked) : std::nullopt;
      if (term && *term < 0) lines.push_back({17891815, {}});
    }
    if (lines.empty()) return;
    if (lines.size() > 2) lines.resize(2);
    out_.push_back({kWarning, std::move(lines), ~0u, true});
  }

  void fee_warning(const Contract& draft) {
    Contract asked = draft;
    asked.fee = offer_cash(w(), c_.t, sheet_);
    if (terms_.exchange) { asked.members.clear(); if (*terms_.exchange != kNoExchange) asked.members.push_back(*terms_.exchange); }
    if (list_ != kRenews && pays_fee_cap(w(), c_.t, &asked).value_or(false)) { say(kWarning, list_ == kBuys ? 17891811 : 17891812); return; }
    const auto base = club_accept_base(c_, draft.player, draft.buyer, !is_invalid_date(draft.loan_date));
    const auto term = !base ? std::nullopt : list_ == kSells ? seller_fee_term(c_, asked) : fee_term(c_, asked);
    if (!term || *base <= 0 || *base + *term >= 0) return;
    if (list_ == kBuys) say(kWarning, 17891809);
    else if (list_ == kSells) say(kWarning, asked.members.empty() ? 17891810 : 17891685);
  }

  void opening_with_club(const Contract& draft) {   // 0x140F860E0, 0x140F83010
    const uint32_t seller = uint32_t(draft.subject);
    const auto chance = club_accept_chance(c_, draft);
    const auto weight = plan_weight(c_, draft.player, seller);
    if (!chance || !weight) return;
    const int standing = club_standing_term(w(), draft.buyer, seller, true), plans = -*weight;
    if (*chance >= kLikely) {
      if (standing > 0 && standing > plans) say(kOffer, 17891789);
      else if (plans > 0 && plans > standing) say(kOffer, 17891790);
      else say(kOffer, club_ties_term(w(), draft.buyer, seller, true) ? 17891791 : 17891792);
    } else if (standing < 0 && standing < plans) {
      say(kOffer, 17891796);
    } else {
      say(kOffer, plans < 0 && plans < standing ? 17891797 : 17891798);
    }
  }

  void opening_with_player(const Contract& draft) {   // 0x140F85F00, 0x140F82D30
    const Player& p = w().players[sheet_.player];
    const uint32_t club = on_loan(p) ? p.loan_owner : p.team0;
    const auto chance = own_chance(draft);
    if (!chance) return;
    const int standing = club_standing_term(w(), draft.buyer, club, false), plans = plan_flag_weight_term(w(), c_.t, sheet_.player, draft.buyer, club);
    if (*chance >= kLikely) say(kOffer, standing > 0 && standing > plans ? 17891793 : plans > 0 && plans > standing ? 17891794 : 17891795);
    // As the original has it: the sentence about clubs he likes better (17891799) asks for the seller of talks that have not begun, and is never said.
    else say(kOffer, plans < 0 && plans < standing ? 17891800 : 17891801);
  }

  const OfferSheet& sheet_;
  OfferTerms terms_;
  size_t list_ = kBuys;
  std::optional<Talks> talks_;
  TalksState state_ = TalksState::none;
};

template <class F>
std::vector<Comment> collect(const World& w, const MlTables& t, pes::competition::Xorshift128& rng, std::vector<std::string>& issues, F&& rules) {
  std::vector<Comment> out;
  const scout::DayCalendar cal(w, false, issues);
  const ChanceContext c{w, t, cal, w.date, issues, &rng};
  rules(c, out);
  return out;
}

}  // namespace

std::vector<Comment> talks_comments(const World& w, const MlTables& t, CommentPage page, uint32_t player, pes::competition::Xorshift128 rng, std::vector<std::string>& issues) {
  if (player >= w.players.size()) return {};
  return collect(w, t, rng, issues, [&](const ChanceContext& c, std::vector<Comment>& out) {   // 0x140F23F00
    if (page == CommentPage::my_team) TalksRules(c, out, kRenews, player).run();
    if (page != CommentPage::other_teams) TalksRules(c, out, kSells, player).run();
    if (page != CommentPage::my_team) TalksRules(c, out, kBuys, player).run();
  });
}

std::vector<Comment> offer_comments(const World& w, const MlTables& t, const OfferSheet& sheet, bool own, pes::competition::Xorshift128 rng, std::vector<std::string>& issues) {
  if (sheet.player >= w.players.size()) return {};
  return collect(w, t, rng, issues, [&](const ChanceContext& c, std::vector<Comment>& out) { OfferRules(c, out, sheet).run(own); });
}

std::vector<std::string> choose_comments(std::vector<WrittenComment> all, size_t limit) {
  std::erase_if(all, [](const WrittenComment& c) { return c.text.empty(); });
  std::ranges::stable_sort(all, {}, &WrittenComment::text);
  const auto twice = std::ranges::unique(all, {}, &WrittenComment::text);
  all.erase(twice.begin(), twice.end());
  std::ranges::stable_sort(all, {}, &WrittenComment::order);
  if (std::ranges::any_of(all, &WrittenComment::alone)) {
    std::erase_if(all, [](const WrittenComment& c) { return !c.alone; });
    all.resize(1);
  }
  if (!std::ranges::all_of(all, [](const WrittenComment& c) { return c.kind == kAboutPlayer; })) std::erase_if(all, [](const WrittenComment& c) { return c.kind == kAboutPlayer; });
  std::vector<std::string> out;
  constexpr int kKinds = 7, kWholeKinds = 3;   // of the later kinds one each
  for (int kind = 0; kind < kKinds; ++kind)
    for (WrittenComment& c : all) {
      if (c.kind != kind) continue;
      if (out.size() == limit) return out;
      out.push_back(std::move(c.text));
      if (kind >= kWholeKinds) break;
    }
  return out;
}

}  // namespace pes::ml
