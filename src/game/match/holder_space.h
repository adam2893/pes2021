// How much room the man with the ball and each of his team have, and whether somebody presses him.
// Source: PES2021.exe 1.01.00, 0x14069A500 (room), 0x140699960 (pressed), 0x140698D10 with 0x140699610, 0x140699710, 0x140699820 and 0x140698950 (the zones to shoot from), 0x142119390 (a chance), 0x1421197B0 (the stage);
// the names are probable.
// fidelity: exact against the original functions in a recorded match (holder_live.py), but for the order of two men at exactly the same distance.
#pragma once

#include <array>
#include <cstdint>

#include "match/action_groups.h"
#include "match/holder_mates.h"
#include "match/holder_sight.h"

namespace pes::match {

// He lies or staggers. 0x140A6E3C0
inline bool lies(const Walker& w) { return (w.action >= 15 && w.action <= 17) || w.stumbles; }
// He cannot go for the ball now. 0x140A6E450, 0x140A6E0F0, 0x140A6E3C0, 0x140A6E4B0
inline bool is_busy(const Walker& w) { return saves_or_picks_up(w.action) || (w.action >= 73 && w.action <= 76) || (w.action >= 79 && w.action <= 89) || lies(w) || w.action == 11 || w.action == 12; }

// The others around one of the team: within the three circles that belong to his place on the pitch, narrower the farther forward he is.
enum class Room : int32_t { none, little, some, plenty };
struct Surroundings {
  int32_t known = false;
  Vec3 place;                                // where he will be in a moment; the man with the ball: where he is
  Room room = Room::plenty;
  std::array<float, 3> circles{};            // metres
  std::array<int32_t, 4> frames{};           // for how many he has had that room, or less; the last one: plenty
  std::array<int32_t, 3> within{};           // how many of the others are in each circle
  struct Other {
    int32_t counts = false;                  // he is on his feet
    Vec3 place;
    float distance = 0, way = 0;
    int32_t frames = 0;                      // how far ahead `place` is
  };
  std::array<Other, kShapeMen> others{};
};
struct HolderSpace {
  int32_t me = 0;                            // 0 to 10
  std::array<std::array<PassWay::Near, kShapeMen>, 2> near{};    // of both sides, by the squares of their distances from him
  std::array<int32_t, 2> near_count{};
  std::array<Surroundings, kShapeMen> men{};
  const Surroundings& mine() const { return men[static_cast<size_t>(me)]; }
};
// `space` is that of the moment before: the frames go on.
void look_around(HolderSpace& space, const HolderSight& sight, const Holder& he, const HolderMoment& moment);

// Where the ball is as seen from the goal that he attacks. C+2508
enum class Range : int32_t { near, middle, far, out };
struct ShotZones {
  float metres = -1;                         // to the nearest point of the goal line between the posts
  float angle = 0;                           // from straight before that point
  Range aside = Range::out, away = Range::out;
  uint32_t zones = 0;                        // a bit for each of the 13 that the ball is in
  float near_metres = 18, far_metres = 24;   // the limits before the goal; better shooters have wider ones
  static constexpr float kFirstAside = 15.0f, kLastAside = 40.0f;               // degrees: the limits of `aside`
  static constexpr float kAsideNear = 16.0f, kAsideFar = 22.0f;                 // metres: those of `away` when he is not straight before the goal
  static constexpr float kInAir = 12.0f;
  bool can_shoot() const;                    // 0x140699820
  bool straight_on() const;                  // 0x140699710
  bool in_range() const;                     // 0x1406997E0
  bool near_enough() const;                  // 0x1406997A0
  bool in_air() const;                       // 0x140699750: also for a ball that is high
};
ShotZones shot_zones(const HolderSight& sight, const Holder& he, const Vec3& ball);
// The same for one of the 22 and his place in so many frames: how he would stand there with the ball. 0x14063E010, 0x14063E140, 0x14063E270
ShotZones shot_zones_of(const HolderSight& sight, int32_t player, int32_t frames = 0);
// Nothing but perhaps the goalkeeper between him and the goal, and near enough.
bool has_chance(const HolderSight& sight, const Holder& he, const HolderMoment& moment, const ShotZones& zones);
// He has to get rid of the ball. What he knows of his mates may be some frames old.
bool is_pressed(const HolderSight& sight, const Holder& he, const HolderMoment& moment, const HolderSpace& space, const Mates& mates);

// How far the attack has come. It only ever goes on while he thinks about the same ball.
enum class AttackStage : int32_t { keeps_ball, builds_up, goes_forward, near_goal, before_goal };
AttackStage attack_stage(AttackStage before, const HolderSight& sight, const Holder& he, const HolderMoment& moment, const ShotZones& zones);

}  // namespace pes::match
