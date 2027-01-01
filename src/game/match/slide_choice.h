// Which sliding tackle a player makes: the kinds that fit how he comes to the ball and to the opponent, and of their movements the first that brings him there.
// Source: PES2021.exe 1.01.00, 0x140788DA0 (the search) with 0x140785BF0 (one try), 0x1407882A0 and 0x140788150 (its movement), 0x140787600 (row), 0x140787200 (column),
// 0x140787940 (which side), 0x140786E50 and 0x140787080 (turn), 0x1407876C0 (runs or not). The limits come from the section sliding.o of the game's constant_player.bin.
// fidelity: exact against the original function run in the emulation oracle, with made-up situations.
#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/pitch_math.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

struct SlideConstants {
  float change = 0;     // of his speed that may be hidden in the steps, km/h
  float turn = 0;       // degrees his body may turn in every frame until the touch
  float runs_from = 0;  // km/h ahead from which the movements out of a run are taken
};
SlideConstants decode_slide_constants(std::span<const uint8_t> section);

struct SlideBody {
  Vec3 place, step;     // step: metres in the last frame
  float facing = 0, way = 0;   // as MoveNeighbour
};

struct SlideSituation {
  const anim::AnimationData& animation;
  const SlideConstants& constants;
  SlideBody own, other;            // other: the opponent at the ball
  int32_t who = 255, owner = 255;  // number of that opponent; owner of the ball
  int32_t action = 11;             // that he is in while he chooses: 11, 12 once the slide has begun; another one when it is only considered
  bool keeps_ball = false;         // he is to come out of it with the ball (action 12)
  Vec3 aim;                        // where he wants to meet the ball
  Vec3 target;                     // the next point of his way
  Vec3 ball, ball_velocity, ball_velocity_before;  // now, metres in a second; and in the frame before
  float ball_way = 0;              // direction of its flight
  float from_ball = 0;             // KeptDistances::from_ball, his own
  int32_t other_action = 2;
  float other_goal_way = 0;        // MoveNeighbour::action_way
  bool left_footed = false;
  uint8_t ball_winning = 40;       // ability 30 (name probable)
  float body = 1.0f, rate = 54.0f;
};

struct Slide {
  int32_t row = 3045, column = 18;  // of the clip table; without a clip until a movement was tried
  int32_t clip = 0;
  bool mirrored = false;
  int32_t frames = 0;               // of the match until the touch
  float play_speed = 1.0f;
  float turn = 0, turn_limit = 0;   // of his body on the way
  bool keeps_ball = false;          // comes out of it with the ball
  Vec3 aim;
  Vec3 place, change;               // as ReachResult
  int32_t reason = 0;               // 0: he gets there; as ReachResult::reason
};

// Without a movement that brings him there `reason` is not 0 and the slide is the one that comes closest.
Slide choose_slide(const SlideSituation& situation);

}  // namespace pes::match
