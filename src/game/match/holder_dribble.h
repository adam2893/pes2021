// What the man with the ball does if nothing better comes to his mind: he runs with it, tries to get past somebody, or lets a long pass run. Which way he goes he finds by himself: of 72 directions the one
// with the fewest of the others on it, and as near as he can to where his attack leads him.
// Source: PES2021.exe 1.01.00, 0x14212FE70 with 0x14212DC80 (who is ahead), 0x14212EC20 and 0x14212E490 (the direction), 0x14212F1C0 and 0x14212E970 (how fast), 0x142130EE0 (past somebody),
// 0x142131810 (lets it run); 0x14063D3C0 and 0x14063DA00 (where a touch leads). The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (holder_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/attack_image.h"
#include "match/holder_ground.h"
#include "match/holder_sight.h"

namespace pes::match {

// How a dribble goes on, the original's numbers. Those below 2 come from others than this unit.
enum class DribbleHow : int32_t { stops_front = 0, stops_to_goal = 1, stands = 2, turns = 3, runs = 4, sprints = 5, knocks_on = 6 };
struct HolderAnswer {
  enum class Does : int32_t { nothing = 0, dribble = 3, feint = 4 };
  static constexpr int32_t kNoFeint = 44;
  Does does = Does::nothing;
  int32_t how = 0;                           // DribbleHow, or the number of the feint
  float way = 0;                             // degrees; may be a turn and a half outside 0 to 360
  int32_t side = 0;                          // of the feint, 1 or -1
  int32_t goes_on = false;                   // +17; what it changes is open
  int32_t by_image = false;                  // +18: his picture of the attack wants him past somebody
};

// Where a touch in a run leads to, by the speeds before and after it and by the turn. Measured from the original's animations, probably; the numbers come from the game's constant files.
struct DribbleTouches {
  static constexpr int32_t kPaces = 5, kAfter = 4, kWays = 72;
  struct Touch {
    float metres = 0, kmh = 0, turn = 0, run = 0;   // the ball's way to the touch; the speed it is measured for; how far he has turned then, and his way to the next one
  };
  std::array<std::array<Touch, kWays>, kPaces * kAfter> touches{};
  // `before`, `after`: kinds of speed, as the record of a touch has them (+56). `turn`: degrees to the new direction.
  const Touch& at(int32_t before, int32_t after, float turn) const;
};
DribbleTouches decode_dribble_touches(std::span<const uint8_t> section);   // constant_player, ballplayer.o

// What is left of the frames before.
struct DribbleMemory {
  float wanted = -1;                         // the direction he would like, and
  int32_t rounds = false;                    // he goes round somebody, until an event of kind 7 is in the log
  float best = -1;                           // the direction he takes
  int32_t played = 0, frame = 0;             // what he did and when it was, when he decided last
  int32_t attacks = false;                   // he tries to get past somebody
  float after_trick = -1;                    // where he goes after the trick
  int32_t feinted = 0, tricked = 0;          // frames in which no other one comes
  HolderAnswer answer;
};
// At a restart nobody dribbles. `near`: the others around him.
HolderAnswer dribble(DribbleMemory& memory, const HolderView& view, const AttackImage& image, const NearMen& near, const DribbleTouches& touches);

}  // namespace pes::match
