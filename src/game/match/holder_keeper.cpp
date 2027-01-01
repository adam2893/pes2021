#include "match/holder_keeper.h"

#include <array>
#include <cmath>
#include <utility>

#include "match/game_sort.h"
#include "match/holder_dribble.h"
#include "match/holder_eyes.h"

namespace pes::match {
namespace {
using Does = HolderAnswer::Does;
constexpr int32_t kOffersHimself = 8;        // a playing style (a guess, as in holder_passes.cpp)

bool same_side(float a, float b) { return (a < 0.0f) == (b < 0.0f); }

struct Keeper : HolderEyes {
  const Vec3& place(int32_t player) const { return body(player).position; }
  bool may_get_it(int32_t player) const { return player != he.player && v.mates.is[static_cast<size_t>(player % kShapeMen)] == MateIs::free; }
  template <typename Each> void for_mates(const Each& each) const {
    for (int32_t player = he.side * kShapeMen; player < (he.side + 1) * kShapeMen; ++player)
      if (may_get_it(player) && !each(player)) return;
  }

  // The original also clears in a mode with a time limit when he is alone on the pitch (registry +1024, 0x140A3BFC0): not needed in a match.
  HolderAnswer clears() const {
    const int32_t other = nearest_to(m.ball, others);
    const float squared = level_squared(m.ball, place(other)), limit = level_squared(m.ball, m.own_goal) < 400.0f ? 12.0f : 15.0f;
    if (squared < limit * limit) return {.does = Does::clear, .way = s.clears_to};
    // Somebody who is sent elsewhere than to the ball leaves him the time to take it with his hands.
    const bool leaves = level_squared(around.walker(other).way_end, place(other)) > 1.0f && off(around.moves_to(other), around.kept->to_ball(other)) > 10.0f;
    return m.has_ball && s.may_pick_up && squared < 400.0f && leaves ? HolderAnswer{.does = Does::picks_up} : HolderAnswer{};
  }

  // Out of his area, where there is room.
  HolderAnswer dribbles() const {
    if (along(place(he.player)) > 10.0f - pitch.penalty_area_x || from_own_goal(he.player) > 900.0f) return {};
    std::array<std::pair<float, float>, 32> ways;   // and how far he has to turn from his team's attack
    for (size_t n = 0; n < ways.size(); ++n) {
      const float way = math::wrapped_degrees(static_cast<float>(n) * 11.25f + he.attack);
      ways[n] = {way, off(he.attack, way)};
    }
    game_sort(ways.data(), static_cast<int32_t>(ways.size()), [](const auto& a, const auto& b) { return a.second > b.second; });
    for (const auto& [way, turned] : ways) {
      if (turned > 60.0f || metres_to_edge(pitch, m.ball, way) < 15.0f) continue;
      Vec3 there = m.ball;
      go(there, way, 3.0f);
      if (within(others, there) == 0 && within(he.side, there) <= 1) return {.does = Does::dribble, .how = static_cast<int32_t>(DribbleHow::runs), .way = way};
    }
    return {};
  }
  int32_t within(int32_t side, const Vec3& there) const { return side_within(side, there, 10.0f, whole_rate); }

  // To somebody near. 0x142132660
  int32_t near_mate() const {
    const Vec3 ball = m.has_ball ? s.ball->point(whole_rate / 5).position : s.meets_ball;
    const bool before_goal = std::fabs(ball.x) > pitch.penalty_area_x + 1.0f && pitch.penalty_area_half_width - 1.0f > std::fabs(ball.z);
    int32_t best = kNobodyInShape;
    for_mates([&](int32_t player) {
      const auto man = static_cast<size_t>(player % kShapeMen);
      const PassWay& w = v.mates.to_him[man];
      if (w.metres < 15.0f && off(body(player).facing, bearing(player, he.player)) >= 90.0f) return true;
      if ((m.has_ball || !(w.metres < 20.0f)) && w.from_sight >= (m.has_ball ? 140.0f : 90.0f)) return true;
      if (v.space.men[man].room < Room::some) return true;
      const float squared = level_squared(ball, soon(player, whole_rate / 3));
      if (squared < 25.0f || squared > 1600.0f || w.lane < Lane::open) return true;
      if (before_goal && off(around.kept->goal(he.up).ball_way, bearing(he.player, player)) > 80.0f) return true;
      if (s.men[static_cast<size_t>(player)].plays(kOffersHimself)) return best = player, false;
      if (best == kNobodyInShape) best = player;   // the original compares them further on, but nothing comes of it
      return true;
    });
    return best;
  }
  HolderAnswer passes() const {
    if (v.room().room >= Room::some && !(m.has_ball && m.with_ball >= whole_rate)) return {};
    const int32_t whom = near_mate();
    return whom == kNobodyInShape ? HolderAnswer{} : HolderAnswer{.does = Does::pass, .how = static_cast<int32_t>(PassHow::short_pass), .whom = whom};
  }

  // To somebody far up the pitch. 0x142132020
  int32_t far_mate(bool hurried) const {
    const Vec3& mine = place(he.player);
    int32_t best = kNobodyInShape;
    for_mates([&](int32_t player) {
      const Vec3& his = place(player);
      const float way = bearing(he.player, player);
      if (!hurried) {
        if (team.instructions[2] != 0) {
          if (he.up * team.lines[static_cast<size_t>(others)].middle > along(his) || std::fabs(mine.z - his.z) > (pitch.half_width + pitch.half_width) * 0.25f) return true;
        } else if (std::fabs(mine.z) > pitch.goal_area_half_width && std::fabs(his.z) > pitch.goal_area_half_width && !same_side(mine.z, his.z)) {
          return true;
        }
      }
      if (off(he.attack, way) > 80.0f) return true;
      if (std::fabs(mine.z) > pitch.goal_area_half_width + 3.0f && !(pitch.goal_area_half_width > std::fabs(his.z) ? along(his) > 0.0f : same_side(mine.z, his.z))) return true;
      if (around.pitch->distance_squared(he.player, player) < 1225.0f || !nobody({s.ball->point(0).position, way, 6.0f, 30.0f, 2.0f}, whole_rate / 6)) return true;
      if (player == s.keepers_man) return best = player, false;
      if (best == kNobodyInShape) return best = player, true;
      const float farther = along(his) - along(place(best));
      if (farther > 5.0f || (std::fabs(farther) < 10.0f && s.men[static_cast<size_t>(player)].height - s.men[static_cast<size_t>(best)].height > 5)) best = player;
      return true;
    });
    return best;
  }
  HolderAnswer passes_long(int32_t& to) const {
    const int32_t other = nearest(he.player, others).player;
    const auto frames = static_cast<float>(whole_rate);
    bool hurried = static_cast<int32_t>(frames * 3.0f) < m.with_ball;
    if (on_pitch(other)) {
      const Vec3 a = soon(he.player, whole_rate / 4), b = soon(other, whole_rate / 4);
      hurried = hurried || square(a.y - b.y) + square(a.x - b.x) + square(a.z - b.z) < 225.0f;
    }
    if (!on_pitch(to)) {
      if (!hurried && !(m.has_ball && whole_rate < m.with_ball && (static_cast<int32_t>(frames * 2.5f) < m.with_ball || m.forwards_up))) return {};
      to = far_mate(hurried);
      if (!on_pitch(to)) return {};
    }
    return {.does = Does::pass, .how = static_cast<int32_t>(PassHow::long_pass), .whom = to, .outjumps = true};
  }
};
}  // namespace

HolderAnswer keeper_answer(HolderUnit unit, int32_t& long_to, const HolderView& view) {
  const Keeper keeper{{view}};
  switch (unit) {
    case HolderUnit::keeper_clears: return keeper.clears();
    case HolderUnit::keeper_dribbles: return keeper.dribbles();
    case HolderUnit::keeper_passes: return keeper.passes();
    case HolderUnit::keeper_passes_long: return keeper.passes_long(long_to);
    default: return {};
  }
}

}  // namespace pes::match
