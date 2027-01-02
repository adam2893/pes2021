#include "random_selection_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "game_plan_desk.h"
#include "ml/career_view.h"
#include "ml/player_card.h"
#include "ml/player_search.h"
#include "screens/settings_view.h"
#include "ui/shared_parts.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::CategoryPairView;
using screens::DrawnSquadsView;
using screens::SquadHead;
using screens::SquadPlayer;
using screens::TeamWheel;
using screens::TradeChoiceView;
using screens::TradeNotice;
using Side = CategoryPairView::Side;

// texts of the game
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 7077913, kNo = 0x6C0007, kYes = 0x6C0006, kClear = 3342402, kSides[] = {6946829, 6946830}, kAny = 33816653, kCategory = 3145747,
                   kKindTexts[] = {13172771, 13172772, 13172773}, kCategoriesWindow = 13172768, kTooFew[] = {13172769, 13172800, 13172801}, kTradeSettings = 65588, kRounds = 65589,
                   kTradeHelp = 13172770, kNames[] = {65590, 65591, 65592}, kHeads[] = {13172793, 13172794, 13172795}, kFirstRound = 13172775, kNextRound = 13172776, kProtect = 13172777,
                   kUnwanted = 13172778, kToResults = 13172781, kToMatch = 13172782, kEnded = 13172783, kChose = 13172785, kExecuted = 13172786, kKept = 13172787, kBothKept = 13172788,
                   kInstead = 13172789, kLeave = 13172791, kDetails = 3932242;
// of the page "Player Details"
constexpr uint32_t kTitles[] = {1704102, 2162696, 2162696, 1901075}, kItems[] = {2293765, 2293762, 2294115, 2293790}, kInspire = 23068788, kInspires[] = {3211309, 2359443, 2359442}, kLists[] = {23068763, 23068765};
constexpr std::array<uint32_t, 13> kPositions{6619137, 6619143, 6619149, 6619151, 6619155, 6619157, 6619161, 6619163, 6619165, 6619173, 6619175, 6619186, 6619169};
constexpr uint32_t kWindowStays = 300;        // pictures: the windows of this mode close by themselves after 5,000 ms

struct Shared {
  Pages& pages;
  RandomSelection with;
  RandomCategories& chosen;

  std::string text(uint32_t n) const { return pages.text(n); }
  const ml::World& world() const { return with.session.career.world; }
  const ml::DevelopmentTables& tables() const { return with.session.tables.development; }
  std::vector<ui::ButtonHint> hints(bool confirm, bool back) const {
    std::vector<ui::ButtonHint> out;
    if (confirm) out.push_back({ui::kConfirmButton, text(kConfirm)});
    if (back) out.push_back({ui::kReturnButton, text(kReturn)});
    return out;
  }
  void ask_leave(uint32_t now) const {
    pages.ask({"", text(kLeave), {{text(kNo)}, {text(kYes)}}}, [leave = with.leave](size_t answer, uint32_t then) { if (answer) leave(then); }, 0, now);
  }
  SquadPlayer player(uint32_t p) const {
    const view::PlayerView v = view::player_view(world(), tables(), p);
    return {v.id, with.session.names.listed_player(world(), p), text(kPositions.at(size_t(v.position))), int(v.position), v.rating};
  }
  SquadHead head(size_t side, uint32_t line) const { return {view::team_id(with.bases[side]), with.contents.club(with.bases[side]), text(line)}; }
};
using Selection = std::shared_ptr<const Shared>;

std::string filled(std::string words, std::initializer_list<std::string> with) {   // %s and %d, one after the other
  size_t from = 0;
  for (const std::string& w : with) {
    from = std::min(words.find("%s", from), words.find("%d", from));
    if (from == words.npos) break;
    words.replace(from, 2, w);
    from += w.size();
  }
  return words;
}

// A window with one answer. After a while it goes on by itself; with several contents it shows one after the other.
class WindowPage : public Page {
 public:
  using Content = std::variant<TradeNotice, std::string>;   // the second: a text alone
  WindowPage(Selection s, std::vector<Content> contents, std::function<void(uint32_t)> then, uint32_t now) : s_(std::move(s)), contents_(std::move(contents)), then_(std::move(then)) { show(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (!in.confirm && now < since_ + kWindowStays) return;
    if (++at_ < contents_.size()) { show(now); return; }
    const auto then = then_;
    const Selection keep = s_;
    keep->pages.close(now);
    then(now);
  }
  void arrives(uint32_t at) override { since_ = at; }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    return std::visit([&](const auto& v) {
      if constexpr (std::is_same_v<std::decay_t<decltype(v)>, screens::DialogView>) return v.draw(now, nullptr, covered);
      else return v.draw(now, covered);
    }, *view_);
  }
  std::vector<ui::ButtonHint> hints() const override { return s_->hints(true, false); }
  Behind behind() const override { return Behind::page; }

 private:
  void show(uint32_t now) {
    since_ = now;
    ui::Library& lib = s_->pages.lib();
    if (const auto* notice = std::get_if<TradeNotice>(&contents_[at_])) view_.emplace(std::in_place_type<screens::TradeNoticeView>, lib, *notice, now);
    else view_.emplace(std::in_place_type<screens::DialogView>, lib, screens::Question{"", std::get<std::string>(contents_[at_]), {{s_->text(kOk)}}}, now);
  }

  Selection s_;
  std::vector<Content> contents_;
  std::function<void(uint32_t)> then_;
  size_t at_ = 0;
  uint32_t since_ = 0;
  std::optional<std::variant<screens::TradeNoticeView, screens::DialogView>> view_;
};

// ---- the squads and the trade

// "Player Details": the squad he stands in as a narrow list, and four pages about the one with the focus.
class TradeDetailsPage : public Page {
 public:
  // side: whose player `place` of his squad is shown first. beside, line: the squad at the right, and the words above it.
  TradeDetailsPage(Selection s, std::array<ml::Squad, 2> squads, size_t side, size_t place, size_t beside, uint32_t line, uint32_t now)
      : s_(std::move(s)), squads_(std::move(squads)), side_(side) {
    d_.beside = s_->head(beside, line);
    d_.others = players(beside);
    for (size_t i = 0; i < d_.items.size(); ++i) d_.items[i] = s_->text(kItems[i]);
    for (size_t i = 0; i < d_.inspires.size(); ++i) d_.inspires[i] = s_->text(kInspires[i]);
    for (size_t i = 0; i < d_.lists.size(); ++i) d_.lists[i] = s_->text(kLists[i]);
    d_.inspire = s_->text(kInspire);
    at_.focus = place;
    if (place >= screens::TradeDetails::kRows) at_.first = std::min(place, squads_[side].size() - screens::TradeDetails::kRows);   // so the original's list begins
    show(now);
  }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { s_->pages.close(now); return; }
    if (in.trigger) d_.page = (d_.page + size_t(in.trigger > 0 ? 1 : 3)) % d_.kPages;
    else if (in.turn) side_ = 1 - side_;
    else if (!in.step || !at_.move(*in.step, squads_[side_].size(), d_.kRows)) return;
    show(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return covered ? ui::draw_covered(*scene_, now) : scene_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return s_->hints(false, true); }
  Behind behind() const override { return Behind::moving; }

 private:
  std::vector<SquadPlayer> players(size_t side) const {
    std::vector<SquadPlayer> out;
    for (const uint32_t p : squads_[side]) out.push_back(s_->player(p));
    return out;
  }
  void show(uint32_t now) {
    const CareerSession& session = s_->with.session;
    d_.side = s_->text(kSides[side_]), d_.title = s_->text(kTitles[d_.page]);
    d_.list = players(side_), d_.first = at_.first, d_.focus = at_.focus;
    const view::PlayerCard card = view::player_card(s_->world(), session.tables, squads_[side_].at(at_.focus));
    d_.man = card_details(session, card, d_.page);
    d_.names = ability_names(session, d_.page);
    const auto corners = view::ability_graph(s_->tables(), card.player);
    for (size_t i = 0; i < corners.size(); ++i) d_.man.judged.graph[i] = corners[i] / 100.0;
    scene_.emplace(screens::trade_details(s_->pages.lib(), d_, now));
  }

  Selection s_;
  std::array<ml::Squad, 2> squads_;
  size_t side_;
  ui::ListFocus at_;
  screens::TradeDetails d_;
  std::optional<ui::Scene> scene_;
};

class SquadsPage : public Page {
 public:
  SquadsPage(Selection s, std::array<ml::Squad, 2> squads, uint32_t now) : s_(std::move(s)), squads_(std::move(squads)) {
    for (ml::Squad& q : squads_) ml::sort_by_rating(s_->world(), s_->tables(), q, ml::Equals::as_they_were);
    show_squads();
    drawn_->reveal(now);
  }

  void arrives(uint32_t at) override { if (stage_ == Stage::drawn) drawn_->reveal(at); }
  void act(const MenuInput& in, uint32_t now) override {
    if (stage_ == Stage::drawn || stage_ == Stage::exchange) {
      drawn_->go(now);
      if (stage_ == Stage::drawn && in.confirm && drawn_->moving(now)) { drawn_->all_there(now); return; }
      const bool settles = std::exchange(moving_, drawn_->moving(now)) && !moving_;
      if (moving_) return;
      if (settles && stage_ == Stage::drawn && !s_->chosen.rounds) { to_match(now); return; }
      if (stage_ == Stage::exchange) { next_round(now); return; }
      if (in.back) s_->ask_leave(now);
      else if (in.confirm) {
        if (s_->chosen.rounds) first_round(now);
        else to_match(now);
      }
      return;
    }
    if (stage_ == Stage::waits) return;
    if (in.step) { choice_->move(*in.step, now); return; }
    if (in.back) { s_->ask_leave(now); return; }
    if (in.y && choice_->focus() != TradeChoiceView::kOk) {
      const size_t from = stage_ == Stage::target ? 1 - own() : own();
      s_->pages.open(std::make_shared<TradeDetailsPage>(s_, squads_, from, choice_->focus(), 1 - from, kHeads[size_t(stage_) - size_t(Stage::target)], now));
      return;
    }
    if (!in.confirm) return;
    if (choice_->focus() == TradeChoiceView::kOk) { settled(now); return; }
    ticked_ = choice_->focus();   // a second press on the same player keeps the mark
    choice_->tick(ticked_, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return choice_ ? choice_->draw(now, covered) : drawn_->draw(now, covered); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override {
    if (stage_ == Stage::drawn) return s_->hints(true, !moving_);
    if (stage_ == Stage::exchange || stage_ == Stage::waits) return {};
    auto out = s_->hints(true, true);
    out.push_back({ui::kYButton, s_->text(kDetails)});
    return out;
  }

 private:
  enum class Stage : uint8_t { drawn, target, kept, unwanted, waits, exchange };   // waits: a window leads on
  size_t own() const { return s_->with.own; }

  DrawnSquadsView::Squads shown(bool other_first) const {   // as they lie: the one that is chosen from at the left
    DrawnSquadsView::Squads out;
    for (size_t k = 0; k < 2; ++k)
      for (const uint32_t p : squads_[other_first ? 1 - k : k]) out[k].push_back(s_->player(p));
    return out;
  }
  void show_squads() {
    choice_.reset();
    drawn_.emplace(s_->pages.lib(), std::array<SquadHead, 2>{s_->head(0, kSides[0]), s_->head(1, kSides[1])}, shown(false));
  }
  // `from`: the side that is chosen from.
  void show_choice(size_t from, std::array<uint32_t, 2> lines, std::optional<size_t> barred, uint32_t now) {
    ticked_.reset();
    choice_.emplace(s_->pages.lib(), std::array<SquadHead, 2>{s_->head(from, lines[0]), s_->head(1 - from, lines[1])}, shown(from == 1), barred, now);
  }
  void window(std::vector<WindowPage::Content> contents, std::function<void(uint32_t)> then, uint32_t now) { s_->pages.open(std::make_shared<WindowPage>(s_, std::move(contents), std::move(then), now)); }

  void to_match(uint32_t now) { window({s_->text(kToMatch)}, [this](uint32_t then) { ready(then); }, now); }
  void first_round(uint32_t now) {
    for (ml::Squad& q : squads_) ml::sort_by_rating(s_->world(), s_->tables(), q, ml::Equals::by_id);
    begin_round(s_->text(kFirstRound), now);
  }
  void begin_round(std::string words, uint32_t now) {
    ++round_;
    show_choice(0, {kSides[0], kSides[1]}, {}, now);
    explain(Stage::target, TradeNotice::Icon::target, std::move(words), now);
  }
  void explain(Stage next, TradeNotice::Icon icon, std::string words, uint32_t now) {
    stage_ = Stage::waits;
    const size_t n = size_t(next) - size_t(Stage::target);
    window({TradeNotice{.title = s_->text(kNames[n]), .text = std::move(words), .button = s_->text(kOk), .icon = icon}}, [this, next, n](uint32_t then) {
      stage_ = next;
      const auto at = std::find(squads_[own()].begin(), squads_[own()].end(), trade_.kept);
      show_choice(next == Stage::target ? 1 - own() : own(), {kHeads[n], kHeads[n]}, next == Stage::unwanted ? std::optional(size_t(at - squads_[own()].begin())) : std::nullopt, then);
    }, now);
  }
  void settled(uint32_t now) {
    const uint32_t player = squads_[stage_ == Stage::target ? 1 - own() : own()].at(*ticked_);
    if (stage_ == Stage::target) trade_.target = player, explain(Stage::kept, TradeNotice::Icon::kept, s_->text(kProtect), now);
    else if (stage_ == Stage::kept) trade_.kept = player, explain(Stage::unwanted, TradeNotice::Icon::unwanted, s_->text(kUnwanted), now);
    else trade_.unwanted = player, outcome(now);
  }
  void outcome(uint32_t now) {
    std::array<ml::Trade, 2> trades;
    std::array<ml::Team, 2> teams;
    for (size_t k = 0; k < 2; ++k) teams[k] = ml::with_squad(s_->world(), s_->tables(), *s_->world().team_of(s_->with.bases[k]), squads_[k]);
    trades[own()] = trade_;
    trades[1 - own()] = ml::computer_trade(s_->world(), s_->tables(), teams, 1 - own(), s_->with.chance);

    show_squads();
    stage_ = Stage::waits;
    const auto name = [&](uint32_t p) { return s_->with.session.names.listed_player(s_->world(), p); };
    const auto side = [&](size_t k, uint32_t words, std::string player) { return filled(s_->text(words), {s_->with.contents.club(s_->with.bases[k]), s_->text(kSides[k]), std::move(player)}); };
    TradeNotice first{.text = side(0, kChose, name(trades[0].target)) + "\n" + side(1, kChose, name(trades[1].target)), .button = s_->text(kOk)};
    first.result.emplace();
    for (size_t k = 0; k < 2; ++k) first.result->players[k] = s_->player(trades[1 - k].target), first.result->instead[k] = s_->player(trades[k].unwanted);
    for (size_t k = 0; k < 2; ++k)
      for (const uint32_t leaves : {trades[1 - k].target, trades[k].unwanted}) places_[k][leaves == trades[k].unwanted] = size_t(std::find(squads_[k].begin(), squads_[k].end(), leaves) - squads_[k].begin());
    const ml::TradeResult done = ml::settle(trades, squads_);
    TradeNotice second = first;
    second.result->done = true, second.result->kept = done.kept;
    second.text = done.kept[0] && done.kept[1] ? s_->text(kBothKept) + "\n" + s_->text(kInstead)
                  : done.kept[0]               ? side(0, kKept, "") + "\n" + s_->text(kInstead)
                  : done.kept[1]               ? side(1, kKept, "") + "\n" + s_->text(kInstead)
                                               : s_->text(kExecuted);
    window({s_->text(kToResults)}, [this, first, second, done](uint32_t then) {
      window({first, second}, [this, done](uint32_t at) {
        stage_ = Stage::exchange;
        std::array<size_t, 2> places;
        std::array<SquadPlayer, 2> come;
        for (size_t k = 0; k < 2; ++k) places[k] = places_[k][done.kept[k]], come[k] = s_->player(done.leaves[1 - k]);
        drawn_->trade(places, come, at);
      }, then);
    }, now);
  }
  void next_round(uint32_t now) {
    if (round_ < s_->chosen.rounds) { begin_round(filled(s_->text(kNextRound), {std::to_string(round_ + 1)}), now); return; }
    stage_ = Stage::waits;
    window({s_->text(kEnded)}, [this](uint32_t then) { ready(then); }, now);
  }
  void ready(uint32_t now) {
    stage_ = Stage::waits;
    const Selection keep = s_;
    keep->with.ready(squads_, now);
  }

  Selection s_;
  std::array<ml::Squad, 2> squads_;
  Stage stage_ = Stage::drawn;
  bool moving_ = true;                               // players still come in
  size_t round_ = 0;
  ml::Trade trade_;                                  // the user's in this round
  std::array<std::array<size_t, 2>, 2> places_{};    // where the wanted and the unwanted player of each side stand
  std::optional<size_t> ticked_;
  std::optional<DrawnSquadsView> drawn_;             // one of these two is there
  std::optional<TradeChoiceView> choice_;
};

// ---- the rounds

class RoundsPage : public Page {
 public:
  RoundsPage(Selection s, RandomCategories& chosen, std::array<ml::Pool, 2> pools, uint32_t now)
      : s_(std::move(s)), chosen_(chosen), pools_(std::move(pools)), view_(s_->pages.lib(), {s_->text(kTradeSettings), s_->text(kTradeHelp), s_->text(kOk), 3}, rows(), now) { view_.focus(1, now); }

  void act(const MenuInput& in, uint32_t now) override {
    const bool on_row = view_.focus() == 0;
    if (in.step && on_row && (in.step->direction == ui::Direction::left || in.step->direction == ui::Direction::right)) {
      s_->pages.own_sound(kValue);
      chosen_.rounds = (chosen_.rounds + (in.step->direction == ui::Direction::right ? 1 : ml::kMostTradeRounds)) % (ml::kMostTradeRounds + 1);
      view_.rows(rows(), now);
    } else if (in.step) {
      view_.move(*in.step, now);
    } else if (in.back) {
      s_->pages.close(now);
    } else if (in.confirm && !on_row) {
      if (auto squads = ml::draw_squads(pools_[0], pools_[1], s_->with.chance)) s_->pages.open(std::make_shared<SquadsPage>(s_, std::move(*squads), now));
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override { return s_->hints(view_.focus() != 0, true); }

 private:
  std::vector<screens::SettingsView::Row> rows() const { return {{s_->text(kRounds), std::to_string(chosen_.rounds), screens::SettingsView::Row::Kind::choice}}; }

  Selection s_;
  RandomCategories& chosen_;
  std::array<ml::Pool, 2> pools_;
  screens::SettingsView view_;
};

// ---- the categories

class CategoriesPage : public Page {
 public:
  CategoriesPage(Pages& pages, RandomSelection with, RandomCategories& chosen, uint32_t now)
      : chosen_(chosen), s_(std::make_shared<const Shared>(Shared{pages, std::move(with), chosen})), groups_(team_groups(pages, s_->with.session, ClubWheel{.nations = true, .match = true})),
        view_(pages.lib(), {pages.text(kSides[0]), pages.text(kSides[1])}) {
    for (const Side side : {Side::home, Side::away}) plate(side, now);
  }

  void act(const MenuInput& in, uint32_t now) override {
    Column& c = columns_[at_];
    switch (c.level) {
      case Level::plate: on_plate(in, now); return;
      case Level::kinds:
        if (in.step && in.step->direction <= ui::Direction::down) {
          ui::ListFocus at{.focus = c.kind};
          if (at.move(*in.step, CategoryPairView::kKinds, CategoryPairView::kKinds)) c.kind = at.focus, kinds(now);
        } else if (in.back) {
          c.level = Level::plate, plate(at_, now);
        } else if (in.confirm) {
          c.group = 0, groups(now);
        }
        return;
      case Level::groups:
      case Level::members:
        if (in.step) view_.turn(at_, *in.step);
        else if (in.back) c.level == Level::members ? groups(now) : kinds(now);
        else if (in.confirm) taken(now);
        return;
    }
  }
  void again(uint32_t now) override {   // the away side settles once more
    if (at_ == Side::away) columns_[Side::away].settled = false, plate(Side::away, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, covered); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out = s_->hints(true, true);
    const Column& c = columns_[at_];
    if (c.level == Level::plate && c.focus != CategoryPairView::kOk) out.push_back({ui::kXButton, s_->text(kClear)});
    return out;
  }

 private:
  enum class Level : uint8_t { plate, kinds, groups, members };   // groups: the leagues or the parts of the world; members: their teams or nations
  enum Kind : size_t { team, league, nation };
  struct Column { Level level = Level::plate; size_t focus = 0, kind = 0, group = 0; bool settled = false; std::vector<int> nations; };
  using Card = TeamWheel::Card;

  const ml::World& world() const { return s_->world(); }
  auto& lines(Side side) { return chosen_.lines[side]; }

  void plate(Side side, uint32_t now) {
    CategoryPairView::Plate p;
    for (size_t i = 0; i < p.lines.size(); ++i) {
      p.lines[i] = lines(side)[i].shown;
      if (lines(side)[i].of.any()) p.lines[i] = {.name = s_->text(kAny)};
    }
    if (side == at_) p.focus = columns_[side].focus;
    p.settled = columns_[side].settled;
    view_.plate(side, p, now);
  }
  void on_plate(const MenuInput& in, uint32_t now) {
    Column& c = columns_[at_];
    if (in.step && in.step->direction <= ui::Direction::down) {
      ui::ListFocus at{.focus = c.focus};
      if (at.move(*in.step, CategoryPairView::kLines + 1, CategoryPairView::kLines + 1)) c.focus = at.focus, plate(at_, now);
    } else if (in.back) {
      if (at_ == Side::home) { s_->pages.close(now); return; }
      at_ = Side::home;
      columns_[Side::home].settled = false;
      for (const Side side : {Side::home, Side::away}) plate(side, now);
    } else if (in.x && c.focus != CategoryPairView::kOk) {
      lines(at_)[c.focus] = {};
      plate(at_, now);
    } else if (in.confirm && c.focus != CategoryPairView::kOk) {
      c.kind = 0;
      kinds(now);
    } else if (in.confirm) {
      c.settled = true;
      if (at_ == Side::home) {
        at_ = Side::away;
        for (const Side side : {Side::home, Side::away}) plate(side, now);
      } else {
        both_settled(now);
      }
    }
  }
  void both_settled(uint32_t now) {
    std::array<ml::Pool, 2> pools;
    for (size_t side = 0; side < 2; ++side) {
      ml::Categories of;
      std::transform(chosen_.lines[side].begin(), chosen_.lines[side].end(), of.begin(), [](const auto& l) { return l.of; });
      pools[side] = ml::random_pool(world(), s_->tables(), of);
    }
    const ml::Shortage none = ml::too_few(pools[0], pools[1]);
    if (!none.home && !none.away) { s_->pages.open(std::make_shared<RoundsPage>(s_, chosen_, std::move(pools), now)); return; }
    s_->pages.ask({"", s_->text(kTooFew[none.home && none.away ? 0 : none.home ? 1 : 2]), {{s_->text(kOk)}}}, [](size_t, uint32_t) {}, {}, now);
  }

  void kinds(uint32_t now) {
    columns_[at_].level = Level::kinds;
    view_.kinds(at_, s_->text(kCategory), {s_->text(kKindTexts[0]), s_->text(kKindTexts[1]), s_->text(kKindTexts[2])}, columns_[at_].kind, now);
  }
  // What the side has already in one of its lines cannot be taken again.
  bool used(const CategoryPairView::Line::Kind kind, uint32_t number) {
    return std::any_of(lines(at_).begin(), lines(at_).end(), [&](const auto& l) { return !l.of.any() && l.shown.kind == kind && l.shown.number == number; });
  }
  std::vector<size_t> listed(size_t kind) const {   // the groups behind the cards: for a team all, for a league those that are one
    std::vector<size_t> out;
    for (size_t i = 0; i < groups_.groups.size(); ++i) if (kind == Kind::team || groups_.groups[i].league) out.push_back(i);
    return out;
  }
  void groups(uint32_t now) {
    Column& c = columns_[at_];
    c.level = Level::groups;
    std::vector<Card> cards;
    if (c.kind == Kind::nation) {
      for (size_t part = 0; part < view::kWorldParts; ++part) cards.push_back({Card::Kind::countries, uint32_t(part), s_->text(view::world_part_text(part)), {}, {}});
    } else {
      for (const size_t i : listed(c.kind)) {
        cards.push_back(groups_.cards[i]);
        if (c.kind == Kind::league) cards.back().unavailable = used(CategoryPairView::Line::Kind::competition, cards.back().number);
      }
    }
    view_.wheel(at_, "", std::move(cards), c.group, now);
  }
  void members(uint32_t now) {
    Column& c = columns_[at_];
    c.level = Level::members;
    std::vector<Card> cards;
    if (c.kind == Kind::nation) {
      c.nations.clear();
      for (const auto& k : s_->with.session.names.countries())
        if (view::world_part(k.confederation) == c.group) {
          c.nations.push_back(k.id);
          cards.push_back({Card::Kind::country, uint32_t(k.id), s_->with.session.names.country(k.id), {}, {}, used(CategoryPairView::Line::Kind::country, uint32_t(k.id))});
        }
      view_.wheel(at_, s_->text(view::world_part_text(c.group)), std::move(cards), 0, now);
      return;
    }
    for (const uint32_t t : groups_.groups[c.group].clubs) cards.push_back(team_card(s_->with.session, s_->with.contents, t, used(CategoryPairView::Line::Kind::team, view::team_id(t))));
    view_.wheel(at_, groups_.cards[c.group].name, std::move(cards), 0, now);
  }
  void taken(uint32_t now) {
    using Line = CategoryPairView::Line::Kind;
    Column& c = columns_[at_];
    const size_t i = view_.turned(at_);
    if (view_.card(at_).unavailable) return;
    if (c.level == Level::groups && c.kind != Kind::league) { c.group = i; members(now); return; }
    const Card& card = view_.card(at_);
    RandomCategories::Line line{.shown = {.number = card.number, .name = card.name}, .of = {}};
    if (c.kind == Kind::league) line.shown.kind = Line::competition, line.of.teams = groups_.groups[listed(Kind::league)[i]].clubs;
    else if (c.kind == Kind::nation) line.shown.kind = Line::country, line.of.country = c.nations[i];
    else line.shown.kind = Line::team, line.of.teams = {groups_.groups[c.group].clubs[i]};
    lines(at_)[c.focus] = std::move(line);
    c.level = Level::plate;
    plate(at_, now);
  }

  RandomCategories& chosen_;
  Selection s_;
  TeamGroups groups_;
  CategoryPairView view_;
  std::array<Column, 2> columns_;
  Side at_ = Side::home;
};

}  // namespace

void open_random_selection(Pages& pages, RandomSelection with, RandomCategories& categories, uint32_t now) {
  pages.open(std::make_shared<CategoriesPage>(pages, std::move(with), categories, now));
  pages.ask({"", pages.text(kCategoriesWindow), {{pages.text(kOk)}}}, [](size_t, uint32_t) {}, {}, now);
}

}  // namespace pes::platform
