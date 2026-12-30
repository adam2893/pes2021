// "Scouting" of a career: the list of the three scouts' orders with, beside it, who the focused one has found (layout scoutSettingList), and the page where
// an order is given, with the map of its area (layout scoutSetting).
// Evidence: FINDINGS 2026-12-30 (scouting and listed players).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

// A position, a part of the team, or a text where neither is asked for.
enum class TeamPart : uint8_t { goal, defence, midfield, attack };
using ScoutedPosition = std::variant<std::string, TeamPart, int>;   // int: see position_icon

class ScoutListView {
 public:
  static constexpr size_t kOrders = 3, kFound = 15;
  struct Found { std::string name; int position = 0; std::string rating; };
  struct Order {
    bool active = false, news = false;
    ScoutedPosition position;
    std::string area, focus, budget;
    std::vector<Found> found;
    std::string message;                           // instead of the players
  };
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  ScoutListView(ui::Library& lib, uint32_t now);

  void orders(std::array<Order, kOrders> orders, uint32_t now);
  bool move(ui::Step step, uint32_t now);          // whether another order has the focus
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  std::array<Order, kOrders> orders_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

class ScoutOrderView {
 public:
  enum Row : size_t { on, position, special, area, focus, budget, kRows };
  struct Choices {
    std::vector<ScoutedPosition> of;
    size_t at = 0;
    bool open = true;                              // whether the row can be reached and changed
  };
  using Content = std::array<Choices, kRows>;
  struct Map { std::string picture; std::vector<uint32_t> competitions; };   // the area's name among the page's pictures; emblems, at most two are shown

  ScoutOrderView(ui::Library& lib, Content content, Map map, uint32_t now);

  const Content& content() const { return c_; }
  // Up and down to another row, left and right to another choice of it. The row whose choice changed; what follows from that is the caller's (set).
  std::optional<Row> move(ui::Step step, uint32_t now);
  void set(Content content, Map map, uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  Content c_;
  Map map_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
