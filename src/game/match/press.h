// Going for the ball of the other side: where a player runs to meet the opponent, how fast, and when he only keeps an eye on him.
// Source: PES2021.exe 1.01.00, the behaviour "press" (work 52, method table 0x142634948): the opponent 0x1409634B0, the place 0x140962440 with 0x140639100, 0x140638FB0 and 0x1406378F0, the way
// 0x140962AF0, the pace 0x1409636D0, where he looks 0x1409621D0, how he steps 0x140962250.
// fidelity: exact against the original's functions, for a player whom a user steers (press_check.py) and for one whom nobody steers (press_live.py). Not ported: for the first the steps aside near the ball,
// a tired player and a `near` above 5 m; for both the orders at restarts.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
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
  float to_goal = 0;             // the way from the ball to the goal he attacks, as the match keeps it
  std::optional<Vec3> bends_to;  // the next point of the way he is on, if that was laid with a bend,
  Vec3 way_end;                  // and its end
  float to_ball = 0;             // from himself to the ball, as the match keeps it
  bool with_opponent = false;    // BallPlan::with_opponent
  int32_t side = 1;              // of the goal he attacks, 1 or -1
  bool steered = true;           // by a user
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

// The same for a man whom no user steers. He minds who else goes at the ball and whom his team looks after, and may come by a bend.
struct TeamPressMemory {
  PressMemory press;
  int32_t runs_along = false;    // beside the opponent, to the same place: not faster than he
};
static_assert(sizeof(TeamPressMemory) == 28);

struct PressOrder {
  PressRun run;
  int32_t corners = 0;           // WayWish::corners
  std::array<Vec3, 3> corner;
  bool bends = false;            // CloserSight::Player::bends
  Vec3 looks_at;
};
struct CloserSight;
PressOrder press(const CloserSight& sight, int man, TeamPressMemory& memory);

}  // namespace pes::match
