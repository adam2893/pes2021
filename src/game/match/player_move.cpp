#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr float kLowPace = 0.22500001f;
constexpr float kLow = 1.235f, kLowAfter17 = 1.46f;  // metres for a player of 180 cm
}  // namespace

// Seconds into a clip at which it may be entered while running (0x1406B97D0).
float entry_seconds(int32_t clip) {
  switch (clip) {
    case 43: case 2845: case 2999: case 3146: case 3150: case 1753: case 1772: case 1775: return 0.2f;
    case 31: case 1764: case 1766: case 1767: return 0.3f;
    case 35: case 38: case 70: case 1739: case 1743: case 1756: case 2830: case 2835: case 2839: case 2840: case 2843: case 2844: case 2853: case 2856: case 2857: case 2860:
    case 2878: case 3148: case 3196: return 0.1f;
    case 36: case 2838: case 3002: case 3003: case 3004: case 3077: return 0.25f;
    case 39: case 3011: return 0.5f;
    case 69: case 2829: case 2836: case 2842: case 2862: case 2864: case 2865: case 2870: return 0.15f;
    case 2833: return 0.35f;
    case 2846: case 2855: case 2859: case 2869: case 2877: return 0.05f;
    case 3620: case 3625: case 3627: return 0.6f;
    default: return 0.0f;
  }
}

int32_t MoveRules::direction_index(float angle) {
  constexpr float kLimits[] = {-180.0f, -157.5f, -112.5f, -67.5f, -22.5f, 0.0f, 22.5f, 67.5f, 112.5f, 157.5f, 180.0f};
  constexpr int32_t kIndex[] = {9, 8, 7, 6, 5, 0, 1, 2, 3, 4};
  for (size_t i = 0; i < 10; ++i) {
    if (angle >= kLimits[i] && kLimits[i + 1] >= angle) return kIndex[i];
  }
  return 0;
}

float MoveRules::last_kmh() const {
  const Vec3 v = last_step();
  return kmh_from(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z), rate());
}

int32_t MoveRules::blend_out(int32_t clip) const { return anim::match_frames(s.animation.info.ends.at(clip).blend_out, 1.0f, rate()); }

float MoveRules::seconds_to_leave(int32_t clip, float speed) const {
  if (clip >= anim::kNoClip) return 0.0f;
  const auto cancels = s.animation.info.cancels.of(clip);
  const int32_t at = cancels.empty() ? blend_out(clip) : anim::match_frames(cancels.front().frame, 1.0f, rate());
  return static_cast<float>(at) / rate() / speed;
}

float MoveRules::way_to_leave(int32_t clip) const {
  if (clip >= anim::kNoClip) return 0.0f;
  const auto cancels = s.animation.info.cancels.of(clip);
  const anim::Point& way = cancels.empty() ? s.animation.info.ends.at(clip).way_at_blend_out : cancels.front().way;
  const float x = way.x * 0.01f, z = way.z * 0.01f;
  return std::sqrt(z * z + x * x) * s.runner.body;
}

void MoveRules::start(anim::Choice clip, int32_t how, float fade, float speed, float from) {
  m.limit = seconds_to_leave(clip.clip, speed);
  m.fade = fade;
  m.time = m.clip_time = 0.0f;
  result.clip = ClipStart{clip.clip, clip.mirrored, fade, speed, from, how};
}

float MoveRules::pace_for(bool exact, int32_t speed_class, float kmh) const {
  if (exact) return pace_of_class(speed_class, style);
  return speed_class == 0 && keeper_style() ? 0.0f : pace_of_speed(kmh, s.runner.body, style);
}

bool MoveRules::reacting() const {
  if (s.player > 21 || !in_play()) return false;
  if (s.match.frame - s.match.touch_frame >= frames(40.0f)) return false;
  const int32_t kind = s.match.touch_kind;
  return (s.match.touch_player != s.player && kind >= 9 && kind <= 14) || kind == 13 || kind == 10;
}

// Which kind of run: tired, in a hurry, at the ball.
RunSet MoveRules::run_set(bool calm) const {
  if ((s.action == 74 || !in_play()) && s.match.relaxed_except != s.player) return RunSet::relaxed;
  if (s.player <= 21 && s.runner.energy < 20) return RunSet::tired;
  if (s.action == 74) return RunSet::normal;
  const float now = m.pace, top = highest_pace(s.runner), wanted = pace_for(order.exact, want, want_kmh);
  RunSet set = RunSet::normal;
  if ((wanted > now + 0.15f || (want == 3 && order.exact)) && top * 0.895f > now && !calm) {
    if (order.kind == 2 || order.kind == 5 || order.kind == 51 || order.kind == 52 || order.kind == 62) {
      set = RunSet::near_ball_sprint;
      if (top * 0.825f > now) return set;
    }
  }
  if (order.kind == 5 && order.exact && in_play()) {
    const Vec3 ball = ball_in(frames(20.0f));
    if (std::fabs(math::turn(p.facing, direction(p.position, ball))) < 45.0f && level(p.position, ball) < 3.0f && s.height / 100.0f * 0.5f > ball.y) {
      const float way = level(ball_in(2), ball_in(1));
      if (kmh_from(way, rate()) < 16.0f) return RunSet::adjust;
      if (std::fabs(turn_between(p.facing, s.match.ball_way)) > 45.0f) return RunSet::adjust;
    }
  }
  return set;
}

void MoveRules::start_run(int32_t foot, bool calm) {
  m.now.speed_class = limited(m.now.speed_class, 0, 3);
  m.now.speed = limited(m.now.speed, 5.0f, 28.0f);
  if (p.state != MoveState::starting && p.state != MoveState::stopping_run && p.state != MoveState::stopping_walk) {
    m.pace = limited(pace_for(m.now.exact, m.now.speed_class, m.now.speed), 0.0f, highest_pace(s.runner) * 0.95f);
  }
  const RunSet set = run_set(calm);
  m.run_set = set;
  want = limited(want, 0, 3);
  const size_t clip = m.pace < kLowPace ? 0 : m.pace < 0.4f ? 1 : m.pace < 0.7f ? 2 : 3;

  // The stride goes on where the clip before left it.
  const bool left = foot == 1 || foot == 2, late = foot == 1 || foot == 3;
  m.foot = left;
  bool mirrored = left, other_side = false;
  if (set == RunSet::sideways_mirrored || set == RunSet::sideways_low_mirrored || set == RunSet::sideways_sprint_mirrored) mirrored = true, other_side = !left;
  else if (set == RunSet::sideways || set == RunSet::sideways_low || set == RunSet::sideways_sprint) mirrored = false, other_side = left;
  const float phase = other_side ? (late ? 0.25f : 0.5f) : (late ? 0.75f : 0.0f);

  m.limit = 0.1f;
  m.time = m.clip_time = m.fade = 0.0f;
  m.now.direction = 0;
  enter(MoveState::running);
  float fade = 0.3f;
  if (std::fabs(math::turn(p.facing, p.body_facing)) < 45.0f && s.head.y > s.height / 100.0f - s.height / 180.0f * 0.4f) {
    const Vec3 left_foot = from_body(s.left_foot), right_foot = from_body(s.right_foot);
    if (left_foot.x < 0.35f && left_foot.x > -0.1f && right_foot.x < 0.1f && right_foot.x > -0.35f) fade = 0.16666667f;
  }
  m.now.style = style;
  result.clip = ClipStart{kRunClips[static_cast<size_t>(set)][clip], mirrored, fade, 1.0f, 0.0f, 0, set, phase};
  end_spin();
}

bool MoveRules::runs_sideways() const {
  return (m.run_set >= RunSet::sideways && m.run_set <= RunSet::sideways_low_mirrored) || m.run_set == RunSet::sideways_sprint || m.run_set == RunSet::sideways_sprint_mirrored;
}

Vec3 MoveNeighbour::expected_step(float rate) const {
  if (std::fabs(kmh - kStandingKmh) > 0.001f) return step;
  const float length = 0.69444442f / rate;
  return {math::table_sine(facing, length), 0.0f, math::table_sine(facing + 90.0f, length)};
}

int32_t nearest_opponent(const MoveSituation& situation, float facing, float metres, float from, float to, bool on_ground) {
  for (const MoveOpponent& o : situation.opponents) {
    if (o.player > 21) continue;
    if (o.distance_squared > metres * metres && metres > 0.0f) return 255;
    if (o.down && !on_ground) continue;
    const float side = std::fabs(math::turn(facing, math::wrapped_degrees(o.way)));
    if (from <= side && side <= to) return o.player;
  }
  return 255;
}

int32_t foot_after(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t frames, float rate) {
  const auto steps = animation.info.steps.of(clip);
  int32_t foot = 0;
  for (size_t i = 0; i < steps.size(); ++i) {
    if (anim::match_frames(steps[i].frame, 1.0f, rate) >= frames) {
      foot = steps[i].foot;
      break;
    }
    if (i + 1 == steps.size()) foot = (steps[i].foot + 1) % 4;
  }
  return mirrored ? (foot + 2) % 4 : foot;
}

float faster_when_small(float body) {
  // 0x1425E3790
  constexpr std::array<float, 31> kShare = {1.0f, 0.965f, 0.935f, 0.9f, 0.865f, 0.835f, 0.8f, 0.765f, 0.735f, 0.7f, 0.665f, 0.635f, 0.6f, 0.565f, 0.535f, 0.5f,
                                            0.465f, 0.435f, 0.4f, 0.365f, 0.335f, 0.3f, 0.265f, 0.235f, 0.2f, 0.165f, 0.135f, 0.1f, 0.065f, 0.035f, 0.0f};
  const float tall = body > 0.9166f ? body < 1.0833f ? (body - 0.9166f) / 0.1667f : 1.0f : 0.0f;
  return kShare[static_cast<size_t>(limited(static_cast<int32_t>(tall * 30.0f), 0, 30))] * 0.175f;
}

int32_t turn_class(float turn) {
  static constexpr float kLimits[] = {-180.0f, -168.0f, -150.5f, -132.0f, -110.5f, -80.0f, -60.5f, -34.0f, -15.5f, 0.0f,
                                      15.5f,   34.0f,   60.5f,   80.0f,   110.5f,  132.0f, 150.5f, 168.0f, 180.0f};
  for (int32_t i = 0; i < 18; ++i)
    if (turn >= kLimits[i] && turn <= kLimits[i + 1]) return i;
  return 9;
}

int32_t closest_column(const anim::ClipChoices& choices, int32_t row, float side) {
  float nearest = 360.0f;
  int32_t column = 9;
  for (int32_t i = 0; i < 18; ++i) {
    if (choices.at(row, i).clip < 0) continue;
    const float way = i == 8 ? -0.001f : i == 9 ? 0.001f : static_cast<float>(i <= 8 ? i : i - 1) * 22.5f - 180.0f;
    if (const float off = std::fabs(side - way); nearest > off) column = i, nearest = off;
  }
  return column;
}

int32_t nearest_column(const anim::ClipChoices& choices, int32_t row, float side) {
  const int32_t column = turn_class(side);
  return choices.at(row, column).clip >= 0 ? column : closest_column(choices, row, side);
}

int32_t column_beside(const anim::ClipChoices& choices, int32_t row, int32_t from) {
  for (int32_t n = 1; n <= 9; ++n)
    for (const int32_t step : {n, -n})
      if (const int32_t column = (from + (from < 9 ? step : -step) + 18) % 18; choices.at(row, column).clip >= 0) return column;
  return 9;
}

float slow_fade(const PlayerMovement& p, const MoveSituation& s, const std::array<int32_t, 2>& frames_since, float fade) {
  const float rate = s.match.rate;
  float slow = 1.0f;
  if (s.head.y > kBodyHeights[4] * (s.height / 180.0f)) {
    const float across = math::ramp_up(std::fabs(math::turn(p.facing, p.body_facing)), 22.5f, 45.0f);
    const float since = static_cast<float>(rate <= static_cast<float>(frames_since[1]) ? frames_since[0] : frames_since[1]);
    slow = std::max(math::ramp_down(since, rate * 0.25f, rate), across);
  }
  return (1.0f - slow) * fade + slow * 0.3f;
}

int32_t MoveRules::last_foot() const { return foot_after(s.animation, p.clip, p.mirrored, clip_frames, rate()); }

// Where he looks for the choice of the side of a half turn: at the ball, unless nobody has it and the look point is clearly to one side.
float MoveRules::attention(bool by_kind) const {
  const float ball = direction(p.position, ball_in(frames(20.0f))), side = std::fabs(turn_between(facing, to_look));
  const bool elsewhere = !ball_is_held() && side > 22.5f && side < 157.5f;
  const bool kind = by_kind && (order.kind == 47 || (order.kind >= 29 && order.kind <= 31));
  return kind || elsewhere ? math::wrapped_degrees(to_look) : ball;
}

// While the ball is dead players slow down some time after its last touch.
bool MoveRules::only_trots() const {
  if (s.action == 74 || !in_play() || !s.match.ball_dead || order.speed <= 2 || s.runs_on) return false;
  int32_t wait = frames(45.0f);
  if (order.kind == 5) {
    const int32_t dead = std::max(0, s.match.dead_until - s.match.frame);
    wait = static_cast<float>(dead) >= s.frames_left - static_cast<float>(frames(90.0f)) ? frames(120.0f) : frames(60.0f);
  }
  return s.match.frame - s.match.touch_frame > wait;
}

MoveRules::MoveRules(const MoveOrder& o, PlayerMovement& motion, const MoveSituation& situation, MatchRandom& r) : order(o), p(motion), s(situation), random(r) {
  clip_frames = s.clip_frames;
  int32_t speed = order.speed;  // 0 to 4
  if (only_trots()) speed = 2, want_kmh = 11.0f;
  else want_kmh = order.kmh, speed = speed == 5 ? 3 : speed;
  style = order.style == 8 ? 2 : order.style;
  look_elsewhere = order.look_elsewhere;
  sharp = order.sharp;
  target_distance = level(p.position, order.target);
  route_distance = order.route_points != 0 ? level(p.position, order.route_end) : target_distance;
  const float moves = math::direction_degrees(last_step()), kmh = last_kmh();

  // A moving player judges the directions from where he will be in a tenth of a second.
  Vec3 place = p.position;
  if ((std::fabs(turn_between(moves, direction(p.position, order.target))) > 22.5f || target_distance > 1.0f) && kmh > 8.0f) {
    place = plus(p.position, static_cast<float>(frames(6.0f)), last_step());
  }
  Vec3 look = order.look_at;
  if (level(place, look) < 0.2f) look = ball_in(frames(4.0f));
  to_target = direction(place, target_distance <= 0.0f ? ball_in(frames(8.0f)) : order.target);
  to_look = direction(place, look);
  facing = p.facing;
  const bool changing = p.state == MoveState::walking && p.state_before == MoveState::changing_walk && p.memory.limit > p.memory.time;
  running = math::wrapped_degrees(kDirectionAngle[static_cast<size_t>((changing ? p.memory.before : p.memory.now).direction)] + facing);
  switch (p.state) {
    case MoveState::running: if (s.action_frames < frames(12.0f)) running = moves; break;
    case MoveState::entering: case MoveState::stopping_run: case MoveState::stopping_walk: case MoveState::walk_to_run: case MoveState::run_to_side_steps:
    case MoveState::other_side_steps: case MoveState::changing_walk: case MoveState::falling: case MoveState::starting: case MoveState::sharp_turn: case MoveState::speeding_up:
    case MoveState::slowing_down: running = moves; break;
    default: break;
  }
  turn = turn_between(running, to_target);
  if (s.match.scene != 11 && (((style == 4 || style == 5) && speed < 3) || ((order.kind == 51 || order.kind == 52 || order.kind == 2) && !look_elsewhere && style <= 1 &&
                                                                               speed <= 3 && speed != 0 && p.state != MoveState::entering))) look_elsewhere = true;
  if (look_elsewhere && keeper_style() && speed < 4 && std::fabs(turn_between(to_target, to_look)) < 22.5f) look_elsewhere = false;
  target_side = turn_between(facing, to_target);
  look_side = turn_between(facing, to_look);
  target_index = direction_index(target_side);
  turn_index = direction_index(turn);
  look_index = direction_index(look_side);
  want = speed >= 1 && speed <= 4 ? speed - 1 : -1;

  const float size = std::fabs(turn);
  bool turns = false;
  switch (order.kind) {
    case 1: case 16: case 29: case 30: case 31: case 32: case 33: case 36: case 37: case 38: case 39: case 40: case 47: case 112: case 114: turns = speed > 0; break;
    case 2: turns = speed > 1 && size > 67.5f; break;
    case 5: if (!(size > 67.5f)) break; [[fallthrough]];
    case 50: case 51: case 52: case 53: case 54: case 62: case 63:
      if (speed == 4) turns = target_distance > math::ramp_up(kmh, 11.0f, 22.0f) * 2.0f + 2.0f;
      else if (speed == 3) turns = target_distance > 2.5f;
      else turns = speed == 1 || speed == 2;
      break;
    default: break;
  }
  if (turns) sharp = 1;
  m = p.memory;
  if (!(s.playing_pace < 0.0f)) m.pace = s.playing_pace;
}

// Out of an action with the ball or a fall.
void MoveRules::entering() {
  m.time = 0.0f, m.limit = 0.05f, m.clip_time = m.fade = 0.0f;
  const Vec3 ahead = math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing)));
  const float kmh = kmh_from(ahead.z, rate()), share = kmh > 0.0f ? (kmh >= 28.0f ? 1.0f : (kmh - 0.0f) / 28.0f) : 0.0f;
  m.pace = share > 0.7f ? 0.7f : std::max(0.15f, share);
  const float size = std::fabs(turn);
  const auto done = [&] {
    const bool low = s.height / 180.0f * (s.last_action == 17 ? kLowAfter17 : kLow) >= s.head.y;
    if (result.clip) result.clip->fade = s.blends_slowly || s.last_action == 80 || low ? 0.4f : 0.2f;
  };
  if (s.speed_class == 0 || style == 7 || (size > 90.0f && s.speed_class < 2)) {
    if (may_start()) {
      m.now.speed_class = -1, m.now.speed = 0.0f;
      start_moving(false);
    } else {
      m.limit = 0.0f, m.fade = 0.2f;
      start_standing(style < 8 ? standing_row() : 1441, 0.2f);
      m.now.speed_class = -1, m.now.speed = 0.0f, m.now.style = style;
      enter(MoveState::standing);
      end_spin();
    }
    return done();
  }
  const float drift = turn_between(facing, running), drifts = std::fabs(drift), top = highest_pace(s.runner);
  if (drifts < 22.5f && look_elsewhere && size > 22.5f && run_to_side((top - 0.6f) * 0.5f)) return;
  if (drifts < 67.5f && (!look_elsewhere || kmh > 22.0f || s.speed_class == 4 || (route_distance < 0.7f && kmh > 8.0f && s.speed_class > 2))) {
    m.run_set = RunSet::normal;
    m.foot = s.foot == 1 || s.foot == 2;
    m.now.style = style;
    m.limit = m.fade = 0.0f;
    if (s.speed_class == 4 && kmh > 22.0f) m.now.speed_class = 3, m.now.speed = 28.0f;
    else if (s.speed_class >= 3 && s.speed_class <= 4 && kmh > 11.0f) m.now.speed_class = 2, m.now.speed = 16.0f;
    else if (s.speed_class >= 2 && s.speed_class <= 4 && kmh > 5.0f) m.now.speed_class = 1, m.now.speed = 11.0f;
    else m.now.speed_class = 0, m.now.speed = 5.0f;
    start_run(s.foot, false);
    return done();
  }
  end_spin();
  if (drifts > 67.5f && size > 22.5f) {
    judge_speed(last_kmh(), 8.0f);
    if (side_to_run()) return;
  }
  const int32_t index = direction_index(drift), column = kDirectionColumn[static_cast<size_t>(index)];
  const float v = last_kmh();
  const int32_t speed = v >= 8.0f || s.speed_class >= 3 ? (v < 16.0f && s.speed_class < 3 ? 1 : 2) : 0;
  const int32_t as = style <= 1 ? 2 : style == 4 ? 5 : style;
  int32_t row = kWalkRows[static_cast<size_t>(speed)][static_cast<size_t>(as)];
  const bool back = straight_back(column);
  if (back && row == 1338) row = random.chance(50) ? 1339 : 1338;
  else if (back && row == 1346) row = random.chance(20) ? 1347 : 1346;
  else if (row == 1326) row = 1328;
  const anim::Choice clip = choice(row, column);
  m.foot = index < 5;
  m.now.speed = m.before.speed = v;
  m.now.speed_class = m.before.speed_class = speed;
  m.now.direction = index;
  start(clip, 0, 0.3f, start_playback_speed(s.runner.body), entry_seconds(clip.clip));
  m.time = m.limit = 0.0f;
  m.now.style = as;
  enter(MoveState::walking);
  done();
}

void MoveRules::step() {
  m.time = 1.0f / rate() + m.time;
  m.clip_time = 1.0f / rate() + m.clip_time;
  if (gesture()) return;
  switch (p.state) {
    case MoveState::entering: return entering();
    case MoveState::standing: standing(), result.way = p.facing; return;
    case MoveState::turning_on_the_spot: turning(), result.way = p.facing; return;
    case MoveState::running: running_on(), result.way = to_target; return;
    case MoveState::walking: walking(), result.way = to_target; return;
    case MoveState::changing_walk: changing_walk(), result.way = to_target; return;
    case MoveState::stopping_run: return stopping_run();
    case MoveState::starting: return starting();
    case MoveState::stopping_walk: return stopping_walk();
    case MoveState::speeding_up: return speeding_up();
    case MoveState::slowing_down: return slowing_down();
    case MoveState::sharp_turn: return sharp_turn();
    case MoveState::walk_to_run: return walk_to_run();
    case MoveState::run_to_side_steps: return run_to_side_steps();
    case MoveState::other_side_steps: return other_side_steps();
    case MoveState::turning_into_run: return turning_into_run();
    case MoveState::run_to_walk: return running_into_walk();
    case MoveState::standing_differently: return standing_otherwise();
    case MoveState::falling: return falling();
    case MoveState::waiting_for_restart: waiting_for_restart(), result.way = p.facing; return;
    case MoveState::set_piece_taker_waits: taker_waits(), result.way = p.facing; return;
    case MoveState::along_the_line: stepping_along_the_line(), result.way = to_target; return;
    case MoveState::gesture: gesturing(), result.way = p.facing; return;
    default: return;
  }
}

}  // namespace pes::match
