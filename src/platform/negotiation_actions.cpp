#include "negotiation_actions.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/career_values.h"
#include "ml/negotiation_view.h"
#include "ml/player_card.h"
#include "ml/user_precheck.h"
#include "negotiation_screens.h"
#include "screens/policy_view.h"
#include "screens/role_view.h"
#include "screens/staff_report_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using A = view::PlayerAction;
using view::NegotiationList;

// Texts of the game.
constexpr uint32_t kNo = 0x6C0007, kYes = 0x6C0006, kOk = 0x6C0019;
constexpr uint32_t kRenewal = 1900723, kTransfer = 1638655, kManagement = 1901251, kConfirmed = 18154059;
constexpr uint32_t kEndTalks = 17957599, kLeaves = 18219627, kTalksOver = 17957860, kNewTerms = 17891505;
constexpr uint32_t kKeepOffer = 17891702, kOfferKept = 17891703, kBasicEffect = 1835229, kSpecialEffect = 1835230;
constexpr uint32_t kWatched = 36044842, kNotWatched = 36044852, kOnLoanList = 17957594, kOffLoanList = 17957595, kNoNickname = 17694881;

uint32_t name_of(A a) {
  switch (a) {
    case A::renew: return 1901250;
    case A::accept_renewal: case A::accept: return 1901110;
    case A::renegotiate_renewal: case A::renegotiate: return 1900653;
    case A::end_renewal: case A::end_talks: return 1900581;
    case A::refuse_renewal: return 1900852;
    case A::keep_renewal_offer: case A::keep_offer: return 17891701;
    case A::start_talks: return 1900583;
    case A::exercise_option: case A::sign_youth: return 36044814;
    case A::receive_fee: return 1901244;
    case A::list: return 36044815;
    case A::unlist: return 36044845;
    case A::loan_list: return 1900791;
    case A::unloan_list: return 1900792;
    case A::transfer_policy: return 1901252;
    case A::release: return 1900600;
    case A::team_role: return 1704550;
    case A::borrow_year: return 1901258;
    case A::borrow_half: return 1901259;
    case A::nickname: return 1901062;
    case A::compare: return 1900699;
    case A::end_comparison: return 1900771;
  }
  return 0;
}

// The windows of the menu: the role's effects, and how the manager takes offers for the player, which is stored when it closes.
class RolePage : public Page {
 public:
  RolePage(Pages& pages, const screens::RoleEffects& content) : pages_(pages), view_(pages.lib(), content) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step);
    if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {ui::dialog_hints(pages_.lib()).back()}; }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  screens::RoleView view_;
};

// The staff's letter after a deal; `read` runs when it is closed.
class ReportPage : public Page {
 public:
  ReportPage(Pages& pages, const screens::StaffReport& content, std::function<void(uint32_t)> read) : pages_(pages), view_(pages.lib(), content), read_(std::move(read)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (!in.confirm) return;
    const auto read = read_;   // the page is gone when it closes
    pages_.close(now);
    read(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {ui::dialog_hints(pages_.lib()).front()}; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  screens::StaffReportView view_;
  std::function<void(uint32_t)> read_;
};

class PolicyPage : public Page {
 public:
  using Content = screens::PolicyView::Content;
  PolicyPage(Pages& pages, Content content, std::function<void(const Content&, uint32_t)> closed, uint32_t now)
      : pages_(pages), view_(pages.lib(), content, now), closed_(std::move(closed)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    else if (in.confirm) view_.take(now);
    else if (in.back) {
      closed_(view_.content(), now);
      pages_.close(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return view_.hints(); }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  screens::PolicyView view_;
  std::function<void(const Content&, uint32_t)> closed_;
};

// One player's menu. With groups it stays open below its questions, refusals and windows, and closes when something has been done or a page opens.
class PlayerMenu : public std::enable_shared_from_this<PlayerMenu> {
 public:
  PlayerMenu(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, uint32_t player, ActionCalls calls)
      : pages_(pages), s_(session), contents_(contents), list_(list), player_(player), calls_(std::move(calls)), below_(pages.depth()) {}

  void open(uint32_t now) {
    const auto actions = view::player_actions(world(), s_.tables, list_, player_);
    if (!actions) { pages_.missing(name()); return; }
    if (list_ == NegotiationList::youth && actions->transfer.empty()) { tell(pages_.text(kConfirmed), now); return; }
    screens::ListDialog d{name(), {}};
    std::vector<A> rows;
    for (const auto& [title, group] : {std::pair{kRenewal, &actions->renewal}, {kTransfer, &actions->transfer}, {kManagement, &actions->management}}) {
      if (group->empty()) continue;
      d.rows.push_back({pages_.text(title), true});
      rows.push_back(A{});   // a heading is never chosen
      for (const A a : *group) d.rows.push_back({pages_.text(name_of(a))}), rows.push_back(a);
    }
    stays_ = true;
    pages_.choose(std::move(d), [self = shared_from_this(), rows = std::move(rows)](size_t row, uint32_t then) { self->take(rows[row], then); }, now);
  }
  void open(std::vector<A> entries, uint32_t now) {   // without groups: the window of a question, which a choice closes
    screens::Question q{name(), "", {}};
    for (const A a : entries) q.answers.push_back({pages_.text(name_of(a))});
    const size_t nothing = entries.size();
    pages_.ask(std::move(q), [self = shared_from_this(), entries = std::move(entries)](size_t row, uint32_t then) { if (row < entries.size()) self->take(entries[row], then); }, nothing, now);
  }

 private:
  ml::World& world() { return s_.career.world; }
  std::string name() { return s_.names.listed_player(world(), player_); }
  void leave(uint32_t now) { if (stays_) pages_.close_to(below_, now); }   // else its window has closed, and what lies above belongs to the page below
  void tell(std::string text, uint32_t now) {   // after something has been done
    pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [self = shared_from_this()](size_t, uint32_t then) { self->leave(then); }, 0, now);
  }
  void ask(std::string text, std::function<void(PlayerMenu&, uint32_t)> yes, uint32_t now) {
    pages_.ask({"", std::move(text), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [self = shared_from_this(), yes = std::move(yes)](size_t answer, uint32_t then) { if (answer == 1) yes(*self, then); }, 0, now);
  }
  void changed(uint32_t now) { s_.unsaved = true; calls_.changed(now); }

  void take(A a, uint32_t now) {   // 0x140CC5630
    ml::Player& p = world().players[player_];
    switch (a) {
      case A::accept: case A::accept_renewal: case A::exercise_option: case A::sign_youth: case A::release: command(a, now); return;
      case A::end_talks: end(list_ == NegotiationList::other_teams ? 0 : 1, now); return;
      case A::end_renewal: end(2, now); return;
      case A::refuse_renewal:
        ask(with_proceed(s_, pages_.text(kLeaves), 6), [](PlayerMenu& m, uint32_t then) {
          ml::rule_out_renewal(m.world(), m.player_);
          m.close_talks(2, then);
        }, now);
        return;
      case A::list: case A::unlist: ml::set_watched(p, a == A::list); changed(now); tell(pages_.text(a == A::list ? kWatched : kNotWatched), now); return;
      case A::loan_list: case A::unloan_list: ml::set_loan_listed(p, a == A::loan_list); changed(now); tell(pages_.text(a == A::loan_list ? kOnLoanList : kOffLoanList), now); return;
      case A::renew: renew(now); return;
      case A::start_talks: case A::borrow_year: case A::borrow_half: start(a, now); return;
      case A::nickname: tell(pages_.text(kNoNickname), now); return;   // the career gives no nicknames yet
      case A::compare: case A::end_comparison: leave(now); calls_.compare(a == A::compare); return;
      case A::renegotiate: renegotiate(list_ == NegotiationList::other_teams ? 0 : 1, now); return;
      case A::renegotiate_renewal: renegotiate(2, now); return;
      case A::keep_renewal_offer: keep(2, now); return;
      case A::keep_offer: keep(list_ == NegotiationList::other_teams ? 0 : 1, now); return;
      case A::team_role: role(); return;
      case A::transfer_policy: policy(now); return;
      case A::receive_fee: tell(action_question(s_, contents_, a, list_, player_), now); return;   // a message only: the fee came with the club's own word
    }
  }

  void end(size_t list, uint32_t now) {
    ask(with_proceed(s_, pages_.text(kEndTalks), list == 2 ? 7 : 9), [list](PlayerMenu& m, uint32_t then) { m.close_talks(list, then); }, now);
  }
  void close_talks(size_t list, uint32_t now) {
    if (const auto slot = view::talks_slot(world(), list, player_)) ml::end_negotiations(world(), list, *slot);
    changed(now);
    tell(pages_.text(kTalksOver), now);
  }

  // Takes his new terms back. It costs no hours on the deadline day; the original's table does not know the two commands and its text then has no number.
  void keep(size_t list, uint32_t now) {
    ask(with_proceed(s_, pages_.text(kKeepOffer), 9), [list](PlayerMenu& m, uint32_t then) {
      if (const auto slot = view::talks_slot(m.world(), list, m.player_)) ml::withdraw_new_terms(m.world(), list, *slot);
      m.changed(then);
      m.tell(m.pages_.text(kOfferKept), then);
    }, now);
  }

  void role() {
    const int phase = world().dev.at(player_).phase;
    const view::RoleEffects effects = view::role_effects(phase);
    screens::RoleEffects c{pages_.text(view::team_role_text(phase)), {}};
    const auto add = [&](uint32_t title, const std::vector<view::RoleEffect>& from) {
      screens::RoleEffects::Group g{pages_.text(title), {}};
      for (const auto& e : from) g.effects.push_back(s_.names.text(e.text, {e.strength ? pages_.text(e.strength) : ""}));
      c.groups.push_back(std::move(g));
    };
    add(kBasicEffect, effects.basic);
    if (!effects.special.empty()) add(kSpecialEffect, effects.special);
    pages_.open(std::make_shared<RolePage>(pages_, c));
  }

  void policy(uint32_t now) {   // 0x140B6ECA0, stored by 0x140B6F170
    const view::TransferPolicy at = view::transfer_policy(world(), player_);
    const PolicyPage::Content c{at.all_refused, {at.on_transfer_list, at.open_to_high_offers, at.on_loan_list}};
    pages_.open(std::make_shared<PolicyPage>(pages_, c, [self = shared_from_this()](const PolicyPage::Content& set, uint32_t then) {
      ml::PlayerListing listing;
      listing.refuse_all = set.refuse;
      listing.transfer = set.boxes[0], listing.above_value = set.boxes[1], listing.loan = set.boxes[2];
      ml::set_player_listing(self->world(), self->player_, listing);
      self->changed(then);
    }, now));
  }

  void command(A a, uint32_t now) {
    const auto c = view::action_command(world(), a, list_, player_);
    if (!c) { pages_.missing(pages_.text(name_of(a))); return; }
    if (refused(ml::check_command(world(), s_.tables, *c), *c, now)) return;
    ask(action_question(s_, contents_, a, list_, player_), [c = *c, a](PlayerMenu& m, uint32_t then) { m.run(c, a, then); }, now);
  }
  void run(const ml::UserCommand& c, A a, uint32_t now) {
    screens::StaffReport letter = deal_report(s_, contents_, a, list_, player_);
    const ml::ValidatedCommand v = ml::run_validated_command(world(), s_.tables, c, nullptr, &s_.career.rng);
    if (refused(v, c, now)) return;
    if (v.report.result != ml::CommandResult::Done) { pages_.notice(v.report.issues.empty() ? "this is not possible now" : v.report.issues.back()); return; }
    leave(now);
    close_report(s_, contents_, letter);
    changed(now);
    pages_.open(std::make_shared<ReportPage>(pages_, letter, [&pages = pages_, &s = s_, id = c.id, calls = calls_](uint32_t then) { command_ran(pages, s, id, calls, then); }));
  }

  void renew(uint32_t now) {   // 0x140CC6660
    const ml::UserCommand c = *view::action_command(world(), A::renew, list_, player_);
    if (refused(ml::check_command(world(), s_.tables, c), c, now)) return;
    if (const auto slot = view::talks_slot(world(), 2, player_)) { ml::end_negotiations(world(), 2, *slot); changed(now); }
    leave(now);
    open_offer(pages_, s_, contents_, c, calls_, now);
  }
  void start(A a, uint32_t now) {   // 0x140CC7BF0; from a list of players 0x140C77C70, which asks nothing
    const ml::UserCommand c = *view::action_command(world(), a, list_, player_);
    if (refused(ml::check_command(world(), s_.tables, c), c, now)) return;
    if (calls_.compare) { leave(now); open_offer(pages_, s_, contents_, c, calls_, now); return; }
    const bool dear = world().finance.transfer < ml::record_value(world(), s_.tables.development.rating, player_);
    ask(with_proceed(s_, start_question(s_, dear), c.id), [c](PlayerMenu& m, uint32_t then) { m.leave(then); open_offer(m.pages_, m.s_, m.contents_, c, m.calls_, then); }, now);
  }
  void renegotiate(size_t list, uint32_t now) {   // 0x140CC5EF0, 0x140CC65F0
    const auto slot = view::talks_slot(world(), list, player_);
    if (!slot) { pages_.missing(pages_.text(name_of(A::renegotiate))); return; }
    const int command = list == 2 ? ml::kCmdRenewalReOffer : ml::kCmdReOffer;
    ml::ReOffer o;
    o.list = int(list);
    o.slot = *slot;
    if (tell_refusal(pages_, s_, command, player_, ml::reoffer_precheck(world(), s_.tables, o), now)) return;
    ask(with_proceed(s_, pages_.text(kNewTerms), command), [list, slot = *slot](PlayerMenu& m, uint32_t then) { m.leave(then); open_next_offer(m.pages_, m.s_, m.contents_, list, slot, m.calls_, then); }, now);
  }

  bool refused(const ml::ValidatedCommand& v, const ml::UserCommand& c, uint32_t now) {
    return v.kind != ml::ValidatedCommand::Kind::Validated && tell_refusal(pages_, s_, c.id, v.player, v.precheck, now);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  NegotiationList list_;
  uint32_t player_;
  ActionCalls calls_;
  size_t below_;   // how many pages lie below the menu
  bool stays_ = false;   // the menu stays open below its questions
};

}  // namespace

void open_player_menu(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, uint32_t player, ActionCalls calls, uint32_t now) {
  std::make_shared<PlayerMenu>(pages, session, contents, list, player, std::move(calls))->open(now);
}

void open_list_menu(Pages& pages, CareerSession& session, const CareerScreens& contents, view::PlayerListKind kind, uint32_t player, ActionCalls calls, uint32_t now) {
  // The list only matters to "Sign", which there is for players of the youth team alone.
  std::make_shared<PlayerMenu>(pages, session, contents, NegotiationList::youth, player, std::move(calls))->open(view::list_actions(session.career.world, kind, player), now);
}

}  // namespace pes::platform
