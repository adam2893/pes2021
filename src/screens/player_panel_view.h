// The panel about one player beside the original's lists of players: its pages, each a layout of its own, the buttons at its head turning them.
// Evidence: FINDINGS 2026-12-29 (the squad list).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "ui/library.h"
#include "ui/scene.h"

namespace pes::screens {

// Who he is (layout playerListInfoBasicB).
struct PlayerFacts {
  using Graph = std::array<double, 6>;                         // shooting, passing, strength, defending, speed, dribbling, each 0 to 1
  enum class Foot : uint8_t { right, left, both };
  std::string name, rating;
  int position = 0;                                            // see position_icon
  Foot foot = Foot::right;
  Graph graph{};
  std::optional<Graph> other;                                  // of the player he is compared with
  std::array<int, 13> pitch{};                                 // by position: 0 cannot play there, 1, 2
  std::string nationality, league, team, playing_style, age;
  struct Inspire { std::string what; int stars = 0; };
  std::array<Inspire, 3> inspires;
};

// Up to 17 rows of one page (layout playerListInfoAbility).
struct PlayerRows {
  static constexpr size_t kMost = 17;
  struct Row {
    enum class Kind : uint8_t { header, item, value, ability, trained };   // trained: an ability with the bar of its progress
    Kind kind = Kind::item;
    std::string name, value;
    int good = 0;                                              // of an ability: the colour behind its value, 0 to 3
    std::optional<double> progress;                            // of a trained one to its next point, 0 to 1; none: no bar
    struct Other { std::string value; int good = 0; int more = 0; };   // the compared player's; more: whether his own is higher (1) or lower (-1)
    std::optional<Other> other = {};
  };
  std::vector<Row> rows;
};

// His role in the club (layout playerListInfoRole).
struct PlayerRole {
  std::string role;
  struct Scale { std::string left, right; double at = 0.5; };  // 0: wholly the left word, 1: the right one
  std::array<Scale, 4> personality;
  double impact = 0, impact_joined = 0;                        // 0 to 1; what he had when he came is drawn over what he has
};

// How well he plays each position (layout playerListInfoAptitude).
struct PlayerPositions {
  struct Mastery { std::string rank; ui::Colour colour; double part = 0; };
  std::array<Mastery, 13> positions;
};

// A page whose values this program does not have yet: its frame and title alone.
struct PlayerPageMissing { bool sheet = false; };              // sheet: the frame of the development sheet, or else of rows

using PlayerPage = std::variant<PlayerFacts, PlayerRows, PlayerRole, PlayerPositions, PlayerPageMissing>;

// `corner`: where the panel begins. page: from 1. The shared packages (cmn...) must be open.
ui::Scene player_panel(ui::Library& lib, const PlayerPage& content, std::string title, size_t page, size_t pages, const ui::Box& corner);

}  // namespace pes::screens
