// The original's pages about awards: a competition's individual titles, the eleven of a season or a month, the players and the manager of the year, and the
// list these are opened from. Evidence: FINDINGS 2026-12-31 (the pages of "Database"); captures of all of them.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "screens/emblems.h"
#include "ui/scene.h"

namespace pes::screens {

struct AwardWinner { uint32_t team = 0; std::string name, club; };

// Best player, top scorer, most assists, best manager, each with what the title is called.
class CompetitionTitlesView {
 public:
  struct Title { std::string what; std::optional<AwardWinner> winner; };   // none: "-"
  CompetitionTitlesView(ui::Library& lib, const std::array<Title, 4>& titles);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

class BestElevenView {
 public:
  using Eleven = std::array<std::optional<AwardWinner>, 11>;   // from the goalkeeper to the forwards, as World::Award counts them
  BestElevenView(ui::Library& lib, std::string title, const Eleven& eleven);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

class PlayersOfYearView {
 public:
  struct Place { std::string place, picture, name, country, club; int position = 0; };
  PlayersOfYearView(ui::Library& lib, std::string title, const std::array<std::optional<Place>, 3>& places);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

class ManagerOfYearView {
 public:
  ManagerOfYearView(ui::Library& lib, std::string title, const Manager& manager, const std::string& club, const std::string& nation);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

// A page with nothing but names to choose from; some cannot be taken now and are passed over.
class NameListView {
 public:
  struct Row { std::string name; bool available = true; };
  NameListView(ui::Library& lib, std::string title, std::vector<Row> rows, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }   // the number of rows when none can be taken
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  std::vector<Row> rows_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
