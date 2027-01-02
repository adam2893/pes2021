// What the man with the ball knows of the pitch before he decides: who is near, how the others close their half behind them, and how much the place of each of his team is worth.
// Source: PES2021.exe 1.01.00, 0x14063C670 (who is near), 0x142138220 with 0x1421396E0 and 0x142139650 (the line of the defence), 0x142137F90 with 0x142138CF0, 0x142138FF0, 0x142139410 and
// 0x142139080 (the worth of a place); the names are probable.
// fidelity: exact against the original functions in a recorded match (holder_live.py), but for the order of two men at exactly the same distance.
#pragma once

#include <array>
#include <cstdint>

#include "match/walk_sight.h"

namespace pes::match {

struct NearMan {
  int32_t player = kNobodyInShape;
  float distance = 0, way = 0;               // from where it is asked for
  Vec3 place;
};
struct NearMen {
  int32_t count = 0;                         // the nearest first
  std::array<NearMan, kShapeMen> men;
};
NearMen near_men(const PitchView& pitch, int32_t side, const Vec3& from);

// Seen from the team that attacks. Of the others count those who have nobody behind them within 50 degrees to both sides; each of them closes the fan of 50 degrees to both sides before him.
struct DefenceLine {
  static constexpr int32_t kPoints = 71;     // a metre apart, the first 35 metres to one side of the middle
  struct Cover {
    int32_t player = kNobodyInShape;
    Vec3 behind;                             // a metre behind him
    float home = 0;                          // direction to the goal of the team that attacks
  };
  struct Gap {                               // between two of them, or one and the side line
    int32_t number = 0;
    std::array<int32_t, 2> men{kNobodyInShape, kNobodyInShape};
    float from = 0, to = 0;                  // z, the smaller one first
    Vec3 deepest;                            // z of its deepest place, x is that of the last man
    float depth = 0;                         // metres from that place to the last man's line
  };
  int32_t count = 0;                         // of points; 0: the other team has nobody but its goalkeeper
  std::array<Vec3, kPoints> points;          // how far forward the defence is open there
  int32_t covers_count = 0, gaps_count = 0;
  std::array<Cover, kShapeMen> covers;       // across the pitch
  std::array<Gap, kShapeMen + 1> gaps;
  Vec3 last;                                 // behind the last man of the others
  Vec3 deepest;                              // the point with the greatest depth, and that depth
  float depth = 0;
  float up = 0;

  float along(float z) const;                // x of the line there
};
DefenceLine defence_line(const WalkSight& sight);

// From 0 to 1, for one of the own team: how far forward he is, how far behind the line of the defence, and how free his sight of the goal is; and their mean.
struct PlaceWorth {
  float all = 0, forward = 0, behind = 0, sight = 0;
};
// Somebody who is not on the pitch keeps the worth he had `before`.
std::array<PlaceWorth, kShapeMen> places_worth(const WalkSight& sight, const DefenceLine& line, const std::array<PlaceWorth, kShapeMen>& before = {});

}  // namespace pes::match
