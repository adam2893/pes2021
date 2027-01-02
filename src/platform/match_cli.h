// The portable match engine without a window: one kick, or one player who is steered.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>

#include "practice.h"

namespace pes::platform {

// Lines of the file: a word and its values, # starts a comment. docs/me/kick-example.txt has all words. Prints one line per frame.
// Returns 0 when the kick was played.
int run_kick(const std::string& data_dir, const std::string& kick_path);

// One player on an empty pitch, steered by the buttons and sticks that a text file gives by frame (docs/me/control-example.txt has all words).
// Prints one line per frame. Returns 0 when all frames were played.
int run_control(const std::string& data_dir, const std::string& control_path);

// What such a file says.
struct Controlled {
  Vec3 place, ball{0, kBallRadius, 0};
  float facing = 0;
  bool with_ball = false;
  bool penalty = false;         // instead of the places above
  std::optional<Vec3> opponent; // as good as the player; with him there are two users
  float opponent_facing = 270.0f;
  std::optional<Vec3> keeper;   // the goalkeeper of the goal at the end x > 0; without the line nobody keeps it
  bool teams = false, user_plays = true;   // two whole teams instead of the single players; the computer may have both
  PlayerTraits traits{.runner = {.speed = 75, .acceleration = 75, .defence = 60},
                      .with_ball = {.dribbling = 75, .ball_control = 75, .tight_possession = 75, .speed = 75, .acceleration = 75, .physical = 70, .weak_foot_use = 1, .weak_foot = 1},
                      .balance = 70};
  PlayerTraits keeper_traits{.runner = {.speed = 60, .acceleration = 65, .defence = 60}, .height = 190.0f, .jump = 75, .defensive_awareness = 70, .keeping = {80, 80, 80, 80, 80, false}};
  uint32_t seed = 1;
  int32_t frames = 0;
  std::map<int32_t, Pad> pads, second_pads;  // from this frame on
  std::set<int32_t> resets;     // before these frames player and ball go back to where they began
};
Controlled parse_control(const std::string& path);
void set_up(Practice& practice, const Controlled& start);
using Pads = std::array<Pad, 2>;   // of the player's user and of the opponent's
void press(const Controlled& c, int32_t frame, Pads& pads);   // what the file says of this frame
PlayerFrame play_frame(Practice& practice, const Controlled& c, const Pads& pads, PlayerOrder* order = nullptr);

}  // namespace pes::platform
