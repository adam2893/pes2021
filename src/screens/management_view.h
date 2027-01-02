// The pages behind the tiles of "Management Career": the titles a manager has won (layout titleCollection), a season with its competitions and players
// (teamRecord) and a favourite player with his diary (playerHallOfFame). Evidence: FINDINGS 2026-12-31 (Management Career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "screens/competition_lists.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class TitlesView {
 public:
  static constexpr size_t kSeasons = 13;
  struct Row {
    CompetitionName competition;
    std::string count;
    std::vector<std::string> seasons;   // won in these, the oldest first; the first thirteen are shown
    std::string more;                   // how many are not
    bool fresh = false;                 // the mark of something new
  };
  // No rows: the page's own words for it.
  TitlesView(ui::Library& lib, std::vector<Row> rows, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  std::vector<Row> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

class SeasonView {
 public:
  static constexpr size_t kResults = 3;
  struct Result { CompetitionName competition; std::string words; };
  struct Player { std::string name; int position = 0; std::string words; };
  struct Season {
    std::string name, club, seasons;         // seasons: how long he is there
    uint32_t emblem = 0;                     // the club's
    std::vector<Result> results;             // the first three are shown
    std::vector<Player> players;
  };
  SeasonView(ui::Library& lib);

  void season(Season s, size_t number, size_t of);   // number: from 0, for the buttons that turn the page
  bool move(ui::Step step);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show();

  ui::Library& lib_;
  Season season_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

class FavouritePlayerView {
 public:
  struct Line { std::string when, what; };
  struct Player {
    std::string name;
    int number = 0;                          // of his shirt; 0: not known, none is drawn
    std::vector<Line> lines;                 // the oldest first
  };
  FavouritePlayerView(ui::Library& lib);

  void player(Player p, size_t number, size_t of);
  bool move(ui::Step step);
  // With its own picture behind it and the game's name. shortcut: the original also shows the player himself on the left, in a scene of its own.
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  void show();

  Player player_;
  ui::ListFocus at_;
  ui::Draw backdrop_;
  ui::Scene header_;
  ui::Scene scene_;
};

}  // namespace pes::screens
