// Standing, turning on the spot and the first step.
#include <algorithm>
#include <array>
#include <cmath>

#include "match/player_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kFacingColumn = 9;  // the column of clips without a direction; mirrored ones stand in column 8
constexpr int32_t kReadyRow = 1441;

template <size_t N>
int32_t drawn(MatchRandom& random, const std::array<int32_t, N>& rows) { return rows[static_cast<size_t>(random.below(static_cast<int32_t>(N)))]; }

// Standing, by situation (0x1425DDBD0 to 0x1425DDCD7).
constexpr std::array<int32_t, 4> kAtOpponentsBack = {1437, 1436, 1437, 1436}, kPlain = {1439, 1438, 1439, 1438}, kStepping = {1444, 1441, 1442, 1443},
                                 kWaiting = {1445, 1446, 1447, 1448};
constexpr std::array<int32_t, 12> kKeeperWaiting = {1445, 1446, 1447, 1448, 1449, 1450, 1451, 1452, 1453, 203, 207, 208};
constexpr std::array<int32_t, 2> kStyle6 = {1454, 1455}, kTired = {1637, 1638}, kVeryTired = {1635, 1636};
constexpr std::array<int32_t, 10> kBeforeRestart = {1603, 1604, 1605, 1606, 1607, 1608, 1609, 1610, 1611, 1612};
constexpr std::array<int32_t, 5> kBeforeRestartInArea = {1607, 1608, 1609, 1610, 1611};
constexpr std::array<int32_t, 8> kKeeperBeforePenalty = {1595, 1596, 1597, 1598, 1599, 1600, 1601, 1602};

bool idle_clip(int32_t clip) { return clip >= 2260 && clip <= 2263; }
}  // namespace

int32_t MoveRules::standing_row() {
  const bool keeps_at_restart = s.match.phase == 3 && s.goalkeeper;
  if (s.match.scene == 24 || (s.player <= 21 && !s.active)) return drawn(random, kWaiting);
  if (s.match.staged || s.player > 21) return drawn(random, kWaiting);
  switch (style) {
    case 2: return keeps_at_restart ? 1457 : drawn(random, kStepping);
    case 3: {
      const int32_t energy = s.player <= 21 ? s.runner.energy : 100;
      if ((s.match.phase == 3 && static_cast<float>(static_cast<uint32_t>(s.match.phase_frames)) > rate() * 3.0f) || energy >= 20) {
        return in_play() || s.match.restart != 6 ? drawn(random, kKeeperWaiting) : drawn(random, kWaiting);
      }
      const int32_t row = drawn(random, kTired);
      return energy < 5 && random.chance(25) ? drawn(random, kVeryTired) : row;
    }
    case 4: return 1456;
    case 5: return 1457;
    case 6: return drawn(random, kStyle6);
    case 7: return 1458;
    default: break;
  }
  const int32_t row = drawn(random, kPlain);
  if (!ball_is_held()) return row;
  const MoveNeighbour& owner = s.players[static_cast<size_t>(s.match.ball_owner)];
  if (!(level(p.position, owner.position) < 10.0f) || !own_ball_opponent()) return row;
  return std::fabs(turn_between(p.facing, owner.facing)) > 135.0f ? drawn(random, kAtOpponentsBack) : row;
}

bool MoveRules::own_ball_opponent() const {
  const bool away = s.player >= 11 && s.player < 22, owner_away = s.match.ball_owner >= 11;
  return away != owner_away;
}

// Another standing clip, mirrored so that he can turn to the look point.
void MoveRules::start_standing(int32_t row, float fade) {
  const int32_t clip = choice(row, kFacingColumn).clip;
  bool mirrored = random.chance(50);
  if (!keeper_style()) mirrored = choice(row, look_side > -0.5f ? 9 : 8).mirrored;
  result.clip = ClipStart{clip, mirrored, fade, 1.0f, 0.0f, 0};
}

bool MoveRules::looks_away() const { return look_index != 0 && look_index != 5 && std::fabs(look_side) >= 33.75f && order.kind != 121; }

bool MoveRules::may_start() const {
  if (want == -1) return false;
  float near = look_elsewhere ? 0.1f : 0.2f;
  if (s.match.phase == 2 && !s.match.restart_waits) near = 0.5f;
  else if ((order.kind == 1 || order.kind == 2) && !s.settled) near = 0.2f;
  else if ((order.kind == 63 || order.kind == 77) && (style == 4 || style == 5)) near = 0.1f;
  else if (order.kind == 81 && (style == 2 || style == 4 || style == 5)) near = 0.2f;
  else if (order.kind == 82) near = 0.1f;
  if (near >= target_distance) return false;
  float most = 112.5f;
  if (s.settled) {
    const float share = target_distance > 0.5f ? (target_distance < 3.0f ? (target_distance - 0.5f) / 2.5f : 1.0f) : 0.0f;
    most = s.match.phase == 2 ? 67.5f : share * 45.0f + 67.5f;
  }
  const float ball = math::turn(math::wrapped_degrees(to_look), direction(p.position, ball_in(1)));
  if (std::fabs(ball) > 90.0f) most = 180.0f;
  return !look_elsewhere || look_side * look_side <= most * most;
}

bool MoveRules::at_close_ball() const { return order.kind == 5 && p.clip != 2852 && level(p.position, ball_in(20)) < 7.0f; }

// Back to plain standing from another way of standing.
void MoveRules::stand_again(float clip_fade, float fade) {
  m.now.style = style;
  m.time = m.limit = m.clip_time = 0.0f;
  m.fade = fade;
  start_standing(style < 8 ? standing_row() : kReadyRow, clip_fade);
  enter(MoveState::standing);
}

void MoveRules::stand_differently() {
  const int32_t row = standing_row(), clip = choice(row, kFacingColumn).clip;
  bool mirrored = random.chance(50);
  if (!keeper_style()) mirrored = std::fabs(look_side) <= 1.0f ? p.mirrored : choice(row, look_side > -0.5f ? 9 : 8).mirrored;
  start({clip, mirrored}, 0, 0.3f, static_cast<float>(random.below(5)) * 0.05f + 0.9f, 0.0f);
  const float length = static_cast<float>(blend_out(clip)) / rate();
  m.limit = static_cast<float>(random.below(3 * static_cast<int32_t>(rate()))) / rate() + 5.0f;
  m.limit = limited(length, 0.0f, m.limit);
  m.now.style = style;
  enter(MoveState::standing_differently);
  end_spin();
}

void MoveRules::turn_on_the_spot() {
  if (in_play() && (look_index == 4 || look_index == 9) && std::fabs(look_side) > 168.75f) {
    // A half turn goes past the ball.
    const float side = math::turn(p.facing, attention(false));
    if (std::fabs(side) > 22.5f && std::fabs(side) < 157.5f && !same_side(look_side, side)) {
      look_index = look_index == 4 ? 9 : 4;
      look_side = look_index == 4 ? -167.5f : 167.5f;
      to_look = facing - look_side;
    }
  }
  to_look = turned_towards(facing, to_look, 167.5f);
  int32_t row = kTurnOnTheSpotRows[static_cast<size_t>(style)];
  if (s.action == 74 || (style == 3 && (s.match.phase == 2 || s.match.ball_dead))) row = 1356;
  start(choice(row, kDirectionColumn[static_cast<size_t>(look_index)]), 0, 0.16666667f, 1.0f, 0.0f);
  m.goal = to_look;
  m.fade = 0.16666667f;
  m.now.style = style;
  enter(MoveState::turning_on_the_spot);
  end_spin();
}

void MoveRules::standing() {
  m.now.speed = 0.0f, m.now.speed_class = -1;
  if (!(m.time < m.limit)) {
    if (may_start()) return start_moving(false);
    if (looks_away()) return turn_on_the_spot();
    bool special = s.match.phase == 3 && s.match.restart == 6, keeps = false;
    if (special && s.match.phase_frames >= frames(60.0f)) special = random.below(frames(300.0f)) == 0 || (m.now.style != style && style == 4);
    if (special) {
      if (style == 4 || style == 5) special = keeps = s.goalkeeper;
      else special = style == 2;
    }
    if (special) {
      // Waiting for a penalty: catching breath, or getting ready to save it.
      m.now.style = style;
      m.time = m.limit = m.clip_time = m.fade = 0.0f;
      const bool before_goal = !(std::fabs(p.position.x) <= s.match.pitch.penalty_area_x - 0.4f) && std::fabs(p.position.z) < s.match.pitch.penalty_area_half_width;
      const int32_t row = keeps ? drawn(random, kKeeperBeforePenalty) : before_goal ? drawn(random, kBeforeRestartInArea) : drawn(random, kBeforeRestart);
      const anim::Choice clip = choice(row, turn_between(facing, to_look) > 0.0f ? 9 : 8);
      result.clip = ClipStart{clip.clip, clip.mirrored, 0.4f, 1.0f, 0.0f, 0};
      enter(keeps ? MoveState::keeper_before_penalty : MoveState::waiting_for_restart);
    } else {
      const bool close = at_close_ball();
      const int32_t row = style >= 8 ? kReadyRow : close ? 1443 : standing_row();
      if (m.now.style == style && !close) {
        const bool calm = std::fabs(look_side) < 11.25f && (style < 4 || style > 7 || style == 6);
        if (clip_frames >= blend_out(p.clip) && (calm || idle_clip(p.clip))) stand_differently();
      } else {
        m.now.style = style;
        m.time = m.limit = m.clip_time = 0.0f;
        m.fade = 0.25f;
        const int32_t clip = choice(row, kFacingColumn).clip;
        bool mirrored = random.chance(50);
        if (!keeper_style()) mirrored = std::fabs(look_side) <= 1.0f ? p.mirrored : choice(row, look_side > -0.5f ? 9 : 8).mirrored;
        result.clip = ClipStart{clip, mirrored, 0.25f, 1.0f, 0.0f, 0};
        enter(MoveState::standing);
      }
    }
  }
  if (order.kind == 121 || idle_clip(p.clip)) return;
  if (std::fabs(look_side) > 0.1f && std::fabs(look_side) < 135.0f) {
    const float most = m.limit > m.time ? 240.0f / rate() : 0.70833331f;
    result.facing = math::wrapped_degrees(limited(look_side, -most, most) + p.facing);
  }
}

void MoveRules::turning() {
  const anim::BodyTurn body = s.animation.info.turns.at(p.clip);
  const int32_t from = anim::match_frames(body.from, 1.0f, rate()), to = anim::match_frames(body.to, 1.0f, rate()), out = blend_out(p.clip), now = clip_frames;
  if (!p.spins && now >= from && now < (from + 2 * to) / 3) {
    const int32_t left = static_cast<int32_t>(static_cast<float>(to - now) / p.play_speed + 0.5f);
    if (std::fabs(turn_between(facing, m.goal)) / static_cast<float>(left) < 45.0f) result.spin = MoveResult::Spin{m.goal, left};
  }
  m.now.speed_class = -1, m.now.speed = 0.0f;
  if (may_start()) return start_moving(look_elsewhere);
  if (now < to && now < out) return;
  if (looks_away()) return turn_on_the_spot();
  if (now >= out) stand_again(0.2f, 0.2f);
}

void MoveRules::standing_otherwise() {
  m.now.speed_class = -1, m.now.speed = 0.0f;
  if (may_start()) return start_moving(false);
  if (m.clip_time >= m.fade) {
    if (looks_away()) return turn_on_the_spot();
    bool over = std::fabs(look_side) > 22.5f;
    if (!over && !(m.time < m.limit && m.now.style == style && clip_frames < blend_out(p.clip))) {
      if (style < 4 || style > 7 || style == 6) return stand_differently();
      over = true;
    }
    const bool close = at_close_ball();
    if (over || close) {
      const int32_t row = style >= 8 ? kReadyRow : close ? 1443 : standing_row();
      start_standing(row, 0.3f);
      m.now.style = style;
      m.time = m.limit = m.clip_time = 0.0f;
      m.fade = 0.2f;
      enter(MoveState::standing);
      end_spin();
    }
  } else if (want != -1 && look_elsewhere && looks_away()) {
    return turn_on_the_spot();
  }
  if (order.kind == 121) result.facing = math::wrapped_degrees(limited(look_side, -0.2361111f, 0.2361111f) + p.facing);
}

void MoveRules::waiting_for_restart() {
  m.now.speed_class = -1, m.now.speed = 0.0f;
  if (may_start()) start_moving(false);
  else if (m.now.style != style) stand_again(0.25f, 0.25f);
}

void MoveRules::keeper_waits() {
  m.now.speed_class = -1, m.now.speed = 0.0f;
  if (may_start()) start_moving(false);
  else if ((m.now.style != style && style != 4) || clip_frames >= blend_out(p.clip)) stand_again(0.3f, 0.25f);
}

// Outside of play the decision can ask for a gesture instead.
bool MoveRules::gesture() {
  if (in_play() || p.state == MoveState::gesture) return false;
  struct Gesture { int32_t slow, fast; };
  Gesture clips;
  switch (order.gesture) {
    case 34: clips = {452, 466}; break;
    case 35: clips = {377, 505}; break;
    case 36: clips = {449, 468}; break;
    case 37: clips = {320, 481}; break;
    case 38: case 47: clips = {249, 295}; break;
    case 39: case 48: clips = {378, 195}; break;
    case 40: case 49: clips = {448, 465}; break;
    case 41: case 50: clips = {420, 461}; break;
    default: return false;
  }
  const int32_t clip = last_kmh() > 13.5f ? clips.fast : clips.slow;
  start({clip, random.chance(50)}, 0, 0.3f, 1.1f, 0.5f);
  m.limit = limited(static_cast<float>(blend_out(clip)) / rate(), 0.0f, 2.0f);
  m.fade = 0.3f;
  m.now.style = style;
  enter(MoveState::gesture);
  end_spin();
  return true;
}

void MoveRules::gesturing() {
  m.now.speed_class = -1, m.now.speed = 0.0f;
  if (clip_frames >= blend_out(p.clip) - frames(30.0f) || m.time >= m.limit) stand_again(0.3f, 0.25f);
}

}  // namespace pes::match
