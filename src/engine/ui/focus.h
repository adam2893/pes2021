// How the original's menus move the focus: when a held direction counts, and which choice it leads to.
// Evidence: FINDINGS 2026-12-29 (moving through a menu), 26 steps in the running original. Not covered: lists longer than the screen (pages, scrolling), the mouse, the free direction of a stick.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "ui/scene.h"

namespace pes::ui {

enum class Direction { up, down, left, right };

struct Step { Direction direction; bool fresh; };   // fresh = pressed just now, not held

// Turns held direction buttons into steps: at once, again after more than 333 ms, then after more than 66 ms each.
class DirectionRepeat {
 public:
  using Buttons = std::array<bool, 4>;   // by Direction
  // Called once per picture. Of several held directions the first in the order of `Direction` counts.
  std::optional<Step> step(uint64_t now_ms, const Buttons& held, const Buttons& pressed);

 private:
  std::optional<uint64_t> last_;
  bool repeating_ = false;
};

// The choice that the focus goes to from `choices[from]`, or nothing if it stays. `choices` are the visible ones that can be chosen; of equally near ones
// the first counts. `goes_round`: the screen's own setting (the main menu does not, most others do): a fresh step, not a held one, then leads from
// one edge of the screen to the other.
std::optional<size_t> next_choice(std::span<const Box> choices, size_t from, Step step, bool goes_round, float screen_width = 1920, float screen_height = 1080);

// The same for the choices of the game plan's page, whose original goes from middle to middle: the nearest one within 45 degrees of the direction, one that
// lies further aside (up to 55 degrees) only if there is no other. The first `group` choices belong together, and so do the rest; the other group counts
// only when the own one has nothing. It never goes round. Evidence: FINDINGS 2026-12-31 (the game plan), 24 steps in the running original.
std::optional<size_t> next_around(std::span<const Box> choices, size_t from, Direction direction, size_t group);

// The focus in a list with more rows than places: `first` is the row on top. A list that fits its page goes round with a fresh step,
// one that scrolls stops at its ends.
struct ListFocus {
  size_t focus = 0, first = 0;

  void show(size_t places);                                // moves the page so that the focus is on it
  bool move(Step step, size_t total, size_t places);       // up and down only; whether the focus went to another row
};

}  // namespace pes::ui
