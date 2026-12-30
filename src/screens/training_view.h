// The pages behind a career's training lists: the choice of a player's training with what it does for each ability, its focus points (layout trainingSelect),
// and "Skill Training" with the skills, their conditions and who meets them (layout trainingSkillSettingsTeam). The lists of players: player_list_view.h.
// Evidence: FINDINGS 2026-12-30 (training).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class TrainingView {
 public:
  struct Kind { std::string name; bool open = true; };          // open: whether he can train that way
  struct Ability {
    std::string name, value;
    int good = 0;                                               // the colour behind the value, 0 to 3
    std::optional<int> arrows;                                  // 0 to 5; none: no training acts on it
    std::optional<double> progress;                             // to the next point, 0 to 1
  };
  static constexpr size_t kAreas = 7, kOk = kAreas;
  using Points = std::array<int, kAreas>;
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  TrainingView(ui::Library& lib, std::string player, std::vector<Kind> kinds, size_t focus, uint32_t now);

  void abilities(const std::vector<Ability>& list);
  void kinds(size_t focus, uint32_t now);                       // back to the list of trainings
  void areas(std::string title, const std::array<std::string, kAreas>& names, const Points& points, int most, uint32_t now);
  void points(const Points& points, uint32_t now);
  bool move(ui::Step step, uint32_t now);                       // up and down; left and right are the caller's
  size_t focus() const { return at_.focus; }                    // of the areas: kOk is the button below them
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::string title_;
  std::vector<Kind> kinds_;
  bool on_areas_ = false;
  Points points_{};
  int most_ = 1;
  ui::ListFocus at_;
  ui::Scene scene_;
};

class SkillTrainingView {
 public:
  struct Row { std::string name; bool ticked = false; };
  struct Player { int position = 0; std::string name; };
  struct Details {
    std::string name, help, command, period;
    std::vector<std::string> conditions;                        // at most three
    std::vector<Player> players;                                // at most four
    std::string others;                                         // how many more there are
  };
  SkillTrainingView(ui::Library& lib, std::vector<Row> rows, size_t focus, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);
  void details(const Details& d);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<Row> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
