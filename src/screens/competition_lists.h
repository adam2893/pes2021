// The original's two pages with the competitions of a game as pictures: the categories (a country or a kind) with the competitions of the one that has
// the focus, and the competitions of one category with the teams of the one that has it.
// Evidence: FINDINGS 2026-12-29 (the competitions).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "screens/league_info.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct CompetitionName { std::string name; uint32_t competition = 0; };   // the emblem's number

class CategoryListView {
 public:
  struct Row { std::string name; int category = 0; };                     // the number of the game's category: which picture it has
  static constexpr size_t kMostCompetitions = 8;                          // of a category; more are not shown
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  CategoryListView(ui::Library& lib, std::vector<Row> rows, uint32_t now, size_t focus = 0);

  bool move(ui::Step step, uint32_t now);                                 // whether another row has the focus: `competitions` has to be called then
  size_t focus() const { return at_.focus; }
  void competitions(const std::vector<CompetitionName>& list);            // of the category with the focus
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  ui::Library& lib_;
  std::vector<Row> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

class CompetitionListView {
 public:
  struct Team { std::string name; uint32_t emblem = 0; };
  CompetitionListView(ui::Library& lib, std::vector<CompetitionName> rows, uint32_t now);

  bool move(ui::Step step, uint32_t now);                                 // whether another row has the focus: `teams` has to be called then
  bool turn(int by);                                                      // the pages of the teams; whether there was another one
  size_t focus() const { return at_.focus; }
  void league(const LeagueInfo& info);                                    // in place of the teams, where a league is chosen to play in
  void teams(std::vector<Team> list);                                     // of the competition with the focus; none: they are not known yet
  struct Heads { uint32_t left, right; };                                 // texts of the game
  static constexpr Heads kUsual{1638992, 19661338}, kLeagues{1638907, kLeagueInfoTitle}, kCups{1638992, 45875701};
  void heads(Heads heads);                                                // called before the others; else kUsual
  struct Cup { int teams = 0; bool groups = false, two_legs = false, final_two_legs = false, third_place = false; };
  void cup(const Cup& rules);                                             // in place of the teams: how the cup with the focus is played
  void told(std::string text);                                            // or a text alone
  // `covered`: a question lies over it.
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  void show_teams();
  ui::Library& lib_;
  std::vector<CompetitionName> rows_;
  std::vector<Team> teams_;
  Heads heads_ = kUsual;
  size_t page_ = 0;                                                       // of the teams
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
