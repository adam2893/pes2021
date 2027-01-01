// What all the units ask with which the man with the ball looks for something to do (holder_answer.h): of one of the 22, or of a part of the pitch. Only for their sources.
// Source: PES2021.exe 1.01.00; the addresses are at the questions.
#pragma once

#include <cmath>

#include "match/attack_image.h"

namespace pes::match {

struct SightEyes {
  static float off(float a, float b) { return std::fabs(math::turn(a, b)); }
  const HolderSight& s;
  const Holder& he;
  const WalkSight& around = *s.around;
  const ShapeSight& team = s.team();
  const PitchMeasures& pitch = team.pitch;
  const float rate = team.rate;
  const int32_t whole_rate = static_cast<int32_t>(rate);
  const int32_t others = 1 - he.side;

  // The 22.
  const PitchPlayer& body(int32_t player) const { return around.on_pitch(player); }
  Vec3 soon(int32_t player, int32_t frames) const { return plus(body(player).position, static_cast<float>(frames), body(player).velocity); }
  Vec3 expected(int32_t player, int32_t frames) const { return plus(body(player).position, static_cast<float>(frames), around.expected(player)); }
  float along(const Vec3& p) const { return he.up * p.x; }
  float bearing(int32_t from, int32_t other) const { return around.pitch->bearing[static_cast<size_t>(from)][static_cast<size_t>(other)]; }
  const Neighbour& nearest(int32_t player, int32_t side) const { return around.pitch->near[static_cast<size_t>(player)][static_cast<size_t>(side)][0]; }
  float from_own_goal(int32_t player) const { return around.kept->goal_squared(player, -he.up); }   // squared
  float from_goal(int32_t player) const { return around.kept->goal_squared(player, he.up); }
  float to_goal(int32_t player) const { return around.kept->to_goal(player, he.up); }
  // How many of the others will be around himself on one side. Who of the others keeps the goal is asked of the own team's roles, which makes no difference as long as both have him first. 0x140A4E720
  int32_t others_before_him(float way, float width, float metres, int32_t frames, bool keeper) const {
    const Vec3 here = soon(he.player, frames);
    int32_t count = 0;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      if (!keeper && around.shape().plan_roles[static_cast<size_t>(n)] == Role::none) continue;
      const Vec3 there = soon(others * kShapeMen + n, frames);
      const float squared = level_squared(here, there);
      count += 0.0f < squared && squared < metres * metres && off(way, direction(here, there)) <= width / 2.0f;
    }
    return count;
  }
  // How many of the others will be so near to there. Also those who are not on the pitch any more, a fault of the original. 0x140A4E250, 0x140A4F720
  int32_t others_within(const Vec3& place, float metres, int32_t frames) const { return side_within(others, place, metres, frames); }
  int32_t side_within(int32_t side, const Vec3& place, float metres, int32_t frames) const {
    int32_t count = 0;
    for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) count += level_squared(place, expected(player, frames)) < metres * metres;
    return count;
  }
  // The one of a side who is nearest to a place now. 0x140A4EE40
  int32_t nearest_to(const Vec3& place, int32_t side) const {
    int32_t best = side * kShapeMen;
    float least = 1e9f;
    for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) {
      const float metres = body(player).takes_part ? level(body(player).position, place) : 10000.0f;
      if (least > metres) least = metres, best = player;
    }
    return best;
  }
  MenInFan men(int32_t side, const Fan& fan, int32_t frames) const { return men_in_fan(s, side, fan, false, static_cast<float>(frames)); }
  bool nobody(const Fan& fan, int32_t frames) const { return men(others, fan, frames).count == 0; }
};

struct HolderEyes : SightEyes {
  HolderEyes(const HolderView& view) : SightEyes{view.sight, view.he}, v(view) {}
  const HolderView& v;
  const HolderMoment& m = v.moment;
};

}  // namespace pes::match
