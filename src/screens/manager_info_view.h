// "Manager Info" of a club (layout managerInfo): who its manager is, and beside him one of his two tactics on a small pitch and in words.
// Evidence: FINDINGS 2026-12-31 (Team Information).
#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "screens/emblems.h"
#include "ui/scene.h"

namespace pes::screens {

class ManagerInfoView {
 public:
  struct Man { int position = 0; std::array<float, 2> place{}; };   // depth 0 to 48, across 0 to 105
  struct Formation { std::string name; std::array<Man, 11> men; };  // "4-3-3"
  struct Tactic {
    std::string title, fluid_words;                                 // "Offensive Tactic", "Fluid Formation: Off"
    bool fluid = false;                                             // the three formations can be turned
    std::array<Formation, 3> formations;                            // the first alone if it is not
    std::array<std::string, 7> words;                               // the instructions, as in GamePlanView
    int support_range = 0, defensive_line = 0, compactness = 0;     // 1 to 10
  };
  ManagerInfoView(ui::Library& lib, const Manager& manager, std::array<Tactic, 2> tactics);

  void turn();                                                      // to the other tactic
  void turn_formation(int by, uint32_t now);                        // nothing happens where it is not fluid
  bool fluid() const { return tactics_[page_].fluid; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show();
  void show_formation();

  std::array<Tactic, 2> tactics_;
  size_t page_ = 0, formation_ = 0;
  ui::Scene scene_;
  ui::Box pitch_;                                                   // where a man's point lies, inside its part
};

}  // namespace pes::screens
