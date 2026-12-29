// One frame of a goalkeeper's movement as a whole: when he moves in this way at all, what the frame begins with, whether the clip has done its part, and
// where the frame turns him and takes him.
#include "match/keeper_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kSetsOff = 2;       // MoveNeighbour::gait: a turn with the first steps, or a start; it is ended before he moves in his own way
constexpr int32_t kFreeRestart = 6;   // MoveMatch::restart: he moves like the others (which one is not established)
constexpr int32_t kCalled = 21;       // kind of an action after which he keeps his speed for a second (meaning not established)
constexpr float kTopSpeed = 28.0f;    // km/h of a whole KeeperMovement::drift

float limited_unit(float v) { return v <= 1.0f ? std::max(0.0f, v) : 1.0f; }
float share_of_ability(float v) { return v > 40.0f ? v < 99.0f ? (v - 40.0f) / 59.0f : 1.0f : 0.0f; }
// 1 up to 5 km/h, 0 from 20 on.
float slowness(float kmh) { return kmh > 5.0f ? kmh < 20.0f ? (kmh - 20.0f) / -15.0f : 0.0f : 1.0f; }
// 0x140A92AB0: by so many degrees to the side of `step`, but not beyond `to`, however long the way round is.
float turned_that_way(float from, float to, float step) {
  float rest = math::turn(from, to);
  if (rest * step < 0.0f) rest = rest - (rest >= 0.0f ? 1.0f : -1.0f) * 360.0f;
  return math::wrapped_degrees(from + (std::fabs(step) > std::fabs(rest) ? rest : step));
}
}  // namespace

bool KeeperRules::just_fell() const {
  return ((s.last_action >= 56 && s.last_action <= 61) || s.last_action == 69) && s.action_frames < second() && k.clip == kNone;
}

bool KeeperRules::idles(int32_t clip) {
  return one_of(clip, {1747, 1779, 1834, 1838, 1864, 2265, 2849, 2850, 2851, 2852, 2871, 3264, 3265, 3266, 3267});
}

bool KeeperRules::stops(int32_t clip) {
  for (int32_t d = 0; d < 8; ++d) {
    const auto at = static_cast<size_t>(d);
    if (std::any_of(rows.stopping.begin(), rows.stopping.end(), [&](const KeeperRow& row) { return row[at] == clip; }) || keeper_stops(clip, at)) return column = d, true;
  }
  return one_of(clip, {1780, 1781, 1858, 1859, 3009, 3054, 3106}) || idles(clip);
}

bool KeeperRules::slows(int32_t clip) {
  if (clip == kNone) return false;
  for (int32_t d = 0; d < 8; ++d) {
    if (std::any_of(rows.braking.begin(), rows.braking.end(), [&](const KeeperRow& row) { return row[static_cast<size_t>(d)] == clip; })) return column = d, true;
  }
  return false;
}

float KeeperRules::seconds_played() const {
  const auto at = std::find_if(v.clips.begin(), v.clips.end(), [&](const KeeperView::Playing& playing) { return playing.clip == p.clip; });
  return at == v.clips.end() ? 0.0f : at->seconds;
}

bool KeeperRules::runs_off(int32_t clip) const {
  const KeeperLink* link = keeper_link(clip);
  return in(rows.into_run, clip) || (link && link->to == 3 && link->from < 3);
}

bool KeeperRules::sprints_off(int32_t clip) const {
  const KeeperLink* link = keeper_link(clip);
  return in(rows.into_sprint, clip) || (link && link->to == 4 && link->from < 4);
}

bool KeeperRules::applies(int32_t asked_style, std::optional<int32_t>& speed_class) {
  constexpr int32_t kMoves = 2, kGuards = 3;   // kinds of action: a player's movement, a goalkeeper's
  if (!v.is_goalkeeper || v.gait == kSetsOff || s.match.restart == kFreeRestart) return false;
  const int32_t gone = std::abs(k.last_frame - s.match.frame);
  const auto others_way = [&] {
    if (gone == 1) {
      const float now = last_kmh();
      speed_class = now < 2.5f ? 0 : now < 8.0f ? 1 : now < 13.5f ? 2 : now < 22.0f ? 3 : 4;
    }
    return false;
  };
  if (asked_style > 6) return k.ahead_only = true, k.waited = 0, others_way();

  bool goes_on = one_of(p.clip, {1861, 1863, 1845, 3719});
  const bool guards = s.action == kGuards;
  if (guards && order.kind == 5 && s.player <= 21) return false;
  if (s.action == kMoves && (order.kind == 85 || (order.kind == 5 && s.player <= 21 && rate() * 0.5f > s.frames_left && k.moves))) goes_on = true;
  k.waited = guards ? 0 : k.waited + 1;
  if (k.moves && k.hold >= second() / 10) goes_on = true;
  else if (!goes_on && gone > 1 && gone < second() / 4 && order.kind != 5 && order.kind != 17) return false;
  if (guards || goes_on) {
    k.ahead_only = s.action == kMoves && (((order.kind == 62 || order.kind == 77) && order.speed == 4) || one_of(p.clip, {1845, 3719}));
    return true;
  }
  if (k.waited < 0) return false;

  bool keeps = false;
  if (order.kind != 62 && k.waited <= second() / 10) {
    keeps = true;
  } else if (k.last_frame - k.began >= second() / 2) {
    if (k.hold > 0 && k.waited < second() / 10) {
      const Vec3 way = order.target - p.position;
      const float off = std::fabs(turn_between(math::direction_degrees(way), math::direction_degrees(last_step())));
      keeps = off > 45.0f || std::sqrt(way.z * way.z + way.x * way.x) < 3.0f || (v.touch_marked && off < 30.0f);
    }
  } else if (k.waited <= second() / 5 && order.kind != 5 && order.kind != 77) {
    keeps = true;
  }
  return k.hold > second() / 5 || keeps || others_way();
}

void KeeperRules::begin() {
  const Vec3 step = last_step();
  k.phase = KeeperMovement::kBegins, k.began = s.match.frame;
  k.turns = k.turned = k.linked = k.paced = false;
  k.turn_goal = k.way = 0.0f;
  k.kmh = last_kmh();
  k.drift = scaled(math::unit(step), limited_unit(k.kmh / kTopSpeed));
  k.fits_until = 0;
  k.clip = k.clip_before = k.idle_clip = kNone;
  k.seconds = k.seconds_before = 0.0f;
  k.direction = k.direction_before = k.gait = k.gait_before = k.link_kind = -1;
  if (std::fabs(turn_between(math::direction_degrees(step), p.facing)) < 10.0f && last_kmh() > 22.0f) k.direction = 0, k.gait = 3;
  k.changed = -1;
}

int32_t KeeperRules::ball_passes(const Vec3& place) const {
  const auto way = [&](const Vec3& to) { return level_squared(s.ball.point(0).position, to); };
  int32_t last = BallPath::kPoints - 1;
  float whole = way(s.ball.point(last).position);
  const float there = way(place);
  if (const int32_t down = s.ball.drops.frames[0]; there > whole && down != 0) {
    if (const float drop = way(s.ball.point(down).position); drop > there) whole = drop, last = down;
  }
  if (there == whole && math::length(s.ball.velocity) == 0.0f) return 0;
  if (std::fabs(math::turn(math::direction_degrees(s.ball.velocity), match::direction(s.ball.point(0).position, place))) > 160.0f || whole <= there) return last;
  int32_t first = 0;
  do {
    const int32_t middle = first + (last - first) / 2;
    (way(s.ball.point(middle).position) <= there ? first : last) = middle;
  } while (std::abs(first - last) >= 5);
  for (; first <= last; ++first) {
    if (way(s.ball.point(first).position) >= there) return first;
  }
  return 0;
}

void KeeperRules::prepare() {
  const PitchMeasures& pitch = s.match.pitch;
  k.last_frame = s.match.frame;
  upright = style < 4 || style > 6;
  rows = keeper_rows(style, k.ahead_only);
  blend_out = blend_out_of(p.clip), played = s.clip_frames;
  cancel = info().cancels.of(p.clip).empty() ? 0 : frame_of(info().cancels.at(p.clip).frame);
  kmh = kmh_of(s.recent_step);
  const Vec3 step = last_step();
  way_now = math::direction_degrees(step), way_own = math::direction_degrees(own(step));
  if (!k.paced) k.kmh = kmh;
  k.paced = false;
  if (k.phase == KeeperMovement::kBegins) k.phase = KeeperMovement::kChooses;
  clip_turn = turn_of(p.clip, p.mirrored);
  turn_ends = std::fabs(clip_turn) < 10.0f ? 0 : turn_to(p.clip);

  // Beside his goal he first comes back in front of it.
  const bool behind = s.player <= 21 && std::fabs(p.position.x) > pitch.goal.line && pitch.goal.half_width > std::fabs(p.position.z);
  const Vec3 way = Vec3{target.x, target.y, behind ? (p.position.z + target.z) * 0.5f : target.z} - p.position;
  plan_distance = math::length(s.heads_for - p.position);
  distance = math::length(way);
  target_way = goes = distance > 0.0f ? math::direction_degrees(way) : math::direction_degrees(heading(p.facing, 0.01f));

  Vec3 look = order.look_at - p.position;
  if (!(std::sqrt(look.z * look.z + look.x * look.x) > 0.0f)) look = heading(p.facing, 1.0f);
  if (k.ahead_only) look = heading(goes, 1.0f);
  faces = math::direction_degrees(look);
  const float side = math::turn(p.facing, math::wrapped_degrees(faces)), size = std::fabs(side);
  if (size > 140.0f) {   // he turns round over the side on which the ball is, but not against a trunk that is twisted already
    const float ball = math::wrapped_degrees(v.ball_way);
    const float to_ball = math::turn(p.facing, ball), trunk = math::turn(p.facing, p.body_facing);
    if (!(std::fabs(trunk) <= 40.0f || same_side(side, trunk))) faces = p.facing - (side >= 0.0f ? 1.0f : -1.0f) * 170.0f;
    else if (!same_side(side, to_ball)) faces = turned_towards(faces, ball, (180.0f - size) + 5.0f);
  }

  if (order.kind == 5 && gait != 0) {   // in time for the ball
    const auto frames = static_cast<float>(std::max(1, ball_passes(target)));
    const float x = (target.x - p.position.x) / frames, z = (target.z - p.position.z) / frames, needed = kmh_from(std::sqrt(z * z + x * x), rate());
    if (needed > 15.0f) gait = std::max(gait, 3);
    else if (needed > 10.0f) gait = std::max(gait, 2);
    else gait = std::min(gait, 3);
  }
  share = gait == 0 ? 0.0f : gait == 1 ? 0.3f : gait == 3 || gait == 4 ? 1.0f : 0.6f;
  may_sprint = gait == 4 && s.action != 2;
  if (beyond_line(p.position.x + rate() * step.x * 1.6f) && std::fabs(p.position.x) > pitch.goal.line - 1.0f) may_sprint = false;
  if (std::fabs(step.x) > 0.0f && beyond_line(rate() * heading(goes, std::sqrt(step.z * step.z + step.x * step.x)).x * 0.5f + p.position.x)) may_sprint = false;
  if (distance < 0.2f) share = 0.0f, gait = 0;
  if (k.ahead_only) {
    faces = goes;
    if (!(share > 0.0f)) goes = p.facing;
  } else if (share <= 0.0f) {
    goes = faces;
  }
  if (k.hold > 0) --k.hold;
  if (k.fits_until > 0) --k.fits_until;
}

// While a clip is kept: whether another one may follow from the next frame on.
bool KeeperRules::over() {
  const bool special = one_of(p.clip, {1060, 1860, 3658});
  if (sprints_off(p.clip) && !special && kmh < 8.0f && blend_out >= played) return false;
  const bool timed = one_of(order.kind, {5, 52, 62, 77});
  const float off = std::fabs(turn_between(way_now, target_way));
  const auto soon_beyond = [&] { return beyond_line(static_cast<float>(second()) * last_step().x / 10.0f + p.position.x); };
  bool ends = false;
  if (blend_out > played) {
    if (turn_ends > 0) {
      const bool free = cancel <= played && cancel > 0;
      if (free) ends = off > 45.0f || soon_beyond();
      if (!ends && played < turn_ends) return false;
      if (timed) ends = true;
    } else {
      if (cancel > 0 && cancel <= played) ends = off > 45.0f;
      else if (cancel <= 0 && off > 45.0f) --k.hold;
      if (special && soon_beyond() && off > 45.0f) ends = true;
      if (!stands) {
        const KeeperLink* link = keeper_link(p.clip);
        if (link && !(link->kmh_to < 2.5f)) {
          Vec3 way = heading(link->way_to, 1.0f);
          if (p.mirrored) way.x = way.x * -1.0f;
          if (std::fabs(turn_between(way_own, math::direction_degrees(way))) > 45.0f) return false;
        }
      } else if (kmh < 5.0f) {
        if (distance > 0.5f || (style == 4 && distance > 0.3f)) ends = true;
        if (v.in_play && v.frames_of_play != 0 && v.frames_of_play <= second() / 10) ends = true;
      }
    }
  }
  const bool slowing = slows(p.clip);
  if (timed && ((idles(p.clip) && k.hold < second() / 15) || (slowing && k.hold < second() / 10))) ends = true;
  return ends || k.hold <= 0 || blend_out < played || (k.turns && blend_out - 1 <= played);
}

void KeeperRules::frame() {
  style = order.style, gait = order.speed, target = order.target;
  was_called = s.last_action == kCalled && s.action_frames < second();
  if (v.has_way && level(target, p.position) < 1.0f) target = s.heads_for;
  if (std::abs(k.last_frame - s.match.frame) >= 2) begin();
  prepare();

  if (k.phase == KeeperMovement::kPlays) {
    next_step();
    if (over()) k.hold = 0, k.phase = KeeperMovement::kChooses;
  } else {
    k.phase = KeeperMovement::kChooses;
    choose();
    bool waits = false;   // for the end of a turn that another action began
    if (k.clip == kNone && !(std::fabs(clip_turn) < 45.0f)) {
      waits = !(std::fabs(turn_between(way_now, goes)) > 60.0f && played >= cancel) || p.clip == 3044;
      if (s.player <= 21 && ((order.kind == 5 && rate() > s.frames_left) || just_fell())) waits = false;
    }
    float fade = 0.2f;
    if (waits && played < turn_ends && played < blend_out) next = kNone;
    else if (next != kNone && (next != p.clip || mirrored != p.mirrored || k.clip == kNone) && fits(fade)) start(fade);
  }

  const float clip_way = p.clip == 1888 ? way_now : math::direction_degrees(math::turned(whole_way(s.animation, p.clip, p.mirrored, body()), p.facing));
  turn_body(clip_way);
  step_on(clip_way);
}

float KeeperRules::turn_per_frame() {
  if (slows(p.clip)) return 2.0f;
  const float slow = slowness(kmh);
  if (!idles(p.clip)) {
    if (stops(p.clip)) return (1.0f - slow) + slow * 3.0f;
    if (steps_slowly(p.clip)) return 1.0f;
    if (turns_back(p.clip)) return 0.5f;
  }
  return (slow + slow) + (1.0f - slow);
}

// Where he faces, as long as the clip has no turn of its own.
void KeeperRules::turn_body(float clip_way) {
  const float most = turn_per_frame();
  const float side = math::turn(p.facing, math::wrapped_degrees(faces)), ball = math::wrapped_degrees(v.ball_way);
  float to = std::fabs(side) > 160.0f ? turned_that_way(p.facing, math::wrapped_degrees(faces), math::turn(p.facing, ball) < 0.0f ? most * -1.0f : most)
                                      : turned_towards(p.facing, faces, most);
  if (order.kind == 5 && std::fabs(turn_between(p.facing, faces)) > 90.0f && std::fabs(math::turn(ball, math::wrapped_degrees(to))) > angle(ball, p.facing)) {
    to = turned_towards(p.facing, ball, most);
  }

  const float bend = turn_between(clip_way, goes);
  const bool into_sprint = one_of(p.clip, {1836, 3713, 1848, 3743}), side_run = one_of(p.clip, {1845, 3719});
  const bool ahead = stops(p.clip) ? kmh > 16.0f
                                   : !steps_slowly(p.clip) && !idles(p.clip) && (kmh >= 5.0f || into_sprint) && std::fabs(bend) < 45.0f && std::fabs(side) < 45.0f;
  if (into_sprint || (side_run && std::fabs(turn_between(goes, faces)) > 90.0f)) {
    const float lead = limited(turn_between(faces, p.facing) + bend, -90.0f, 90.0f);
    to = turned_towards(p.facing, math::wrapped_degrees(math::wrapped_degrees(faces) + lead * 0.8f), std::fabs(most));
  } else if (ahead) {
    to = turned_towards(p.facing, limited(bend, -20.0f, 20.0f) * 0.5f + faces, most);
  }
  if (std::fabs(turn_of(p.clip, p.mirrored)) <= 0.0f) result.facing = to, result.spin = BodyOrder::Spin{to, 1, false, false};
}

// The step of the frame: that of the clip, bent and stretched towards where he is to go.
void KeeperRules::step_on(float clip_way) {
  const bool stopping = stops(p.clip), idle = idles(p.clip);
  const float facing = result.facing.value_or(p.facing);
  const Vec3 own_step = v.step_of(p.clip, seconds_played());
  float clip_kmh = kmh_from(std::sqrt(own_step.x * own_step.x + own_step.z * own_step.z), rate());

  const int32_t old = k.clip_before;
  const bool turned_back = old != kNone && turns_back(old);
  const bool turning = reverses || (old != kNone && turns_back(p.clip));
  bool begins = old != kNone && (slows(old) || steps_slowly(old));
  if (old != kNone && stops(old)) begins = true;
  if (old != kNone ? k.gait_before == 0 : kmh < 5.0f) begins = true;

  const float turn_now = turn_of(p.clip, p.mirrored);
  float way = std::fabs(turn_now) <= 0.0f
                  ? turned_towards(clip_way, turned_towards(turned_towards(way_now, clip_way, 10.0f), goes, one_of(p.clip, {1845, 3719}) ? 20.0f : 10.0f), 25.0f)
                  : k.turn_goal;
  float most = kmh > 22.0f ? 4.0f : kmh > 16.0f ? 5.0f : kmh > 13.5f ? 6.0f : 7.0f;
  if (!v.foot_led) most = most * 0.8f;
  const int32_t since = k.last_frame - k.changed;
  if (since <= 0 && begins) way = idle ? goes : clip_way, most = 180.0f;
  const float bend = limited(math::turn(math::wrapped_degrees(way_now), math::wrapped_degrees(way)), -most, most);
  Vec3 step = math::turned(last_step(), bend);
  if (!(std::sqrt(step.z * step.z + step.x * step.x) > 0.0f)) step = heading(goes, 0.001f);

  const bool pushed = s.contact.pushes && std::sqrt(s.contact.push.z * s.contact.push.z + s.contact.push.x * s.contact.push.x) > 0.0f;
  const bool off = std::fabs(turn_between(clip_way, goes)) > 30.0f || one_of(next, {1845, 3719, 1860, 1060, 3658}) || one_of(p.clip, {1060, 1860, 3658});
  const auto go_on = [&](const Vec3& step) { result.step = step, k.paced = true; };
  const auto keep_up = [&] { if (clip_kmh > 0.0f) result.clip_speed = limited((k.kmh + 1.0f) / clip_kmh, 0.9f, 1.15f); };

  if (stopping || turning || pushed || k.clip == kNone || off || k.linked) {
    k.kmh = kmh;
    if (clip_kmh > 0.0f) {
      if (off && brakes) k.kmh = 8.0f;
      const float fits = (k.kmh + 1.0f) / clip_kmh;
      float speed = limited(fits, 0.9f, 1.1f);
      if (turning) speed = speed + 0.1f;
      if (p.clip == 1842) speed = 1.3f;
      if (k.kmh > clip_kmh) speed = std::min(fits, 1.0f);
      result.clip_speed = speed;
    }
    if (turned_back && !turning) go_on(heading(k.way, per_frame(k.kmh, rate())));
    else if (kmh <= 1.0f && distance > 0.01f && stopping) go_on(scaled(math::unit(heading(target_way, 0.001f)), 0.003f));
  } else {
    int32_t row = 0;
    bool straight_on = false;
    for (int32_t g = 0; g < 4; ++g) {
      if (in(rows.going[static_cast<size_t>(g)], p.clip)) straight_on = true, row = g;
    }
    const bool setting_off = in(rows.into_run, p.clip) || in(rows.into_sprint, p.clip);
    if (std::fabs(turn_now) <= 0.0f) straight_on = true;
    if (std::fabs(bend) > 20.0f && most < 180.0f) straight_on = false;
    if (row == 0 && idle) row = -1;
    bool steers = straight_on && std::fabs(turn_now) < 22.0f && k.fits_until == 0 && k.gait >= 0;
    if (p.clip == 1888) clip_kmh = 12.0f, steers = true;

    const bool timed = order.kind == 5;
    float in_time = 0.0f;
    if (timed) {
      const auto frames = static_cast<float>(std::max(1, ball_passes(target) - second() / 3 - second() / 6));
      const float x = (target.x - p.position.x) / frames, z = (target.z - p.position.z) / frames;
      in_time = kmh_from(std::sqrt(z * z + x * x), rate());
    }
    if (!steers && !setting_off) {
      k.kmh = last_kmh();
      keep_up();
    } else {
      if (setting_off) clip_kmh = clip_kmh * 1.5f;
      else if (keeper_sprints(p.clip)) clip_kmh = clip_kmh * 1.1f;
      const auto between = [&](float least, float wanted, float most) { return wanted <= clip_kmh * most ? std::max(clip_kmh * least, wanted) : clip_kmh * most; };
      const float quick = s.player <= 21 ? share_of_ability(static_cast<float>(s.runner.acceleration)) : 30.0f / 59.0f;
      const float top = s.player <= 21 ? share_of_ability(static_cast<float>(s.runner.speed)) : 30.0f / 59.0f;
      float wanted = 0.0f;
      switch (row) {
        case -1: wanted = std::min(1.0f, kmh_from(distance, rate())); break;
        case 1: wanted = between(0.7f, timed ? in_time : 15.0f, 1.2f); break;
        case 2: wanted = between(0.8f, timed ? in_time : 20.0f, 1.2f); break;
        case 3: wanted = between(0.9f, timed ? in_time : 30.0f, top * 0.2f + 1.0f); break;
        default:
          wanted = timed ? in_time : clip_kmh;
          wanted = style == 4 || style == 5 ? between(0.7f, wanted + 2.0f, 1.3f) : between(0.7f, wanted, 1.2f);
      }
      if (wanted > k.kmh) {
        const float slow = k.kmh > 2.0f ? k.kmh < 10.0f ? (k.kmh - 10.0f) * -0.125f : 0.0f : 1.0f;
        float more = 54.0f / rate() * 0.8f;
        more = more + (more * slow + more * slow);
        more = more - more * 0.2f * (1.0f - quick);
        k.kmh = more + k.kmh;
      } else if (brakes) {
        k.kmh = (k.kmh * 0.7f + clip_kmh * 0.3f) * 0.7f + wanted * 0.3f;
      } else {
        k.kmh = (k.kmh <= wanted + 9.0f ? std::max(wanted - 9.0f, k.kmh) : wanted + 9.0f) * 0.5f + wanted * 0.5f;
      }

      float to = math::direction_degrees(step);
      if (std::fabs(turn_between(to, clip_way)) <= 6.0f) {
        if (std::fabs(turn_between(to, way_now)) > 90.0f && since <= 0) k.kmh = k.kmh * 0.7f;
      } else if (since <= 0 && (begins || turned_back || k.gait_before == 0)) {
        to = target_way;
      }
      if (row == -1) to = target_way;
      go_on(heading(to, per_frame(k.kmh, rate())));
      if (since > second() / 10 && !v.foot_led) k.kmh = last_kmh();
      keep_up();
    }
  }

  // Where he goes, smoothed, and a little of where the next clip would take him.
  const auto mix = [](const Vec3& more, float part, const Vec3& old_part) {
    return Vec3{more.x * part + old_part.x * (1.0f - part), more.y * part + old_part.y * (1.0f - part), more.z * part + old_part.z * (1.0f - part)};
  };
  const Vec3 now = scaled(math::unit(last_step()), limited_unit(k.kmh / kTopSpeed));
  k.drift = {now.x * 0.1f + k.drift.x * 0.9f, now.y * 0.1f + k.drift.y * 0.9f, now.z * 0.1f + k.drift.z * 0.9f};
  Vec3 to_come;
  if (next != kNone) {
    to_come = heading(math::direction_degrees(math::turned(whole_way(s.animation, next, mirrored, body()), facing)), clip_kmh / kTopSpeed);
  }
  k.drift = mix(to_come, played >= cancel && cancel > 0 ? 0.2f : 0.1f, k.drift);
}

KeeperFrame move_keeper(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, const KeeperView& view, KeeperMovement& memory, MatchRandom& random) {
  const MoveRules request(order, motion, situation, random);
  KeeperRules rules(order, motion, situation, view, memory, random);
  KeeperFrame frame;
  memory.moves = rules.applies(request.style, frame.speed_class);
  if (!memory.moves) return frame;
  rules.frame();
  MoveResult& r = rules.result;
  if (r.clip) motion.play_speed = r.clip->speed;
  for (float& lean : motion.lean) lean = lean * 0.8f;
  r.memory = motion.memory;
  r.state = MoveState::entering, r.way = math::wrapped_degrees(memory.turned ? memory.turn_goal : request.to_target);
  motion.state_before = motion.state, motion.state = *r.state, motion.way = *r.way;
  frame.result = std::move(r);
  return frame;
}

}  // namespace pes::match
