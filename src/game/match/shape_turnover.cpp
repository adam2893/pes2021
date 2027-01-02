// The change between attack and defence. A team always keeps two shapes, one for each; a share of 0 to 1 says for each man how far he has gone over to the one that
// counts now. Without it a whole team would jump into its new shape as soon as the ball is lost. Source: PES2021.exe 1.01.00, 0x1404FEDC0, 0x1404F52E0, 0x1404F5500.
#include "match/shape_turnover.h"

#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/pitch_math.h"
#include "match/shape_helpers.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

constexpr float kOctant = 45.0f;

// Won the ball: whoever is behind it goes at once.
float share_with_ball(const ShapeSight& s, int i, const Turnover& t) {
  const ShapeMan& man = s.men[at(i)];
  const float along = man.place.x * s.up, ball = s.real_ball.x * s.up;
  const float time = s.rate * (1.4f - ramp_up(along - ball, -30.0f, -10.0f) * 0.7f);
  float share = 1.0f - ramp_down(static_cast<float>(t.frames), 0.0f, time);
  if (man.follows < kPlayersOnPitch && s.before->roles[at(i)] <= Role::defensive_midfielder) {
    const float behind = ramp_up(ball - along, 5.0f, 12.0f);
    share -= behind + behind;
  }
  return t.frames > 1 && t.share[at(i)] > share ? t.share[at(i)] : share;
}

// Lost it: the better he defends and the less he is before the ball, the sooner he is back.
float share_without_ball(const ShapeSight& s, int i, int32_t row, const Turnover& t) {
  const ShapeMan& man = s.men[at(i)];
  const float along = man.place.x * s.up, ball = s.real_ball.x * s.up;
  const float before_line = ramp_up(along - s.up * s.own_lines().back, 5.0f, 12.0f), away = ramp_up(level(s.ball, man.place), 10.0f, 18.0f);
  const float defends = man.switches_at_once && man.task == 58 ? 99.0f : static_cast<float>(man.defending);
  const float tired = ramp_down(static_cast<float>(man.condition), 20.0f, 80.0f);
  const float eager = (1.0f - tired) * ramp_down(static_cast<float>(s.attack_level), 1.0f, 2.0f);
  const float good = ((tired * 15.0f) + 65.0f) - eager * 15.0f, poor = ((tired * 15.0f) + 55.0f) - eager * 5.0f;
  const float able = ramp_up(defends, poor, good);
  float time = s.rate * (1.4f - able * ramp_down(ball - along, -5.0f, 20.0f));
  if (row != 2) time = time + (((((((before_line * 0.7f) + 0.1f) * away) + 0.2f) * time) - time) * (able * 100.0f)) / 100.0f;
  float share = 1.0f - ramp_down(static_cast<float>(t.frames), 0.0f, time);
  if (row == 0) share = 1.0f;
  if (s.up * man.place.x > s.up * s.ball.x) share = std::max(able, share);
  return share;
}

// The eight ways out for whoever has the ball, each an eighth of a circle, are closed by men next to him, by the side line or because nobody could be reached there.
// 0x1404F5500
bool shut_in(const ShapeSight& s) {
  if (s.keeps_duties) return false;
  std::array<bool, 8> open{true, true, true, true, true, true, true, true};
  int closed = 0;
  const auto close = [&](size_t k) { open[k] = false, ++closed; };
  if (const float z = s.real_ball.z, side = std::fabs(z); side > 25.0f) {
    if (z <= 0.0f) {
      close(3), close(4);
      if (side > 30.0f) close(2), close(5);
    } else {
      close(0), close(7);
      if (side > 28.0f) close(1), close(6);   // two metres earlier than on the other side: so in the original
    }
  }
  int near = 0;
  for (const ShapeMan& man : s.men) {
    const float squared = level_squared(s.ball, man.place);
    if (!man.on_pitch || squared > 12.25f) continue;
    ++near;
    const float reach = ramp_down(std::sqrt(squared), 0.8f, 3.5f) * 45.0f + 25.0f, way = direction(s.ball, man.place);
    const float from_real = level_squared(s.real_ball, man.place), real_way = direction(s.real_ball, man.place);
    for (size_t k = 0; k < open.size(); ++k) {
      if (!open[k]) continue;
      const float begins = static_cast<float>(k) * kOctant, ends = static_cast<float>(k + 1) * kOctant;
      const bool stands_there = from_real < 3.5f * 3.5f && from_real > 0.0f && std::fabs(math::turn(begins + 22.5f, real_way)) < kOctant * 0.5f;
      if (stands_there || reach > std::min(angle(way, begins), angle(way, ends)) + 15.0f) close(k);
    }
  }
  if (near < 2) return false;
  size_t goes = 0;
  if (s.holder_step.x != 0.0f || s.holder_step.z != 0.0f) {
    const float way = math::direction_degrees(s.holder_step);
    while (goes < 7 && way >= static_cast<float>(goes + 1) * kOctant) ++goes;
  }
  if (open[goes] || closed < 4) return false;
  if (closed >= 8) return true;
  for (size_t k = 0; k < open.size(); ++k)
    if (open[k] && open[(k + 1) % open.size()]) return false;
  const auto can_pass_there = [&](size_t k) {
    for (const ShapeOther& mate : s.others) {
      if (!mate.on_pitch || level_squared(s.ball, mate.place) > 324.0f) continue;
      const float way = direction(s.ball, mate.place);
      if (way < static_cast<float>(k) * kOctant || way >= static_cast<float>(k + 1) * kOctant || angle(way, s.facing[at(s.holder)]) > 85.0f) continue;
      bool cut = false;
      for (size_t i = 0; i < s.men.size() && !cut; ++i)
        cut = s.men[i].on_pitch && s.before->roles[i] != Role::none && cuts_way(s.real_ball, mate.place, mate.place, s.men[i].place, 19.444445f, s.rate) >= 0.0f;
      if (!cut) return true;
    }
    return false;
  };
  for (size_t k = 0; k < open.size(); ++k)
    if (open[k] && !can_pass_there(k)) close(k);
  return closed == 8;
}
}  // namespace

float cuts_way(const Vec3& from, const Vec3& to, const Vec3& target, const Vec3& man, float speed, float rate, bool target_counts) {
  float dx = to.x - from.x, dz = to.z - from.z;
  if (const float length = std::sqrt(dz * dz + dx * dx); length != 0.0f) dx = dx / length, dz = dz / length;
  const float to_side = -dz, start_along = -(from.z * dz + from.x * dx), start_side = -(from.z * dx + to_side * from.x);
  const float side = (to_side * man.x + man.z * dx) - (from.z * dx + to_side * from.x);
  const float along = (man.z * dz + man.x * dx) - (from.z * dz + from.x * dx);
  if (along < 0.0f && std::fabs(along) > 0.5f) return -1.0f;
  if (target_counts) {
    if (square(man.z - from.z) + square(man.x - from.x) > square(from.z - to.z) + square(from.x - to.x) &&
        square(to.z - man.z) + square(to.x - man.x) > square(to.z - target.z) + square(to.x - target.x)) return -1.0f;
    const float target_side = (target.z * dx + to_side * target.x) + start_side, target_along = (target.z * dz + target.x * dx) + start_along;
    if ((std::fabs(math::turn(direction(from, target), direction(from, to))) < 20.0f || target_side < 0.7f) && along > target_along) {
      if (std::fabs(side - target_side) < 1.5f || std::fabs(side) > std::fabs(target_side)) return -1.0f;
    }
  }
  const float reach = rate * ((100.0f / (rate * 17.7f)) * (along / speed)) + 0.6f;
  return std::fabs(side) > 0.5f && std::fabs(side) > reach ? -1.0f : std::fabs(side);
}

bool presses_at_once(const ShapeSight& s) {
  if (!s.in_play || s.has_ball || s.only_restarted || s.instructions[0] == 1) return false;
  if (s.holder < kPlayersOnPitch) return shut_in(s);
  float margin = 0;
  if (s.real_ball.y > 1.5f || (s.ball_height > 1.5f && s.ball_velocity.y > 0.0f)) margin = s.rate;
  else if (const float x = s.up * s.ball.x; x < 0.0f) margin = x <= -28.0f ? s.rate / 5.0f : s.rate / 10.0f;
  return s.nearest_to_ball_in[1] > margin + s.nearest_to_ball_in[0];
}

void follow_turnover(const ShapeSight& s, const TeamShape& shape, bool mixes, bool changed, int32_t frame, Turnover& t) {
  const float now = s.has_ball ? 1.0f : -1.0f;
  if (changed) {
    t.frames = 0, t.hemmed_in_at = -1;
    for (size_t i = 0; i < t.share.size(); ++i) t.at_change[i] = s.in_play ? now * t.share[i] : 1.0f;
  } else ++t.frames;
  if (!s.in_play) t.hemmed_in_at = -1;
  if (!mixes) {
    t.share.fill(1.0f);
    return;
  }
  const std::array<float, kShapeMen> last = t.share;
  for (int i = 0; i < kShapeMen; ++i) {
    float share = s.has_ball ? share_with_ball(s, i, t) : share_without_ball(s, i, s.before->seats[0][at(i)].row, t);
    if (s.in_play && sign(t.at_change[at(i)]) == now) share = share + (1.0f - std::fabs(t.at_change[at(i)]));
    t.share[at(i)] = std::min(1.0f, std::max(0.0f, share));
  }
  if (presses_at_once(s)) {
    for (size_t i = 0; i < last.size(); ++i)
      if (shape.seats[0][i].row != 0) t.share[i] = std::max(0.0f, last[i] - 1.0f / (s.rate * 0.5f));
    t.hemmed_in_at = frame;
  } else if (t.hemmed_in_at > 0) {
    for (size_t i = 0; i < last.size(); ++i)
      if (last[i] < 1.0f) t.share[i] = std::min(1.0f, 1.0f / s.rate + last[i]);
  }
}

}  // namespace pes::match
