// The career's main menu: which entries its tabs have on each kind of day, and moving in, out and past what cannot be taken.
#include <cstdio>

#include "menu/career_menu.h"

using namespace pes::menu;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static std::vector<int> ids(const CareerTab& t) { std::vector<int> out; for (const CareerEntry& e : t.entries) out.push_back(e.id); return out; }

int main() {
  CareerDay day;
  const auto no = [](uint8_t) { return false; };
  const auto yes = [](uint8_t) { return true; };
  CHECK(career_tabs(day).size() == 6 && ids(career_tabs(day)[0]) == std::vector<int>{12});
  day.transfer_deadline = true;
  CHECK((ids(career_tabs(day)[0]) == std::vector<int>{16, 12}));
  day.kind = CareerDay::Kind::match_day;
  CHECK((ids(career_tabs(day)[0]) == std::vector<int>{9, 11, 10, 13}));   // as captured on 22 August 2020
  day.kind = CareerDay::Kind::season_end;
  CHECK(ids(career_tabs(day)[0]) == std::vector<int>{14});
  day = {};
  day.nation_plays = true;
  CHECK((ids(career_tabs(day)[1]) == std::vector<int>{69, 70, 26}));

  // A tab without an entry that can be taken is passed over, and so is such an entry.
  day = {};
  CareerMenu menu(career_tabs(day), [](uint8_t id) { return id == CareerEntry::next || id == CareerEntry::squad_list || id == CareerEntry::player_status; },
                  [](uint8_t id) { return id == CareerEntry::messages; });
  CHECK(menu.tab() == 0 && !menu.entry() && !menu.panel());
  menu.focus_tab(1);
  CHECK(menu.tab() == 0);
  menu.focus_tab(2);
  CHECK(menu.tab() == 2 && !menu.is_new(menu.tabs()[2]) && menu.is_new(menu.tabs()[3]));
  CHECK(!menu.confirm() && menu.entry() == 1u);   // the schedule cannot be taken here: the squad list is the first that can
  menu.focus_entry(0);
  CHECK(menu.entry() == 1u);
  menu.focus_entry(2);
  const auto taken = menu.confirm();
  CHECK(taken && !taken->panel && taken->entry == CareerEntry::player_status);
  menu.focus_tab(0);
  menu.focus_panel(CareerMenu::Panel::news);
  CHECK(menu.tab() == 2 && !menu.panel());        // nothing outside the open list
  CHECK(menu.back() && !menu.entry() && !menu.back());
  menu.focus_panel(CareerMenu::Panel::news);
  const auto panel = menu.confirm();
  CHECK(panel && panel->panel == CareerMenu::Panel::news);
  menu.focus_tab(0);
  CHECK(menu.tab() == 0 && !menu.panel());

  CareerMenu nothing(career_tabs(day), no, yes);
  CHECK(!nothing.confirm() && !nothing.entry());
  // The modes League and Cup (the program's tables, and seen in the original on 2 January 2027).
  const auto tabs = [](const ModeDay& d) { std::vector<std::vector<int>> out; for (const CareerTab& t : mode_tabs(d)) out.push_back(ids(t)), out.back().insert(out.back().begin(), t.title.id); return out; };
  using Tabs = std::vector<std::vector<int>>;
  CHECK((tabs({.match = true}) == Tabs{{2, 9, 10}, {18}, {4, 39, 38, 74, 76}, {7, 60, 61, 88}, {8, 64, 65, 67}}));
  CHECK((tabs({.several = true}) == Tabs{{2, 12}, {18}, {4, 39, 38, 74, 76}, {7, 60, 61}, {8, 64, 65, 67}}));
  CHECK((tabs({.own_rules = true, .season_end = true}) == Tabs{{14}, {18}, {4, 39, 38, 74, 76}, {7, 60, 61}, {8, 64, 65, 67}}));
  CHECK((tabs({.cup = true, .match = true}) == Tabs{{2, 9, 10}, {18}, {7, 60, 61}, {8, 64, 65, 67}}));
  std::printf(failures ? "career menu unit: FAILED\n" : "career menu unit: ok\n");
  return failures ? 1 : 0;
}
