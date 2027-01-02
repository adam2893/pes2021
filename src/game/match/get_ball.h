// A man goes and gets the ball: a pass that is meant for him, or one that nobody has. He settles on a place of its way, runs there by the way and at the pace that bring him to it in time, slows down for it,
// stops and turns to it, or goes at an opponent who is there first.
// Source: PES2021.exe 1.01.00, the behaviour "get the ball" (work 5, method table 0x1426301E0): its frame 0x14094E0E0 and its state (0x140945110, 0x14094DAD0, 0x1409452B0, 0x140945EC0, 0x140948FD0,
// 0x140946D70, 0x140946FB0, 0x140947800, 0x140947A00, 0x14094C850, 0x14094BD20), with four of its seven routes: the run (table 0x1426339D8), the stop (0x14262FF60), the step to the side
// (0x14262FEE0) and the opponent (0x142630160). Of the others, the one round the ball never begins, the one to the next play is only ever reset, and the throw-in comes with the restarts.
// shortcut: for a man whom no user steers, and in play that runs; a user's men take the same rules with the messages of his pad on top (slice D, later), a throw-in has its own route (slice E).
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "match/ball_ahead.h"
#include "match/get_ball_memory.h"
#include "match/holder_mind.h"
#include "match/match_board.h"
#include "match/reach_time.h"
#include "match/way_plan.h"

namespace pes::match {

inline constexpr int32_t kGetTheBall = 5;    // number of the work

// What he asks of his own movement.
class GetBallQuestions {
 public:
  virtual ~GetBallQuestions() = default;
  virtual std::optional<ReachTime> to(const ReachQuestion& question) = 0;                     // reach_time.h
  virtual std::optional<Vec3> ahead(int32_t action, const AheadQuestion& question) = 0;       // ball_ahead.h
};

struct GetBallSight {
  const MatchBoard& board;
  int32_t player = 0;
  int32_t up = 1;                            // the way his side plays, 1 or -1
  bool side_has_ball = false;                // TeamData +597
  struct Man {
    bool plays = true;
    int32_t work_before = 0;                 // PlayerData +1492
    bool contests = false;                   // he goes for the ball and for an opponent at it (+5204)
    GetBallKind kind = GetBallKind::none;    // +5207
  };
  std::array<Man, 22> men;
  // Of the other side.
  int32_t first_other = kNoPlayer;           // the first at the ball (TeamData +120)
  int32_t sent_other = kNoPlayer;            // who is sent to it (0x140A62960)
  int32_t other_keeper = kNoPlayer;
  struct Touch {
    int32_t kind = 0, side = 2, frame = 0;   // the last one
    int32_t receiver = kNoPlayer;            // whom the last kick was for (0x140A3E900)
  } touch;
  int32_t since = 0;                         // BallPlanView::since
  float ball_way = 0;                        // degrees (ball +10564)
  std::array<float, 22> sends_to{};          // CloserSight::Player::sends_to
  // His own.
  const Runner* runner = nullptr;
  Vec3 at_run;                               // BallPlan::at_run
  int32_t at_run_in = 0;                     // BallPlan::run_frames
  int32_t next_action = 0;                   // what he does next with the ball (ActB +20), 0: nothing yet
  float next_way = 0;                        // and the way of it
  int32_t next_kick = 7;                     // the kick that he goes for, 7 (a trap) without one (0x140934AB0)
  int32_t kick_work = 0;                     // the work that it is for (ActB +32)
  float kick_way = 0;                        // where he means to send the ball (ActB +56)
  bool ordered = false;                      // HolderOrder::valid
  Vec3 ordered_to;                           // HolderOrder::to
  bool hurries = false;                      // he has an order, or has been sent at a sprint (0x140934220)
  float body_facing = 0;                     // PlayerMovement::facing
  float runs_to = 0;                         // PlayerMovement::way
  Vec3 mean_step;                            // of his last five frames (0x140A6C780)
  float body_size = 1;                       // ActionState +88
  Vec3 stops;                                // stop_offset (ActB +4796 and +4804)
  WayPlan way;                               // that he is on
  bool ball_out = false;                     // area bit 2 of the ball (+10136)
  bool ball_collided = false;                // BallReport::collided, 0x140A57930
};

struct GetBallOrder {
  Vec3 target, looks_at, second;
  int32_t pace = 3, action = 2;
  float speed = 16;                          // km/h; negative: as `pace` says
  bool early = true;                         // MoveOrder::early_turn
  int32_t style = 8;                         // MoveOrder::style
  float wanted = -1;                         // the way he wants to go with the ball
};
GetBallOrder get_ball(const GetBallSight& sight, GetBallMemory& memory, GetBallQuestions& ask);

}  // namespace pes::match
