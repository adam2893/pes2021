// What a player keeps of his contacts with others from frame to frame. No padding: parts of MatchState.
#pragma once

#include <array>
#include <cstdint>

#include "match/ball_path.h"
#include "match/contact_reach.h"

namespace pes::match {

struct ContactMemory {
  int32_t other = kNoPlayer;   // whom he met last. This, the depth, the place and the way stay until he meets the next one
  int32_t frame = 0;           // the frame of the match in which he did
  int32_t pushed = 0;          // 1: in the last frame
  float depth = 0;             // how deep the bodies were in each other, metres
  Vec3 place;                  // between them
  Vec3 away;                   // from the other one, the way he is pushed; length 1
  Vec3 shift;                  // what it moved him, metres; y is kept for the rules, he stays on the ground
  Vec3 carried;                // what the pushes of successive frames have moved him together
  int32_t part = 7, other_part = 7;    // Collision::own_part and other_part
  int32_t legs = 0;            // 1: a leg of his was touched, 2: his left shin, 4: his right one
  float room = 0.25f;          // room_of
  int32_t balance = kFullBalance;
};
static_assert(sizeof(ContactMemory) == 9 * sizeof(int32_t) + 4 * sizeof(Vec3));

struct StaggerMemory {
  int32_t step = 0;            // 1 he staggers or falls, 2 he goes on in prepared steps or gets up
  int32_t by_player = 0;       // 0: the ball hit him
  int32_t place = 0;           // Blow::place
  std::array<int32_t, 2> by{kNoPlayer, kNoPlayer};  // who made him stagger the last time, and who brought him down
};
static_assert(sizeof(StaggerMemory) == 5 * sizeof(int32_t));

}  // namespace pes::match
