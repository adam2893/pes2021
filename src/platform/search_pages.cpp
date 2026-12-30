#include "search_pages.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/career_view.h"
#include "ml/player_card.h"
#include "ml/player_search.h"
#include "player_screens.h"
#include "screens/player_search_view.h"
#include "screens/settings_view.h"
#include "screens/search_dialogs.h"
#include "screens/team_wheel_view.h"
#include "squad_page.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::ConditionListView;
using screens::RangeDialogView;
using screens::SettingsView;
using screens::TeamWheelView;
using view::Field;
using view::SearchConditions;
using view::SearchMethod;
using view::SearchRange;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kClear = 3342402, kPreset = 2293922;
constexpr uint32_t kResults = 1639086, kTransferBudget = 1639046, kSalaryBudget = 1639087;
constexpr uint32_t kSet = 3342388, kNotSet = 7077986, kAnd = 3342436, kOr = 3342437, kNobody = 17039386;
constexpr uint32_t kSelectTeam = 2162714, kEnterName = 2162773, kStrongerFoot = 2293790, kStrongerFootHelp = 15269940, kRightLeg = 2293793, kLeftLeg = 2293796;
constexpr uint32_t kLoad = 7143428, kLoadOne = 1901319, kSave = 7143429, kSaveOne = 1901320, kPresetName = 1901318, kNamed = 1901321;
constexpr uint32_t kSaveTo = 17891751, kChangeName = 1901345, kSaveNow = 1901344, kCancel = 7077928, kLoaded = 1901327, kSaved = 1901322;

const std::string kYenSign = "\xC2\xA5";

// The rows of the page (0x1426A0310).
enum Row : size_t { name, club, country, positions, height, age, value, salary, rating, abilities, style, inspires, skills, roles, special };
constexpr std::array<uint32_t, 15> kRowTexts{2752515, 7078058, 2293760, 6619184, 1900880, 2293765, 1900784, 3342504, 2424925, 2162696, 23068764, 23068788, 23068763, 1835188, 1704549};

// The positions in the order of the list, with their short names.
constexpr std::array<std::pair<view::Position, uint32_t>, 13> kPositions{{
    {view::Position::CF, 6619168}, {view::Position::SS, 6619185}, {view::Position::LWF, 6619198}, {view::Position::RWF, 6619199}, {view::Position::AMF, 6619164}, {view::Position::LMF, 6619200},
    {view::Position::RMF, 6619201}, {view::Position::CMF, 6619156}, {view::Position::DMF, 6619154}, {view::Position::LB, 6619202}, {view::Position::RB, 6619203}, {view::Position::CB, 6619142},
    {view::Position::GK, 6619136}}};

// What the players inspire, with one star and with two (0x1426AD9C8's list), and the page's words about each.
constexpr std::array<std::array<uint32_t, 3>, 3> kInspires{{{3211309, 23134342, 23134343}, {2359443, 23134345, 23134346}, {2359442, 23134348, 23134349}}};
const std::string kStar = "\xE2\x98\x85";

template <size_t N>
bool any(const std::array<bool, N>& a) { return std::find(a.begin(), a.end(), true) != a.end(); }

void add(ui::DrawList& to, ui::DrawList d) { to.insert(to.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); }

std::string between(const SearchRange& r, int shown_from = 0) { return grouped(r.low + shown_from) + " - " + grouped(r.high + shown_from); }

// How many there are and what may still be spent, over the pages of the search. The number is that of the page's last look at the career.
ui::Scene results_bar(Pages& pages, const CareerSession& s, size_t found) {
  const auto m = view::finance_view(s.career.world);
  return ui::information_bar(pages.lib(), "", {{pages.text(kResults), std::to_string(found)}, {pages.text(kTransferBudget), kYenSign + " " + yen(m.transfer_budget)}, {pages.text(kSalaryBudget), kYenSign + " " + yen(m.salary_free)}});
}

// ---- the dialogs ----

class TextPage : public Page {
 public:
  TextPage(Pages& pages, std::string title, std::string text, std::function<void(std::string, uint32_t)> taken, uint32_t now)
      : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), std::move(title), std::move(text), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (!in.typed.empty()) view_.add(in.typed, now);
    if (in.erase) view_.back(now);
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const auto taken = std::move(taken_);   // closing ends this page
    const std::string text = view_.text();
    pages_.close(now);
    taken(text, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  bool types() const override { return true; }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  std::function<void(std::string, uint32_t)> taken_;
  screens::TextDialogView view_;
};

class AmountPage : public Page {
 public:
  AmountPage(Pages& pages, std::string title, int64_t amount, std::function<void(int64_t)> taken, uint32_t now)
      : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), std::move(title), kYenSign, amount, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.confirm) taken_(view_.amount());
    if (in.confirm || in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  std::function<void(int64_t)> taken_;
  screens::AmountDialogView view_;
};

// From which to which value. `range` is one of the session's conditions and changes at once.
class RangePage : public Page {
 public:
  RangePage(Pages& pages, std::string title, RangeDialogView::Kind kind, SearchRange& range, SearchRange bounds, int shown_from, uint32_t now)
      : pages_(pages), title_(title), kind_(kind), range_(range), bounds_(bounds), shown_from_(shown_from), view_(pages.lib(), kind, std::move(title), ends(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const bool most = view_.focus() == 1;
    if (in.confirm && kind_ == RangeDialogView::Kind::amounts) {
      pages_.open(std::make_shared<AmountPage>(pages_, title_, most ? range_.high : range_.low, [this, most](int64_t amount) { view::set_end(range_, most, amount, bounds_); }, now));
      return;
    }
    if (!in.step || view_.move(*in.step, now) || kind_ == RangeDialogView::Kind::amounts) return;
    const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
    view::set_end(range_, most, (most ? range_.high : range_.low) + by, bounds_);
    view_.ends(ends(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (kind_ == RangeDialogView::Kind::amounts) out.insert(out.begin(), {ui::kConfirmButton, pages_.text(kConfirm)});
    return out;
  }
  void again(uint32_t now) override { view_.ends(ends(), now); }
  Behind behind() const override { return Behind::page; }

 private:
  RangeDialogView::Ends ends() const {
    const auto end = [&](int64_t v) {
      if (kind_ == RangeDialogView::Kind::amounts) return RangeDialogView::End{kYenSign + " " + grouped(v)};
      return RangeDialogView::End{std::to_string(v + shown_from_), double(v - bounds_.low), double(bounds_.high - bounds_.low)};
    };
    return {end(range_.low), end(range_.high)};
  }

  Pages& pages_;
  std::string title_;
  RangeDialogView::Kind kind_;
  SearchRange& range_;
  SearchRange bounds_;
  int shown_from_;
  RangeDialogView view_;
};

// ---- the lists behind a row ----

// What such a list is about; everything reads and writes the session's conditions.
struct Condition {
  ConditionListView::Kind kind;
  uint32_t title;
  std::function<std::vector<ConditionListView::Row>()> rows;
  std::function<void(size_t row, uint32_t now)> taken;         // the confirm button on a row
  SearchMethod* method = nullptr;
  std::optional<size_t> focus;                                 // none: on the method
  std::function<void(size_t row, int by)> turned;              // values: left and right
  std::function<bool(size_t row)> clear;                       // values: whether there was something to clear
};

class ConditionPage : public Page {
 public:
  ConditionPage(Pages& pages, const CareerSession& s, size_t found, Condition c, uint32_t now)
      : pages_(pages), c_(std::move(c)), rows_(c_.rows()), view_(pages.lib(), c_.kind, pages.text(c_.title), rows_, method(), c_.focus, now), bar_(results_bar(pages, s, found)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const std::optional<size_t> at = view_.focus();
    if (in.step) {
      if (view_.move(*in.step, now)) return;
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      if (!by) return;
      if (!at) *c_.method = *c_.method == SearchMethod::all ? SearchMethod::any : SearchMethod::all;
      else if (rows_[*at].choice) c_.turned(*at, by);
      again(now);
    } else if (in.confirm && at && rows_[*at].open && !rows_[*at].choice) {
      c_.taken(*at, now);
      again(now);
    } else if (in.x && at && c_.clear && c_.clear(*at)) {
      again(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = view_.draw(now, nullptr, covered);
    add(out, bar_.draw(now));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out;
    const std::optional<size_t> at = view_.focus();
    if (at && !rows_[*at].choice) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    out.push_back({ui::kReturnButton, pages_.text(kReturn)});
    if (at && c_.clear && rows_[*at].value != pages_.text(kNotSet)) out.push_back({ui::kXButton, pages_.text(kClear)});
    return out;
  }
  void again(uint32_t now) override { view_.rows(rows_ = c_.rows(), method(), now); }

 private:
  std::string method() const { return c_.method ? pages_.text(*c_.method == SearchMethod::all ? kAnd : kOr) : ""; }

  Pages& pages_;
  Condition c_;
  std::vector<ConditionListView::Row> rows_;
  ConditionListView view_;
  ui::Scene bar_;
};

// ---- the wheel ----

struct Wheel {
  uint32_t title;
  std::string above;
  std::vector<TeamWheelView::Card> cards;
  std::function<std::vector<uint32_t>(size_t card)> players;   // may be missing
  std::function<void(size_t card, uint32_t now)> taken;
};

class WheelPage : public Page {
 public:
  WheelPage(Pages& pages, const CareerSession& s, Wheel w, uint32_t now) : pages_(pages), s_(s), w_(std::move(w)), view_(pages.lib(), pages.text(w_.title), w_.above, w_.cards, 0, now) { list(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) list(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.confirm) w_.taken(view_.focus(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  void list() {
    if (!w_.players) return;
    std::vector<TeamWheelView::Player> out;
    for (const uint32_t p : w_.players(view_.focus()))
      out.push_back({int(view::player_view(s_.career.world, s_.tables.development, p).position), s_.names.listed_player(s_.career.world, p)});
    view_.players(out);
  }

  Pages& pages_;
  const CareerSession& s_;
  Wheel w_;
  TeamWheelView view_;
};

// ---- the page itself ----

class SearchPage : public Page {
 public:
  SearchPage(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), day_over_(std::move(day_over)), view_(pages.lib(), {pages.text(3342419), "", pages.text(1900712), 0}, rows(), now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    const size_t at = view_.focus();
    if (in.step) {
      if (view_.move(*in.step, now)) return;
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      if (!by || (at != style && at != special)) return;
      const auto turned = [&](size_t from, size_t of) { return (from + (by > 0 ? 1 : of - 1)) % of; };
      if (at == style) c().style = turned(c().style, view::kPlayingStyles);
      else c().special = view::SpecialSearch(turned(size_t(c().special), size_t(view::SpecialSearch::created) + 1));
      again(now);
      return;
    }
    if (in.back) { pages_.close(now); return; }
    if (in.x && at < kRowTexts.size() && is_set(at)) { clear(at); again(now); return; }
    if (in.y) { presets(now); return; }
    if (in.confirm) take(at, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = view_.draw(now, nullptr, covered);
    add(out, bar_->draw(now));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    const size_t at = view_.focus();
    std::vector<ui::ButtonHint> out;
    if (at != style && at != special) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    out.push_back({ui::kReturnButton, pages_.text(kReturn)});
    if (at < kRowTexts.size() && is_set(at)) out.push_back({ui::kXButton, pages_.text(kClear)});
    out.push_back({ui::kYButton, pages_.text(kPreset)});
    return out;
  }
  void again(uint32_t now) override {
    found_ = found(s_).size();
    bar_.emplace(results_bar(pages_, s_, found_));
    view_.rows(rows(), now);
  }

 private:
  SearchConditions& c() { return s_.search.now; }
  const SearchConditions& c() const { return s_.search.now; }

  static std::vector<uint32_t> found(const CareerSession& s) {
    return view::search_players(s.career.world, s.tables, s.search.now, kYenPerUnit, [&s](uint32_t p) { return s.names.listed_player(s.career.world, p); });
  }

  // One condition as it was before anything was asked for.
  void clear(size_t row) {
    const SearchConditions fresh;
    SearchConditions& n = c();
    switch (Row(row)) {
      case name: n.name = fresh.name; break;
      case club: n.club = fresh.club; break;
      case country: n.country = fresh.country; break;
      case positions: n.positions = fresh.positions; n.positions_by = fresh.positions_by; break;
      case height: n.height = fresh.height; break;
      case age: n.age = fresh.age; break;
      case value: n.value = fresh.value; break;
      case salary: n.salary = fresh.salary; break;
      case rating: n.rating = fresh.rating; break;
      case abilities: n.abilities = fresh.abilities; break;
      case style: n.style = fresh.style; break;
      case inspires: n.inspires = fresh.inspires; n.inspires_by = fresh.inspires_by; break;
      case skills: n.skills = fresh.skills; n.skills_by = fresh.skills_by; break;
      case roles: n.roles = fresh.roles; break;
      case special: n.special = fresh.special; break;
    }
  }
  bool is_set(size_t row) const { return !value_of(row).empty(); }
  // What the row says; "" when nothing is asked for.
  std::string value_of(size_t row) const {
    const SearchConditions& n = c();
    const auto range = [](const std::optional<SearchRange>& r) { return r ? between(*r) : ""; };
    const auto on = [&](bool set) { return set ? pages_.text(kSet) : ""; };
    switch (Row(row)) {
      case name: return n.name;
      case club: return n.club == view::kNoTeam ? "" : contents_.club(n.club);
      case country: return n.country ? s_.names.country(*n.country) : "";
      case positions: {
        std::string out;
        for (const auto& [position, text] : kPositions)
          if (n.positions[size_t(position)]) out += (out.empty() ? "" : " " + pages_.text(n.positions_by == SearchMethod::all ? kAnd : kOr) + " ") + pages_.text(text);
        return out;
      }
      case height: return range(n.height);
      case age: return range(n.age);
      case value: return range(n.value);
      case salary: return range(n.salary);
      case rating: return range(n.rating);
      case abilities: return on(std::any_of(n.abilities.begin(), n.abilities.end(), [](const auto& a) { return a.has_value(); }));
      case style: return n.style ? pages_.text(view::style_key_text(n.style)) : "";
      case inspires: return on(n.inspires != SearchConditions{}.inspires);
      case skills: return on(any(n.skills));
      case roles: return on(any(n.roles));
      case special:
        if (n.special == view::SpecialSearch::none) return "";
        if (n.special == view::SpecialSearch::free_agents) return s_.names.text(view::special_search_text(n.special), {pages_.text(1900852), pages_.text(7078015)});
        return pages_.text(view::special_search_text(n.special));
    }
    return "";
  }
  std::vector<SettingsView::Row> rows() const {
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < kRowTexts.size(); ++i) {
      using Kind = SettingsView::Row::Kind;
      const std::string v = value_of(i);
      out.push_back({pages_.text(kRowTexts[i]), v.empty() ? pages_.text(kNotSet) : v, i == name ? Kind::typed : i == style || i == special ? Kind::choice : Kind::page});
    }
    return out;
  }

  void take(size_t row, uint32_t now) {
    using Kind = ConditionListView::Kind;
    SearchConditions& n = c();
    const auto range = [&](std::optional<SearchRange>& r, SearchRange bounds, RangeDialogView::Kind kind) {
      if (!r) r = bounds;
      view_.rows(rows(), now);
      pages_.open(std::make_shared<RangePage>(pages_, pages_.text(kRowTexts[row]), kind, *r, bounds, 0, now));
    };
    const auto list = [&](Condition condition) { pages_.open(std::make_shared<ConditionPage>(pages_, s_, found_, std::move(condition), now)); };
    const uint32_t title = row < kRowTexts.size() ? kRowTexts[row] : 0;
    if (row == kRowTexts.size()) {
      if (found_) open_found_players(pages_, s_, contents_, [&s = s_] { return found(s); }, day_over_, now);
      else pages_.ask({"", pages_.text(kNobody), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
      return;
    }
    switch (Row(row)) {
      case name:
        pages_.open(std::make_shared<TextPage>(pages_, pages_.text(kEnterName), n.name, [this](std::string text, uint32_t then) { c().name = std::move(text); again(then); }, now));
        return;
      case club: clubs(now); return;
      case country: countries(now); return;
      case height: range(n.height, view::kSearchedHeights, RangeDialogView::Kind::bars); return;
      case age: range(n.age, view::kSearchedAges, RangeDialogView::Kind::bars); return;
      case rating: range(n.rating, view::kSearchedRatings, RangeDialogView::Kind::bars); return;
      case value: range(n.value, view::kSearchedMoney, RangeDialogView::Kind::amounts); return;
      case salary: range(n.salary, view::kSearchedMoney, RangeDialogView::Kind::amounts); return;
      case positions:
        list({.kind = Kind::positions, .title = title, .rows = [this] {
                std::vector<ConditionListView::Row> out;
                for (const auto& [position, text] : kPositions) out.push_back({.name = pages_.text(text), .ticked = c().positions[size_t(position)], .position = int(position)});
                return out;
              }, .taken = [this](size_t i, uint32_t) { bool& on = c().positions[size_t(kPositions[i].first)]; on = !on; }, .method = &n.positions_by});
        return;
      case skills:
        list({.kind = Kind::ticks_with_method, .title = title, .rows = [this] {
                std::vector<ConditionListView::Row> out;
                for (size_t i = 0; i < view::kPlayerSkills; ++i)
                  out.push_back({.name = pages_.text(ml::player_field_text(s_.tables.development.dev.skill_ids.at(i))), .ticked = c().skills[i], .help = pages_.text(view::skill_help_text(i))});
                return out;
              }, .taken = [this](size_t i, uint32_t) { c().skills[i] = !c().skills[i]; }, .method = &n.skills_by, .focus = 0});
        return;
      case inspires:   // one star or two of the same kind, not both
        list({.kind = Kind::ticks_with_method, .title = title, .rows = [this] {
                std::vector<ConditionListView::Row> out;
                for (size_t i = 0; i < kInspires.size() * 2; ++i) {
                  const auto& texts = kInspires[i / 2];
                  const int asked = c().inspires[i / 2], stars = int(i % 2) + 1;
                  out.push_back({.name = pages_.text(texts[0]) + (stars == 2 ? kStar + kStar : kStar), .ticked = asked == stars, .open = !asked || asked == stars, .help = pages_.text(texts[size_t(stars)])});
                }
                return out;
              }, .taken = [this](size_t i, uint32_t) { int& asked = c().inspires[i / 2]; asked = asked ? 0 : int(i % 2) + 1; }, .method = &n.inspires_by, .focus = 0});
        return;
      case roles: {
        const auto first = std::find_if(view::kListedRoles.begin(), view::kListedRoles.end(), [&](uint8_t r) { return n.roles[r]; });
        list({.kind = Kind::ticks, .title = title, .rows = [this] {
                std::vector<ConditionListView::Row> out;
                for (const uint8_t r : view::kListedRoles) out.push_back({.name = pages_.text(view::team_role_text(r)), .ticked = c().roles[r], .help = pages_.text(view::team_role_help_text(r))});
                return out;
              }, .taken = [this](size_t i, uint32_t) { bool& on = c().roles[view::kListedRoles[i]]; on = !on; },
              .focus = first == view::kListedRoles.end() ? 0 : size_t(first - view::kListedRoles.begin())});
        return;
      }
      case abilities: list(ability_list()); return;
      case style: case special: return;
    }
  }

  // The 29 abilities and, last, the stronger foot. The resistance to injuries and the foot are words to choose from, for everything else there is a range.
  Condition ability_list() {
    const auto field = [this](size_t i) { const auto& ids = s_.tables.development.dev.ability_ids; return i < ids.size() ? Field(ids[i]) : Field::StrongerFoot; };
    const auto chosen = [](Field f) { return f == Field::InjuryResistance || f == Field::StrongerFoot; };
    Condition out{.kind = ConditionListView::Kind::values, .title = kRowTexts[abilities], .focus = 0};
    out.rows = [this, field, chosen] {
      std::vector<ConditionListView::Row> all;
      for (size_t i = 0; i <= s_.tables.development.dev.ability_ids.size(); ++i) {
        const Field f = field(i);
        const auto& asked = c().abilities[size_t(f)];
        const int from = view::ability_bounds(f).shown_from;
        const bool foot = f == Field::StrongerFoot;
        std::string value = pages_.text(kNotSet);
        if (asked) value = foot ? pages_.text(asked->low ? kLeftLeg : kRightLeg) : chosen(f) ? std::to_string(asked->low + from) : between(*asked, from);
        all.push_back({.name = pages_.text(foot ? kStrongerFoot : ml::player_field_text(int(f))), .value = std::move(value), .choice = chosen(f),
                       .help = pages_.text(foot ? kStrongerFootHelp : view::ability_help_text(i))});
      }
      return all;
    };
    out.taken = [this, field](size_t i, uint32_t now) {
      const view::AbilityBounds bounds = view::ability_bounds(field(i));
      auto& asked = c().abilities[size_t(field(i))];
      if (!asked) asked = bounds.range;
      pages_.open(std::make_shared<RangePage>(pages_, pages_.text(ml::player_field_text(int(field(i)))), RangeDialogView::Kind::bars, *asked, bounds.range, bounds.shown_from, now));
    };
    out.turned = [this, field](size_t i, int by) {   // "not asked for", then the values
      auto& asked = c().abilities[size_t(field(i))];
      const int64_t last = view::ability_bounds(field(i)).range.high, all = last + 2;
      const int64_t to = ((asked ? asked->low + 1 : 0) + by + all) % all;
      asked = to ? std::optional(SearchRange{to - 1, to - 1}) : std::nullopt;
    };
    out.clear = [this, field](size_t i) { return std::exchange(c().abilities[size_t(field(i))], std::nullopt).has_value(); };
    return out;
  }

  void clubs(uint32_t now) {
    const auto groups = std::make_shared<const std::vector<view::ClubGroup>>(view::club_groups(s_.career.world, s_.tables));
    using Card = TeamWheelView::Card;
    using Part = view::ClubGroup::Part;
    Wheel w{.title = kSelectTeam};
    for (const view::ClubGroup& g : *groups) {
      if (g.regulation >= 0) w.cards.push_back({Card::Kind::competition, s_.names.competition_picture(g.regulation), s_.names.whole_competition(g.regulation), g.country, {}});
      else w.cards.push_back({Card::Kind::clubs, g.part == Part::europe ? 0u : g.part == Part::africa ? 1u : g.part == Part::latin_america ? 3u : 4u, pages_.text(g.text), {}, {}});
    }
    w.taken = [this, groups, names = w.cards](size_t i, uint32_t then) {
      const view::ClubGroup& g = groups->at(i);
      Wheel in{.title = kSelectTeam, .above = names[i].name};
      for (const uint32_t team : g.clubs) {
        const view::StrengthView v = view::strength_view(s_.career.world, s_.tables.development, team);
        in.cards.push_back({Card::Kind::team, view::team_id(team), contents_.club(team), {}, TeamWheelView::Strength{{v.forwards, v.midfield, v.defence}, v.stars}});
      }
      in.players = [this, groups, i](size_t card) { return view::listed_squad(s_.career.world, groups->at(i).clubs[card]); };
      in.taken = [this, groups, i](size_t card, uint32_t at) { c().club = groups->at(i).clubs[card]; pages_.close_to(depth_, at); };
      pages_.open(std::make_shared<WheelPage>(pages_, s_, std::move(in), then));
    };
    depth_ = pages_.depth();
    pages_.open(std::make_shared<WheelPage>(pages_, s_, std::move(w), now));
  }

  void countries(uint32_t now) {
    using Card = TeamWheelView::Card;
    Wheel w{.title = kRowTexts[country]};
    for (size_t part = 0; part < view::kWorldParts; ++part) w.cards.push_back({Card::Kind::countries, uint32_t(part), pages_.text(view::world_part_text(part)), {}, {}});
    w.taken = [this](size_t part, uint32_t then) {
      Wheel in{.title = kRowTexts[country], .above = pages_.text(view::world_part_text(part))};
      std::vector<int> ids;
      for (const auto& k : s_.names.countries())
        if (view::world_part(k.confederation) == part) ids.push_back(k.id), in.cards.push_back({Card::Kind::country, uint32_t(k.id), s_.names.country(k.id), {}, {}});
      in.players = [this, ids](size_t card) { return view::best_of_country(s_.career.world, s_.tables, ids[card], TeamWheelView::kPlayers); };
      in.taken = [this, ids](size_t card, uint32_t at) { c().country = ids[card]; pages_.close_to(depth_, at); };
      pages_.open(std::make_shared<WheelPage>(pages_, s_, std::move(in), then));
    };
    depth_ = pages_.depth();
    pages_.open(std::make_shared<WheelPage>(pages_, s_, std::move(w), now));
  }

  std::string preset_name(size_t i) const {
    const std::string& own = s_.search.presets[i].name;
    return own.empty() ? s_.names.text(kPresetName, {std::to_string(i + 1)}) : own;
  }
  // The menu closes with what it says at the end (0x140CC0570).
  void presets(uint32_t now) {
    screens::ListDialog d{pages_.text(kPreset), {{pages_.text(kLoad), true}}};
    for (size_t i = 0; i < 3; ++i) d.rows.push_back({s_.names.text(kLoadOne, {preset_name(i)}), false});
    d.rows.push_back({pages_.text(kSave), true});
    for (size_t i = 0; i < 3; ++i) d.rows.push_back({s_.names.text(kSaveOne, {preset_name(i)}), false});
    depth_ = pages_.depth();
    pages_.choose(std::move(d), [this](size_t row, uint32_t then) {
      const size_t i = (row - 1) % 4;
      if (row < 4) { c() = s_.search.presets[i].conditions; tell(kLoaded, i, then); return; }
      pages_.ask({"", s_.names.text(kSaveTo, {preset_name(i)}), {{pages_.text(kChangeName)}, {pages_.text(kSaveNow)}, {pages_.text(kCancel)}}}, [this, i](size_t answer, uint32_t at) {
        if (answer == 1) save(i, at);
        if (answer == 0)
          pages_.open(std::make_shared<TextPage>(pages_, s_.names.text(kNamed, {preset_name(i)}), preset_name(i), [this, i](std::string text, uint32_t when) {
            if (text.find_first_not_of(' ') != text.npos) s_.search.presets[i].name = std::move(text);   // 0x140CC0220: of blanks alone it is no name
            save(i, when);
          }, at));
      }, 2, then);
    }, now);
  }
  void save(size_t i, uint32_t now) {
    s_.search.presets[i].conditions = c();
    tell(kSaved, i, now);
  }
  void tell(uint32_t text, size_t preset, uint32_t now) {
    pages_.ask({"", s_.names.text(text, {preset_name(preset)}), {{pages_.text(kOk)}}}, [this](size_t, uint32_t then) { pages_.close_to(depth_, then); }, 0, now);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  std::function<void(uint32_t)> day_over_;
  size_t found_ = 0;                        // how many, when the page was last looked at
  size_t depth_ = 0;                        // of the pages, this one on top
  SettingsView view_;
  std::optional<ui::Scene> bar_;
};

}  // namespace

void open_search(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now) {
  pages.open(std::make_shared<SearchPage>(pages, session, contents, std::move(day_over), now));
}

}  // namespace pes::platform
