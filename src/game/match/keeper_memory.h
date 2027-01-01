// What a goalkeeper whom no user moves keeps from frame to frame (keeper_play.h). Part of the match state: plain values, no padding.
#pragma once

#include <array>
#include <cstdint>

#include "match/keeper_mind.h"
#include "match/keeper_place.h"
#include "match/keeper_press.h"
#include "match/keeper_ready.h"
#include "match/keeper_sends.h"
#include "match/player_move.h"
#include "match/save_request.h"
#include "match/way_plan.h"

namespace pes::match {

// What the referee keeps of the law about his hands (hands_law.h).
struct HandsAllowed {
  int32_t let_go = kNoPlayer;                // he has sent the ball away out of his hands, and nobody else has touched it
  int32_t handles = false;                   // he may use his hands,
  int32_t picks_up = false;                  // and the ball is in his penalty area
};

// An order to clear the ball that waits until he finds a movement for it.
struct KeptKick {
  int32_t waits = false, since = 0;          // the frame in which he last decided on it
  float direction = 0;
  int32_t ignores_opponents = false;         // KickOrder::ignores_opponents
  int32_t fetches = false;                   // until then he does what KeeperTask::gets_pass is
};

struct KeeperPlay {
  HandsAllowed hands;
  KeeperMemory mind;
  KeeperDecision decision;
  SaveWork saving;
  int32_t task = static_cast<int32_t>(KeeperTask::keeps_place);   // his work, and for how many frames it has been the same
  int32_t task_frames = 0;
  int32_t task_before = static_cast<int32_t>(KeeperTask::keeps_place);   // the other work before it
  int32_t worked = static_cast<int32_t>(KeeperTask::keeps_place), weighed = false;   // `task` and KeeperDecision::weighed as the last frame left them
  int32_t claims = false;                    // he goes for the ball, and his side leaves it to him: claims_ball()
  int32_t thought = 0;                       // the frame in which he last thought; 0: never
  // The last order: he goes on with it in frames in which he does not think.
  int32_t action = 2;
  MoveOrder move;
  PlaceMemory place;                         // of the work that keeps his place,
  int32_t lets_past = false;                 // of his saving run (saving_run()),
  ReadyMemory ready;                         // of getting ready for a shot,
  PenaltyGuess penalty;                      // of a penalty,
  KeeperPressMemory press;                   // and of the work that goes for the ball,
  int32_t lets_come = false;                 // which last let it come to him
  Beaten beaten;                             // SaveJudgeView::beaten_before
  KeptKick kept;
  HandsAsked sends;                          // the ball that he has in his hands,
  HandsPlan plan;                            // and what he means to do with it
  WayPlan way;                               // the way that he is on,
  Vec3 stops;                                // and stop_offset() when he last thought
  int32_t side_had = 2, side_frames = 0;     // which side the ball counts for (BallHistory::side), and for how many frames
  MatchRandom decides;                       // the random numbers of his decisions
};
static_assert(sizeof(KeeperMemory) == sizeof(SavingRun) + 6 * sizeof(int32_t) && sizeof(KeeperDecision) == 13 * sizeof(int32_t) + sizeof(Vec3) && sizeof(SaveWork) == 6 * sizeof(int32_t) + sizeof(float) + sizeof(Vec3));
static_assert(sizeof(KeeperPlay) == sizeof(PenaltyGuess) + sizeof(HandsAllowed) + sizeof(KeeperMemory) + sizeof(KeeperDecision) + sizeof(SaveWork) + 14 * sizeof(int32_t) + sizeof(KeptKick) + sizeof(HandsAsked) + sizeof(HandsPlan) + sizeof(MoveOrder) + sizeof(PlaceMemory) + sizeof(ReadyMemory) + sizeof(KeeperPressMemory) + sizeof(WayPlan) + sizeof(Vec3) + sizeof(MatchRandom));

}  // namespace pes::match
