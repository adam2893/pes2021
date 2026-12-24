#include "match/passing_lanes.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

constexpr float kLeastSpeed = 0.694444418f;  // metres per second
constexpr uint8_t kLobAbility = 80;          // low pass

Vec3 after(const PitchPlayer& p, int32_t steps) {
  const auto n = static_cast<float>(steps);
  return {n * p.velocity.x + p.position.x, n * p.velocity.y + p.position.y, n * p.velocity.z + p.position.z};
}

// The two ways a-b and c-d cross, seen from above. Touching does not count.
bool cross(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  if (!(((d.z - a.z) * (a.x - b.x) + (a.x - d.x) * (a.z - b.z)) * ((c.z - a.z) * (a.x - b.x) + (a.x - c.x) * (a.z - b.z)) < 0.0f)) return false;
  if (!(((c.x - b.x) * (c.z - d.z) + (b.z - c.z) * (c.x - d.x)) * ((c.x - a.x) * (c.z - d.z) + (a.z - c.z) * (c.x - d.x)) < 0.0f)) return false;
  return std::fabs((b.x - a.x) * (d.z - c.z) - (d.x - c.x) * (b.z - a.z)) >= 0.00000011920929f;
}

// Where a pass ends, seen from the team that defends there.
enum class PitchZone { FarAway = 0, BeforeMidfield = 1, Wing = 2, BetweenLines = 3, BehindDefence = 4 };

// The middle of the team's midfield, at least 7.8 m in front of its last line.
float midfield_line(const PitchView& pitch, int team) {
  float least = 200.0f, most = 0;
  for (int p = team * kPlayersOfTeam; p < (team + 1) * kPlayersOfTeam; ++p) {
    const PitchPlayer& player = pitch.players[static_cast<size_t>(p)];
    if (!player.takes_part || !player.in_midfield) continue;
    least = std::fmin(player.position.x, least), most = std::fmax(player.position.x, most);
  }
  const auto side = static_cast<float>(pitch.teams[static_cast<size_t>(team)].side);
  const float middle = ((least - most) * 50.0f) / 100.0f + most, ahead = side * 7.8f + pitch.teams[static_cast<size_t>(team)].lines.back;
  return side * middle > ahead * side ? middle : ahead;
}

PitchZone zone_of(const PitchView& pitch, int team, const Vec3& target, float area_half_width) {
  const PitchTeam& own = pitch.teams[static_cast<size_t>(team)];
  const TeamLines& other = pitch.teams[static_cast<size_t>(1 - team)].lines;
  const auto side = static_cast<float>(own.side);
  const float x = target.x * side;
  if (x > (((other.middle - other.back) * 50.0f) / 100.0f + other.back) * side) return PitchZone::FarAway;
  if (x <= own.lines.back * side) return PitchZone::BehindDefence;
  if (std::fabs(target.z) > area_half_width) return PitchZone::Wing;
  return x > midfield_line(pitch, team) * side ? PitchZone::BeforeMidfield : PitchZone::BetweenLines;
}
}  // namespace

int32_t opponent_near_way(const PitchView& pitch, int32_t kicker, const Vec3& target, float widest, const BallPath& path, float rate, Side side) {
  const Vec3 ball = path.point(0).position;
  const float distance = level_squared(ball, target), way = direction(ball, target);
  int32_t nearest = kNoPlayer;
  float least = 360.0f;
  for (const Neighbour& n : pitch.near[static_cast<size_t>(kicker)][static_cast<size_t>(1 - team_of(kicker))]) {
    if (n.distance_squared < 9.0f) continue;
    if (n.distance_squared > distance) break;
    const float share = n.distance_squared / distance;
    if (share < 0.040000003f || (side != Side::Any && share > 0.64000005f) || !on_pitch(n.player)) continue;
    const float metres = std::sqrt(n.distance_squared);
    const Vec3 place = after(pitch.players[static_cast<size_t>(n.player)], static_cast<int32_t>((rate * (metres + metres)) / 60.0f));
    const float beside = math::turn(way, direction(ball, place));
    if ((side == Side::Left && beside > 0.0f) || (side == Side::Right && beside < 0.0f)) continue;
    if (std::fabs(beside) <= (side == Side::Any ? widest : 22.5f) && std::fabs(least) > std::fabs(beside)) least = beside, nearest = n.player;
  }
  return nearest;
}

Vec3 moves_with(const PitchPlayer& p, float least) {
  if (p.gait != 1 && (p.gait != 5 || square(least) <= square(p.velocity.z) + square(p.velocity.x))) return p.velocity;
  return {math::table_sine(p.facing, least), 0.0f, math::table_sine(p.facing + 90.0f, least)};
}

float interception_risk(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, float distance, const Vec3& from, float more, float rate) {
  const Vec3& receiver_place = pitch.players[static_cast<size_t>(receiver)].position;
  const float to_receiver = direction(target, receiver_place), receiver_away = level(target, receiver_place);
  const float reach = ((ramp_up(distance, 5.0f, 30.0f) * 100.0f) * 5.0f) / 100.0f + 5.0f;
  const float cone = math::crt_atan2(reach, distance) * kDegrees, way = direction(from, target);

  float most = 0;
  for (const Neighbour& n : pitch.near[static_cast<size_t>(receiver)][static_cast<size_t>(1 - team_of(kicker))]) {
    if (!on_pitch(n.player)) continue;
    if (pitch.distance_squared(n.player, receiver) > distance * distance) break;
    const PitchPlayer& opponent = pitch.players[static_cast<size_t>(n.player)];
    if (opponent.cannot_reach) continue;
    const auto frames = static_cast<int32_t>(std::sqrt(pitch.distance_squared(kicker, n.player)) * 2.0f);
    // Where he will be, and where he wants to go.
    const std::array<Vec3, 2> places{after(opponent, static_cast<int32_t>((rate * static_cast<float>(std::min(frames, 30))) / 60.0f + 0.5f)),
                                     opponent.wants_to_go + opponent.position};
    if (cross(from, target, places[0], places[1])) {
      most = std::fmax(1.0f, most);
      continue;
    }
    std::array<float, 2> risks{};
    for (size_t i = 0; i < places.size(); ++i) {
      const float seen = direction(from, places[i]);
      if (std::fabs(math::turn(seen, direction(target, places[i]))) > 90.0f) {
        risks[i] = (1.0f - std::fabs(math::turn(way, seen)) / cone) + more;
        continue;
      }
      risks[i] = (1.0f - level(target, places[i]) / reach) + more;
      if (more > 0.01f) continue;
      // The receiver stands between him and the target.
      const float covered = ramp_down(std::fabs(math::turn(to_receiver, direction(target, opponent.position))), 30.0f, 60.0f);
      const float nearer = ramp_down(receiver_away / level(target, opponent.position), 0.5f, 1.0f);
      risks[i] = (1.0f - (covered * 0.5f) * nearer) * risks[i];
    }
    const float risk = std::fmax(risks[0], risks[1]);
    if (risk >= 0.0f) most = std::fmax(risk >= 1.0f ? 1.0f : risk, most);
  }
  return most;
}

bool lobs_over_opponent(const PitchView& pitch, int32_t kicker, uint8_t low_pass, const Vec3& target, bool through, const LobConstants& c) {
  if (!on_pitch(kicker) || low_pass < kLobAbility) return false;
  const Vec3 here = pitch.players[static_cast<size_t>(kicker)].position, way = target - here;
  float distance = std::sqrt(way.z * way.z + way.x * way.x);
  if (distance > (through ? c.pass_dist_max_through : c.pass_dist_max + 1.0f)) return false;
  if (!through && distance >= 13.0f) distance = 13.0f;
  const float back = math::wrapped_degrees(-1.0f * math::wrapped_degrees(math::direction_degrees(way)));
  for (const Neighbour& n : pitch.near[static_cast<size_t>(kicker)][static_cast<size_t>(1 - team_of(kicker))]) {
    if (n.distance_squared < square(c.enemy_dist_min)) continue;
    if (n.distance_squared > square(c.enemy_dist_max - 1.0f)) return false;
    if (!on_pitch(n.player)) continue;
    const Vec3 ahead = math::turned(pitch.players[static_cast<size_t>(n.player)].position - here, back);
    if (ahead.z >= 1.0f && ahead.z / distance <= 0.5f && std::fabs(ahead.x) <= c.enemy_x_pos && angle(0.0f, math::direction_degrees(ahead)) <= 35.0f) return true;
  }
  return false;
}

bool changes_sides(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, const BallPath& path, float rate) {
  if (!on_pitch(receiver)) return false;
  const Vec3 ball = path.point(0).position;
  const float distance = level_squared(ball, target);
  if (distance < 484.0f || distance > 1600.0f || std::fabs(ball.z) > std::fabs(target.z)) return false;
  const float way = direction(ball, target), across = angle(way, 90.0f);
  if (across < 55.0f || across > 145.0f) return false;

  const PitchTeam& team = pitch.teams[static_cast<size_t>(team_of(kicker))];
  const auto side = static_cast<float>(team.side);
  const PitchPlayer& to = pitch.players[static_cast<size_t>(receiver)];
  if (ball.x * side > to.position.x * side && std::fabs(to.position.x - ball.x) > 10.0f) return false;
  const Vec3 run = moves_with(to, kLeastSpeed / rate);
  if (std::sqrt(run.z * run.z + run.x * run.x) > (100.0f / (rate * 22.5f)) * 0.7f) {
    const float runs = math::direction_degrees(run);
    if (angle(runs, direction(to.position, target)) > 65.0f && angle(team.attack_direction, runs) > 65.0f) return false;
  }
  for (const Neighbour& n : pitch.near[static_cast<size_t>(receiver)][static_cast<size_t>(1 - team_of(kicker))]) {
    if (!on_pitch(n.player) || n.distance_squared > 56.25f) break;
    if (side * to.position.x <= side * pitch.players[static_cast<size_t>(n.player)].position.x) return false;
  }
  const float facing = pitch.players[static_cast<size_t>(kicker)].facing;
  if (angle(facing, target.z > ball.z ? 0.0f : 180.0f) > 90.0f || angle(facing, team.attack_direction) < 55.0f) return false;

  // Nobody ahead of the line of the pass who could reach it.
  const Side ahead = (target.z <= ball.z ? team.side <= 0 : team.side > 0) ? Side::Left : Side::Right;
  const int32_t opponent = opponent_near_way(pitch, kicker, target, 10.0f, path, rate, ahead);
  if (!on_pitch(opponent)) return true;
  const float seen = pitch.bearing[static_cast<size_t>(kicker)][static_cast<size_t>(opponent)];
  const Side stands = math::turn(math::wrapped_degrees(way), math::wrapped_degrees(seen)) < 0.0f ? Side::Left : Side::Right;
  return ahead != stands;
}

bool crosses_from_wing(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, const BallPath& path, float area_half_width,
                       float goal_area_half_width) {
  if (!on_pitch(receiver)) return false;
  const Vec3 ball = path.point(0).position;
  if (area_half_width > std::fabs(ball.z)) return false;
  if (std::fabs(target.z) > goal_area_half_width && std::fabs(target.z - ball.z) < 15.0f) return false;
  if (level_squared(ball, target) < 400.0f) return false;
  const int team = team_of(kicker);
  const float across = angle(pitch.teams[static_cast<size_t>(team)].attack_direction, direction(ball, target));
  if (across < 45.0f || across > 135.0f) return false;
  const PitchZone zone = zone_of(pitch, 1 - team, target, area_half_width);
  return zone == PitchZone::BetweenLines || zone == PitchZone::BehindDefence;
}

}  // namespace pes::match
