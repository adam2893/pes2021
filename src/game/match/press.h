// Going for the ball of the other side while the button is held: whom a player presses, where he runs to meet him, how fast, and when he only keeps an eye on him.
// Source: PES2021.exe 1.01.00, the action request 0x142634948: the opponent 0x1409634B0, the place 0x140962440 with 0x140639100, 0x140638FB0 and 0x1406378F0, the way 0x140962AF0, the pace
// 0x1409636D0, how he steps 0x140962250.
// fidelity: compared with the original's functions for a player whom a user steers (press_check.py). Not ported: what only the players of a side without a user do (two more ways of closing in, 0x140697970 and
// 0x140962F50, changing the side near their goal, the plan of their team), the steps aside when the original has worked out that he can cut the ball off within 3.5 m, the slower steps of a tired
// player, a `near` above 5 m, and restarts. The decisions bring them (slice D).
#pragma once

#include <cstdint>
#include <span>

#include "match/ball_path.h"
#include "match/pitch_measures.h"
#include "match/tackle_choice.h"

namespace pes::match {

constexpr int32_t kPress = 52;   // number of the task

struct PressConstants {
  bool given = false;            // without it the player takes the plain rules and `near` is 5 m
  float near = 5.0f;             // metres: closer to where he goes he keeps his eyes on the ball
};
PressConstants decode_press_constants(std::span<const uint8_t> pes15_test);   // section pes15Test.o of constant_match.bin

// What stays while the button is held.
struct PressMemory {
  int32_t on = false;
  float side = 0;                // on which side of the opponent he comes, 1 or -1; 0: straight at the ball
  int32_t closes = false;        // false: the opponent faces him, and he does not sprint into him
  Vec3 target;                   // where he goes; kept in the frame after somebody has touched the ball
};
static_assert(sizeof(PressMemory) == 24);

struct PressBody : TackleBody {
  float action_way = 0;          // the direction his action takes him
  int32_t pace = 0;              // 0 to 4: how fast his last order sent him
};

struct PressSituation {
  const BallPath& ball;
  const PitchMeasures& pitch;
  const PressConstants& constants;
  PressBody own, other;          // other: whom he presses
  float from_ball = 0;           // metres between him and the ball, as the match keeps them
  float other_to_ball = 0;       // the way from the other one to the ball, as the match keeps it
  bool owned = false;            // the other one has the ball
  float ball_way = 0;            // degrees
  Vec3 next_play;                // NextPlay::place
  bool plays_next = false;       // the own player is to play the ball next
  Vec3 meets_ball;               // where he himself could get to it; counts while nobody has it
  bool just_touched = false;     // somebody has touched the ball in the last frame
  Vec3 looks_at;                 // what his steps keep in view
  int32_t side = 1;              // of the goal he attacks, 1 or -1
  bool sprints = false;          // the button for it is held, too
  uint8_t aggression = 40;       // ability 31
  float rate = 54.0f;
};

struct PressRun {
  Vec3 target;
  int32_t action = 2;            // 3: with his eyes on the ball
  int32_t pace = 0;              // 0 to 4, as MoveOrder::speed
  float kmh = 0;
  int32_t style = 0;             // MoveOrder::style
};
PressRun press(const PressSituation& situation, PressMemory& memory);

}  // namespace pes::match
