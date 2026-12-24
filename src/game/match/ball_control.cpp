#include "match/ball_control.h"

#include <cmath>

#include "math/angle.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
constexpr int32_t kUpward = 7, kSeveral = 13, kNoLaunch = 8;  // kinds of a kick

// The original's square of a length, the vertical part first.
float square(const Vec3& v) { return (v.y * v.y + v.x * v.x) + v.z * v.z; }
Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }
bool on_pitch(int player) { return player >= 0 && player < kPlayers; }

float turn_between(float from, float to) {
  float turn = to - from;
  if (std::fabs(turn) > 180.0f) turn = turn - (turn >= 0.0f ? 1.0f : -1.0f) * 360.0f;
  return turn;
}

bool counts(const TouchSetting& s, int player) {
  const PlayerAtBall& p = s.players[static_cast<size_t>(player)];
  if (!s.kicks[static_cast<size_t>(player)].touches) return false;
  if (p.may_touch) return true;
  if (!s.late_touches || p.action_contact == 0 || std::abs(p.action_contact - p.action_frame) >= 2) return false;
  const Vec3& ball = s.path.point(0).position;
  const float x = ball.x - p.x, z = ball.z - p.z;
  return z * z + x * x < 1.0f;
}

struct Sum {
  Kick kick;
  void add(const Kick& k) { kick = {kick.velocity + k.velocity, kick.spin + k.spin}; }
};
}  // namespace

void begin_ball_frame(Ball& ball) {
  ball.last_position = ball.now.position;
  ball.last_velocity = ball.now.velocity;
  ball.new_path = ball.moved = ball.collided = ball.hit_goal = ball.kicked = ball.touched_body = false;
  ball.hit = Obstacle::None;
}

bool take_touches(Ball& ball, const TouchSetting& s) {
  Sum all, clean;
  int touches = 0, contested = 0, strongest = kNoPlayer;
  float strength = 0.0f;
  const KickRecord* last = nullptr;
  for (int i = 0; i < kPlayers; ++i) {
    const int player = (i + s.first_team * kPlayersPerTeam) % kPlayers;
    if (!counts(s, player)) continue;
    const KickRecord& record = s.kicks[static_cast<size_t>(player)];
    const PlayerAtBall& kicker = s.players[static_cast<size_t>(player)];
    // Without a receiver the original takes the height of player 0.
    const PlayerAtBall& receiver = s.players[on_pitch(record.receiver) ? static_cast<size_t>(record.receiver) : 0];
    Kick kick = solve_kick(record, {s.path, s.constants, s.world, receiver.height, kicker.low_lofted_pass, kicker.weighted_pass});
    last = &record;

    const float own = square(kick.velocity);
    const bool over_contested = touches != 0 && s.kicks[static_cast<size_t>(strongest)].contested;
    if (over_contested && !record.contested) {
      strongest = player;  // the strength stays that of the contested kick
    } else if (touches == 0 || ((over_contested || !record.contested) && own > strength)) {
      strongest = player;
      strength = own;
    }
    if (record.kind == kUpward) {
      const float most = 50000.0f / (s.world.steps_per_second * 3600.0f);
      if (kick.velocity.y >= most) kick.velocity.y = most;
    }
    ++touches;
    all.add(kick);
    if (record.contested) ++contested;
    else clean.add(kick);
  }
  if (touches == 0) return false;
  if (contested == touches && ball.collided && ball.cause == FlightCause::Contact && on_pitch(ball.body_player) && strongest != ball.body_player)
    return false;

  if (contested > 0 && contested < touches) {
    all = clean;
    touches -= contested;
  }
  int32_t kind = last->kind;
  KickNote note = last->note;
  Kick kick = all.kick;
  if (touches > 1) {
    const float n = static_cast<float>(touches);
    kind = kSeveral;
    note.aim = note.second = {};
    kick = {{kick.velocity.x / n, kick.velocity.y / n, kick.velocity.z / n}, {kick.spin.x / n, kick.spin.y / n, kick.spin.z / n}};
  }

  // The same kick again, a frame or two later.
  const float rate = s.world.steps_per_second;
  if (s.last.kind == kind && s.last.team == strongest / kPlayersPerTeam && s.last.squad_place == s.players[static_cast<size_t>(strongest)].squad_place &&
      s.match_frame - s.last.frame < 3) {
    const float close = 3000.0f / (rate * 3600.0f);
    if (close * close > square(s.path.step(0, rate) - kick.velocity)) return false;
  }
  if (kind != kNoLaunch) apply_kick(ball, strongest, scaled(kick.velocity, rate), kick.spin, s.kicks[static_cast<size_t>(strongest)], kind == kSeveral, s);
  ball.note = note;
  return true;
}

void apply_kick(Ball& ball, int player, const Vec3& velocity, const Vec3& spin, const KickRecord& record, bool shared, const TouchSetting& s) {
  if (on_pitch(player)) {
    ball.kick_shield = 1;
    ball.last_player = player;
  }
  // The ball has met the goal in this frame and is sent back the way it came: it starts where it met the goal, not behind it.
  if (!record.contested && ball.goal_contact.y >= 0.0f) {
    const Vec3 way = s.path.step(0, s.world.steps_per_second);
    if (std::fabs(turn_between(math::direction_degrees(velocity), math::direction_degrees(way))) > 80.0f) {
      const float twice = square(way) + square(way);
      if (twice + twice > square(ball.now.position - ball.goal_contact)) {
        const Vec3 back = ball.goal_contact - ball.now.position;
        if ((back.y * velocity.y + back.x * velocity.x) + back.z * velocity.z > 0.0f) ball.now.position = ball.goal_contact;
        ball.now.position.y = std::fmax(ball.now.position.y, kBallRadius);
      }
    }
  }
  ball.now = launch_ball(ball.now.position, velocity, spin, &record.contact, true, s.path, s.constants, s.world);
  if (record.no_spin) {
    ball.now.no_spin = true;
    ball.now.no_spin_kind = record.no_spin_kind;
    prepare_no_spin(ball.now, s.match_frame);
  }
  ball.phase = 0.0f;
  ball.spin_rate = std::sqrt(square(kBallInverseInertia * ball.now.angular_momentum)) / 6.2831855f;

  ball.collided = ball.collided || shared;
  ball.cause = shared ? FlightCause::Contact : FlightCause::Kick;
  ball.kicker = player;
  ball.resting = false;
  ball.special_action = false;
  if (on_pitch(player)) {
    const PlayerAtBall& p = s.players[static_cast<size_t>(player)];
    if (record.contested && p.action != 20) {
      ball.body_player = player;
      ball.body_detail = p.action;
    }
    ball.special_action = p.state == 18 && (p.action_variant == 22 || p.action_variant == 23);
  }
  ball.new_path = ball.moved = ball.kicked = true;
}

void place_ball(Ball& ball, const Vec3& position, const Quaternion& rotation) {
  ball.now.position = {position.x, position.y >= kBallRadius ? position.y : kBallRadius, position.z};
  ball.now.velocity = ball.now.angular_momentum = {};
  ball.now.rotation = math::multiply(rotation, ball.now.rotation);
  ball.cause = FlightCause::Placed;
  ball.new_path = true;
}

void rebuild_path(Ball& ball, BallPath& path, const BallConstants& constants, const BallWorld& world, const PitchSituation& pitch) {
  if (!ball.new_path) return;
  ball.new_path = false;
  path.note = ball.note;
  path.bounced = false;
  ball.path_end = ball.now;
  if (ball.resting) path.points.fill({ball.now.position, ball.now.rotation, ball.now.angular_momentum});
  else predict_path(ball.path_end, path, constants, world);

  // Landings do not matter outside the pitch and in most restarts.
  const bool outside = std::fabs(ball.now.position.x) > pitch.half_length || std::fabs(ball.now.position.z) > pitch.half_width;
  const bool restart = pitch.phase == 9 ? pitch.restart_step > 1 : pitch.phase >= 2 && pitch.phase <= 10 && pitch.phase % 2 == 0 && pitch.play != 3;
  if (outside || restart) path.drop_on_pitch = false;
}

}  // namespace pes::match
