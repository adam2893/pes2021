// Whether the man who goes at the one with the ball presses him or stays before him and delays him.
// Source: PES2021.exe 1.01.00, 0x1406295A0 (the choice), 0x140A51D50 (nobody is before him), 0x14062AF10 (another one presses already). The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (first_defender_live.py).
// shortcut: only while the match runs, and without the special scenes (registry +944) and staged restarts; they belong to slice E.
#pragma once

#include <array>
#include <cstdint>

#include "match/mark_place.h"

namespace pes::match {

// Everything of both teams is as it was published in the frame before.
struct DefenderSight {
  const MarkSight* marks = nullptr;          // `task` in it is not asked for
  const MarkMemory* memory = nullptr;
  const MarkerMemories* markers = nullptr;
  struct Man {
    Vec3 meets_ball;                         // BallPlan::at, ::with_opponent and ::soon
    bool with_opponent = false;
    int32_t soon = 0;
    int32_t work_frames = 0;                 // his work has been the same for so many frames (+1720)
    float to_ball = 0;                       // the frames that he needs to the ball (kept +149568)
    bool waits = false;                      // a user steers him and waits with it (registry +384, +13)
  };
  std::array<Man, kPlayersOnPitch> men;
  std::array<int32_t, 4> round_ball{kNobodyInShape, kNobodyInShape, kNobodyInShape, kNobodyInShape};   // +42312: who closes the sides round the ball (0x140536FC0)
  int32_t level = 0;                         // MarkerSight::level
  bool user_waits = false;                   // a user plays this side with at most this much help: 1 (0x140A55D40)
  bool outnumbered = false;                  // kept +150632: fewer of them than of the others are before the own goal (0x14045C230)
  int32_t ball_lies = 0;                     // kept +154060: for how many frames the ball has not moved
  int32_t gets_ball = kNobodyInShape;        // NextPlay::player
  int32_t touch_restart = 0;                 // +28 of the last touch: of which restart it was
  int32_t half = 1, minute = 0;              // of the match (+4456; 0x140A74DB0)
  bool goes_in = false;                      // +46870 (open)
  float ball_height = 0;                     // metres
  Vec3 ball_in_tenth;
};

// Task::to_ball: Task::presses or Task::delays (or what he does next, if that is one of the two). 0x1406295A0
int32_t press_or_delay(const DefenderSight& sight, int man);
// Who is asked to press leaves it to another one and only delays. 0x14062AF10
bool leaves_it_to_another(const DefenderSight& sight, int man);
// Who has the ball, or while nobody has it the first of the other team at it, could go for the goal: nobody of this team goes at him or stands before him. The original does not ask whether it is a team
// mate who has it. `ball_in_tenth`: where the ball is in a tenth of a second; only asked for while nobody has it. 0x140A51D50
bool has_open_way(const WalkSight& sight, const Vec3& ball_in_tenth);

}  // namespace pes::match
