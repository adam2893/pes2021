// The page after a match outside a career: the score, the players' ratings and where to go next (layout pauseMenu). Evidence: FINDINGS 2027-01-02 (matches
// outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class FullTimeView {
 public:
  static constexpr size_t kPlayers = 11;    // of a side that the page shows at once
  struct Player { int shirt = 0; std::string name; int rating = 0; bool best = false; };   // rating: times 10; best: of the match
  struct Side { uint32_t team = 0; std::string name; int goals = 0; std::vector<Player> players; };
  struct Content { std::array<Side, 2> sides; int minutes = 90; std::optional<std::array<int, 2>> penalties; };
  struct Button { std::string name, icon; };   // icon: of matchMenuIcon_tex

  FullTimeView(ui::Library& lib, const Content& c, const std::vector<Button>& buttons, size_t focus, uint32_t now);   // three or five buttons and no other number
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, bool covered) const;

 private:
  void show(uint32_t now);

  ui::Scene info_, list_, choices_;
  size_t buttons_, focus_;
};

}  // namespace pes::screens
