// What a goalkeeper does next: goes on, joins another gait with a clip made for it, sets off, turns back, turns on the spot or stops. 0x14070AB60
#include "match/keeper_move_rules.h"
#include "match/kick_motion.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kToBall = 5, kStays = 17;   // MoveOrder::kind
constexpr int32_t kFreeKick = 5;              // MoveMatch::restart
constexpr int32_t kIdle = 1834, kIdleReady = 2871;
bool sets_off_quickly(int32_t clip) { return one_of(clip, {3658, 1060, 1860}); }
}  // namespace

void KeeperRules::choose() {
  next_step();
  stepping = next;
  if ((k.clip != kNone || !may_sprint) && order.kind != kStays && !(std::fabs(clip_turn) > 0.0f && turn_ends > played) && !reverses) {
    if (find_link(order.kind == 63 && opponent < 25.0f)) return;
    if (k.clip != kNone && k.clip == k.clip_before && k.direction != k.direction_before) {
      stops_first = true;
    } else if (!stands) {
      const bool can_go_on = way_off <= 60.0f || faces_off <= 100.0f || k.ahead_only;
      if (!can_go_on || (way_off > 135.0f && faces_off < 45.0f && (between || kmh > 5.0f))) stops_first = true;
    }
  }

  bool chosen = false;
  if ((kmh < 5.0f || stands) && share > 0.0f && !brakes) chosen = starts_quickly() || run_off();
  if (reverses && !chosen) turn_back(), chosen = true;
  if (turns_here && !chosen && distance < 1.5f && (kmh < 5.0f || (stands && kmh < 11.0f)) && (distance < 0.5f || faces_off > 60.0f) && !one_of(p.clip, {1780, 1858}) &&
      order.kind != kStays && faces_off > 30.0f) {
    turn_here(), chosen = true;
  }
  const bool on = passes(), goes_on = (!on && share > 0.0f && !stops_first && (!stands || next != kNone)) ||
                                      (brakes && (way_off <= 67.5f || kmh <= 8.0f) && way_off <= 135.0f) || chosen;
  if (!goes_on) stop(on);

  if (next == 1864 && faces_off > 20.0f && distance < 1.5f) next = faces_side <= 0.0f ? 3699 - (mirrored ? 1 : 0) : 3698 + (mirrored ? 1 : 0);
  if (!in(rows.stopping[3], next) && !turns_here && turns_back(p.clip) && played < blend_out && way_off < 45.0f) next = kNone;
}

// Clips for a start in a hurry: to a ball that will be there soon, or to a penalty (probable).
bool KeeperRules::starts_quickly() {
  const int32_t owner = s.match.ball_owner;
  const bool owner_kicks = owner <= 21 && one_of(s.players[static_cast<size_t>(owner)].action, {8, 9, 10, 94});
  bool quick = !upright && distance > 1.6f && plan_distance < 2.5f && !may_sprint && v.ball_distance < 20.0f && !owner_kicks && !s.team_has_ball &&
               v.rival_arrives >= static_cast<float>(second() / 3);
  if (s.match.touch_restart == kFreeKick && may_sprint) quick = true;
  if ((order.keeper_quick_start || (!upright && quick)) && share >= 1.0f && distance > 1.0f && one_of(direction, {0, 2, 6})) {
    next = direction == 0 ? (v.ball_distance < 10.0f ? 3658 : v.ball_distance < 15.0f ? 1060 : 4205) : plan_distance < 2.0f ? 4210 : 1860;
  } else if (s.match.restart == kFreeKick && v.taker <= 21 && v.taker_touch != 0 && share >= 1.0f && distance > 0.5f && one_of(direction, {2, 6})) {
    next = 4210;
  } else {
    return false;
  }
  mirrored = direction == 6, latest = 0.2f;
  return true;
}

bool KeeperRules::run_off() {
  const bool runs = v.rival_arrives < static_cast<float>(second() / 3) || beyond_line(heading(static_cast<float>(direction) * 45.0f + p.facing, 3.0f).x + p.position.x) ||
                    !may_sprint || used < 2;
  if ((runs && used < 2) || turns_back(k.clip) || angle(faces, p.facing) > 45.0f || runs_off(p.clip) || sprints_off(p.clip) || upright || k.link_kind == 5) return false;
  next = (!runs && direction != 4 ? rows.into_sprint : rows.into_run)[static_cast<size_t>(direction)];
  mirrored = direction == 0 ? p.mirrored : direction == 4 ? turn_between(faces, p.facing) >= 0.0f : direction > 4;
  latest = 0.2f;
  return true;
}

// He goes back the way he came without turning round.
void KeeperRules::turn_back() {
  const size_t speed = sprints ? 2 : kmh > 5.0f && kmh < 11.0f ? 0 : 1;
  const int32_t to = k.direction >= 0 ? (k.direction + 4) % 8 : direction;
  next = rows.turning_back[speed][static_cast<size_t>(to)];
  mirrored = to <= 4;
  if (next == 4198) mirrored = !mirrored;
  if (to == 0 || to == 4) mirrored = p.mirrored;
  latest = 0.2f;
}

void KeeperRules::turn_here() {
  next = faces_off > 135.0f ? 4209 : faces_off > 90.0f ? 1859 : faces_off > 45.0f ? 1858 : 4208;
  mirrored = same_side(faces_side, turn_of(next, false)) == false;
  latest = 0.2f;
}

// He brakes but keeps going.
bool KeeperRules::passes() const {
  bool on = used <= 0 && faces_off < 90.0f && kmh > 13.5f && (!stops_first || s.team_has_ball);
  if (kmh > 11.0f) {
    if (used <= 0 && distance > 0.5f && (way_off < 45.0f || (order.kind != kToBall && way_off < 90.0f))) on = true;
    if (!stops_first && gait < 4 && way_off < 45.0f && distance < 1.5f) on = true;
  }
  return on && !brakes && !was_called && !stands && !beyond_line(heading(way_now, 2.0f).x + p.position.x);
}

void KeeperRules::stop(bool on) {
  latest = 0.3f;
  const int32_t way = octant(way_own);
  int32_t speed = kmh > 22.0f || (kmh > 16.0f && sprints) ? 3 : kmh > 13.5f ? 2 : kmh > 8.0f ? 1 : 0;
  if (sprints && kmh > 13.5f) speed = 3;
  if (on) speed = std::max(speed, 2);
  if (stands) speed = 0;
  if (sprints_off(p.clip) && kmh > 13.5f) speed = 3;
  if (sets_off_quickly(p.clip)) speed = 1;
  next = kNone;
  if (speed != 0 || kmh < 8.0f) {
    const auto g = static_cast<size_t>(speed), d = static_cast<size_t>(way);
    if (on || (!brakes && way_off < 90.0f && (speed >= 2 ? distance > 0.4f && (way <= 4 || way_off < 60.0f) : distance > 1.0f))) next = rows.braking[g][d];
    if (next == kNone) next = rows.stopping[g][d];
    mirrored = way > 4;
  }

  const bool stays = used == 0 && (stops_first || one_of(next, {kIdleReady, kIdle})) && stand();
  if (way == 0 || way == 4 || stays) mirrored = p.mirrored;
  if (next == 3756) mirrored = own(heading(p.body_facing, 1.0f)).x < 0.0f;
  if (!(share > 0.0f && way_off <= 90.0f && faces_off <= 135.0f) && (k.direction == 0 || std::fabs(turn_between(way_now, p.facing)) < 22.5f) && kmh > 8.0f &&
      faces_off > 60.0f && s.match.pitch.goal.line - 1.0f > std::fabs(p.position.x)) {   // out of a run ahead he stops with a turn
    next = kmh < 12.0f ? 3009 : kmh < 25.0f ? 3054 : 3106;
    mirrored = faces_side <= 0.0f;
    latest = 0.2f;
  }
}

// The clip in which he stands, by where play is. False: he does not stand yet.
bool KeeperRules::stand() {
  bool stays = false, relaxed = false;
  const Vec3& place = s.match.play_place;
  const float away = level(p.position, place);
  if (next == kIdle) {
    stays = true;
    if (style == 4) {
      next = 1747;
      if (v.taker <= 21 && v.taker_action == kPenalty && v.taker_touch != 0 &&
          static_cast<float>(second()) * 1.5f + static_cast<float>(v.taker_frame) >= static_cast<float>(v.taker_touch)) {
        next = one_of(p.clip, {3989, 3990}) ? p.clip : 3989 + (random.either_way(10) >= 5 ? 1 : 0);
      }
    } else if (style == 6) {
      relaxed = true;
    } else {
      next = away < 5.0f ? 1747 : 1779;
      if (away > 27.0f && s.match.pitch.penalty_area_half_width > std::fabs(place.z) && (!k.turns || played < blend_out) && v.in_play && v.frames_of_play != 0) next = 1864;
    }
  }
  if (next == kIdleReady) {
    stays = true;
    if (style == 1) next = 2849;
    else if (style == 3 || (style == 2 && !(away <= 45.0f))) relaxed = true;
    else if (style != 0) next = 2265;
    if (!s.team_has_ball && away < (s.match.restart != 5 ? 10.0f : 30.0f)) relaxed = false;
  }
  if (order.kind == kToBall || relaxed) {
    stays = true;
    if (k.idle_clip == kNone) {   // a draw below 0 stands for the last clip
      const int32_t first = order.kind == kToBall ? 2850 : 3264, clips = order.kind == kToBall ? 3 : 4, drawn = random.either_way(clips);
      k.idle_clip = static_cast<int16_t>(first + (drawn < 0 ? clips - 1 : drawn));
    }
    next = k.idle_clip;
  }
  return stays;
}

}  // namespace pes::match
