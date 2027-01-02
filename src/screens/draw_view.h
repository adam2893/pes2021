// The original's pages on which the teams of a league or cup stand in their places before it begins: a table, the tree of a cup, or its groups. A team can
// be chosen and another one put in its place; the button under them goes on. The page with the team of each person is made the same way.
// Evidence: FINDINGS 2027-01-02 (the modes League and Cup), captures of both pages.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class DrawView {
 public:
  struct Team { uint32_t emblem = 0; std::string name; bool own = false; };
  static constexpr size_t kTablePlaces = 20;
  static DrawView table(ui::Library& lib, const std::vector<Team>& teams, uint32_t now);                   // throws std::invalid_argument for more than its places
  static DrawView tree(ui::Library& lib, const std::vector<Team>& teams, bool third_place, uint32_t now);  // ... and for a number the tree has no places for
  struct Group { std::string name; std::vector<Team> teams; };
  static DrawView groups(ui::Library& lib, const std::vector<Group>& groups, uint32_t now);                // two to eight, or twelve, of four teams; a choice's number counts through them
  static DrawView people(ui::Library& lib, const std::vector<Team>& people, uint32_t now);                 // up to 32; emblem 0: nobody's yet

  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }                        // of `teams`; their number: the button
  bool on_button() const { return focus_ + 1 == choices_.size(); }
  void focus(size_t choice, uint32_t now);
  void pick(std::optional<size_t> team, uint32_t now);           // that one waits for another to change places with
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  struct Choice { std::string part, plate, name; std::vector<std::string> fades; };   // fades: what is weaker while it is picked
  DrawView(ui::Library& lib, ui::Scene scene, std::vector<Choice> teams, const std::string& button, const std::string& name, const std::string& words, uint32_t now);
  void show(uint32_t now);

  ui::Scene scene_;
  std::vector<Choice> choices_;   // the button is the last one
  size_t focus_;
  std::optional<size_t> picked_;
};

}  // namespace pes::screens
