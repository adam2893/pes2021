// The Random Selection Match on the installed files, against one played in the original (lab, FINDINGS 2027-01-02): Andorra with players of the Belgian
// league, Antwerp and Arsenal against Belgium with players of Cercle Brugge and of Andorra. Needs PES_DATA (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>

#include "career_session.h"
#include "menu/lineup_order.h"
#include "ml/career_view.h"
#include "ml/random_selection.h"
#include "pc/construct_world.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {
using Names = std::vector<std::string>;
// The squads as the first page of the trade listed them.
const Names kHome{"N. PÉPÉ", "G. XHAKA", "DANI CEBALLOS", "K. TIERNEY", "K. DIATTA", "T. BONGONDA", "CLINTON MATA", "S. NASRI", "R. MORIOKA", "D. ARSLANAGIC", "S. BASTIEN",
                  "AURÉLIO BUTA", "N. PENNETEAU", "D. LAMKEL ZE", "O. KAYA", "M. MØLLER DÆHLI", "I. MBOYO", "C. DE NORRE", "T. PEYRE", "RENATO NETO", "S. NICHOLSON", "K. STEPPE",
                  "P. SANDLER", "LEE SEUNG-WOO"};
const Names kAway{"M. HASSEN", "K. DABILA", "A. GORY", "K. HAZARD", "I. SAADI", "D. DE BELDER", "J. PANZO", "L. MOSER", "K. HOGGAS", "J. OMOLO", "D. VELKOVSKI", "VITINHO", "L. FOSTER",
                  "C. DEKUYPER", "SERGI MORENO", "ILDEFONS LIMA", "JORDI RUBIO", "T. SOMERS", "MARC REBÉS", "V. RODRÍGUEZ", "O. DEMAN", "JORDI ALÁEZ", "Z. BASSONG", "LUDOVIC CLEMENTE"};
// The menu before the match, after Xhaka and Dabila had changed sides.
const Names kHomeEleven{"N. PENNETEAU (C)", "D. ARSLANAGIC", "K. DABILA", "K. TIERNEY", "CLINTON MATA", "RENATO NETO", "DANI CEBALLOS", "T. BONGONDA", "K. DIATTA", "N. PÉPÉ", "I. MBOYO"};
const Names kAwayEleven{"M. HASSEN", "ILDEFONS LIMA", "J. PANZO", "JORDI RUBIO", "J. OMOLO (C)", "G. XHAKA", "K. HAZARD", "A. GORY", "K. HOGGAS", "T. SOMERS", "I. SAADI"};
}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  if (argc != 2) return 2;
  platform::CareerSession s(data, argv[1], "eng");
  ml::World& w = s.career.world = platform::world_of_matches(s.vfs, s.exe);
  const auto& t = s.tables.development;
  const auto team = [&](const char* name) -> const ml::Team& {
    const auto at = std::find_if(w.teams.begin(), w.teams.end(), [&](const ml::Team& x) { return s.names.team(x.handle) == name; });
    if (at == w.teams.end()) throw std::runtime_error(name);
    return *at;
  };

  // The groups of the team choice outside a career, and the cup's clubs, as the running original lists them (2 January 2027).
  const auto groups = ml::view::match_groups(w, s.tables);
  Names near_the_end, cup;
  for (const auto& g : groups)
    if (g.regulation >= 0) near_the_end.push_back(s.names.whole_competition(g.regulation));
  CHECK(groups.size() == 29 && near_the_end.size() == 27 && near_the_end.front() == "Jupiler Pro League");
  near_the_end.erase(near_the_end.begin(), near_the_end.end() - 4);
  CHECK((near_the_end == Names{"CFA Super League", "TOYOTA Thai League", "AFC Champions League", "PAS League"}));
  for (const uint32_t c : groups[groups.size() - 2].clubs) cup.push_back(s.names.team(c));
  CHECK(cup.size() == 32 && !groups[groups.size() - 2].league);
  cup.resize(6);
  CHECK((cup == Names{"MELBOURNE VICTORY", "PERTH GLORY", "SYDNEY", "BEIJING FC", "GUANGZHOU EVERGRANDE", "SHANGHAI SHENHUA"}));
  Names classic;
  for (const uint32_t c : ml::view::classic_teams(w)) {
    classic.push_back(s.names.team(c));
    CHECK(w.team_of(c)->roster.size() > 15);
  }
  CHECK((classic == Names{"EUROPEAN CLASSICS", "WORLD CLASSICS"}));

  const ml::Team &andorra = team("ANDORRA"), &belgium = team("BELGIUM");
  ml::Categories home, away;
  for (const auto& g : ml::view::club_groups(w, s.tables))
    if (std::count(g.clubs.begin(), g.clubs.end(), team("ANTWERP").handle)) home[0].teams = g.clubs;
  home[1].teams = {team("ANTWERP").handle};
  home[3].teams = {team("ARSENAL").handle};
  away[2].teams = {team("CERCLE BRUGGE").handle};
  away[3].country = andorra.country;
  const std::array<ml::Pool, 2> pools{ml::random_pool(w, t, home), ml::random_pool(w, t, away)};

  // Everybody drawn there stands in the pools, and the trade's order is the original's.
  std::array<ml::Squad, 2> squads;
  for (size_t k = 0; k < 2; ++k) {
    for (const std::string& name : k ? kAway : kHome) {
      const auto at = std::find_if(pools[k].begin(), pools[k].end(), [&](const ml::Drawable& d) { return s.names.listed_player(w, d.player) == name; });
      if (at == pools[k].end()) { std::printf("%s is not in the pool\n", name.c_str()); return 1; }
      squads[k].push_back(at->player);
    }
    ml::Squad again(squads[k].rbegin(), squads[k].rend());
    ml::sort_by_rating(w, t, again, ml::Equals::by_id);
    CHECK(again == squads[k]);
  }
  const ml::Chance chance{[&](uint32_t n) { return std::uniform_int_distribution<uint32_t>(0, n - 1)(s.lots); }, [&] { return std::uniform_real_distribution<float>(0, 1)(s.lots); }};

  // The computer of Belgium took Xhaka, the second best: the first or the second of the order of worth.
  s.lots.seed(1);
  const std::array<ml::Team, 2> before{ml::with_squad(w, t, andorra, squads[0]), ml::with_squad(w, t, belgium, squads[1])};
  int xhaka = 0;
  for (int i = 0; i < 20; ++i) {
    const ml::Trade c = ml::computer_trade(w, t, before, 1, chance);
    xhaka += c.target == squads[0][1];
    CHECK(std::count(squads[0].begin(), squads[0].end(), c.target) && std::count(squads[1].begin(), squads[1].end(), c.kept) && std::count(squads[1].begin(), squads[1].end(), c.unwanted));
  }
  CHECK(xhaka > 2);

  // The trade and the two elevens.
  const auto r = ml::settle({{{.target = squads[1][1], .kept = squads[0][0], .unwanted = squads[0][2]}, {.target = squads[0][1], .kept = squads[1][0], .unwanted = squads[1][22]}}}, squads);
  CHECK(!r.kept[0] && !r.kept[1]);
  for (size_t k = 0; k < 2; ++k) {
    const ml::Team x = ml::with_squad(w, t, k ? belgium : andorra, squads[k]);
    std::array<int, 11> positions;
    const auto formation = x.tactics.positions();
    std::copy(formation.begin(), formation.end(), positions.begin());
    Names eleven;
    for (const size_t i : menu::match_menu_order(positions)) eleven.push_back(s.names.listed_player(w, x.roster.at(x.slots[i])) + (x.slots[i] == x.captain ? " (C)" : ""));
    CHECK(eleven == (k ? kAwayEleven : kHomeEleven));
  }

  // Draws: from both pools, from everybody, and Andorra's players alone, who are too few.
  for (int i = 0; i < 20; ++i) {
    const auto drawn = ml::draw_squads(pools[0], pools[1], chance);
    CHECK(drawn);
    if (!drawn) break;
    for (size_t k = 0; k < 2; ++k)
      for (const uint32_t p : (*drawn)[k]) CHECK(std::any_of(pools[k].begin(), pools[k].end(), [p](const ml::Drawable& d) { return d.player == p; }));
  }
  const ml::Pool all = ml::random_pool(w, t, {});
  CHECK(all.size() > 17000 && ml::draw_squads(all, all, chance));
  ml::Categories few;
  few[3].country = andorra.country;
  CHECK(!ml::too_few(all, ml::random_pool(w, t, few)).home && ml::too_few(all, ml::random_pool(w, t, few)).away);

  std::printf("%d failures\n", fails);
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("random selection: %s\n", e.what());
  return 1;
}
