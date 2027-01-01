// What the man with the ball can do with it, and what one of the ways to decide it answers. The original has 25 of them ("units"): each looks at one kind of thing, and a choice between
// their answers follows. Source: PES2021.exe 1.01.00, 0x14211ECF0 (a unit's answer, 28 bytes) and 0x14210E790 (what becomes of it); the names of the units are those of the original's
// classes (BallPlayerUnitShoot ...), the others are probable.
#pragma once

#include <cstdint>

#include "match/ball_path.h"
#include "match/team_shape.h"

namespace pes::match {

// The original's numbers.
enum class HolderUnit : int32_t {
  shoot, clear, pass_before_goal, pass_behind, pass_forward, pass_to_side, pass_safely, cross, early_cross, pass_long, pass_one_two, pass_high_ball, pass_special, pass_to_target,
  pass_on_request, pass_at_random, dribble, feint, keeper_clears, keeper_dribbles, keeper_passes, keeper_passes_long, keeper_directs, one_pattern, set_play, none
};

enum class PassHow : int32_t { short_pass, long_pass, cross, through };
enum class ShotHow : int32_t { none, straight, over_keeper, curled, knuckled, from_air };   // the last two names are guesses

struct HolderAnswer {
  enum class Does : int32_t { nothing = 0, shot = 1, pass = 2, dribble = 3, feint = 4, clear = 5, picks_up = 6 };   // the last one: a goalkeeper, with his hands
  static constexpr int32_t kNoFeint = 44;
  Does does = Does::nothing;
  int32_t how = 0;                           // PassHow, DribbleHow, ShotHow, or the number of the feint
  float way = 0;                             // of a dribble, a feint or a clearance: degrees; may be a turn and a half outside 0 to 360
  int32_t side = 0;                          // of the feint, 1 or -1
  int32_t goes_on = false;                   // of a dribble, +17; what it changes is open
  int32_t by_image = false;                  // +18: his picture of the attack wants him past somebody
  // Of a pass.
  int32_t whom = kNobodyInShape;
  bool gives_and_goes = false;               // +16: he runs on and wants the ball back
  bool outjumps = false;                     // +17: who gets it is much taller than the man who follows him
  bool ahead = false;                        // +18: into the space before him
  bool over_them = false;                    // +20: a long ball because the way is not free (a guess)
  Vec3 at;                                   // of a shot: where the ball is to go
};

}  // namespace pes::match
