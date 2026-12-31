// What follows the touch of a save: he slides on, lies, gets up, and turns to where he wants to go with the ball.
#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_plans.h"
#include "match/ball_reach.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turned;

constexpr int32_t kInHurry = 4;       // MoveOrder::speed
constexpr float kNear = 1.0f, kFar = 6.25f;   // square metres
constexpr float kLine = 0.2f;         // metres that he stays inside the goal line
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

}  // namespace

bool SaveFrame::head_to_left() const { return math::turn(motion_.facing, to(s_.head_before)) < 0.0f; }   // 0x1407517F0

// 0 to 2: he lies, the ball safe under him (2) or not yet; 3, 4: he is still on his way; 5 and more: he is on his feet or comes to them by himself. 0x14081FC20
int32_t SaveFrame::ending() const {
  const int32_t clip = motion_.clip, now = played();
  const size_t cancels = info_.cancels.of(clip).size();
  int32_t stage = 0;
  if (now >= blend_out(clip) - 2) stage = 3;
  else if (cancels >= 2 && now >= cancel(clip, cancels - 1) - 2) stage = 2;
  else if (cancels > 0 && cancel(clip, 0) > 0 && now > cancel(clip, 0)) stage = 1;
  const int32_t lying = action_.kind == static_cast<int32_t>(SaveKind::catches) && stage < 3 ? 1 : 0;
  switch (save_ends(clip)) {
    case 0: return 4;
    case 1: return stage != 0 ? 5 : 4;
    case 2: return lying;
    case 3: return stage == 0 ? lying : 5;
    case 4: return stage >= 2 || (cancels == 1 && stage != 0) ? 5 : lying;
    case 6: return s_.head.y >= 0.5f * size_ && stage != 0 ? 5 : 2;
    case 7: return 3;
    default: return 5;
  }
}

Vec3 not_back(const Vec3& place, const Vec3& target) {
  const float ahead = direction(place, {0.0f, 0.0f, place.z}), by = math::turn(ahead, direction(place, target));
  if (std::fabs(by) <= 90.0f) return target;
  Vec3 beside = place;
  go(beside, wrapped_sum(ahead, by >= 0.0f ? 90.0f : -90.0f), level(place, target));
  return beside;
}

std::optional<float> SaveFrame::way_to_go() const {
  const Vec3& target = order_.move.target;
  if (!(square(target.x) + square(target.z) > kNear) || !(level_squared(motion_.position, target) > kNear)) return {};
  return to(not_back(motion_.position, target));
}

// 0x140753AD0 of a catch, 0x140744680 of a pick-up
bool SaveFrame::lets_go_for(int32_t action) const {
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  const auto cancels = info_.cancels.of(clip);
  if (action_.kind == kPicksUp) return now >= (cancels.empty() ? 0 : anim::match_frames(cancels.front().frame, kPickUpSpeed, rate_));
  if (action_.kind != static_cast<int32_t>(SaveKind::catches)) return false;
  if (action == kPunt && one_of(clip, {1999, 2000})) return now >= blend_out(clip);
  if (action == kKeeperThrow && ending() != 5 && !is_down_clip(clip)) return false;
  return cancels.size() >= 2 && now >= cancel(clip, cancels.size() - 1);
}

// The arms that have just played the ball do not meet it again.
void SaveFrame::lets_own_touch_pass() {
  if (!save_.arms_pass) return;
  action_.parts.let_through(BallParts::kArms);
  if (motion_.clip == 1568) action_.parts.let_through(part_bit(7));
  if (s_.match.touch_frame <= s_.match.frame - part_of_second(one_of(motion_.clip, {1508, 1527, 1596, 1678, 1689}) ? 10 : 15)) save_.arms_pass = false, action_.parts = {};
}

// Low over the ground he slides on in the way he flew.
void SaveFrame::slides_on(int32_t frames) {
  if (body_.glide.frame < body_.glide.frames || action_.kind == static_cast<int32_t>(SaveKind::snaps_under) || save_.hurries || save_.slides || save_.wanted.reach == 0 || frames <= 0) return;
  const float low = size_ * 0.25f;
  if (!(on_pitch_at(body_.stance.pelvis).y < low) || !(on_pitch_at(body_.stance.belly).y < low)) return;
  const float share = save_.wanted.height <= 6 ? 0.7f : 0.5f;
  const Vec3 step = mean_step(body_, 10);
  asked_.glide = BodyOrder::Glide{.to = motion_.position + scaled(step, static_cast<float>(frames) * share), .frames = frames, .first = step, .last = scaled(step, 0.8f * share)};
  save_.slides = true;
}

// 0x1406E9800. A glide that still runs counts without what it adds to each step.
Vec3 SaveFrame::slows_to(float kmh, int32_t frames) const {
  const Vec3 step = mean_step(body_, 1) - (body_.glide.frame < body_.glide.frames ? body_.glide.extra : Vec3{});
  return place_at_speed({motion_.position, motion_.facing, step, size_, rate_}, kmh, frames);
}

// 0x140757FB0
// shortcut: a foot led to the ball (0x1407615E0) is not ported; add it with the planted feet of goalkeepers (ME-B2).
void SaveFrame::after_touch(std::optional<int32_t>& next) {
  int32_t clip = motion_.clip, now = s_.clip_frames;
  const int32_t reach = save_.wanted.reach;
  const bool holds = holds_ball(), falls = action_.kind == static_cast<int32_t>(SaveKind::snaps_under);
  const SaveClip* const row = save_clip(clip);
  const BallOut out = holds ? BallOut{} : ball_runs_out();
  bool late = clip != 1335 && (save_.late || (holds && clip == 1360) || out.calm);
  if (row != nullptr && within(row->ends, 3, 4)) late = ending() == 5;
  if (save_.out_of_run) late = true;
  if (save_.hurries || clip == 1550) late = false;
  save_.late = late;

  const size_t cancels = info_.cancels.of(clip).size();
  int32_t until = blend_out(clip) - 1;
  if (cancels > 0 && !late) {
    until = cancel(clip, 0);
    if (cancels > 1 && now > until + 1) until = cancel(clip, cancels - 1);
  }
  const RecoilSituation gives = recoil();
  move_trunk(save_.recoil, gives, state_.random[static_cast<size_t>(s_.player)]);
  slides_on((late && cancels > 0 ? cancel(clip, 0) : until) - now);
  int32_t left = until - now;
  const bool soon = clip == 1678 && (opponent_time() < static_cast<int32_t>(rate_) || second_at_ball(state_, team_of(s_.player)) <= static_cast<int32_t>(rate_));
  if (((!holds && one_of(clip, {1380, 1382, 1384, 1386, 1393, 1408})) || ((soon || clip == 1483) && cancels < 2)) && left != 0) left -= (1 + soon) * static_cast<int32_t>(rate_ * 0.2f + 0.5f);

  move_arms(save_.recoil, gives, state_.random[static_cast<size_t>(s_.player)]);
  if (challenged(left) || (!save_.hurries && takes_over(round_the_post(rising(left))))) {
    save_.hurries = true;
    trunk_comes_back(save_.recoil, gives, left, true);
    save_.step = 6, save_.waits = -1;
    return;
  }
  if (takes(saves_again(changing(seconds()), true, state_.random[static_cast<size_t>(s_.player)]))) clip = motion_.clip, now = played();

  const int32_t end = ending();
  const bool on_feet = holds && end >= 5 && !late;
  bool over = false;
  if (left <= 0 || save_.hurries || on_feet) {
    over = true;
    if (end <= 2 && left > 0) over = !save_.out_of_run && !save_.hurries && reach < 4;
    if (left > 0 && (end == 4 || ((end == 2 || end >= 5) && !(save_.hurries && on_feet)))) over = false;
  }
  if (end >= 5 && !falls && !late) over = true;
  trunk_comes_back(save_.recoil, gives, left, over);
  if (end == 1 && holds) over = false;
  if (end == 0 && !holds && !one_of(clip, {1332, 1563, 1591, 1632}) && blend_out(clip) > now && !save_.long_dive && first_in_line(state_, team_of(s_.player)) != s_.player && opponent_time() > 2 * static_cast<int32_t>(rate_)) over = false;
  if (falls) {
    action_.parts.let_through(BallParts::kLegs | BallParts::kArms);
    if (clip == 1657 && left < part_of_second(4)) over = true;
  }
  if (!over) {
    if (left <= 0) return;
    const int32_t frames = std::min(left, part_of_second(4));
    if (!holds && action_.kind == static_cast<int32_t>(SaveKind::catches)) plays_at(1.2f, frames);
    else if (1.0f > s_.head.y || falls || now >= save_.left + part_of_second(2)) plays_at(1.0f, frames);
    else plays_at(reach == 0 ? 0.95f : 0.9f, 2);   // still in the air or on his feet
    return;
  }

  if (end == 2 && holds && clip != 1715 && order_.move.speed != kInHurry) {
    asked_.clip = ClipStart{.clip = 1715, .mirrored = head_to_left(), .fade = 0.2f};
  } else if (end < 5) {
    if (holds) return gets_up(end);
    if (end != 2) return gets_up_without_ball(end, out);
    asked_.clip = ClipStart{.clip = 2987, .mirrored = motion_.mirrored, .fade = 0.2f};
    save_.step = 6, save_.waits = -1;
  } else if (!holds && one_of(clip, {1622, 1623, 1624, 1658, 1659, 1679, 1680})) {
    stops(next);
  } else if (end == 5) {
    save_.step = 6, save_.waits = -1;
  }
}

// 0x140763560
// shortcut: he does not play for time (movements 1757 and 1758), because the state does not know the score; add it with the referee (slice E).
void SaveFrame::gets_up(int32_t end) {
  const PitchMeasures& pitch = s_.match.pitch;
  const Vec3 &at = motion_.position, &target = order_.move.target;
  float by = 180.0f;
  if (const std::optional<float> way = way_to_go(); way && std::fabs(at.x) > pitch.penalty_area_x + 2.0f) by = math::turn(motion_.facing, *way);
  if (std::fabs(by) > 135.0f) by = math::turn(motion_.facing, out_of_goal());
  const bool far = square(target.x) + square(target.z) >= kFar && level_squared(at, target) >= kFar && std::fabs(at.x - pitch.penalty_area_x) >= 2.0f && std::fabs(at.z - pitch.penalty_area_half_width) >= 2.0f;
  if ((end <= 1 || (end == 2 && far)) && on_pitch_at(body_.stance.belly).y < size_ * 0.7f) {
    const int32_t row = end == 2 ? 1752 : 1748 + 2 * far + head_to_left();
    const anim::Choice choice = setting_.animation.choices.at(row, closest_column(setting_.animation.choices, row, by));
    save_.later = choice.clip == 1996 && save_.wanted.reach <= 2 ? 0.2f : 0.0f;
    asked_.clip = ClipStart{.clip = choice.clip, .mirrored = choice.mirrored, .fade = 12.0f / rate_, .speed = 0.1f, .from = save_.later};
    action_.caught.mirrored = choice.mirrored;
    asked_.clip_speed = 0.1f;
    save_.waits = part_of_second(10);
  }
  save_.turn_frames = 0;
  save_.step = 4;
  const int32_t frames = frames_of(12.0f, rate_);
  const float half = s_.kmh * 0.5f;
  const Vec3 step = mean_step(body_, 1);
  Vec3 goal = slows_to(half, frames);
  if (const float over = std::fabs(goal.x) - (pitch.goal.line - kLine); over > 0.0f) goal.x -= std::copysign(std::min(over, 0.2f), goal.x);
  asked_.glide = BodyOrder::Glide{.to = goal, .frames = frames, .first = step, .last = scaled(math::unit(step), per_frame(std::min(half, 5.0f), rate_)), .settle = frames_of(6.0f, rate_)};
}

void SaveFrame::plays_at(float speed, int32_t frames) {
  const float from = asked_.clip ? asked_.clip->speed : motion_.play_speed, now = from + (speed - from) / static_cast<float>(frames);
  asked_.clip_speed = now;
  if (asked_.clip) asked_.clip->speed = now;
}

void SaveFrame::restart() {
  asked_.clip = ClipStart{.clip = motion_.clip, .mirrored = motion_.mirrored, .fade = 0.2f, .from = save_.later};
  if (save_.turn_frames > 0) asked_.spin = {.to = save_.turn_to, .frames = save_.turn_frames, .with_clip = true};
}

RiseSituation SaveFrame::rising(int32_t left) const {
  const size_t me = static_cast<size_t>(s_.player);
  const Stance& pose = body_.stance;
  const ContactMemory& met = state_.contacts[me];
  return {.around = s_, .motion = motion_, .contact = met, .kind = static_cast<SaveKind>(action_.kind), .seconds = seconds(), .left = left, .size = size_,
          .to_other = on_pitch(met.other) ? to(state_.motion[static_cast<size_t>(met.other)].position) : 0.0f, .step = mean_step(body_, 1), .target = order_.move.target,
          .meets = save_.meets, .reach = save_.wanted.reach, .opponent_time = opponent_time(), .pelvis_moved = on_pitch_at(pose.pelvis) - body_.pelvis_before, .belly = on_pitch_at(pose.belly),
          .left_hand = on_pitch_at(pose.left_hand), .right_hand = on_pitch_at(pose.right_hand), .left_foot = on_pitch_at(pose.left_foot), .right_foot = on_pitch_at(pose.right_foot),
          .gk_awareness = traits_.keeping.awareness, .holds = holds_ball(), .turns = body_.spin_frame < body_.spin_frames, .changed = save_.changed != 0, .run_over = save_.run_over != 0};
}

bool SaveFrame::takes_over(const Rise& rise) {
  motion_.position = motion_.position + rise.shift;
  if (rise.spin) asked_.spin = rise.spin;
  if (rise.glide) asked_.glide = rise.glide;
  if (rise.ends_spin) asked_.ends_spin = true;
  if (rise.clip) asked_.clip = rise.clip;
  return rise.clip.has_value();
}

bool SaveFrame::challenged(int32_t left) {
  if (!takes_over({.clip = when_challenged(rising(left))})) return false;
  return save_.changed = true;
}

// 0x14074DD30
void SaveFrame::up_with_ball(std::optional<int32_t>& next) {
  if (save_.waits > 0) {
    --save_.waits;
    return;
  }
  if (save_.waits == 0) save_.waits = -1, restart();
  if (order_.move.speed == kInHurry) plays_at(motion_.clip == 1997 ? 2.0f : 1.3f, 2);
  else plays_at(1.0f, 10);
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  const auto cancels = info_.cancels.of(clip);
  const bool behind = angle(motion_.facing, to(order_.move.target)) > 120.0f;
  int32_t last = blend_out(clip);
  if (!cancels.empty()) {
    bool early = is_down_clip(clip);
    if (clip == 1998) {
      const int32_t near = nearest_opponent(s_, motion_.facing, 100.0f, -180.0f, 180.0f);
      early = early || !on_pitch(near) || level(s_.players[static_cast<size_t>(near)].position, motion_.position) > 3.0f;
    }
    if (early && !behind) last = cancel(clip, 0);
    if (within(clip, 1363, 1365)) last = cancel(clip, cancels.size() - 1);
  }
  // Far outside the area he goes on at a run.
  const float runs_from = one_of(clip, {1996, 1999}) ? 0.3f : clip == 2000 ? 0.9f : 0.0f;
  if (runs_from > 0.0f && std::fabs(motion_.position.x) >= s_.match.pitch.penalty_area_x + 4.0f && std::fabs(seconds() - runs_from) < 0.03f && level_squared(motion_.position, order_.move.target) > kNear) {
    asked_.clip = ClipStart{.clip = 2001, .mirrored = motion_.mirrored, .fade = 0.2f, .from = 0.3f};
    return;
  }
  if (challenged(last - now)) return;
  if (now > last) stops(next), asked_.clip_speed = 0.5f;
  turn_to_target(now);
}

// 0x140759970. `frames`: the original gives the time that is left, or, while he gets up with the ball, the time that has passed.
void SaveFrame::turn_to_target(int32_t frames) {
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  if (!holds_ball() || within(clip, 1366, 1368) || within(clip, 1704, 1706) || within(clip, 2053, 2055) || one_of(clip, {1351, 1369, 1701, 1702, 1708, 2050, 2051})) return;
  const int32_t first = info_.cancels.of(clip).empty() ? blend_out(clip) : cancel(clip, 0);
  if ((clip == 2003 && now < first / 3) || (clip == 1997 && now < first - first / 7)) return;
  const float by = math::turn(motion_.facing, way_to_go().value_or(out_of_goal())) / static_cast<float>(std::max(1, frames));
  const float most = 3.0f * std::max(0.2f, std::min(1.0f, kmh_from(level({}, mean_step(body_, 20)), rate_) / 16.0f));
  motion_.facing = wrapped_sum(motion_.facing, limited(by, -most, most));   // at once; the turn of his movement comes on top (0x141EB56D0)
}

// How fast the movement he ends with plays.
void SaveFrame::plays_on(int32_t last, int32_t left) {
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  const bool down = is_down_clip(clip), hurries = save_.hurries != 0;
  constexpr float kFast = 1.2f;
  const bool in_air = !down && save_.start.jumps_from < now && now < save_.start.lands;
  if (!in_air && order_.move.speed == kInHurry && (!hurries || clip == 1997)) {
    const bool fast = (last > 2 * static_cast<int32_t>(rate_) && !s_.match.ball_dead) || (left <= part_of_second(6) && down && s_.kmh > 11.0f);
    return plays_at((fast ? kFast : 1.0f) + math::ramp_up(static_cast<float>(traits_.keeping.awareness), 40.0f, 99.0f) * 0.3f, 2);
  }
  if ((clip == 1471 || (hurries && !in_air)) && s_.kept.metres(s_.player) < 10.0f) return plays_at(kFast, 2);
  plays_at(1.0f, std::max(1, std::min(left, static_cast<int32_t>(rate_ * 0.3f + 0.5f))));
}

// 0x1407706A0
void SaveFrame::lies(std::optional<int32_t>& next) {
  if (save_.waits > 0) {
    --save_.waits;
    return;
  }
  if (save_.waits == 0) save_.waits = -1, restart();
  const MoveMatch& match = s_.match;
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  const bool holds = holds_ball(), down = is_down_clip(clip), catches = action_.kind == static_cast<int32_t>(SaveKind::catches);
  const float belly = on_pitch_at(body_.stance.belly).y;
  const int32_t end = ending();
  const auto cancels = info_.cancels.of(clip);
  bool early = match.phase == 1 || save_.is_to_play || (match.phase == 2 && !save_.hurries);
  if (within(clip, 1366, 1368) && (match.pitch.penalty_area_x + 0.3f > std::fabs(motion_.position.x) || std::fabs(motion_.position.z) > match.pitch.penalty_area_half_width - 0.3f)) early = false;
  if (order_.move.kind == 17 && (within(clip, 1985, 1987) || within(clip, 2008, 2010))) early = false;
  if (match.phase == 1 && !save_.is_to_play && clip == 1986 && turned(order_.move.target - motion_.position, against(motion_.facing)).z > 2.0f) early = false;
  if (within(clip, 2050, 2051) && (cancels.size() < 2 || now > cancel(clip, 1) || angle(motion_.facing, out_of_goal()) > 120.0f)) early = false;
  if (end == 5 && (size_ * 0.5f > s_.head.y || size_ * 0.7f > belly || clip == 1618 || clip == 1375)) early = false;
  if (down && match.phase != 2 && within(clip, 1978, 1980) && order_.move.speed == kInHurry && angle(to(order_.move.target), math::direction_degrees(mean_step(body_, 1))) < 30.0f) early = false;

  int32_t last = blend_out(clip);
  if (early) {
    const ContactMemory& met = state_.contacts[static_cast<size_t>(s_.player)];
    const bool bumped = met.pushed != 0 && met.depth > 0.05f;
    const bool at_second = one_of(clip, {402, 2023}) || bumped || (catches && !save_.hurries && !down);
    // Somebody else of his side is there first, and the others are far.
    const bool not_his = first_in_line(state_, team_of(s_.player)) != s_.player && match.touch_frame + static_cast<int32_t>(rate_) / 2 <= match.frame && opponent_time() > 2 * static_cast<int32_t>(rate_);
    if (within(clip, 1988, 1991) || one_of(clip, {1350, 2011}) || match.phase == 2 || (match.touch_restart != kPenaltyRestart && ((catches && !down && holds) || not_his))) save_.in_peace = true;
    if (cancels.size() == 1 || (!cancels.empty() && !at_second && !save_.in_peace)) last = cancel(clip, 0);
    else if (!cancels.empty()) last = cancel(clip, at_second ? 1 : cancels.size() - 1);
    if (clip == 1657) last -= part_of_second(4);
    if (clip == 2016) last -= static_cast<int32_t>(rate_ * 0.2f + 0.5f);
    if (within(clip, 2008, 2010) && size_ * 1.2f >= s_.head.y) last += static_cast<int32_t>(rate_ * 0.15f + 0.5f);
    if (!holds && clip == 1409 && s_.head.y >= size_ * 1.2f) last -= static_cast<int32_t>(rate_ * 0.4f + 0.5f);
  }
  int32_t left = last - now;
  const RiseSituation here = rising(left);
  if (takes_over(for_loose_ball(here))) {
    save_.changed = true;
    return;
  }
  if (takes_over({.clip = when_run_over(here)})) {
    save_.run_over = true;
    return;
  }
  if (const int32_t rest = blend_out(clip) - now; clip == 2015 && body_.spin_frame >= body_.spin_frames && rest > 0 && rest < static_cast<int32_t>(rate_) / 2)
    asked_.spin = {.to = turned_towards(motion_.facing, s_.kept.to_ball(s_.player), 48.0f / rate_ * static_cast<float>(2 * rest)), .frames = rest, .with_clip = true};
  if (left > 0) plays_on(last, left);
  if (holds && match.phase != 9 && ending() == 5 && order_.move.speed != 0 && !within(clip, 2050, 2051) && clip != 1361) left -= static_cast<int32_t>(rate_ * 0.2f + 0.5f);  // he is to go somewhere
  if (left <= 0) {
    stops(next);
    // The rest of the movement at the speed of the run that follows.
    const float runs = within(clip, 1973, 1975) || one_of(clip, {1978, 1980}) || within(clip, 1985, 1987) || within(clip, 2008, 2010) ? 16.0f : clip == 1979 ? 28.0f : s_.kmh;
    asked_.clip_speed = std::fmin(1.5f, std::fmax(0.8f, runs / s_.kmh));
  }
  turn_to_target(left);
}

}  // namespace pes::match
