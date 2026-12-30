// Whether a player throws himself into the way of a kick, where he means to meet the ball, and the movement he does it with. Nobody asks him to: every defender near a kick does it, also
// one that a user steers.
// Source: PES2021.exe 1.01.00, 0x140A08EA0 with 0x140A0B350 (whether), 0x140A4D970 (whose kick), 0x140A0A0A0 (where), 0x140A0B190 with 0x140729880 (whether he gets there), 0x14072BAE0 (what he
// sees), 0x140728420 (the row of the clip table), 0x14072B020 (the clip), 0x1407289D0, 0x140728DB0, 0x140728F70, 0x1407293F0, 0x1407282D0, 0x1407292C0.
// fidelity: compared with the original's functions (block_check.py). Not ported: the one player with a movement of his own (row 297), a setting of the user that forbids diving, the level of a
// team below which it does not block (all three do not occur in the recordings).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/kept_distances.h"
#include "match/match_random.h"
#include "match/pitch_math.h"
#include "match/pitch_measures.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

constexpr int32_t kBlock = 14;       // number of the action

struct BlockConstants {
  bool on = false;
  float wait = 0, wait_fast = 0;     // seconds since the last touch before he goes for a ball that is nobody's; the second one for a hard one
  // A team whose user has no full help with his passes blocks only from close by, unless the player presses.
  struct Close {
    bool on = false, by_goal_only = false;
    float distance = 0, distance_shot = 0;                                                // metres
    bool crosses = false, long_passes = false, shots = false, passes = false, passes_to_come = false;   // the kicks it counts for
  } close;
};
BlockConstants decode_block_constants(std::span<const uint8_t> section);  // block.o of constant_player.bin

// Any of the 22 as the match published him.
struct BlockPlayer {
  int32_t action = 2, frame = 0, touch = 0;  // touch: frame of the touch his action is about; 0: none
  int32_t began = 0;                         // match frame in which that action began
  int32_t ball_use = 13;                     // as MoveNeighbour
  bool feints = false;                       // a kick
  bool let_go = false;                       // the kick was broken off
  float facing = 0, kick_way = 0;            // kick_way: where his kick sends the ball
  Vec3 place, expected;                      // expected: the step others count on
};

struct BlockSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  const BlockConstants& constants;
  const PitchMeasures& pitch;
  std::span<const BlockPlayer> players;      // all 22, 0 to 10 of the one team
  const KeptDistances& kept;
  int32_t player = 0;
  std::array<int32_t, 3> opponents = {255, 255, 255};   // of his, nearest to the ball first
  int32_t owner = 255;                       // of the ball
  int32_t goalkeeper = 255;                  // of his team
  // The own player:
  Vec3 step, recent_step;                    // of the last frame, and the mean of the last twenty
  std::optional<Vec3> target;                // where he is going
  int32_t gait = 0, work = 0;
  bool steered = false;                      // by a user
  uint8_t reaction = 40;                     // ability 21
  float height = 180.0f;                     // cm
  float body() const { return height / 180.0f; }
  // The match:
  float side = 1;                            // of the goal his team attacks, 1 or -1
  bool own_ball = false;                     // his team counts as having the ball
  bool close_only = false;                   // a user without full help steers one of his team
  bool awaited = false;                      // an opponent is about to touch the ball that is nobody's
  int32_t phase = 1, frame = 0;
  int32_t touch_kind = 0, touch_team = 2, touch_frame = 0;   // the last touch of the ball
  int32_t run_frames = 0;                    // since somebody owns the ball, or since the last touch
  float rate = 54.0f;
};

struct Block {
  Vec3 aim;                                  // where he means to meet the ball
  bool loose = false;                        // it has been kicked already
};
// Takes a number at random for some of the movements he tries.
std::optional<Block> choose_block(const BlockSituation& situation, MatchRandom& random);

struct BlockMove {
  int32_t row = 0, column = 9, clip = -1;    // of the clip table
  bool mirrored = false;
  float turn = 0;                            // of his body until the touch, degrees
  int32_t touch = 0, cut = 0;                // frame of the touch in the clip; frames left out at the start
  int32_t pace = 0;                          // 0 from a stand, 1 out of a run, 2 across his way, 3 with a dive
  bool dives() const { return row == 298 || row == 299; }
};
// The movement he begins with now; takes a number at random for some.
BlockMove block_move(const BlockSituation& situation, const Block& block, MatchRandom& random);

// How far his speed may be bent for it, as BallReach has them.
struct BlockLimits { float faster = 4, backwards = 4, slower = 6, to_left = 4, to_right = 4, sideways_slower = 7; };
BlockLimits block_limits(int32_t row, float kmh_ahead, float kmh_aside);

}  // namespace pes::match
