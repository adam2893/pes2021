#include "match/dodge_aside.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/match_state.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;

constexpr int32_t kShotAtGoal = 5, kTraps = 7, kFirstKick = 8, kThirdKick = 10, kMetSomething = 14;   // kinds of actions, and of touches
constexpr int32_t kGoesForBall = 5;                                              // BoardPlayer::work
constexpr int32_t kStandsStill = 757, kHopsAhead = 774, kDucksAhead = 778;       // rows of the clip table: out of the way without turning
constexpr int32_t kNetRunning = 782, kNet = 784;
constexpr float kNearGoal = 45.0f;                                               // metres from the middle of the pitch, along it
constexpr float kFastest = 22.0f;                                                // km/h; from there on some rules do not change any more

constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
constexpr bool ran_with_it(int32_t touch) { return touch == 6 || touch == 7; }

class Rules {
 public:
  explicit Rules(const AsideSituation& s) : s_(s), b_(s.board), own_(b_.players[static_cast<size_t>(s.player)]), place_(s.from.position) {}

  // Of the ball.
  bool lets_it_pass() const;
  int32_t at_the_ball() const;
  bool keeps_out_of_flight(int32_t after) const;
  bool keeps_out_of_kick(int32_t kicker, int32_t after) const;
  bool jumps_clear(Aside& out) const;
  struct Turn { float by = 0; bool clamped = false; };
  Turn turned_from_ball(const std::optional<Vec3>& looks_at) const;
  // Of the goal.
  bool runs_into_net() const;
  bool stops_himself(Aside& out) const;
  bool runs_into_post() const;
  bool goes_round(Aside& out) const;
  Vec3 nearest_post() const;

  int32_t whole_rate() const { return static_cast<int32_t>(b_.rate); }
  const Vec3& ball(int32_t frame) const { return b_.ball.point(frame).position; }

 private:
  float metres_ahead_of_line() const { return b_.pitch.goal.line - std::fabs(place_.x); }
  bool moves() const { return !(100.0f / (b_.rate * 72.0f) >= math::length(step_if_moves(own_.step, own_.gait, b_.rate))); }   // 5 km/h
  float way() const { return wrapped_degrees(math::direction_degrees(own_.expected)); }
  float own_way() const { return math::direction_degrees(s_.from.step); }
  float ball_way() const { return math::direction_degrees(b_.ball.step(0, b_.rate)); }
  int32_t speed_class() const { return angle(s_.from.facing, own_way()) > 45.0f || s_.kmh < 11.0f ? 0 : s_.kmh >= kFastest ? 2 : 1; }   // 0x140736D30
  int32_t clip_of(int32_t row, int32_t column) const { return s_.animation.choices.at(row, column).clip; }
  struct NetAhead { Vec3 hit, aim; };
  std::optional<NetAhead> net_ahead() const;
  bool round_post_movement(Aside& out) const;

  const AsideSituation& s_;
  const MatchBoard& b_;
  const BoardPlayer& own_;
  const Vec3 place_;
};

// 0x140A07BF0: it is not his. A user's player only gets out of the way of a shot.
bool Rules::lets_it_pass() const {
  const AsideSituation::Touch& touch = s_.touch;
  const int32_t side = side_of(s_.player);
  if (waits_at_restart(own_.action) || !on_his_feet(own_.action) || own_.action == kTraps) return false;
  if (s_.penalty_taker == s_.player) return true;
  if (s_.goalkeeper == s_.player || (is_player(touch.player) && side_of(touch.player) != side) || s_.possession != side) return false;
  if ((s_.steered && touch.kind != kShotAtGoal) || own_.work == kGoesForBall || s_.first == s_.player) return false;
  return static_cast<uint32_t>(b_.frame - touch.frame) >= static_cast<uint32_t>(5 * whole_rate()) / 48;
}

// Whoever has it, or else is about to play it.
int32_t Rules::at_the_ball() const {
  if (is_player(b_.owner)) return b_.owner;
  int32_t found = kNoPlayer;
  for (int32_t side = 0; side < 2; ++side)
    for (const int32_t p : nearest_to_ball(b_, side)) {
      const BoardPlayer& o = b_.players[static_cast<size_t>(p)];
      if (o.touch != 0 && o.before_touch() && (kicks_in_play(o.action) || o.action == kTraps || runs_with_ball(o.action))) found = p;
    }
  return found;
}

// 0x140A07570: it flies on, low enough, and it is for somebody behind him or for the goal; or it is for him and he runs away from it.
bool Rules::keeps_out_of_flight(int32_t after) const {
  const AsideSituation::Touch& touch = s_.touch;
  if (static_cast<double>(math::length(b_.ball.velocity)) < 0.8 || ball(after).y >= static_cast<float>(own_.height_cm) * 0.01f + 0.3f) return false;
  if (!(is_player(touch.player) && side_of(touch.player) == side_of(s_.player)) && !touch.scores) return false;
  const auto from_ball = [&](int32_t p) { return b_.kept.from_ball[static_cast<size_t>(p)]; };
  const int32_t receiver = passed(touch.kind) ? touch.receiver : kNoPlayer;
  if (receiver == s_.player) return !(std::fabs(turn(ball_way(), from_ball(s_.player))) >= 10.0f || std::fabs(turn(own_.facing, ball_way())) >= 10.0f);
  if (!is_player(receiver)) return !passed(touch.kind);
  return !(b_.kept.squared[static_cast<size_t>(s_.player)] > b_.kept.squared[static_cast<size_t>(receiver)] || std::fabs(turn(from_ball(receiver), ball_way())) > 90.0f);
}

// 0x140A07880: a mate is about to shoot, and he stands in the way of the goal.
bool Rules::keeps_out_of_kick(int32_t kicker, int32_t after) const {
  const BoardPlayer& he = b_.players[static_cast<size_t>(kicker)];
  if (he.action >= kFirstKick && he.action < kThirdKick) return false;
  if (he.action == kThirdKick) {
    const float wide = b_.pitch.goal.half_width + 3.5f, line = s_.side * b_.pitch.goal.line;
    const Vec3& there = ball(after);
    const float to_him = direction(there, plus(own_.place, static_cast<float>(after), own_.expected));
    if (turn(direction(there, {line, 0.0f, s_.side * wide}), to_him) < 0.0f || turn(direction(there, {line, 0.0f, -s_.side * wide}), to_him) > 0.0f) return false;
  }
  return !(b_.kept.metres(s_.player) > 6.0f);
}

// 0x140735700: he turns his back to the ball, the less the faster he runs.
Rules::Turn Rules::turned_from_ball(const std::optional<Vec3>& looks_at) const {
  static constexpr std::array<float, 3> kMost{100.0f, 45.0f, 22.5f};
  const float to = looks_at ? direction(ball(0), *looks_at) : ball_way();
  const float whole = turn(s_.from.facing, wrapped_degrees(wrapped_degrees(to) + 180.0f)), most = kMost[static_cast<size_t>(speed_class())];
  const float by = whole > most ? most : std::fmax(-most, whole);
  return {by, std::fabs(whole - by) > 0.1f};
}

// 0x14073BD80 with 0x1407358E0
bool Rules::jumps_clear(Aside& out) const {
  // By how the ball flies there, and by his speed: low, up to the knee, higher; the last and the first when he does not have it in front or behind him.
  static constexpr std::array<std::array<int32_t, 3>, 5> kRows{{{757, 757, 757}, {775, 779, 779}, {776, 780, 780}, {777, 781, 781}, {774, 778, 778}}};
  constexpr float kFar = 25.0f;   // squared
  const float rate = b_.rate, body = s_.from.body;
  if (level_squared(place_, ball(frames_of(3.0f, rate))) > kFar && level_squared(place_, ball(frames_of(9.0f, rate))) > kFar) return false;
  const Vec3 flies = b_.ball.step(0, rate);
  if (square(per_frame(kFastest, rate)) > flies.y * flies.y + flies.x * flies.x + flies.z * flies.z) return false;
  if (angle(ball_way(), direction(ball(0), place_)) > 90.0f) return false;
  const float fast = math::ramp_up(s_.kmh, 8.0f, kFastest);
  if (angle(s_.from.facing, b_.kept.to_ball(s_.player)) > fast * 45.0f * fast + 135.0f) return false;

  const int32_t speed = speed_class(), turns = frames_of(12.0f, rate);
  const Vec3& soon = ball(turns + frames_of(3.0f, rate));
  const int32_t first = body_part(soon.y, body), then = body_part(ball(turns + frames_of(6.0f, rate)).y, body);
  int32_t height = first + then <= 4 ? 1 : first >= 6 && then >= 6 ? 3 : 2;
  if (speed != 0 && angle(s_.from.facing, wrapped_degrees(wrapped_degrees(ball_way()) + 180.0f)) > 45.0f) height = height == 3 ? 4 : height == 1 ? 0 : height;
  out.from = Aside::ball, out.row = kRows[static_cast<size_t>(height)][static_cast<size_t>(speed)], out.clip = clip_of(out.row, out.column);
  if (out.clip < 0) return false;
  const Turn away = turned_from_ball({});
  const auto off_ball = [&](bool mirrored) { return level_squared(place_ + math::turned(clip_way(s_.animation, out.clip, mirrored, 0, body), wrapped_degrees(away.by + s_.from.facing)), soon); };
  out.mirrored = away.clamped ? turn(s_.from.facing, direction(place_, ball(0))) > 0.0f : off_ball(true) > off_ball(false);

  // The ball comes through where he will be, or he has the time to turn away from it.
  const int32_t after = turns + frames_of(2.0f, rate);
  const Vec3 &half = ball(after / 2 + 1), &there = ball(after + 1), &step = s_.from.step;
  out.at = there;
  const float length = std::sqrt(square(step.z) + square(step.x)) * static_cast<float>(turns) + 1.0f, ahead = own_way(), back = wrapped_degrees(wrapped_degrees(ahead) + 180.0f);
  std::array<Vec3, 4> area;
  area[0] = area[1] = plus(place_, static_cast<float>(after / 2), step);
  go(area[0], wrapped_degrees(wrapped_degrees(ahead) + 90.0f), 0.25f), go(area[0], back, 0.5f);
  go(area[1], wrapped_degrees(wrapped_degrees(ahead) - 90.0f), 0.25f), go(area[1], back, 0.5f);
  area[2] = area[1], area[3] = area[0];
  go(area[2], ahead, length), go(area[3], ahead, length);
  for (size_t i = 0; i < area.size(); ++i)
    if (cross(half, there, area[i], area[(i + 1) % area.size()])) return true;
  return reach_ball({.clip = out.clip, .mirrored = out.mirrored, .ball = there, .turn = away.by, .frames = turns, .faster = 3.0f, .backwards = 3.0f, .slower = 5.0f, .to_left = 9.0f, .to_right = 9.0f,
                     .sideways_slower = 9.0f}, s_.from, s_.animation).reaches;
}

// 0x140A07E40: beside the goal, or behind it, he is about to run against its side or its back; in it, out of the pitch side.
bool Rules::runs_into_net() const {
  const float line = b_.pitch.goal.line, half = b_.pitch.goal.half_width, back = b_.pitch.net_back_at_ground, x = std::fabs(place_.x), goes = way();
  if (line - 1.0f > x || !moves()) return false;
  const float end = place_.x >= 0.0f ? 1.0f : -1.0f, across = place_.z < 0.0f ? -1.0f : 1.0f;
  const bool beside = half < std::fabs(place_.z), behind = !beside && s_.behind_line == 2;
  const float depth = end * (x > back ? back : line);
  const float one = beside ? direction(place_, {end * line, 0.0f, across * half}) : direction(place_, {depth, 0.0f, half});
  const float other = beside ? direction(place_, {back * end, 0.0f, across * half}) : direction(place_, {depth, 0.0f, -half});
  const float from = one <= other ? one : other, to = one <= other ? other : one;
  if ((line >= x || behind || beside) ? (goes > to || from > goes) : (to > goes && goes > from)) return false;
  return !(line > x) || !(angle(direction(place_, {end * line, 0.0f, across * half}), goes) < 15.0f);
}

// 0x140736DE0: where the way he faces meets the back or the sides of the goal, and where he then turns: along the back, or to the front of the goal.
std::optional<Rules::NetAhead> Rules::net_ahead() const {
  const float line = b_.pitch.goal.line, half = b_.pitch.goal.half_width, back = b_.pitch.net_back_at_ground, end = place_.x <= 0.0f ? -1.0f : 1.0f, inner = half - 1.0f;
  const bool outside = s_.behind_line == 2;
  Vec3 from = place_;
  go(from, wrapped_degrees(wrapped_degrees(s_.from.facing) + 180.0f), 0.2f);
  const Vec3 to = place_ + math::turned({0.0f, 0.0f, 100.0f}, s_.from.facing);
  const Vec3 corners[2]{{end * back, 0.0f, half}, {end * back, 0.0f, -half}}, posts[2]{{end * line, 0.0f, half}, {end * line, 0.0f, -half}};
  const auto hit = [&](const Vec3& a, const Vec3& b) -> std::optional<Vec3> {
    if (!cross(from, to, a, b)) return {};
    const float share = *meeting(from, to, a, b);
    return Vec3{(to.x - from.x) * share + from.x, (to.y - from.y) * share + from.y, (to.z - from.z) * share + from.z};
  };
  const std::array<std::optional<Vec3>, 3> hits{hit(corners[0], corners[1]), hit(corners[0], posts[0]), hit(corners[1], posts[1])};
  size_t nearest = 0;
  float distance = half * half + line * line;
  for (size_t i = 0; i < hits.size(); ++i) {
    if (!hits[i] || square(hits[i]->z) + square(hits[i]->x) == 0.0f) continue;
    const Vec3& h = *hits[i];
    if (const float his = square(place_.y - h.y) + square(place_.x - h.x) + square(place_.z - h.z); distance > his) nearest = i, distance = his;
  }
  if (!hits[nearest]) return {};
  NetAhead out{.hit = *hits[nearest]};
  if (nearest == 0) {
    out.aim = outside ? Vec3{(back + 10.0f) * end, 0.0f, out.hit.z} : Vec3{end * line, 0.0f, std::clamp(out.hit.z, -inner, inner)};
    out.hit.z = std::clamp(out.hit.z, -(half - 0.5f), half - 0.5f);
  } else {
    out.aim = {end * line, 0.0f, (nearest == 1 ? 1.0f : -1.0f) * (outside ? half * 3.0f : inner)};
    if (line + 0.5f > std::fabs(out.hit.x)) out.hit.x = (line + 0.5f) * end;
    if (std::fabs(out.hit.x) > back - 0.5f) out.hit.x = (back - 0.5f) * end;
  }
  return out;
}

int32_t frames_to_net(const anim::AnimationData& animation, int32_t clip, float rate) {   // he has his hands in it before the clip's touch
  return 3 * anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, rate) / 8;
}

// 0x14073C5D0
bool Rules::stops_himself(Aside& out) const {
  const float facing = s_.from.facing;
  if (std::fabs(place_.x) < kNearGoal || (angle(own_way(), facing) > 45.0f && s_.kmh > 11.0f)) return false;
  const std::optional<NetAhead> net = net_ahead();
  if (!net) return false;
  out.from = Aside::net, out.row = s_.kmh > kFastest ? kNetRunning : kNet, out.clip = clip_of(out.row, out.column);
  out.at = net->hit, out.turn = turn(facing, direction(net->hit, net->aim)), out.mirrored = out.turn < 0.0f;
  if (out.clip < 0) return false;
  const bool at_side = std::fabs(net->hit.x) < b_.pitch.net_back_at_ground - 0.01f;
  if (angle(facing, at_side ? 0.0f : 90.0f) > 45.0f && angle(facing, at_side ? 180.0f : 270.0f) > 45.0f) return false;
  return reach_ball({.clip = out.clip, .mirrored = out.mirrored, .ball = out.at, .frames = frames_to_net(s_.animation, out.clip, b_.rate), .backwards = 8.0f, .slower = 8.0f, .to_left = 8.0f, .to_right = 8.0f,
                     .sideways_slower = 8.0f}, s_.from, s_.animation).reaches;
}

// 0x140A084D0. Not with the ball, and not when he is the one to get a ball that is closer to the post than he is.
bool Rules::runs_into_post() const {
  const float line = b_.pitch.goal.line, half = b_.pitch.goal.half_width, off = std::fabs(place_.z) - half;
  if (metres_ahead_of_line() > 1.0f || off > 1.0f || off < -1.0f || !moves() || s_.had_ball == s_.player || s_.goalkeeper == s_.player) return false;
  const Vec3 post{(place_.x >= 0.0f ? 1.0f : -1.0f) * line, 0.0f, (place_.z >= 0.0f ? 1.0f : -1.0f) * half}, &now = ball(0);
  if (angle(direction(place_, post), way()) > 15.0f && std::fabs(place_.x - post.x) > 0.5f && std::fabs(place_.z - post.z) > 0.5f) return false;
  const float metres = level(place_, post);
  if (metres > 5.0f) return false;
  const bool for_him = s_.first == s_.player || nearest_to_ball(b_, side_of(s_.player))[0] == s_.player;
  return !(for_him && line > std::fabs(now.x) && level(now, post) < 2.0f && metres > level(place_, now));
}

Vec3 Rules::nearest_post() const {   // 0x140737390: to where he is in ten frames
  const float line = b_.pitch.goal.line, half = b_.pitch.goal.half_width;
  const Vec3 soon = plus(place_, 10.0f, s_.from.step);
  const std::array<Vec3, 4> posts{Vec3{line, 0.0f, half}, Vec3{line, 0.0f, -half}, Vec3{-line, 0.0f, half}, Vec3{-line, 0.0f, -half}};
  size_t nearest = 0;
  float distance = half * half + line * line;
  for (size_t i = 0; i < posts.size(); ++i)
    if (const float his = square(soon.y) + square(soon.x - posts[i].x) + square(soon.z - posts[i].z); distance > his) nearest = i, distance = his;
  return posts[nearest];
}

// 0x1407368D0. Along the pitch he passes the post on its inner side, across it by where the ball is; or he goes sideways already.
bool Rules::round_post_movement(Aside& out) const {
  static constexpr std::array<std::array<int32_t, 3>, 3> kRows{{{763, 763, 764}, {787, 787, 788}, {789, 789, 790}}};
  const float facing = s_.from.facing, goes = own_way(), aside = turn(facing, goes);
  if (!(s_.kmh > 8.0f)) return false;
  size_t how = 0;
  if (std::fabs(aside) >= 45.0f) {
    if (std::fabs(aside) <= 60.0f || std::fabs(aside) >= 120.0f) return false;
    how = 2, out.mirrored = aside < 0.0f;
  } else if (angle(goes, 0.0f) < 30.0f) {
    out.mirrored = place_.x > 0.0f;
  } else if (angle(goes, 180.0f) < 30.0f) {
    out.mirrored = !(place_.x > 0.0f);
  } else if (metres_ahead_of_line() >= 0.0f) {
    const float to_ball = turn(facing, direction(place_, ball(0))), off = std::fabs(to_ball);
    how = 1, out.column = off > 135.0f ? 17 : off > 45.0f ? 13 : 9, out.mirrored = to_ball < 0.0f;
  } else {
    const float corner = place_.z * place_.x;
    out.mirrored = s_.behind_line == 2 ? corner < 0.0f : corner > 0.0f;
  }
  out.row = kRows[how][s_.kmh > kFastest ? 2 : s_.kmh > 13.5f ? 1 : 0], out.clip = clip_of(out.row, out.column);
  return out.clip >= 0;
}

// 0x14073C9C0
bool Rules::goes_round(Aside& out) const {
  out.from = Aside::post;
  if (std::fabs(place_.x) < kNearGoal || !round_post_movement(out)) return false;
  out.at = nearest_post();
  return reach_ball({.clip = out.clip, .mirrored = out.mirrored, .ball = out.at, .frames = anim::match_frames(s_.animation.info.touches.at(out.clip).frame, 1.0f, b_.rate), .faster = 3.0f, .backwards = 3.0f,
                     .slower = 8.0f, .to_left = 6.0f, .to_right = 6.0f, .sideways_slower = 6.0f}, s_.from, s_.animation).reaches;
}

// 0x14073CD80: half on the way that his clip leads him, half to where the ball is where the clip has it.
AsideStart start_from_ball(const AsideSituation& s, const Aside& aside, float turned_by) {
  const float rate = s.from.rate, facing = s.from.facing, turns = aside.row == kStandsStill || aside.row == kHopsAhead || aside.row == kDucksAhead ? 0.0f : turned_by;
  const int32_t touch = anim::match_frames(s.animation.info.touches.at(aside.clip).frame, 1.0f, rate);
  const float then = wrapped_degrees(wrapped_degrees(facing) + turns);
  const Vec3 by_clip = s.from.position + math::turned(clip_way(s.animation, aside.clip, aside.mirrored, 0, s.from.body), wrapped_degrees(turns * 0.5f + facing));
  Vec3 off = place_for_ball(s.animation, aside.clip, aside.mirrored, 0, s.from, then, s.board.ball.point(touch + 1).position) - by_clip;
  const float kmh = kmh_from(std::sqrt(square(off.z) + square(off.x)) / static_cast<float>(touch), rate), most = math::ramp_down(s.kmh, 8.0f, kFastest) * 12.0f + 3.0f;
  if (kmh >= most) off = scaled(off, most / kmh);
  const float body = s.animation.info.touches.at(aside.clip).body_angle * (aside.mirrored ? -1.0f : 1.0f);
  return {.glide = {.to = off + by_clip, .frames = touch + 1, .first = s.from.step, .last = math::turned(step_at_touch(s.animation, aside.clip, aside.mirrored, 0, 1.0f, s.from.body, rate), then)},
          .spin = BodyOrder::Spin{.to = wrapped_degrees(wrapped_degrees(wrapped_degrees(facing) + body) + turns), .frames = touch}};
}

}  // namespace

std::optional<Aside> lets_ball_pass(const AsideSituation& s) {
  const Rules r(s);
  if (!ball_comes_near(s.board.kept, s.board.ball, s.player, s.board.rate) || !r.lets_it_pass()) return {};
  const int32_t kind = s.touch.kind, who = r.at_the_ball(), after = 13 * r.whole_rate() / 48;
  const bool sent = kind == kShotAtGoal || passed(kind);
  if (!is_player(who)) {
    // shortcut: after a touch of somebody who runs with the ball the original also asks which way it was meant to go, and does nothing when none is noted; add it when that way is kept with a touch.
    if (!(sent || ran_with_it(kind)) || !r.keeps_out_of_flight(after)) return {};
  } else {
    const BoardPlayer& he = s.board.players[static_cast<size_t>(who)];
    if (side_of(who) != side_of(s.player) || who == s.player || !kicks_in_play(he.action) || he.touch - he.played >= 8 * r.whole_rate() / 48 || !r.keeps_out_of_kick(who, after)) return {};
  }
  Aside out;
  if (!r.jumps_clear(out)) return {};
  if (!sent) out.looks_at = s.board.players[static_cast<size_t>(s.player)].place;
  return out;
}

std::optional<Aside> stops_at_net(const AsideSituation& s) {
  const Rules r(s);
  Aside out;
  if (!r.runs_into_net() || !r.stops_himself(out)) return {};
  return out;
}

std::optional<Aside> rounds_post(const AsideSituation& s) {
  const Rules r(s);
  Aside out;
  if (!r.runs_into_post() || !r.goes_round(out)) return {};
  return out;
}

AsideStart start_aside(const AsideSituation& s, const Aside& aside) {
  if (aside.from == Aside::ball) return start_from_ball(s, aside, Rules(s).turned_from_ball(aside.looks_at).by);
  const anim::MotionInfo& info = s.animation.info;
  const float rate = s.from.rate;
  // 0x14073D7D0 and 0x14073DA40
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, rate); };
  const int32_t frames = aside.from == Aside::net ? frames_to_net(s.animation, aside.clip, rate) : frame_of(info.touches.at(aside.clip).frame);
  AsideStart out{.glide = {.to = place_for_ball(s.animation, aside.clip, aside.mirrored, 0, s.from, wrapped_degrees(s.from.facing), aside.at), .frames = frames + 1, .first = s.from.step,
                           .last = math::turned(step_at_touch(s.animation, aside.clip, aside.mirrored, 0, 1.0f, s.from.body, rate), s.from.facing)}};
  if (const auto turns = info.turns.of(aside.clip); aside.from == Aside::post && !turns.empty())
    out.spin = BodyOrder::Spin{.to = direction(out.glide.to, s.board.ball.point(0).position), .frames = frame_of(turns.front().to) - frame_of(turns.front().from)};
  return out;
}

bool turns_late(int32_t clip) { return (clip >= 2063 && clip <= 2066) || clip == 2070 || (clip >= 2072 && clip <= 2074) || clip == 2076 || clip == 2077; }

bool ball_comes_near(const KeptDistances& kept, const BallPath& ball, int32_t player, float rate) {
  const float share = rate * 0.3f;
  const Vec3 step = ball.step(0, rate);
  return !(kept.squared[static_cast<size_t>(player)] > square(share * step.z) + square(share * step.x));
}

int32_t penalty_taker_at_ball(const BallHistory& history) {
  int32_t taker = kNoPlayer;
  for (const BallHistory::Touch& touch : history.touches) {
    if (touch.kind == kMetSomething) continue;
    if (!is_player(touch.player) || (is_player(taker) && touch.player != taker)) break;
    taker = touch.player;
    if (touch.restart == kPenaltyRestart) return taker;
  }
  return kNoPlayer;
}

bool flies_into_goal(const BallPath& ball, const PitchMeasures& pitch) {
  const GoalFrame& goal = pitch.goal;
  for (int32_t i = 0; i < BallPath::kPoints; ++i) {
    const Vec3& at = ball.point(i).position;
    if (std::fabs(at.x - 0.10868593f) > goal.line) return goal.half_width - goal.post_thickness * 0.5f > std::fabs(at.z) && goal.height - goal.bar_thickness * 0.5f > at.y;   // the offset has one sign for both goals, as in the original
  }
  return false;
}

}  // namespace pes::match
