// A transfer window played by the buttons of the original's screens and written down as typed commands: buying, borrowing, further offers, accepting, ending
// talks, renewing, refusing, the transfer list, a release, training, a skill and a scout, on ordinary days and on the last one (UI-4, acceptance 2).
//   menu_transfers_test <saves folder with a career in slot 1> <commands file> <last day>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "button_player.h"
#include "ml/career_values.h"
#include "ml/career_view.h"
#include "ml/player_card.h"
#include "ml/date.h"
#include "ml/negotiation_view.h"
#include "ml/offer_sheet.h"
#include "ml/player_actions.h"
#include "ml/player_search.h"
#include "ml/training_view.h"
#include "ml/user_precheck.h"
#include "ml/user_training.h"
#include "player_screens.h"
#include "talk_numbers.h"

namespace {

using namespace pes::ml;
using view::NegotiationList;
using view::TalkKind;
using A = view::PlayerAction;

constexpr size_t kTiles = kCareer + 1;   // the page "Negotiations"

[[noreturn]] void wrong(const std::string& what) { throw std::runtime_error(what); }

struct Player : ButtonPlayer {
  const World& w() const { return career().world; }
  const MlTables& t() const { return app.career()->tables; }
  void at(size_t depth, const std::string& page) { if (app.depth() != depth) wrong("not opened or not left: " + page + ", " + std::to_string(app.depth()) + " pages"); }
  static std::string number(uint32_t player) { return "#" + std::to_string(player); }

  // ---- the ways to the pages
  void open_entry(size_t below) {   // of "Team Management"
    press({Key::right, Key::take});
    press(Key::down, below);
    press({Key::take});
    at(kCareer + 1, "an entry of Team Management");
  }
  void open_tile(size_t n) {   // two beside each other, in three rows
    press(Key::down, n / 2);
    press(Key::right, n % 2);
    press({Key::take});
    at(kTiles + 1, "a list of the negotiations");
  }
  void leave() {
    for (int n = 0; app.depth() > kCareer; ++n) { if (n > 9) wrong("a page cannot be left"); press({Key::back}); }
    press({Key::back, Key::left});
    check();
  }
  // Yes to every question and through every message above the page.
  void agree(size_t page) {
    for (int n = 0; app.depth() > page; ++n) { if (n > 9) wrong("a command does not come to its end"); press({Key::right, Key::take}); }
  }

  // ---- the menu of a player
  static std::vector<A> entries(const view::PlayerActions& a) {
    std::vector<A> out = a.renewal;
    out.insert(out.end(), a.transfer.begin(), a.transfer.end());
    out.insert(out.end(), a.management.begin(), a.management.end());
    return out;
  }
  std::vector<A> entries(NegotiationList list, uint32_t player) const {
    const auto a = view::player_actions(w(), t(), list, player);
    return a ? entries(*a) : std::vector<A>{};
  }
  static bool has(const std::vector<A>& all, A a) { return std::find(all.begin(), all.end(), a) != all.end(); }
  void take_entry(const std::vector<A>& all, A a) {
    const auto it = std::find(all.begin(), all.end(), a);
    if (it == all.end()) wrong("the menu has no such entry");
    press(Key::down, size_t(it - all.begin()));
    press({Key::take});
  }
  void take_action(NegotiationList list, uint32_t player, A a) {   // from the career's page
    open_entry(1);
    open_tile(list == NegotiationList::my_team ? 0 : list == NegotiationList::other_teams ? 1 : 5);
    const auto all = view::negotiation_players(w(), list);
    const auto it = std::find(all.begin(), all.end(), player);
    if (it == all.end()) wrong("the list does not show the player");
    press(Key::down, size_t(it - all.begin()));
    press({Key::take});
    at(kTiles + 2, "a player's menu");
    take_entry(entries(list, player), a);
  }

  // ---- the page of an offer
  struct Change { OfferItem item; int steps; };
  // Sets one row and sends the offer; the terms as they are then.
  OfferTerms send(OfferSheet sheet, std::optional<Change> change, size_t below) {
    at(below + 1, "the conditions of an offer");
    size_t row = 0;
    if (change) {
      while (sheet.rows.at(row).item != change->item) ++row;
      press(Key::down, row);
      if (sheet.rows[row].kind == OfferRow::Kind::box) {
        press({Key::take});
        set_row(sheet, change->item, 1);
      } else {
        press(Key::right, size_t(change->steps));
        for (int n = 0; n < change->steps; ++n) set_row(sheet, change->item, sheet.rows[row].at + 1);
      }
    }
    press(Key::down, sheet.rows.size() - row);
    const OfferTerms terms = offer_terms(w(), t(), sheet);
    press({Key::take});
    agree(below);
    return terms;
  }
  static std::string money(int64_t hundreds) { return std::to_string(hundreds * 100); }
  static std::string with_player(const OfferTerms& o) {
    std::string s;
    if (o.wage) s += " salary=" + money(*o.wage);
    if (o.end) {
      const view::Day d = view::day_of(*o.end);
      char b[32];
      std::snprintf(b, sizeof b, " until=%04d-%02d-%02d", int(d.year), int(d.month), int(d.day));
      s += b;
    }
    if (o.offer_value) s += " release=" + money(*o.offer_value);
    static constexpr const char* kBonuses[] = {" appearance=", " win=", " goal=", " cleansheet="};
    if (o.options) for (size_t i = 0; i < 4; ++i) s += kBonuses[i] + money((*o.options)[i]);
    return s;
  }
  static std::string with_club(const OfferTerms& o) {
    std::string s;
    if (o.exchange) s += " exchange=" + (*o.exchange == kNoExchange ? "none" : number(*o.exchange));
    if (o.buyout) s += *o.buyout ? " option=" + money(*o.buyout_value) + " option-salary=" + money(*o.buyout_wage) : " option=no";
    return s;
  }

  // ---- a first offer, by the search
  // The dearest player the club can pay easily and may ask for.
  std::optional<uint32_t> wanted(A a) const {
    std::optional<uint32_t> best;
    int32_t most = 0;
    for (uint32_t p = 0; p < w().players.size(); ++p) {
      if (!w().players[p].id30 || w().players[p].team0 == view::kNoTeam || asked.count(p)) continue;
      const int32_t value = record_value(w(), t().development.rating, p);
      if (value <= most || value > w().finance.transfer / (a == A::start_talks ? 6 : 60)) continue;
      if (!has(view::list_actions(w(), view::PlayerListKind::found, p), a)) continue;
      const auto c = view::action_command(w(), a, NegotiationList::youth, p);
      if (c && check_command(w(), t(), *c).kind == ValidatedCommand::Kind::Validated) best = p, most = value;
    }
    return best;
  }
  void offer_for(A a, bool option) {
    const auto player = wanted(a);
    if (!player) wrong("nobody to make an offer for");
    asked.insert(*player);
    const auto name = [&](uint32_t p) { return app.career()->names.listed_player(w(), p); };
    open_entry(1);
    open_tile(3);
    press({Key::sort, Key::take});   // no name any more, and a new one
    type(name(*player));
    press({Key::take, Key::up, Key::take});
    at(kTiles + 2, "the players found");
    const auto found = view::search_players(w(), t(), app.career()->search.now, pes::platform::kYenPerUnit, name);
    const auto it = std::find(found.begin(), found.end(), *player);
    if (it == found.end()) wrong("the search does not find " + name(*player));
    press(Key::down, size_t(it - found.begin()));
    press({Key::take});
    const UserCommand c = *view::action_command(w(), a, NegotiationList::youth, *player);
    std::string why;
    const auto sheet = open_offer(w(), t(), c, why);
    if (!sheet) wrong("no conditions: " + why);
    take_entry(view::list_actions(w(), view::PlayerListKind::found, *player), a);
    const OfferTerms terms = send(*sheet, option ? std::optional(Change{OfferItem::buyout, 1}) : std::nullopt, kTiles + 2);
    if (!view::talks_slot(w(), 0, *player)) wrong("the offer was not sent");
    typed << (a == A::start_talks ? "buy " : "loan ") << number(*player) << (a == A::borrow_half ? " term=short" : "") << (option ? with_club(terms) : "") << "\n";
    leave();
    ++offers;
  }

  // ---- the club's own players
  std::vector<uint32_t> by_value() const {   // the dearest first
    std::vector<uint32_t> out = view::negotiation_players(w(), NegotiationList::my_team);
    std::stable_sort(out.begin(), out.end(), [&](uint32_t a, uint32_t b) { return record_value(w(), t().development.rating, a) > record_value(w(), t().development.rating, b); });
    return out;
  }
  void renew(size_t n, bool more) {
    for (const uint32_t p : by_value()) {
      if (asked.count(p) || !has(entries(NegotiationList::my_team, p), A::renew)) continue;
      const UserCommand c = *view::action_command(w(), A::renew, NegotiationList::my_team, p);
      if (check_command(w(), t(), c).kind != ValidatedCommand::Kind::Validated) continue;
      if (n--) continue;
      asked.insert(p);
      std::string why;
      const auto sheet = open_offer(w(), t(), c, why);
      if (!sheet) wrong("no conditions: " + why);
      take_action(NegotiationList::my_team, p, A::renew);
      const OfferTerms terms = send(*sheet, more ? std::optional(Change{OfferItem::wage, 3}) : std::nullopt, kTiles + 1);
      if (!view::talks_slot(w(), 2, p)) wrong("the new contract was not offered");
      typed << "renew " << number(p) << (more ? with_player(terms) : "") << "\n";
      leave();
      ++renewals;
      return;
    }
    wrong("nobody to renew with");
  }
  void put_on_list() {
    for (const uint32_t p : by_value()) {
      const auto now_set = view::transfer_policy(w(), p);
      if (asked.count(p) || now_set.all_refused || now_set.on_transfer_list || now_set.open_to_high_offers || now_set.on_loan_list) continue;
      if (!has(entries(NegotiationList::my_team, p), A::transfer_policy)) continue;
      take_action(NegotiationList::my_team, p, A::transfer_policy);
      press({Key::down, Key::take, Key::back});
      if (!view::transfer_policy(w(), p).on_transfer_list) wrong("the player was not put on the transfer list");
      typed << "list " << number(p) << " transfer\n";
      leave();
      ++listed;
      return;
    }
    wrong("nobody to put on the transfer list");
  }
  void release() {
    auto all = by_value();
    std::reverse(all.begin(), all.end());
    for (const uint32_t p : all) {
      if (asked.count(p) || !has(entries(NegotiationList::my_team, p), A::release)) continue;
      const auto c = view::action_command(w(), A::release, NegotiationList::my_team, p);
      if (!c || check_command(w(), t(), *c).kind != ValidatedCommand::Kind::Validated) continue;
      take_action(NegotiationList::my_team, p, A::release);
      agree(kTiles + 1);
      if (w().players[p].team0 == w().manager_club) wrong("the player was not released");
      typed << "release " << number(p) << " sure=yes\n";
      leave();
      ++released;
      return;
    }
    wrong("nobody to release");
  }

  // ---- the talks: a further offer at the first answer, then accepted; what comes to nothing is ended
  std::vector<view::TalkView> talks() const {
    std::vector<view::TalkView> out;
    for (const auto kind : {TalkKind::Purchase, TalkKind::Sale, TalkKind::Renewal})
      for (auto& x : view::talks(w(), kind)) if (x.player && x.state != view::TalkState::Over) out.push_back(std::move(x));
    return out;
  }
  std::string talk_number(TalkKind kind, uint32_t player) {
    const auto all = talks();
    numbers.update(all);
    for (size_t i = 0; i < all.size(); ++i) if (all[i].kind == kind && all[i].player == player) return "bsr"[size_t(kind)] + std::to_string(numbers.of(i));
    wrong("no such talks");
  }
  void answer_talks() {
    talk_numbers_seen();
    std::vector<std::pair<TalkKind, uint32_t>> open;
    for (const auto& x : talks()) if (open.empty() || open.back() != std::pair{x.kind, *x.player}) open.push_back({x.kind, *x.player});
    for (const auto& [kind, player] : open) {
      if (w().deadline_started && w().deadline_hours < 4) return;   // the day must not end here
      if (!view::talks_slot(w(), size_t(kind), player)) continue;
      const bool renewal = kind == TalkKind::Renewal;
      const NegotiationList list = kind == TalkKind::Purchase ? NegotiationList::other_teams : NegotiationList::my_team;
      const auto all = entries(list, player);
      const A again = renewal ? A::renegotiate_renewal : A::renegotiate, yes = renewal ? A::accept_renewal : A::accept, no = renewal ? A::end_renewal : A::end_talks;
      if (!has(all, again) && !has(all, yes)) continue;   // no answer yet, or settled
      int& round = rounds[{kind, player}];
      const std::string talk = talk_number(kind, player);
      if (has(all, again) && round == 0) { another_offer(kind, list, player, again, talk); ++round; ++counters; }
      else if (renewal && has(all, A::refuse_renewal) && !refused) {
        take_action(list, player, A::refuse_renewal);
        agree(kTiles + 1);
        typed << "refuse " << talk << "\n";
        ++refused;
      } else if (has(all, yes) && view::action_command(w(), yes, list, player) && !(kind == TalkKind::Purchase && accepted[0] && !ended)) {
        const auto c = view::action_command(w(), yes, list, player);
        if (check_command(w(), t(), *c).kind != ValidatedCommand::Kind::Validated) { std::printf("  not allowed: accept %s\n", talk.c_str()); continue; }
        take_action(list, player, yes);
        agree(kTiles + 1);
        typed << "accept " << talk << "\n";
        ++accepted[size_t(kind)];
      } else if (has(all, no)) {
        take_action(list, player, no);
        agree(kTiles + 1);
        typed << "end " << talk << "\n";
        ++ended;
      } else continue;
      if (app.depth() < kTiles) wrong("the day has ended");
      leave();
      talk_numbers_seen();
    }
  }
  void talk_numbers_seen() { numbers.update(talks()); }
  void another_offer(TalkKind kind, NegotiationList list, uint32_t player, A again, const std::string& talk) {
    std::string why;
    const auto sheet = open_reoffer(w(), t(), size_t(kind), *view::talks_slot(w(), size_t(kind), player), why);
    if (!sheet) wrong("no conditions: " + why);
    const OfferRow* bar = nullptr;
    for (const OfferRow& r : sheet->rows) if (!bar && r.kind == OfferRow::Kind::bar && r.enabled && r.at + 2 <= r.last) bar = &r;
    if (!bar) wrong("nothing to change in an offer");
    take_action(list, player, again);
    press({Key::right, Key::take});   // yes, new conditions
    const OfferTerms terms = send(*sheet, Change{bar->item, 2}, kTiles + 1);
    typed << "counter " << talk << (terms.fee ? " fee=" + money(*terms.fee) : "") << with_club(terms) << with_player(terms) << "\n";
  }
  void exercise() {
    for (const uint32_t p : view::negotiation_players(w(), NegotiationList::other_teams)) {
      if (!has(entries(NegotiationList::other_teams, p), A::exercise_option)) continue;
      const auto c = view::action_command(w(), A::exercise_option, NegotiationList::other_teams, p);
      if (!c || check_command(w(), t(), *c).kind != ValidatedCommand::Kind::Validated) continue;
      take_action(NegotiationList::other_teams, p, A::exercise_option);
      agree(kTiles + 1);
      typed << "exercise " << number(p) << "\n";
      leave();
      ++exercised;
      return;
    }
  }

  // ---- training and scouts
  void train() {
    const auto cards = view::squad_cards(w(), t(), w().manager_club);
    const uint32_t one = cards.at(0).player.player, two = cards.at(1).player.player;
    const auto before = view::training_of(w(), one);
    int kind = 0;
    while (kind == before->kind || !training_kind_allowed(w(), one, kind, t().development.training)) ++kind;
    const auto go = [&](int from, int to) { press(to > from ? Key::down : Key::up, size_t(std::abs(to - from))); };
    open_entry(2);
    press({Key::take});
    at(kCareer + 2, "a player's training");
    go(before->kind, kind);
    press({Key::take});
    if (view::training_of(w(), one)->kind != kind) wrong("the training was not chosen");
    typed << "train " << number(one) << " " << kind << "\n";
    press({Key::down, Key::take});
    go(view::training_of(w(), two)->kind, kFocusedTraining);
    press({Key::take, Key::right, Key::right, Key::right, Key::down, Key::right, Key::right});
    press(Key::down, 6);
    press({Key::take});
    const auto after = view::training_of(w(), two);
    if (after->kind != kFocusedTraining || after->points[0] != 3 || after->points[1] != 2) wrong("the points were not given");
    typed << "train " << number(two) << " shooting=3 passing=2\n";
    leave();
    // The first skill somebody can learn.
    size_t skill = 0;
    while (view::skill_candidates(w(), t().development, skill).empty()) ++skill;
    const uint32_t learner = view::skill_candidates(w(), t().development, skill).front();
    open_entry(3);
    press(Key::down, skill);
    press({Key::take, Key::take, Key::take});
    const auto learns = view::skill_in_training(w(), t().development);
    if (!learns || learns->player != learner || learns->skill != skill) wrong("the skill was not chosen");
    typed << "skill " << number(learner) << " " << t().development.dev.skill_ids[skill] << "\n";
    leave();
    ++trained;
  }
  void order_scout() {
    const view::ScoutView before = view::scouts_view(w()).at(0);
    if (before.region != 0 || !before.found.empty()) wrong("a new career's scout has an order already");
    open_entry(1);
    open_tile(2);
    press({Key::take});
    at(kTiles + 2, "a scout's order");
    if (!before.active) press({Key::right});
    press({Key::down});
    press(Key::right, (2 + 6 - before.group) % 6);
    press({Key::down, Key::down, Key::right, Key::back});
    const view::ScoutView after = view::scouts_view(w()).at(0);
    if (!after.active || after.group != 2 || after.region != 1) wrong("the scout did not get the order: " + std::to_string(before.active) + std::to_string(before.group) + ", " + std::to_string(after.active) + std::to_string(after.group) + " " + std::to_string(after.region));
    typed << "scout 1 on group=forwards area=england\n";
    leave();
    ++scouted;
  }

  std::set<uint32_t> asked;
  std::map<std::pair<TalkKind, uint32_t>, int> rounds;
  pes::platform::TalkNumbers numbers;
  int offers = 0, renewals = 0, listed = 0, released = 0, counters = 0, refused = 0, ended = 0, exercised = 0, trained = 0, scouted = 0, on_last_day = 0;
  std::array<int, 3> accepted{};   // purchases, sales, renewals
};

int play(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return 77;
  int y = 0, m = 0, d = 0;
  if (argc != 4 || std::sscanf(argv[3], "%d-%d-%d", &y, &m, &d) != 3) { std::fprintf(stderr, "usage: menu_transfers_test <saves folder> <commands file> <last day>\n"); return 1; }
  using enum Key;
  Player p{{MenuApp({data, argv[1], "use", {}, 7}), std::ofstream(argv[2])}};
  p.typed << "chance 7\nload 1\n";
  p.press({down, right, take, down, down, take, take});   // Master League, Load, the first place
  if (p.app.depth() < kCareer) { std::printf("the career was not opened\n"); return 1; }
  p.go_through();
  const int64_t last = day_number(make_date(y, m, d));
  for (int stop = 0; day_number(p.w().date) < last; ++stop) {
    if (stop > 200) { std::printf("the career stands still\n"); return 1; }
    const view::Day today = view::day_of(p.w().date);
    std::printf("stop %d, %04d-%02d-%02d, %zu talks\n", stop, int(today.year), int(today.month), int(today.day), p.talks().size());
    std::fflush(stdout);
    const bool last_day = p.w().deadline_hours != 0;
    const int before = p.counters + p.ended + p.accepted[0] + p.accepted[1] + p.accepted[2] + p.offers;
    p.answer_talks();
    p.exercise();
    if (stop == 1) { p.train(); p.order_scout(); p.release(); }
    if (stop == 1) { p.offer_for(A::start_talks, false); p.offer_for(A::borrow_year, true); p.renew(0, false); p.renew(0, true); }
    if (stop == 1 || stop == 2 || stop == 3) p.put_on_list();
    if (stop == 2) { p.offer_for(A::borrow_half, false); p.offer_for(A::start_talks, false); }
    if (last_day) {
      if (p.w().deadline_hours > 5) p.offer_for(A::start_talks, false);
      p.answer_talks();
      p.on_last_day += p.counters + p.ended + p.accepted[0] + p.accepted[1] + p.accepted[2] + p.offers - before;
    }
    if (view::calendar_view(p.w()).match) {
      const int64_t match = day_number(p.w().date);
      p.press({take, down, down, down, take});   // Skip Match
      if (day_number(p.w().date) == match) p.press({right, take});   // the first time it asks
    } else if (last_day) {
      p.press({take, take});   // Skip One Hour
      p.typed << "hour\n";
      p.go_through();
      p.talk_numbers_seen();   // the program numbers what came in this hour
      p.press({take, down, take, right, take});   // Next, and yes
    } else {
      p.press({take, take});   // Next
    }
    p.typed << "next\n";
    p.go_through();
  }
  std::printf("by buttons: %d offers, %d renewals, %d further offers, accepted %d/%d/%d (purchases, sales, renewals), %d ended, %d refused, %d options used, %d released, %d listed, "
              "%d commands on the last day, %d pictures\n", p.offers, p.renewals, p.counters, p.accepted[0], p.accepted[1], p.accepted[2], p.ended, p.refused, p.exercised, p.released, p.listed,
              p.on_last_day, p.drawn);
  return p.offers == 5 && p.renewals == 2 && p.counters > 2 && p.accepted[0] && p.accepted[1] && p.accepted[2] && p.ended && p.released && p.listed == 3 && p.trained && p.scouted &&
         p.on_last_day > 1 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  try { return play(argc, argv); }
  catch (const std::exception& e) { std::printf("menu_transfers_test: %s\n", e.what()); return 1; }
}
