// "Advanced Search": how many players of a new career meet some conditions and which clubs and countries the wheels offer, against what the running original
// said for the same club (30 December 2026); then the page itself, operated by its buttons.
//   player_search_test <saves folder with a career in slot 1>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "menu_app.h"
#include "ml/career.h"
#include "ml/player_search.h"
#include "ml/world_save.h"

using namespace pes::ml::view;
using pes::platform::CareerSession;
using pes::platform::MenuApp;
using pes::platform::MenuInput;
using pes::ui::Direction;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

namespace {

size_t count(const CareerSession& s, const SearchConditions& c) {
  return search_players(s.career.world, s.tables, c, [&](uint32_t p) { return s.names.listed_player(s.career.world, p); }).size();
}

// Conditions about what a career does not change from the first of July to the original's day in August.
void check_counts(const CareerSession& s) {
  const auto n = [&](const char* what, size_t original, const SearchConditions& c) {
    const size_t ours = count(s, c);
    std::printf("%-14s %5zu, original %5zu\n", what, ours, original);
    if (ours != original) ++failures;
  };
  SearchConditions c;
  n("everybody", 17233, c);
  for (const auto& [style, original] : {std::pair<size_t, size_t>{1, 910}, {2, 281}, {3, 393}}) c.style = style, n("a style", original, c);
  c = {}; c.positions[size_t(Position::SS)] = c.positions[size_t(Position::CF)] = true; c.positions_by = SearchMethod::any; n("SS or CF", 5761, c);
  c = {}; c.inspires[size_t(Inspires::low_pass)] = 1; n("low pass, one", 383, c);
  c = {}; c.skills[0] = c.skills[3] = true; n("two skills", 118, c);
  c = {}; c.special = SpecialSearch::created; n("created", 0, c);
}

void check_wheels(const CareerSession& s) {
  static const std::vector<std::string> kGroups{
      "Jupiler Pro League", "3F Superliga", "English League", "English 2nd Division", "Ligue 1 Uber Eats", "Ligue 2 BKT", "Serie A TIM", "Serie BKT", "Eredivisie", "Liga NOS",
      "Tinkoff Russian Premier Liga", "Scottish Premiership", "Spanish League", "Spanish 2nd Division", "Raiffeisen Super League", "S\xC3\xBCper Lig", "PEU League", "Other European Teams",
      "Other Clubs (Africa)", "Liga Profesional de F\xC3\xBAtbol", "BRASILEIR\xC3\x83O ASSA\xC3\x8D 2020", "BRASILEIR\xC3\x83O S\xC3\x89RIE B 2020", "Campeonato PlanVital",
      "Liga BetPlay DIMAYOR", "PLA League", "Other Latin American Teams", "CFA Super League", "TOYOTA Thai League", "PAS League", "Other Clubs (Asia)"};
  const auto groups = club_groups(s.career.world, s.tables);
  std::vector<std::string> names;
  for (const auto& g : groups) names.push_back(g.regulation < 0 ? s.names.text(g.text) : s.names.whole_competition(g.regulation));
  CHECK(names == kGroups);
  CHECK(groups.size() > 1 && groups[1].clubs.size() == 12 && s.names.team(groups[1].clubs[0]) == "AAB" && listed_squad(s.career.world, groups[1].clubs[0]).size() == 25);

  std::array<std::vector<int>, kWorldParts> parts;
  for (const auto& c : s.names.countries()) if (const auto part = world_part(c.confederation)) parts[*part].push_back(c.id);
  CHECK(s.names.country(parts[0].at(0)) == "ALBANIA" && s.names.country(parts[0].at(1)) == "ANDORRA" && s.names.country(parts[4].at(0)) == "AFGHANISTAN" && s.names.country(parts[4].at(1)) == "AUSTRALIA");
  const auto best = best_of_country(s.career.world, s.tables, parts[0].at(0), 32), all = best_of_country(s.career.world, s.tables, parts[0].at(0), 1000);
  std::printf("players of the first country: %zu\n", all.size());
  CHECK(best.size() == 32 && s.names.listed_player(s.career.world, best[0]) == "T. STRAKOSHA" && std::equal(best.begin(), best.end(), all.begin()));
}

void check_ranges() {
  SearchRange r{15, 50};
  set_end(r, false, 51, {15, 50}); CHECK((r == SearchRange{50, 50}));
  set_end(r, true, 20, {15, 50}); CHECK((r == SearchRange{20, 20}));
  set_end(r, true, 30, {15, 50}); CHECK((r == SearchRange{20, 30}));
  set_end(r, false, 31, {15, 50}); CHECK((r == SearchRange{31, 31}));
  set_end(r, false, 3, {15, 50}); CHECK((r == SearchRange{15, 31}));
}

enum class Key { up, down, left, right, take, back, x, y, erase };

struct Player {
  MenuApp app;
  uint32_t now = 90;

  void give(const MenuInput& in) {
    if (!app.act(in, now)) throw std::runtime_error("the program has ended");
    now += 90;
    if (app.draw(now).empty()) throw std::runtime_error("an empty picture");
  }
  void press(std::initializer_list<Key> keys, int times = 1) {
    while (times--)
      for (const Key k : keys) {
        MenuInput in;
        if (k == Key::take) in.confirm = true;
        else if (k == Key::back) in.back = true;
        else if (k == Key::x) in.x = true;
        else if (k == Key::y) in.y = true;
        else if (k == Key::erase) in.erase = true;
        else in.step = pes::ui::Step{std::array{Direction::up, Direction::down, Direction::left, Direction::right}[size_t(k)], true};
        give(in);
      }
  }
  void type(std::string text) { MenuInput in; in.typed = std::move(text); give(in); }
};

void check_page(Player& p) {
  using enum Key;
  p.press({down, right, take, down, down, take, take});   // the career in the first slot
  for (int i = 0; i < 3; ++i) p.give({});                    // its window goes, then the list
  p.press({take});                                          // the staff's welcome
  const CareerSession& s = *p.app.career();
  const auto print = [&] { pes::ml::World w = s.career.world; w.explained = 0; return session_fingerprint(w, s.career.rng, s.career.alt); };
  const uint64_t before = print();
  p.press({right, take, down, take, right, down, take, take});   // and the explanation of a first visit
  const size_t page = p.app.depth();
  const SearchConditions& c = s.search.now;
  const auto on_page = [&] { return p.app.depth() == page; };

  p.press({take});                                        // the name
  CHECK(p.app.types());
  p.type("M\xC3\xBC"), p.type("x"), p.press({erase, take});
  CHECK(on_page() && !p.app.types() && c.name == "M\xC3\xBC" && count(s, c) > 0 && count(s, c) < 100);
  p.press({take}), p.type("y"), p.press({back});
  CHECK(on_page() && c.name == "M\xC3\xBC");
  p.press({x});
  CHECK(c.name.empty());

  p.press({down, take, down, take, down, take});          // the second league, its second club
  CHECK(on_page() && c.club != kNoTeam && s.names.team(c.club) == "AGF" && count(s, c) == s.career.world.team_of(c.club)->roster.size());
  p.press({x, down, take, take, take});                   // the first country
  CHECK(on_page() && c.club == kNoTeam && c.country && s.names.country(*c.country) == "ALBANIA");
  p.press({x, down, take, right, down, take, down, take, back});
  CHECK(on_page() && !c.country && c.positions[size_t(Position::CF)] && c.positions[size_t(Position::SS)] && c.positions_by == SearchMethod::any && count(s, c) == 5761);

  p.press({down, down, take});                            // the age: from 15 to 50 at once, then 14 up at the lower end
  CHECK((c.age == SearchRange{15, 50}));
  p.press({right}, 14);
  p.press({down, left, back});
  CHECK(on_page() && (c.age == SearchRange{29, 49}));
  p.press({down, take, take, up, back});                  // an amount that is not taken, then one that is: 1,000,000 with the sixth digit from the left
  CHECK((c.value == SearchRange{0, 99999900000}));
  p.press({take, up, take, back});
  CHECK(on_page() && (c.value == SearchRange{100000, 99999900000}));

  p.press({down, down, down, take, take, right, back});   // the first ability from 41; the last two are chosen with left and right
  CHECK((c.abilities[size_t(Field::OffensiveAwareness)] == SearchRange{41, 99}));
  p.press({down}, 28);
  p.press({right, right, down, left});
  CHECK((c.abilities[size_t(Field::InjuryResistance)] == SearchRange{1, 1}) && (c.abilities[size_t(Field::StrongerFoot)] == SearchRange{1, 1}));
  p.press({x, back, down, left});
  CHECK(on_page() && !c.abilities[size_t(Field::StrongerFoot)] && c.style == kPlayingStyles - 1);
  p.press({right, down, take, take, down, take, down, take, back});   // one star, not two of the same, and one of the next
  CHECK(on_page() && c.style == 0 && c.inspires == (std::array{1, 1, 0}));
  p.press({down, down, take, down, take, back});
  CHECK(on_page() && std::count(c.roles.begin(), c.roles.end(), true) == 1 && c.roles[kListedRoles[1]]);

  const SearchConditions asked = c;                       // kept under a name, cleared, and fetched again
  p.press({y, down, down, down, down, take, take}), p.type("!"), p.press({take, take});
  CHECK(on_page() && s.search.presets[1].conditions == asked && s.search.presets[1].name == "Preset 2!");
  p.press({y, take, take});
  CHECK(on_page() && c == SearchConditions{});
  p.press({y, down, take, take});
  CHECK(on_page() && c == asked);
  p.press({y, take, take, down, left});                   // nobody: a word about it and no list
  CHECK(c.special == SpecialSearch::created);
  p.press({down, take});
  CHECK(p.app.depth() == page + 1);
  p.press({take, up, right, right, down, take});
  CHECK(p.app.depth() == page + 1 && c.special == SpecialSearch::transfer_list);
  p.press({down, take, back, back});
  CHECK(on_page());
  p.press({back, take});                                  // the conditions stay when the page is left
  CHECK(on_page() && c.special == SpecialSearch::transfer_list && print() == before);
}

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 2;
  CareerSession s(data, argv[1], "use");
  s.load(1);
  check_ranges();
  check_counts(s);
  check_wheels(s);
  Player p{MenuApp({data, argv[1], "use", {}, 1})};
  check_page(p);
  std::printf("player search: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("player search: %s\n", e.what());
  return 1;
}
