#include "match/holder_mates.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"

namespace pes::match {
namespace {
constexpr int32_t kHurt = 87;                // a kind of action
constexpr int32_t kPresses = 52, kDelays = 51;   // kinds of work
constexpr int32_t kTraps = 7;
constexpr uint64_t kOneTouchPass = 1u << 12; // a bit of the skills
constexpr int32_t kShortPasses = 6;          // ShapeSight::told: a style of play that makes them easier (guess)

bool out_of_play(int32_t a) { return a == 73 || a == 75 || a == 76 || (a >= 79 && a <= 89); }
float kmh(const Vec3& step, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }

// 0x142118700
void meet(PassWay& w, const HolderSight& s, const HolderMoment& m, int32_t other, int32_t frames, bool ahead) {
  const PitchPlayer& p = s.around->on_pitch(other);
  const auto until = static_cast<float>(static_cast<int32_t>(static_cast<float>(frames) * ramp(level(m.ball, p.position), 1.0f, 30.0f)));
  const Vec3 soon = plus(p.position, until, p.velocity);
  if (!(std::fabs(math::turn(w.way, math::wrapped_degrees(direction(s.body().position, p.position)))) <= 90.0f)) return;
  const float far = w.metres - 2.0f;
  Vec3 from = m.ball;
  go(from, w.way, 1.0f);
  go(from, math::wrapped_degrees(w.way + 180.0f), 10.0f);
  bool closed = in_fan(p.position, from, w.way, 5.0f, far + 10.0f, 10.0f);
  if (!closed) {
    const std::optional<float> share = foot_share(m.ball, w.to, p.position);
    if (share && *share > 0.0f && *share <= 1.0f) {
      const Vec3 on_way{m.ball.x + (w.to.x - m.ball.x) * *share, 0.0f, m.ball.z + (w.to.z - m.ball.z) * *share};
      const int32_t work = s.around->walker(other).work;
      closed = level(m.ball, soon) > 1.5f && (work == kDelays || work == kPresses ? 1.5f : 1.0f) > level(soon, on_way);
    }
  }
  if (closed) {
    w.openness = 0.0f;
    return;
  }
  Vec3 end = m.ball;
  go(end, direction(m.ball, w.to), w.metres);
  const std::optional<float> share = foot_share(m.ball, end, soon);
  if (!share || !(*share >= 0.0f)) return;
  const float part = std::min(*share, 1.0f);
  const Vec3 on_way{(end.x - m.ball.x) * part + m.ball.x, 0.0f, (end.z - m.ball.z) * part + m.ball.z};
  const float beyond = *share > 1.0f ? ramp(std::fabs(math::turn(w.way, direction(on_way, soon))), 45.0f, 90.0f) : 1.0f;
  const float along = level(m.ball, on_way), beside = level(soon, on_way);
  if (!(along >= 0.2f)) return;
  const float later = std::max(along - 1.0f, 0.0f);
  float needs = std::min(along * 0.6f, (later * later) * 0.3f);
  if (!ahead) needs = needs * (beyond * beyond);
  if (w.trouble > 1.0f) needs = needs * (w.trouble + 1.0f);
  const float open = (std::max(beside - 1.0f, 0.0f) / needs) * 100.0f;
  if (w.openness > open) w.openness = open;
}

// How far the offside line of the others goes back until then, or the ball.
float line_soon(const HolderSight& s, const Holder& he, int32_t frames) {
  const WalkSight& around = *s.around;
  const KeptDistances::Goal& goal = around.kept->goal(he.up);
  std::array<std::pair<float, int32_t>, kShapeMen> order;
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const int32_t player = (1 - he.side) * kShapeMen + n;
    order[static_cast<size_t>(n)] = {goal.along[static_cast<size_t>(player)], player};
  }
  std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  float line = 0.0f;
  for (size_t n = 0; n < 5 && order[n].first < KeptDistances::kNowhere; ++n) {
    const PitchPlayer& p = around.on_pitch(order[n].second);
    if (!p.takes_part || order[n].second == around.their_keeper) continue;
    const float x = static_cast<float>(frames) * p.velocity.x + p.position.x;
    if (he.up * x > he.up * line) line = x;
  }
  const float ball = s.ball->point(frames).position.x;
  return he.up * ball > he.up * line ? ball : line;
}

// Frames until the ball can be played.
int32_t frames_to_ball(const HolderSight& s, const HolderMoment& m) {
  const float rate = s.team().rate;
  int32_t frames = static_cast<int32_t>(rate * 0.2f + 0.5f);
  const bool rolls = s.ball_kmh() > 5.0f;
  if (!m.has_ball && s.me().action == kTraps && s.touch_at >= s.played) return s.touch_at - s.played;
  if (!rolls || (m.has_ball && s.next_touch.y < 0.0f)) return frames;
  const Vec3& place = m.has_ball ? s.next_touch : m.ball;
  float before = level_squared(s.ball->point(0).position, place);
  frames = 1;
  do {
    const float now = level_squared(s.ball->point(frames).position, place);
    if (now > before) break;
    ++frames, before = now;
  } while (static_cast<int32_t>(rate) >= frames && frames < BallPath::kPoints);
  return frames - 1;
}

MateIs mate_is(const HolderSight& s, const Holder& he, const Mates& mates, int32_t player) {
  const ShapeSight& team = s.team();
  const PitchPlayer& p = s.around->on_pitch(player);
  if (!p.takes_part) return MateIs::absent;
  MateIs is = MateIs::free;
  if (player == he.player) {
    is = MateIs::himself;
  } else {
    const auto third = static_cast<float>(static_cast<int32_t>(team.rate) / 3);
    if (std::fabs(third * p.velocity.x + p.position.x) > team.pitch.goal.line || std::fabs(third * p.velocity.z + p.position.z) > team.pitch.half_width) is = MateIs::leaves_pitch;
    if (team.part == 3 && team.restart == 5 && (player == s.takers[0] || player == s.takers[1])) is = MateIs::takes_restart;
    if (team.part != 3 || team.restart < 2 || team.restart > 4) {
      const float line = he.up * mates.line;
      if ((p.velocity.x * 0.0f + p.position.x) * he.up > line || (static_cast<float>(mates.line_frames) * p.velocity.x + p.position.x) * he.up > line) is = MateIs::offside;
    }
  }
  const Walker& w = s.around->walker(player);
  if ((w.action >= 15 && w.action <= 17) || w.is_down) is = MateIs::staggers;
  if (saves_or_picks_up(w.action)) is = MateIs::saves;
  if (out_of_play(w.action)) is = MateIs::out_of_play;
  if (w.action == kHurt) is = MateIs::hurt;
  return is;
}

}  // namespace

float metres_to_edge(const PitchMeasures& pitch, const Vec3& from, float way) {
  const float line = pitch.goal.line, half = pitch.half_width;
  way = math::wrapped_degrees(way);
  const std::array<float, 4> corner{direction(from, {line, 0, half}), direction(from, {line, 0, -half}), direction(from, {-line, 0, -half}), direction(from, {-line, 0, half})};
  Vec3 a, b;
  if (way >= corner[0] && corner[1] > way) a = {line, 0, half * 2.0f}, b = {line, 0, -half * 2.0f};
  else if (way >= corner[1] && corner[2] > way) a = {line * 2.0f, 0, -half}, b = {-line * 2.0f, 0, -half};
  else if (way >= corner[2] && corner[3] > way) a = {-line, 0, -half * 2.0f}, b = {-line, 0, half * 2.0f};
  else if ((way >= corner[3] && way < 360.0f) || (corner[0] > way && way >= 0.0f)) a = {-line * 2.0f, 0, half}, b = {line * 2.0f, 0, half};
  else return -1.0f;
  Vec3 far = from;
  go(far, way, 1000.0f);
  const std::optional<float> share = meeting(a, b, from, far);
  if (!share || !cross(a, b, from, far)) return -1.0f;
  return level(from, {(b.x - a.x) * *share + a.x, 0.0f, (b.z - a.z) * *share + a.z});
}

PassWay pass_way(const HolderSight& s, const Holder& he, const HolderMoment& m, const Vec3& to, int32_t frames, bool ahead) {
  const ShapeSight& team = s.team();
  PassWay w;
  w.to = to, w.metres = level(m.ball, to), w.way = direction(m.ball, to);
  w.from_attack = angle(w.way, s.around->up_way());
  w.goes = !(w.from_attack > 60.0f) ? Turn::forwards : w.from_attack <= 110.0f ? Turn::sideways : Turn::backwards;
  w.from_sight = std::fabs(math::turn(w.way, m.looks));
  w.turns = !(w.from_sight > 60.0f) ? Turn::before_him : w.from_sight > 110.0f ? Turn::behind_him : Turn::beside_him;
  float comes = 0.0f;
  if (!m.controls) {
    const Vec3& v = team.ball_velocity;
    const float fast = ramp(std::sqrt(v.x * v.x + v.z * v.z) * 3.6f, 10.0f, 60.0f), squared = fast * fast, far = ramp(w.metres, 10.0f, 30.0f);
    const float against = std::fabs(math::turn(math::direction_degrees(v), w.way));
    const float straight = against <= 90.0f ? 1.0f : against >= 150.0f ? 0.0f : (against - 150.0f) / -60.0f;
    comes = straight * squared + far * squared;
    if ((s.his().skills & kOneTouchPass) != 0) comes = comes * 0.5f;
  }
  const float runs = s.me().pace == 4 ? ramp(kmh(s.around->expected(he.player), team.rate), 16.0f, 28.0f) : 0.0f;
  const float high = m.ball.y <= 0.10868593f ? 0.0f : m.ball.y >= 1.0f ? 1.0f : (m.ball.y - 0.10868593f) / 0.8913141f;
  w.trouble = (((comes * 2.0f + w.trouble) + runs * 1.5f) + ramp(w.from_sight, 60.0f, 130.0f) * 1.5f) + high;
  const auto skill = static_cast<float>(s.his().low_pass);
  const float poor = team.told(kShortPasses) || !(skill < 99.0f) ? 0.0f : skill > 80.0f ? (skill - 99.0f) / -19.0f : 1.0f;
  w.trouble = (poor * 0.3f + 0.7f) * w.trouble;
  w.openness = 150.0f;
  bool empty = true;
  for (int32_t player = 0; player < kPlayersOnPitch; ++player) {
    const PitchPlayer& p = s.around->on_pitch(player);
    if (!p.takes_part) continue;
    const auto side = static_cast<size_t>(team_of(player));
    if (static_cast<int32_t>(side) != he.side) empty = false, meet(w, s, m, player, frames, ahead);
    w.near[side][static_cast<size_t>(w.near_count[side]++)] = {player, level(plus(p.position, static_cast<float>(frames), p.velocity), to)};
  }
  for (size_t side = 0; side < 2; ++side)
    std::stable_sort(w.near[side].begin(), w.near[side].begin() + w.near_count[side], [](const PassWay::Near& a, const PassWay::Near& b) { return a.distance < b.distance; });
  w.lane = empty ? Lane::empty : w.openness < 10.0f ? Lane::closed : w.openness < 40.0f ? Lane::narrow : w.openness < 60.0f ? Lane::half_open : w.openness < 100.0f ? Lane::open : w.openness < 130.0f ? Lane::wide : Lane::empty;
  return w;
}

void look_at_mates(Mates& mates, const HolderSight& s, const Holder& he, const HolderMoment& m, bool to_him, bool into_space, int32_t only) {
  const ShapeSight& team = s.team();
  mates.line_frames = static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(team.rate)) * 0.3f);
  mates.line = line_soon(s, he, mates.line_frames);
  mates.frames = frames_to_ball(s, m);
  for (size_t n = 0; n < kShapeMen; ++n) {
    const int32_t player = team.player(static_cast<int>(n));
    if (on_pitch(only) && only != player) continue;
    mates.is[n] = mate_is(s, he, mates, player);
    if (mates.is[n] != MateIs::free) {
      for (PassWay* w : {&mates.to_him[n], &mates.into_space[n]}) w->lane = Lane::closed, w->openness = 0.0f;
      continue;
    }
    const PitchPlayer& p = s.around->on_pitch(player);
    if (to_him) {
      PassWay& w = mates.to_him[n] = pass_way(s, he, m, plus(p.position, static_cast<float>(static_cast<uint32_t>(team.rate * 0.2f + 0.5f)), p.velocity), mates.frames, false);
      ++mates.lanes[static_cast<size_t>(w.lane)], ++mates.turns[static_cast<size_t>(w.goes)], ++mates.turns[static_cast<size_t>(w.turns)];
    }
    if (into_space) {
      const float attack = s.around->up_way(), to_attack = math::turn(direction(s.body().position, p.position), attack);
      const float apart = std::sqrt(s.around->pitch->distance_squared(he.player, player));
      const float way = math::wrapped_degrees(((to_attack >= 0.0f ? 1.0f : -1.0f) * 45.0f) * ramp(apart, 0.0f, 30.0f) + attack);
      const Vec3 step = s.around->expected(player);
      const float runs = step.x == 0.0f && step.z == 0.0f ? 0.0f : math::direction_degrees(step);
      const float forwards = kmh(step, team.rate) * math::table_sine(std::fabs(math::turn(attack, runs)) + 90.0f, 1.0f);
      Vec3 to = p.position;
      go(to, way, ramp(forwards, 0.0f, 20.0f) * 5.0f + 8.0f);
      if (to.x * he.up > team.pitch.penalty_area_x) {
        to = p.position;
        go(to, way, metres_to_edge(team.pitch, p.position, way) * 0.5f);
      }
      mates.into_space[n] = pass_way(s, he, m, to, mates.frames, true);
    }
  }
}

}  // namespace pes::match
