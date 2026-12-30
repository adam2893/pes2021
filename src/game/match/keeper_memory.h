// What a goalkeeper whom no user moves keeps from frame to frame (keeper_play.h). Part of the match state: plain values, no padding.
#pragma once

#include <array>
#include <cstdint>

#include "match/keeper_mind.h"
#include "match/player_move.h"
#include "match/save_request.h"

namespace pes::match {

// What the referee keeps of the law about his hands (hands_law.h).
struct HandsAllowed {
  int32_t let_go = kNoPlayer;                // he has sent the ball away out of his hands, and nobody else has touched it
  int32_t handles = false;                   // he may use his hands,
  int32_t picks_up = false;                  // and the ball is in his penalty area
};

struct KeeperPlay {
  HandsAllowed hands;
  KeeperMemory mind;
  KeeperDecision decision;
  SaveWork saving;
  int32_t reaction = 0;                      // match frames before he may react
  int32_t task = static_cast<int32_t>(KeeperTask::keeps_place);   // his work, and for how many frames it has been the same
  int32_t task_frames = 0;
  int32_t thought = 0;                       // the frame in which he last thought; 0: never
  int32_t behind_line = 0;                   // KeeperSight::behind_line
  // The last order: he goes on with it in frames in which he does not think.
  int32_t action = 2;
  MoveOrder move;
};
static_assert(sizeof(KeeperMemory) == 7 * sizeof(int32_t) + sizeof(Vec3) && sizeof(KeeperDecision) == 13 * sizeof(int32_t) + sizeof(Vec3) && sizeof(SaveWork) == 5 * sizeof(int32_t) + sizeof(Vec3));
static_assert(sizeof(KeeperPlay) == sizeof(HandsAllowed) + sizeof(KeeperMemory) + sizeof(KeeperDecision) + sizeof(SaveWork) + 6 * sizeof(int32_t) + sizeof(MoveOrder));

}  // namespace pes::match
