// The test view of a match (docs/md1-plan.md, part 6): both elevens of a setup stand where their places lie, and one of the user's is steered with a ball. It
// shows what the match engine can do by now and decides nothing: the others stand still and take no part (placeholders PH-2, PH-3).
#pragma once
#include <array>
#include <functional>
#include <string>
#include <vector>

#include "match/match_interface.h"
#include "practice.h"

namespace pes::platform {

struct ViewedPlayer {
  uint32_t player = 0;       // SetupPlayer::player
  uint8_t position = 0;      // of his place in the formation: 0 GK to 12 CF
  std::string name;
  PlayerTraits traits;
  Vec3 place;
  float facing = 0;
};
struct ViewedMatch {
  std::array<std::string, 2> teams;                  // home, away
  std::array<std::vector<ViewedPlayer>, 2> sides;    // the starters by place; a place without a player is left out
  size_t user = 0;                                   // his side; it plays towards +x
  const std::vector<ViewedPlayer>& eleven() const { return sides[user]; }
  size_t first() const;                              // the user begins with his foremost player
};
// Throws std::runtime_error when the user's side has nobody yet.
ViewedMatch viewed_match(const Setup& setup, const std::function<std::string(const SetupSide&)>& team_name, const std::function<std::string(const SetupPlayer&)>& player_name);

// He is the one who is steered now: at his place, the ball half a metre ahead of him.
void take_over(Practice& practice, const ViewedPlayer& player);

// The report of a match that was left: the elevens, no goals, not finished. A career refuses it (report_fault).
Report left_match(const Setup& setup, double seconds);

// For checks without a window: each of the user's eleven sprints for so many frames without a ball. Metres per player.
std::vector<float> sprint_of_each(Practice& practice, const ViewedMatch& match, int frames);

}  // namespace pes::platform
