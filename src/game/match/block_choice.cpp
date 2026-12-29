#include "match/block_choice.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

constexpr int32_t kLongPass = 8, kPass = 9, kShot = 10, kFeint = 18, kWatches = 3;   // actions
constexpr int32_t kLongKicked = 3, kShotAt = 5;                                      // BallControl::touch_kind
constexpr int32_t kPresses = 52;                                                     // work
constexpr int32_t kStandsStill = 239, kAside = 249, kAsideRunning = 265, kStretches = 294;   // rows of the clip table
constexpr float kMostMissed = 0.869487464f, kMissed = 0.760801554f;                    // metres of height between the ball and the part of him that is to meet it

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool open_kick(int32_t action) { return within(action, 8, 10); }   // 0x140A6E340
// Also those of a restart and of goalkeepers. 0x140A6E320
constexpr bool kicks(int32_t action) {
  return open_kick(action) || action == 25 || action == 27 || action == 28 || within(action, 31, 33) || within(action, 36, 39) || within(action, 41, 43) || action == 50 || action == 51 || action == 54 ||
         within(action, 56, 61) || within(action, 63, 66) || action == 68;
}
constexpr bool out_of_hand(int32_t action) { return within(action, 56, 61) || action == 69 || within(action, 26, 29); }   // 0x140A6E450, 0x140A6E5C0: what these are is a guess
constexpr bool plain_touch(int32_t kind) { return kind == 6 || kind == 7 || within(kind, 9, 14); }  // a touch that is no kick; 0x140A6CE10
float sign_of(float v) { return 0.0f > v ? -1.0f : 1.0f; }

// What he sees of the kick when he chooses a movement. 0x14072BAE0
struct View {
  Vec3 at, flight;          // where he means to meet the ball; metres it goes in a frame
  bool loose = false;
  int32_t pace = 0;         // BlockMove::pace
  int32_t crosses = 0;      // 0 the ball does not come his way, 1 it crosses his way, 2 he gets to it only with a dive
  int32_t kind = 0;         // as BallControl::touch_kind: 3 a long pass, 5 a shot
  int32_t height = 0;       // BodyHeight class of the ball
  float angle = 0;          // to the side, for the column of the clip table
  float squared = 0;        // of the distance
  int32_t ahead = 0;        // 0 close by, 1 a step ahead, 2 further
  float kmh = 0;            // ahead
  bool at_goal = false;     // in front of his own goal
  bool dives = false;
  bool reacts = true;       // in time
};

struct Reach {
  bool there = false;
  int32_t late = 0;          // frames after the ball, below 0: before it
  int32_t kicker = 255;
  bool dives = false;
};

class Defender {
 public:
  Defender(const BlockSituation& s, MatchRandom& random) : s_(s), own_(s.players[static_cast<size_t>(s.player)]), random_(random) {}

  std::optional<Block> choose();
  BlockMove move(const Block& block, bool forced) { return move(view(block), forced); }

 private:
  int32_t frames(float of_60) const { return frames_of(of_60, s_.rate); }
  const Vec3& ball(int32_t match_frames) const { return s_.ball.point(match_frames).position; }
  float ball_kmh() const { return kmh_from(level(ball(2), ball(1)), s_.rate); }   // 0x140A57650
  float ball_way() const { return direction_degrees(s_.ball.velocity); }
  const BlockPlayer& of(int32_t player) const { return s_.players[static_cast<size_t>(player)]; }
  bool keeper() const { return s_.player == s_.goalkeeper; }
  Vec3 seen(const Vec3& v) const { return math::turned(v, wrapped_degrees(-1.0f * own_.facing)); }
  float off_front(float way) const { return angle(own_.facing, way); }
  float goal_line() const { return -s_.side * s_.pitch.goal.line; }   // his own one
  Vec3 soon(float of_60) const { return plus(own_.place, static_cast<float>(frames(of_60)), s_.recent_step); }
  int32_t first_touch(int32_t of_clip) const {
    const auto touches = s_.animation.info.touches.of(of_clip);
    return touches.empty() ? 0 : anim::match_frames(touches.front().frame, 1.0f, s_.rate);
  }

  int32_t kicker() const;
  bool looks_out() const;
  bool sees_kick(const BlockPlayer& him, bool& hard) const;
  bool sees_ball(bool& hard) const;
  struct Way { Vec3 to, from; };
  std::optional<Way> way_of_ball(int32_t kicker, bool loose) const;
  bool too_far_for_helped(int32_t kicker, const Way& way, float distance) const;
  bool body_in_time(bool loose, const Vec3& to) const;
  bool may_stretch(bool loose, float distance) const;
  bool sees_past_others(float way, float distance) const;
  bool out_of_reach(const Vec3& to, float way, float distance, bool hard) const;

  Vec3 flight(int32_t kicker, bool loose) const;
  View view(const Block& block) const;
  BlockMove move(const View& view, bool forced);
  bool reacts_to(const BlockPlayer& him) const;
  int32_t crossing_class(const View& v, float way, int32_t kicker) const;
  int32_t distance_class(const View& v) const;
  float side_angle(const View& v) const;
  bool may_dive(const View& v, int32_t kicker) const;
  int32_t row(const View& v);
  float column_angle(int32_t row, const View& v) const;
  Reach reach(const Block& block, bool forced);

  const BlockSituation& s_;
  const BlockPlayer& own_;
  MatchRandom& random_;
};

// An opponent in the later half of his swing, or in a feint. 0x140A4D970
int32_t Defender::kicker() const {
  const auto swings = [](const BlockPlayer& him, bool feint) { return him.touch != 0 && him.frame >= him.touch >> 1 && him.frame <= him.touch - (feint ? 1 : 0); };
  if (on_pitch(s_.owner)) {
    const BlockPlayer& him = of(s_.owner);
    if (!kicks(him.action) && (s_.work != kPresses || !him.feints)) return 255;
    return swings(him, !kicks(him.action)) ? s_.owner : 255;
  }
  bool feint = false;
  for (const int32_t p : s_.opponents) {
    if (!on_pitch(p)) continue;
    const BlockPlayer& him = of(p);
    if (!kicks(him.action)) {
      if (!him.feints) continue;
      feint = true;   // stays so for those after him, as in the original
    }
    if (swings(him, feint)) return p;
  }
  return 255;
}

// 0x140A0B350
bool Defender::looks_out() const {
  if (!s_.constants.on || s_.phase == 2 || level_squared(own_.place, ball(0)) > 100.0f) return false;
  if (keeper() && std::fabs(own_.place.x) > s_.pitch.penalty_area_x && s_.pitch.penalty_area_half_width > std::fabs(own_.place.z)) return false;
  if (s_.touch_team == team_of(s_.player) && static_cast<float>(s_.frame - s_.touch_frame) < s_.rate * 0.2f) return false;
  return !s_.own_ball;
}

bool Defender::sees_kick(const BlockPlayer& him, bool& hard) const {
  constexpr float kNear = 1.3f, kNearIfAsked = 3.0f, kFar = 7.0f;
  float limit = s_.work == kPresses || s_.steered ? kNearIfAsked : kNear;
  if (him.feints) limit *= 1.2f;
  if (him.action == kLongPass || him.action == kShot) {
    if (him.action == kShot) limit *= 1.3f;
    float share = him.action == kLongPass ? 0.8f : 0.7f;
    const int32_t next = std::max(him.touch - him.frame, 0) + 1;
    if (ball(next).y > 0.5f) share *= 0.5f;
    if (him.touch != 0 && static_cast<float>(him.frame) > static_cast<float>(him.touch) * share) {
      const Vec3& there = ball(next);
      if (within(s_.work, 51, 52) || s_.work == 5) hard = true;
      else if (him.action == kShot && std::fabs(turn(own_.facing, direction(own_.place, there))) < 33.75f)
        hard = in_lane(own_.place, there, direction(there, {goal_line(), 0, 0}), 1.5f, kFar);
      if (hard) limit = kFar;
    }
  }
  if (level(own_.place, him.place) > limit) return false;
  if (him.let_go || out_of_hand(him.action)) return false;
  if (open_kick(him.action) && (him.ball_use == 0 || him.ball_use == 1 || him.ball_use == 8 || him.ball_use == 11)) return false;
  if (him.action == kPass && him.touch != 0 && static_cast<float>(him.touch) * 0.8f > static_cast<float>(him.frame)) return false;
  if (!him.feints) return true;
  if (90.0f > angle(own_.facing, him.facing)) return false;
  if (std::fabs(turn(direction(him.place, {goal_line(), 0, 0}), him.facing)) > 67.5f) return false;
  return him.touch == 0 || static_cast<float>(him.frame) <= static_cast<float>(him.touch) * 0.7f;
}

bool Defender::sees_ball(bool& hard) const {
  if (s_.awaited) return false;
  const float speed = level(s_.ball.velocity, {}) * 3.6f;
  const bool fast = speed > 70.0f || (s_.work == 60 && s_.touch_kind == kShotAt && speed > 55.0f);
  if (s_.run_frames >= static_cast<int32_t>(s_.rate * (fast ? s_.constants.wait_fast : s_.constants.wait))) return false;
  if (!plain_touch(s_.touch_kind) && s_.touch_team == team_of(s_.player)) return false;
  const float to_him = direction(ball(0), own_.place);
  if (angle(ball_way(), to_him) > 85.0f || off_front(to_him + 180.0f) > 135.0f) return false;
  const float least = s_.work == 17 ? 20.0f : s_.rate * 0.2f > static_cast<float>(s_.frame - s_.touch_frame) ? 30.0f : 40.0f;
  if (least > ball_kmh() || s_.touch_kind <= 0 || s_.touch_kind > kShotAt) return false;
  hard = s_.touch_kind == kShotAt;
  return true;
}

// Where he gets into the way: where the way he goes, or the line across his front, meets the way of the ball. 0x140A0A0A0
std::optional<Defender::Way> Defender::way_of_ball(int32_t kicker, bool loose) const {
  constexpr float kLong = 20.0f, kAcross = 10.0f, kClose = 1.5f;
  const int32_t steps = frames(16.0f), steps_with_dive = frames(28.0f);
  if (loose) return Way{ball(steps + 1), ball(0)};
  float way = ball_way();
  Vec3 from = ball(0);
  const BlockPlayer* him = on_pitch(kicker) ? &of(kicker) : nullptr;   // his touch is still to come
  if (him) {
    way = him->feints ? direction(ball(1), {goal_line(), 0, 0}) : him->kick_way;
    from = ball(him->touch - him->frame + 1);
  }
  Vec3 far = from;
  go(far, wrapped_degrees(way), kLong);

  float front = own_.facing;
  for (int32_t quarter = 0; quarter < 360; quarter += 90)
    if (std::fabs(turn(own_.facing, static_cast<float>(quarter))) < 20.0f) { front = static_cast<float>(quarter); break; }

  const float kmh = kmh_from(level(own_.expected, {}), s_.rate);
  float goes = direction_degrees(own_.expected);
  bool runs = false;
  if (std::fabs(turn(own_.facing, way)) < 140.0f) {
    if (kmh > 11.0f) {
      runs = true;
      if (s_.target)
        if (const float planned = direction(own_.place, *s_.target); std::fabs(std::fabs(turn(way, goes)) - 90.0f) > std::fabs(std::fabs(turn(way, planned)) - 90.0f)) goes = planned;
    }
    if (std::fabs(turn(way, goes)) < 45.0f && std::fabs(turn(own_.facing, goes)) < 45.0f)
      goes = wrapped_degrees(goes + (0.0f > turn(goes, direction(own_.place, from)) ? -22.5f : 22.5f));
  }

  Vec3 base = own_.place;
  bool straight = false;
  if (kmh > 5.0f) {
    if (std::fabs(turn(goes, way)) >= 112.5f) runs = false, straight = true, front = way;
    const bool fast = kmh_from(seen(own_.expected).z, s_.rate) >= 13.5f;
    base = plus(own_.place, static_cast<float>(frames(fast ? 20.0f : 8.0f)), own_.expected);
  } else {
    go(base, own_.facing, 0.3f);
  }
  Vec3 one = base, other = base;
  go(one, runs ? goes : wrapped_degrees(front + 90.0f), kAcross);
  go(other, wrapped_degrees(runs ? goes + 180.0f : front - 90.0f), kAcross);

  const Vec3 nowhere{0, -1.0f, 0};
  Vec3 to = (straight ? foot_on(from, far, one) : crossing(from, far, one, other)).value_or(nowhere);
  if (kClose > level(from, to)) to = from, go(to, wrapped_degrees(way), kClose);
  if (to.y >= 0.0f && !straight && std::fabs(turn(own_.facing, direction(own_.place, to))) >= 100.0f)
    if (const auto foot = foot_on(from, far, base); foot && foot->y >= 0.0f) to = *foot;
  if (to.y < 0.0f) return {};

  const float distance = level(from, to);
  float rise = 0, speed = 0;
  int32_t left = 0;
  bool hard = false;
  if (him) {
    left = him->touch - him->frame, hard = him->action == kLongPass || him->action == kShot, speed = hard ? 90.0f : 75.0f;
    if (him->action == kLongPass) rise = std::max(0.0f, ramp_up(distance, 0.5f, 3.0f) * 0.8f - ramp_down(level({goal_line(), 0, 0}, from), 18.0f, 28.0f) * 0.6f);
    else if (him->action == kShot) rise = ramp_up(distance, 1.75f, 5.0f) * 0.9f;
  }
  to.y = rise + from.y;
  if (speed > 0.0f) {
    const float arrives = distance / (speed * 1000.0f / (s_.rate * 3600.0f)) + static_cast<float>(left);
    if (arrives > static_cast<float>(steps) + 2.0f && (!hard || arrives > static_cast<float>(steps_with_dive) + 2.0f)) return {};
  }
  if (him && within(him->action, 65, 66)) return {};
  return Way{to, from};
}

bool Defender::too_far_for_helped(int32_t kicker, const Way& way, float distance) const {
  const BlockConstants::Close& close = s_.constants.close;
  if (!close.on || s_.work == kPresses || !s_.close_only) return false;
  bool counts = !close.by_goal_only || s_.side * way.to.x <= 3.0f - s_.pitch.penalty_area_x;
  float limit = close.distance;
  const auto shot = [&] { return limit = close.distance_shot, close.shots; };
  if (on_pitch(kicker)) {
    const int32_t action = of(kicker).action;
    if ((action == kLongPass || action == kPass) && close.crosses && way.from.x >= s_.pitch.penalty_area_x &&
        std::fabs(way.from.z) >= (s_.pitch.penalty_area_half_width - s_.pitch.goal_area_half_width) * 25.0f / 100.0f + s_.pitch.goal_area_half_width &&
        angle(direction(way.from, {way.from.x, 0, 0}), direction(way.from, way.to)) < 50.0f) counts = false;
    if (action == kLongPass) counts = counts && close.long_passes;
    else if (action == kPass) counts = counts && close.passes_to_come;
    else if (action == kShot) counts = shot() && counts;
  } else if (s_.touch_kind == 1 || s_.touch_kind == 2) {
    counts = counts && close.passes && !s_.steered;
  } else if (s_.touch_kind == kLongKicked) {
    counts = counts && close.long_passes;
  } else if (s_.touch_kind == kShotAt) {
    counts = shot() && counts;
  }
  return counts && distance >= limit;
}

// The ball is not over him, and he does not run past it.
bool Defender::body_in_time(bool loose, const Vec3& to) const {
  const float tall = s_.height / 100.0f;
  if (!loose) return ball(0).y < tall + 0.1f;
  if (65.0f > ball_kmh() && ball(0).y >= tall * 0.5f) return false;
  return !(kmh_from(seen(own_.expected).z, s_.rate) > 13.5f && tall * 0.5f > to.y && std::fabs(seen(to - own_.place).x) > 0.5f);
}

// He may also go for it without getting there in time.
bool Defender::may_stretch(bool loose, float distance) const {
  if (!loose) return true;
  if ((s_.touch_kind == 1 || s_.touch_kind == 2) && (distance >= 1.25f || static_cast<float>(s_.frame - s_.touch_frame) > s_.rate * 0.1f)) return false;
  const float reacts = ramp_up(static_cast<float>(s_.reaction), 40.0f, 99.0f);
  if (s_.run_frames < static_cast<int32_t>(s_.rate * (0.3f - reacts * reacts * 0.3f))) return true;
  return (s_.touch_kind == kShotAt || s_.touch_kind == kLongKicked) && ball_kmh() > 50.0f;
}

// Nobody stands between him and the place. 0x140A4F890
bool Defender::sees_past_others(float way, float distance) const {
  Vec3 from = own_.place;
  go(from, wrapped_degrees(way), 0.5f);
  for (int32_t p = 0; p < static_cast<int32_t>(s_.players.size()); ++p)
    if (in_lane(of(p).place, from, way, team_of(p) == team_of(s_.player) ? 0.75f : 1.0f, distance * 0.7f)) return false;
  return true;
}

// Without getting there in time he does not turn far for it, except on his goal line.
bool Defender::out_of_reach(const Vec3& to, float way, float distance, bool hard) const {
  if (level_squared(to, {goal_line(), 0, 0}) <= square(s_.pitch.goal.half_width) || std::fabs(turn(own_.facing, way)) <= 60.0f) return false;
  float limit = hard ? 2.0f : 0.6f;
  if (kmh_from(level(own_.expected, {}), s_.rate) >= 5.0f && 78.75f > angle(direction_degrees(own_.expected), way)) limit = 0.4f >= to.y ? (hard ? 3.0f : 2.4f) : (hard ? 2.2f : 1.5f);
  return distance > limit;
}

std::optional<Block> Defender::choose() {
  if (!looks_out()) return {};
  const int32_t who = kicker();
  const bool loose = !on_pitch(who);
  bool hard = false;
  if (!(loose ? sees_ball(hard) : sees_kick(of(who), hard))) return {};
  const std::optional<Way> ball_goes = way_of_ball(who, loose);
  if (!ball_goes) return {};
  const Block block{ball_goes->to, loose};
  const Vec3& to = block.aim;
  const float distance = level(own_.place, to);
  if (distance >= 6.5f || too_far_for_helped(who, *ball_goes, distance)) return {};
  if (std::fabs(to.z) <= s_.pitch.goal.half_width * 0.9f && -s_.pitch.goal_area_x > s_.side * to.x && s_.side * own_.place.x > s_.side * to.x &&
      off_front(s_.side > 0.0f ? 90.0f : 270.0f) > 112.5f && 3.0f > distance) return {};
  if (!body_in_time(loose, to)) return {};

  const float way = direction(own_.place, to);
  const bool stretch = may_stretch(loose, distance);
  const bool in_time = reach(block, true).there;
  if (!in_time) {   // 0x140A0B190
    if (!stretch) return {};
    const Reach late = reach(block, false);
    if (!late.there || late.late > 1) return {};
    const float early = !late.dives ? 0.15f : on_pitch(late.kicker) && of(late.kicker).action == kShot ? 0.3f : 0.22f;
    if (-(s_.rate * early) > static_cast<float>(late.late)) return {};
  }
  if (!sees_past_others(way, distance) || (!in_time && out_of_reach(to, way, distance, hard))) return {};
  return block;
}

// 0x1407292C0
Vec3 Defender::flight(int32_t kicker, bool loose) const {
  if (loose || !on_pitch(kicker)) return s_.ball.step(1, s_.rate);
  const BlockPlayer& him = of(kicker);
  Vec3 one;
  go(one, him.kick_way, 1.0f);
  const float metres = (him.action == kLongPass || him.action == kShot ? 90.0f : 60.0f) * 1000.0f / (s_.rate * 3600.0f);
  return {metres * one.x, metres * one.y, metres * one.z};
}

// He has seen it coming for long enough. 0x1407282D0
bool Defender::reacts_to(const BlockPlayer& him) const {
  return s_.frame - him.began >= static_cast<int32_t>(s_.rate * (ramp_down(static_cast<float>(s_.reaction), 40.0f, 99.0f) * 0.05f + 0.1f) + 0.5f);
}

View Defender::view(const Block& block) const {
  const int32_t who = kicker();
  View v{.at = block.aim, .flight = flight(who, block.loose), .loose = block.loose, .kind = s_.touch_kind};
  v.height = body_part(v.at.y, s_.body());
  v.kmh = kmh_from(std::max(seen(s_.step).z, 0.0f), s_.rate);
  const auto kind_of = [&](const BlockPlayer& him) {
    if (him.frame >= him.touch) return;
    if (him.action == kShot || him.feints) v.kind = kShotAt;
    else if (him.action == kLongPass) v.kind = kLongKicked;
  };
  float way = direction_degrees(v.flight);
  if (on_pitch(s_.owner)) {
    const BlockPlayer& him = of(s_.owner);
    if (open_kick(him.action)) {
      v.reacts = reacts_to(him);
      Vec3 kicked;
      go(kicked, him.kick_way, 1.0f), way = direction_degrees(kicked);
      kind_of(him);
      if (4.0f > level_squared(own_.place, him.place)) v.height = std::min(v.height, 2);
    } else {
      if (him.feints) v.kind = kShotAt;
      way = direction(him.place, own_.place);
    }
  } else {
    for (const int32_t p : s_.opponents) {
      if (v.kind == kShotAt || v.kind == kLongKicked) break;
      if (!on_pitch(p)) continue;
      const BlockPlayer& him = of(p);
      if (!open_kick(him.action)) continue;   // a feint of his is not seen here, as in the original
      v.reacts = reacts_to(him), kind_of(him);
    }
  }
  v.crosses = crossing_class(v, way, who);
  v.dives = may_dive(v, who);
  v.squared = level_squared(own_.place, v.at);
  v.ahead = distance_class(v);
  v.pace = v.crosses != 0 ? (v.kmh >= 13.5f && v.dives ? 3 : 2) : v.kmh > 13.5f;
  v.angle = side_angle(v);
  v.at_goal = -s_.pitch.penalty_area_x >= s_.side * v.at.x && s_.pitch.penalty_area_half_width >= std::fabs(v.at.z);
  return v;
}

// 0x1407289D0. `way`: of the ball
int32_t Defender::crossing_class(const View& v, float way, int32_t kicker) const {
  const float turned = std::fabs(turn(own_.facing, wrapped_degrees(way))), aside = std::fabs(turn(own_.facing, direction(own_.place, v.at)));
  float limit = own_.action == kWatches || v.kmh < 11.0f || aside > 33.75f ? 130.0f : 157.5f;
  if (v.kmh < 8.0f) limit = 112.5f;
  const Vec3 begins = !v.loose && on_pitch(kicker) ? ball(of(kicker).touch - of(kicker).frame) : ball(1);
  Vec3 behind = begins, beyond = begins, ahead = own_.place;
  go(behind, wrapped_sum(way, 180.0f), 1.0f), go(beyond, wrapped_degrees(way), 50.0f), go(ahead, own_.facing, 20.0f);
  const bool cuts = crossing(behind, beyond, own_.place, ahead).has_value();
  if (!cuts) limit = 90.0f;
  if (turned > limit) return 0;
  if (turned > 60.0f && cuts) return 1;
  return aside >= 30.0f || level_squared(own_.place, v.at) < 1.5625f ? 2 : 1;
}

// 0x140728DB0
int32_t Defender::distance_class(const View& v) const {
  const float ahead = seen(v.at - own_.place).z, share = v.loose ? 0.8f : 1.0f, body = s_.body();
  if (v.crosses == 0) return ahead >= share * 0.75f * body;
  if (ahead >= body * 2.75f) return 2;
  return ahead >= share * 1.6f * body;
}

// 0x140728F70
float Defender::side_angle(const View& v) const {
  if (v.pace < 2) return turn(own_.facing, direction(soon(6.0f), v.at));
  Vec3 ahead = s_.recent_step;
  if (const float size = math::length(ahead); size != 0.0f) ahead = {ahead.x / size, ahead.y / size, ahead.z / size};
  const Vec3 there = plus(own_.place, 16000.0f / (s_.rate * 3600.0f) * static_cast<float>(frames(16.0f)), ahead);
  const float off = std::fabs(turn(own_.facing, direction(there, v.at)));
  return sign_of(turn(own_.facing, direction(there, ball(0)))) * off * -1.0f;
}

// 0x1407293F0
bool Defender::may_dive(const View& v, int32_t kicker) const {
  constexpr float kBeside = 3.75f;
  if (v.height > 3) return false;
  const float way = direction(own_.place, v.at), after = static_cast<float>(frames(10.0f));
  for (int32_t p = 0; p < static_cast<int32_t>(s_.players.size()); ++p) {
    if (team_of(p) == team_of(s_.player)) continue;
    const Vec3 there = plus(of(p).place, after, of(p).expected);
    const float squared = level_squared(there, own_.place);
    if (squared < kBeside * kBeside && squared > 0.0f && angle(way, direction(own_.place, there)) < 22.5f) return false;
  }
  if (on_pitch(s_.goalkeeper)) {
    const BlockPlayer& him = of(s_.goalkeeper);
    if ((him.touch != 0 && him.touch + 1 >= him.frame ? 3.0f : 2.3f) > level(him.place, v.at)) return false;
  }
  if (!v.loose && on_pitch(kicker) && of(kicker).action == kPass) return false;
  if (level_squared(own_.place, v.at) <= (v.loose ? 9.0f : 5.29f)) return false;
  return s_.side * own_.place.x <= -(s_.pitch.penalty_area_x - 3.0f);
}

// 0x140728420
int32_t Defender::row(const View& v) {
  const bool shot = v.kind == kShotAt, loose = v.loose;
  const auto one_of_three = [&](int32_t first) { return first + random_.below(3); };
  const auto dive = [&] { return loose || (s_.frame & 1) != 0 ? 298 : 299; };
  if (v.pace == 3) return dive();
  if (v.pace == 1) {
    if (v.height <= 2 || !within(v.kind, 3, 5)) {
      if (loose || !shot) return 282;
      return v.dives ? kAsideRunning : v.height == 0 ? 266 : v.height == 1 ? 267 : 268;
    }
    if (v.kmh >= 22.0f) return 285;
    if (loose && shot && (v.dives || v.at_goal)) return one_of_three(v.height > 3 ? 279 : 276);
    return v.height <= 3 ? 276 : v.height == 4 ? 281 : 283;
  }
  if (v.pace == 0) {
    if (v.height <= 3 && shot) {
      if (v.height > 2) return loose ? one_of_three(251) : kAside;
      if (!loose) return v.height != 0 ? 243 : 240;
      return v.height == 2 ? one_of_three(246) : v.height == 1 ? 244 : 242;
    }
    if (v.height <= 1) return loose ? 242 : kStandsStill;
    if (v.height == 2) return 245;
    if (v.height <= 5) {
      if (shot) return !loose ? 255 : v.height > 4 ? 259 : 256 + random_.below(2);
      return v.at_goal && v.kind == kLongKicked ? (loose ? 259 : 255) : 254;
    }
    if (v.at_goal && shot) return !loose ? 261 : v.height == 6 ? 262 : v.height > 7 ? 264 : 263;
    return shot || v.kind == kLongKicked ? 260 : kStandsStill;
  }
  // Across his way.
  const float kmh = v.kmh;
  if (v.height == 0 || (v.kind == 1 && v.height < 2)) return v.ahead != 0 ? (11.0f > kmh ? 287 : kStretches) : 11.0f > kmh ? 287 : 16.0f > kmh ? 288 : loose ? 290 : 291;
  if (v.height < 2) {
    if (v.ahead == 2 && v.dives) return dive();
    if (std::fabs(v.angle) > 135.0f) return 291;
    if (v.squared >= 2.25f) return kStretches;
    return kmh < 19.0f ? 288 : loose ? 290 : 289;
  }
  if (v.height > 3) {
    if (v.height > 5 || v.ahead == 0) return kmh >= 22.0f ? 305 : 304;
    return kmh >= 22.0f ? 303 : kmh >= 19.0f ? 301 : 300;
  }
  int32_t chosen = kmh >= 19.0f ? kStretches : v.height == 2 && v.kind == 1 ? 295 : 293;
  if (loose && shot && v.at_goal && kmh > 11.0f && kmh < 22.0f) chosen = v.height == 2 ? 295 : 296;
  return v.ahead >= 1 && v.dives ? dive() : chosen;
}

float Defender::column_angle(int32_t row, const View& v) const {
  const float given = v.angle, to_flight = turn(own_.facing, wrapped_degrees(direction_degrees(v.flight)));
  const auto offset = [&](float of_60) { return seen(v.at - soon(of_60)); };
  switch (row) {
    case 239: case 240: case 242: case 243: case 244: case 245: case 246: case 247: case 248: case kAside: case 251: case 252: case 253: case 254: case 255: case 256: case 257: case 259:
    case 262: case 263: case 264: case 266: case 267: case 268: case 282: case 284: {
      constexpr float kMiddle = 0.108685933f, kWide = 1.8f;   // metres
      const float off = std::fabs(offset(6.0f).x), wide = kMiddle >= off ? 0.0f : off >= kWide ? 1.0f : (off - kMiddle) / 1.69131410f;
      const float least = std::fabs(given) > 0.0f ? 1.0f : 0.0f, side = sign_of(given);
      return (68.5f - least) * side * wide + side * least;
    }
    case 260:
      return s_.pitch.goal.line - 1.5f > std::fabs(own_.place.x) ? sign_of(to_flight) : to_flight;
    case 283:
      return kMissed > std::fabs(offset(6.0f).x) ? sign_of(to_flight) : given;
    case 304: {
      if (v.height > 7) return sign_of(given) * -90.0f;
      const Vec3 off = offset(4.0f);
      return off.z * off.z + off.x * off.x > 6.25f ? sign_of(given) * 90.0f : given;
    }
    default: return given;
  }
}

// 0x14072B020
BlockMove Defender::move(const View& v, bool forced) {
  const anim::ClipChoices& choices = s_.animation.choices;
  BlockMove m;
  m.pace = v.pace, m.row = row(v);
  m.column = closest_column(choices, m.row, column_angle(m.row, v));
  const anim::Choice chosen = choices.at(m.row, m.column);
  m.clip = chosen.clip, m.mirrored = chosen.mirrored;
  if (m.clip < 0) return m;
  const float off_ball = turn(own_.facing, wrapped_degrees(direction(ball(0), own_.place) + 180.0f));
  if (v.pace == 2 && m.row == kStandsStill) m.mirrored = !m.mirrored;
  else if (v.pace >= 2 || (v.pace == 1 && std::fabs(turn(own_.facing, direction_degrees(v.flight))) < 120.0f)) m.mirrored = 0.0f > off_ball;

  m.touch = first_touch(m.clip);
  if (const int32_t who = kicker(); !v.loose && on_pitch(who))
    if (const int32_t left = of(who).touch - of(who).frame; m.touch > left && level_squared(own_.place, ball(left)) < 20.25f) m.cut = std::min(m.touch - left, 20 * m.touch / 100);

  const float where = turn(own_.facing, direction(own_.place, v.at));
  const float rest = turn(direction_degrees(ball_from_start(s_.animation, m.clip, m.mirrored, 0, s_.body())), wrapped_degrees(where));
  float most = v.pace == 0 ? 11.25f : 22.5f;
  if (v.pace >= 2) most = own_.action == kWatches && std::fabs(where) < 80.0f ? 22.5f : 11.25f;
  m.turn = std::clamp(rest, -most, most);
  if (v.pace == 0 && 0.0472505279f >= level_squared(own_.place, v.at)) m.turn = 0;
  if (!forced && m.clip == 81 && v.pace == 2 && std::fabs(where) >= 160.0f) {   // everything else stays as the first clip has it
    m.column = closest_column(choices, m.row, sign_of(off_ball) * 175.0f);
    m.clip = choices.at(m.row, m.column).clip;
  }
  return m;
}

// Whether he gets to the ball. `strictly`: with a part of his body, without more change of his speed than his steps can hide; else it only has to be near him. 0x140729880
Reach Defender::reach(const Block& block, bool strictly) {
  const View v = view(block);
  const BlockMove m = move(v, strictly);
  Reach r;
  r.dives = m.clip == 86 || m.clip == 87;
  if (m.clip < 0 || (!r.dives && v.crosses == 2) || !v.reacts) return r;
  if (v.pace == 0 && off_front(direction(own_.place, ball(1))) > 67.5f) return r;
  const Vec3 step = seen(s_.step);
  if (r.dives && (std::fabs(turn(own_.facing, direction(own_.place, v.at))) >= 40.0f || per_frame(11.0f, s_.rate) > step.z)) return r;
  float most = v.pace == 0 ? (v.kind == kShotAt ? 2.5f : 2.0f) : r.dives ? 6.5f : 2.75f;
  if (m.row == kAside || m.row == kAsideRunning) most = 4.0f;
  if (level(own_.place, v.at) > most || v.at.y >= s_.pitch.goal.height + 0.5f) return r;
  const float kmh = kmh_from(step.z, s_.rate);
  if (v.crosses == 1 && ((m.clip == 83 && s_.gait == 2) || kmh < 8.0f)) return r;

  const BlockLimits limits = block_limits(m.row, kmh, kmh_from(step.x, s_.rate));
  const BallReach wanted{.clip = m.clip, .mirrored = m.mirrored, .ball = v.at, .turn = m.turn, .frames = m.touch - m.cut, .faster = limits.faster, .backwards = limits.backwards, .slower = limits.slower,
                         .to_left = limits.to_left, .to_right = limits.to_right, .sideways_slower = limits.sideways_slower};
  const ReachStart from{own_.place, own_.facing, s_.step, s_.body(), s_.rate};
  const float missed = std::fabs(v.at.y - (seen(place_by_clip(wanted, from, s_.animation) - own_.place).y + ball_from_body(s_.animation, m.clip, m.mirrored, 0, s_.body()).y));
  if (missed > kMostMissed) return r;
  r.there = !strictly || (v.height < 7 && (missed <= kMissed || m.row == kAsideRunning) && reach_ball(wanted, from, s_.animation).reaches);

  if (v.loose) {
    r.late = frames_to_pass(s_.ball, soon(6.0f)) - m.touch;
    return r;
  }
  int32_t left = 0;
  if (const int32_t who = kicker(); on_pitch(who)) r.kicker = who, left = of(who).touch - of(who).frame;
  const float flies = level(ball(left), v.at) / level(v.flight, {});
  r.late = flies < 100000.0f ? static_cast<int32_t>(flies) + left - m.touch : std::numeric_limits<int32_t>::min() / 2;   // a ball that lies still: never in time
  return r;
}

}  // namespace

std::optional<Block> choose_block(const BlockSituation& situation, MatchRandom& random) { return Defender(situation, random).choose(); }
BlockMove block_move(const BlockSituation& situation, const Block& block, MatchRandom& random) { return Defender(situation, random).move(block, false); }

BlockLimits block_limits(int32_t row, float kmh_ahead, float kmh_aside) {
  BlockLimits limits;
  if (5.0f > std::fabs(kmh_ahead)) {
    if (5.0f > std::fabs(kmh_aside)) limits.to_left = limits.to_right = 2.0f;
    else limits.sideways_slower = 0, limits.to_left = 0.0f > kmh_aside ? 4.0f : 0.0f, limits.to_right = 0.0f > kmh_aside ? 0.0f : 4.0f;
  }
  if (row == kStandsStill) limits.faster = 7.0f, limits.backwards = limits.slower = 8.0f;
  else if (row == kStretches) limits.faster = 2.0f;
  return limits;
}

BlockConstants decode_block_constants(std::span<const uint8_t> section) {
  BlockConstants c;
  const auto word = [&](size_t at) {
    uint32_t v = 0;
    if (at + 4 <= section.size()) std::memcpy(&v, section.data() + at, 4);
    return v;
  };
  const auto number = [&](size_t at) { const uint32_t v = word(at); float f = 0; std::memcpy(&f, &v, 4); return f; };
  const auto flag = [&](size_t at) { return at < section.size() && section[at] != 0; };
  const size_t close = word(4), waits = word(8), kinds = word(close + 16);
  c.on = flag(0), c.wait = number(waits), c.wait_fast = number(waits + 4);
  c.close = {.on = flag(close + 12), .by_goal_only = word(close) == 1, .distance = number(close + 4), .distance_shot = number(close + 8), .crosses = flag(kinds), .long_passes = flag(kinds + 1),
             .shots = flag(kinds + 2), .passes = flag(kinds + 3), .passes_to_come = flag(kinds + 4)};
  return c;
}

}  // namespace pes::match
