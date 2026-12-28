// The portable match engine without a window: one kick, or one player who is steered.
#pragma once
#include <cstdint>
#include <map>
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
  PlayerTraits traits{.runner = {.speed = 75, .acceleration = 75, .defence = 60},
                      .with_ball = {.dribbling = 75, .ball_control = 75, .tight_possession = 75, .speed = 75, .acceleration = 75, .physical = 70, .weak_foot_use = 1, .weak_foot = 1},
                      .balance = 70};
  uint32_t seed = 1;
  int32_t frames = 0;
  std::map<int32_t, Pad> pads;  // from this frame on
  std::set<int32_t> resets;     // before these frames player and ball go back to where they began
};
Controlled parse_control(const std::string& path);
void set_up(Practice& practice, const Controlled& start);

}  // namespace pes::platform
