#include "negotiation_actions.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/career_values.h"
#include "ml/user_precheck.h"
#include "negotiation_screens.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using A = view::PlayerAction;
using view::NegotiationList;

// Texts of the game.
constexpr uint32_t kNo = 0x6C0007, kYes = 0x6C0006, kOk = 0x6C0019;
constexpr uint32_t kRenewal = 1900723, kTransfer = 1638655, kManagement = 1901251, kConfirmed = 18154059;
constexpr uint32_t kEndTalks = 17957599, kLeaves = 18219627, kTalksOver = 17957860, kNewTerms = 17891505;
constexpr uint32_t kWatched = 36044842, kNotWatched = 36044852, kOnLoanList = 17957594, kOffLoanList = 17957595;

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
  }
  return 0;
}

// One player's menu; it lives as long as one of its dialogs is open.
class PlayerMenu : public std::enable_shared_from_this<PlayerMenu> {
 public:
  PlayerMenu(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, uint32_t player, ActionCalls calls)
      : pages_(pages), s_(session), contents_(contents), list_(list), player_(player), calls_(std::move(calls)) {}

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
    pages_.choose(std::move(d), [self = shared_from_this(), rows = std::move(rows)](size_t row, uint32_t then) { self->take(rows[row], then); }, now);
  }

 private:
  ml::World& world() { return s_.career.world; }
  std::string name() { return s_.names.listed_player(world(), player_); }
  void tell(std::string text, uint32_t now) { pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now); }
  void ask(std::string text, std::function<void(PlayerMenu&, uint32_t)> yes, uint32_t now) {
    pages_.ask({"", std::move(text), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [self = shared_from_this(), yes = std::move(yes)](size_t answer, uint32_t then) { if (answer == 1) yes(*self, then); }, 0, now);
  }
  void changed(uint32_t now) { s_.unsaved = true; calls_.changed(now); }

  void take(A a, uint32_t now) {   // 0x140CC5630
    ml::Player& p = world().players[player_];
    switch (a) {
      case A::accept: case A::accept_renewal: case A::exercise_option: case A::sign_youth: command(a, now); return;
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
      case A::start_talks: start(now); return;
      case A::renegotiate: renegotiate(list_ == NegotiationList::other_teams ? 0 : 1, now); return;
      case A::renegotiate_renewal: renegotiate(2, now); return;
      case A::keep_renewal_offer: case A::keep_offer: case A::receive_fee: case A::transfer_policy: case A::release: case A::team_role: break;
    }
    pages_.missing(pages_.text(name_of(a)));
  }

  void end(size_t list, uint32_t now) {
    ask(with_proceed(s_, pages_.text(kEndTalks), list == 2 ? 7 : 9), [list](PlayerMenu& m, uint32_t then) { m.close_talks(list, then); }, now);
  }
  void close_talks(size_t list, uint32_t now) {
    if (const auto slot = view::talks_slot(world(), list, player_)) ml::end_negotiations(world(), list, *slot);
    changed(now);
    tell(pages_.text(kTalksOver), now);
  }

  void command(A a, uint32_t now) {
    const auto c = view::action_command(world(), a, list_, player_);
    if (!c) { pages_.missing(pages_.text(name_of(a))); return; }
    if (refused(ml::check_command(world(), s_.tables, *c), *c, now)) return;
    ask(action_question(s_, contents_, a, list_, player_), [c = *c](PlayerMenu& m, uint32_t then) { m.run(c, then); }, now);
  }
  void run(const ml::UserCommand& c, uint32_t now) {
    const ml::ValidatedCommand v = ml::run_validated_command(world(), s_.tables, c, nullptr, &s_.career.rng);
    if (refused(v, c, now)) return;
    if (v.report.result != ml::CommandResult::Done) { pages_.notice(v.report.issues.empty() ? "this is not possible now" : v.report.issues.back()); return; }
    changed(now);
    command_ran(pages_, s_, c.id, calls_, now);
  }

  void renew(uint32_t now) {   // 0x140CC6660
    const ml::UserCommand c = *view::action_command(world(), A::renew, list_, player_);
    if (refused(ml::check_command(world(), s_.tables, c), c, now)) return;
    if (const auto slot = view::talks_slot(world(), 2, player_)) { ml::end_negotiations(world(), 2, *slot); changed(now); }
    open_offer(pages_, s_, contents_, c, calls_, now);
  }
  void start(uint32_t now) {   // 0x140CC7BF0
    const ml::UserCommand c = *view::action_command(world(), A::start_talks, list_, player_);
    if (refused(ml::check_command(world(), s_.tables, c), c, now)) return;
    const bool dear = world().finance.transfer < ml::record_value(world(), s_.tables.development.rating, player_);
    ask(with_proceed(s_, start_question(s_, dear), c.id), [c](PlayerMenu& m, uint32_t then) { open_offer(m.pages_, m.s_, m.contents_, c, m.calls_, then); }, now);
  }
  void renegotiate(size_t list, uint32_t now) {   // 0x140CC5EF0, 0x140CC65F0
    const auto slot = view::talks_slot(world(), list, player_);
    if (!slot) { pages_.missing(pages_.text(name_of(A::renegotiate))); return; }
    const int command = list == 2 ? ml::kCmdRenewalReOffer : ml::kCmdReOffer;
    ml::ReOffer o;
    o.list = int(list);
    o.slot = *slot;
    if (tell_refusal(pages_, s_, command, player_, ml::reoffer_precheck(world(), s_.tables, o), now)) return;
    ask(with_proceed(s_, pages_.text(kNewTerms), command), [list, slot = *slot](PlayerMenu& m, uint32_t then) { open_next_offer(m.pages_, m.s_, m.contents_, list, slot, m.calls_, then); }, now);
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
};

}  // namespace

void open_player_menu(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, uint32_t player, ActionCalls calls, uint32_t now) {
  std::make_shared<PlayerMenu>(pages, session, contents, list, player, std::move(calls))->open(now);
}

}  // namespace pes::platform
