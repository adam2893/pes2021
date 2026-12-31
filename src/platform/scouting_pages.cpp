#include "scouting_pages.h"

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
#include "negotiation_screens.h"
#include "scout/scout_day.h"
#include "screens/scouting_view.h"
#include "squad_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::ScoutedPosition;
using screens::ScoutListView;
using screens::ScoutOrderView;
using screens::TeamPart;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kPlayers = 1901168, kScouting = 1901117;
constexpr uint32_t kNotSearching = 18219707, kSearching = 18219718, kFindsNobody = 18219702;
constexpr uint32_t kOff = 1900777, kOn = 1900735, kNone = 1901118, kWeakest = 3342450, kEveryPosition = 2031708, kEverywhere = 2031709, kAnyFocus = 2031710;
constexpr uint32_t kConsider = 3342465, kIgnore = 3342466, kOtherAfrica = 1901129, kAfrica = 6684799;

constexpr uint32_t kAnyPosition = 13;
// The positions an order may name, by its group: any player, forwards, midfielders, defenders, goalkeepers.
const std::vector<uint32_t>& positions_of(uint32_t group) {
  static const std::array<std::vector<uint32_t>, 6> all{{{kAnyPosition}, {kAnyPosition}, {kAnyPosition, 12, 11, 10, 9}, {kAnyPosition, 8, 5, 7, 6, 4}, {kAnyPosition, 1, 3, 2}, {0}}};
  return all.at(group);
}
// The areas as the page offers them, with the picture of each on the map.
struct Area { uint32_t region; const char* picture; };
constexpr std::array<Area, 24> kAreas{{{0, "all"}, {1, "england"}, {2, "france"}, {3, "italy"}, {4, "netherlands"}, {5, "spain"}, {6, "portugal"}, {7, "russia"}, {8, "denmark"},
    {9, "switzerland"}, {10, "scotland"}, {11, "turkey"}, {12, "belgium"}, {13, "otherEurope"}, {14, "brazil"}, {15, "argentina"}, {16, "chile"}, {17, "columbia"},
    {18, "otherSouthAmerica"}, {20, "otherNouthCentralAmerica"}, {21, "china"}, {22, "thailand"}, {23, "otherAsia"}, {24, "otherAfrica"}}};
// What a scout looks for first, in the order of the page: the career's number and the text.
constexpr std::array<std::pair<uint32_t, uint32_t>, 5> kFocuses{{{1, 2424925}, {2, 1901089}, {3, 36700410}, {4, 23068763}, {5, kNone}}};

ScoutedPosition part_of(uint32_t group) {   // 2 to 5
  return std::array{TeamPart::attack, TeamPart::midfield, TeamPart::defence, TeamPart::goal}.at(group - 2);
}

// A part of the world or a country; the list of the orders and the page of one say two of them differently.
std::string area_name(const CareerSession& s, uint32_t region, uint32_t everywhere, uint32_t africa) {
  switch (region) {
    case 0: return s.names.text(everywhere);
    case 13: return s.names.text(6684815);
    case 18: return s.names.text(6684825);
    case 20: return s.names.text(6684941);
    case 23: return s.names.text(6684801);
    case 24: return s.names.text(africa);
    default: return s.names.country(scout::scout_area(s.career.world, s.tables.transfers.scout, region).country);
  }
}

template <class List, class Is>
size_t place(const List& list, Is is) { return size_t(std::find_if(list.begin(), list.end(), is) - list.begin()); }

class ScoutOrderPage : public Page {
 public:
  ScoutOrderPage(Pages& pages, CareerSession& session, const CareerScreens& contents, size_t scout, uint32_t now)
      : pages_(pages), s_(session), scout_(scout), view_(pages.lib(), content(view::scouts_view(session.career.world).at(scout)), map(view::scouts_view(session.career.world).at(scout).region), now),
        budgets_(budgets(pages.lib(), session, contents)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) {
      const auto row = view_.move(*in.step, now);
      if (!row) return;
      ScoutOrderView::Content c = view_.content();
      if (*row == ScoutOrderView::position) c[ScoutOrderView::special] = specials(uint32_t(c[ScoutOrderView::position].at), kAnyPosition);
      open_rows(c);
      view_.set(c, map(kAreas.at(c[ScoutOrderView::area].at).region), now);
      return;
    }
    if (in.back) {   // 0x140B685D0: leaving the page gives the order
      if (scout::set_scout_order(s_.career.world, scout_, order())) s_.unsaved = true;
      pages_.close(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = view_.draw(now), top = budgets_.draw(now);
    out.insert(out.end(), std::make_move_iterator(top.begin()), std::make_move_iterator(top.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  using Choices = ScoutOrderView::Choices;

  Choices specials(uint32_t group, uint32_t position) const {
    const auto& all = positions_of(group);
    Choices out;
    for (const uint32_t p : all) out.of.push_back(p == kAnyPosition ? ScoutedPosition(pages_.text(kNone)) : group == 5 ? part_of(5) : ScoutedPosition(int(p)));
    out.at = place(all, [&](uint32_t p) { return p == position; }) % all.size();
    return out;
  }
  // A switched off scout has nothing to set, and only the parts of the team with several positions have one to choose.
  static void open_rows(ScoutOrderView::Content& c) {
    const bool on = c[ScoutOrderView::on].at == 1;
    for (size_t i = 1; i < c.size(); ++i) c[i].open = on;
    c[ScoutOrderView::special].open = on && c[ScoutOrderView::special].of.size() > 1;
  }
  ScoutOrderView::Content content(const view::ScoutView& o) const {
    ScoutOrderView::Content c;
    c[ScoutOrderView::on] = {{pages_.text(kOff), pages_.text(kOn)}, o.active ? 1u : 0u};
    c[ScoutOrderView::position] = {{pages_.text(kWeakest), pages_.text(kNone), part_of(2), part_of(3), part_of(4), part_of(5)}, o.group};
    c[ScoutOrderView::special] = specials(o.group, o.position);
    for (const Area& a : kAreas) c[ScoutOrderView::area].of.push_back(area_name(s_, a.region, kNone, kAfrica));
    c[ScoutOrderView::area].at = place(kAreas, [&](const Area& a) { return a.region == o.region; }) % kAreas.size();
    for (const auto& [mode, name] : kFocuses) c[ScoutOrderView::focus].of.push_back(pages_.text(name));
    c[ScoutOrderView::focus].at = std::min(place(kFocuses, [&](const auto& f) { return f.first == o.mode; }), kFocuses.size() - 1);
    c[ScoutOrderView::budget] = {{pages_.text(kConsider), pages_.text(kIgnore)}, o.keeps_limits ? 0u : 1u};
    open_rows(c);
    return c;
  }
  ScoutOrderView::Map map(uint32_t region) const {
    ScoutOrderView::Map m{std::string("scoutSetting-area-") + kAreas.at(place(kAreas, [&](const Area& a) { return a.region == region; }) % kAreas.size()).picture, {}};
    for (const int reg : scout::scout_area(s_.career.world, s_.tables.transfers.scout, region).competitions) {
      const uint32_t emblem = s_.names.competition_picture(reg);
      if (emblem && std::find(m.competitions.begin(), m.competitions.end(), emblem) == m.competitions.end()) m.competitions.push_back(emblem);
    }
    if (m.competitions.size() > 2) m.competitions.resize(2);
    return m;
  }
  scout::ScoutOrder order() const {
    const ScoutOrderView::Content& c = view_.content();
    const uint32_t group = uint32_t(c[ScoutOrderView::position].at);
    return {.active = c[ScoutOrderView::on].at == 1, .kind = group, .position = positions_of(group).at(c[ScoutOrderView::special].at), .region = kAreas.at(c[ScoutOrderView::area].at).region,
            .mode = kFocuses.at(c[ScoutOrderView::focus].at).first, .within_budget = c[ScoutOrderView::budget].at == 0};
  }

  Pages& pages_;
  CareerSession& s_;
  size_t scout_;
  ScoutOrderView view_;
  ui::Scene budgets_;
};

class ScoutingPage : public Page {
 public:
  ScoutingPage(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), day_over_(std::move(day_over)), view_(pages.lib(), now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) show(now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    if (scouts_.at(view_.focus()).found.empty()) { give(now); return; }
    // The original sets no title, so its window shows the layout's own, a blank.
    pages_.ask({" ", "", {{pages_.text(kPlayers)}, {pages_.text(kScouting)}}}, [this](size_t answer, uint32_t then) {
      if (answer == 0) open_found_players(pages_, s_, contents_, [&s = s_, scout = view_.focus()] {
        std::vector<uint32_t> players;
        const view::ScoutView order = view::scouts_view(s.career.world).at(scout);
        for (const auto& f : order.found) players.push_back(f.player);
        return players;
      }, true, day_over_, then);
      if (answer == 1) give(then);
    }, 2, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = view_.draw(now, nullptr, covered), top = budgets_->draw(now);
    out.insert(out.end(), std::make_move_iterator(top.begin()), std::make_move_iterator(top.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  void again(uint32_t now) override {
    scouts_ = view::scouts_view(s_.career.world);
    scouts_.resize(ScoutListView::kOrders);
    for (size_t i = 0; i < orders_.size(); ++i) orders_[i] = order(scouts_[i]);
    budgets_.emplace(budgets(pages_.lib(), s_, contents_));
    show(now);
  }

 private:
  void give(uint32_t now) { pages_.open(std::make_shared<ScoutOrderPage>(pages_, s_, contents_, view_.focus(), now)); }
  void show(uint32_t now) {   // that he finds nobody counts as read once it stands there
    const size_t i = view_.focus();
    if (scouts_.at(i).active && scouts_[i].nobody) {
      scout::scout_report_read(s_.career.world, i);
      orders_[i].news = false;
    }
    view_.orders(orders_, now);
  }
  ScoutListView::Order order(const view::ScoutView& o) const {   // 0x140B46100, 0x140B45940
    ScoutListView::Order out{.active = o.active, .news = o.news};
    if (o.group < 2) out.position = pages_.text(o.group == 0 ? kWeakest : kEveryPosition);
    else out.position = o.position == kAnyPosition || o.group == 5 ? part_of(o.group) : ScoutedPosition(int(o.position));
    out.area = area_name(s_, o.region, kEverywhere, kOtherAfrica);
    const size_t focus = place(kFocuses, [&](const auto& f) { return f.first == o.mode; });
    out.focus = pages_.text(focus + 1 < kFocuses.size() ? kFocuses[focus].second : kAnyFocus);
    out.budget = pages_.text(o.keeps_limits ? kConsider : kIgnore);
    for (const auto& f : o.found) {
      const view::PlayerCard p = view::player_card(s_.career.world, s_.tables, f.player);
      out.found.push_back({s_.names.listed_player(s_.career.world, f.player), int(p.player.position), std::to_string(p.player.rating)});
    }
    if (o.active && o.nobody) out.message = pages_.text(kFindsNobody);   // even beside players he found before
    else if (out.found.empty()) out.message = pages_.text(o.active ? kSearching : kNotSearching);
    return out;
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  std::function<void(uint32_t)> day_over_;
  std::vector<view::ScoutView> scouts_;
  std::array<ScoutListView::Order, ScoutListView::kOrders> orders_;
  ScoutListView view_;
  std::optional<ui::Scene> budgets_;
};

}  // namespace

void open_scouting(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now) {
  pages.open(std::make_shared<ScoutingPage>(pages, session, contents, std::move(day_over), now));
}

}  // namespace pes::platform
