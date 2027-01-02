#include "match/get_ball_rules.h"

#include <cmath>
#include <initializer_list>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/pitch_lines.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match::getting {
namespace {

// How long he takes to a place in every way of going, answered when it is asked: to stand there or to pass it, by pace, running or with his eyes elsewhere. 0x140934E90, 0x140934A30
class Table {
 public:
  Table(const Getting& g, const Vec3& place) : g_(g), place_(place) {}
  int32_t frames(bool passes, int32_t pace, bool looks = false) { return at(passes, pace, looks).frames; }
  bool on_the_way(bool passes, int32_t pace, bool looks = false) { return at(passes, pace, looks).on_the_way; }

 private:
  struct Entry {
    bool known = false, on_the_way = false;
    int32_t frames = 0;
  };
  const Entry& at(bool passes, int32_t pace, bool looks) {
    Entry& e = entries_[static_cast<size_t>((passes ? 7 : 0) + (looks ? 3 : -1) + pace)];
    if (e.known) return e;
    e.known = true;
    if (const auto time = g_.ask.to({.place = place_, .pace = pace, .looks_elsewhere = looks, .stops = !passes})) e.frames = time->frames(g_.rate()), e.on_the_way = time->on_the_way;
    return e;
  }
  const Getting& g_;
  Vec3 place_;
  std::array<Entry, 14> entries_{};
};

bool faster(const Vec3& step, float kmh, float rate) { return level_squared(step, {}) > square(per_frame(kmh, rate)); }

// What every route says of itself. 0x140934CB0
void tell(Getting& g, const GetBallMemory::Route& r, float speed) {
  GetBallMemory::Order& o = g.m.order;
  o.watches = r.watches, o.pace = r.pace, o.speed = speed, o.look = r.look, o.second = r.second;
}

// --- He stops for the ball.

constexpr float kSlowing = 0.75f;              // metres, 0x1434A248C

Vec3 stopping_place(const Getting& g) {        // 0x140936300
  const GetBallMemory::Stop& r = g.m.stop;
  const GetBallMemory::Situation& at = g.m.at;
  Vec3 to = at.place;
  if (r.turns) to = to + r.offset;
  else to = plus(to, static_cast<float>(g.he().height_cm) / 100.0f * 0.5f <= g.point(at.frame).y ? 0.0f : 1.0f, at.offset);
  if (r.slows) go(to, g.s.ball_way, std::fmax(kSlowing - level(at.nearest, g.he().place), 0.0f) * 3.0f);
  return to;
}

// Which way he turns to the ball, and where he puts himself to it. 0x140938440
class Turning {
 public:
  explicit Turning(Getting& g) : g_(g), at_(g.m.at), r_(g.m.stop), he_(g.he()), place_(he_.place), to_(at_.place + at_.offset) {}

  void look() {
    const float to_ball = direction(place_, start()), to_place = direction(place_, to_), far = level_squared(place_, to_);
    const int32_t beside_him = nearest_frame(g_.ball(), place_);
    way_ = far < 0.25f ? to_ball : to_place, to_ball_ = to_ball;
    if (shields() || takes_along()) {
      r_.offset = {}, r_.turns = true;
      go(r_.offset, aside_, (g_.ball().peak.y >= 0.75f ? 0.15f : 0.25f) * g_.s.body_size);
    } else {
      r_.offset = {}, r_.turns = false;
    }
    const Vec3& next = g_.point(beside_him);
    if (level_squared(place_, next) > 1.0f || g_.ball().peak.y > 1.0f || far > 1.0f || angle(he_.facing, g_.s.ball_way) < 45.0f || faster(g_.s.mean_step, 13.5f, g_.rate())) way_ = to_ball;
    if (far >= 0.25f && far > 1.0f && off(to_ball, to_place) > 90.0f) {
      float beside_it = 0.0f;
      if (beside_him < g_.frames(0.5f) && off(he_.facing, g_.s.ball_way) < 30.0f && faster(g_.ball().velocity, 28.0f, g_.rate()))
        beside_it = math::turn(to_ball, direction(place_, next)) <= 0.0f ? -90.0f : 90.0f;
      way_ = math::wrapped_degrees(to_ball + beside_it);
    }
    if (level_squared(next, place_) > 0.25f && off(way_, he_.facing) > 135.0f) {
      const float against_it = math::wrapped_degrees(g_.s.ball_way + 180.0f);
      way_ = math::wrapped_degrees(math::wrapped_degrees(he_.facing + 180.0f) + (math::turn(he_.facing, against_it) >= 0.0f ? -45.0f : 45.0f));
    }
    r_.look = place_;
    go(r_.look, way_, 5.0f);
  }

 private:
  const Vec3& start() const { return g_.point(0); }

  // An opponent is about to be there as soon as the ball: he puts himself between the two.
  bool shields() {
    const int32_t other = nearest_by_frames(), frame = at_.frame, his = at_.other_frames;
    if (!is_player(other) || !(his < frame - static_cast<int32_t>(g_.rate() * -0.5f) && his - static_cast<int32_t>(g_.rate() * -0.5f) > frame && his < g_.frames(0.75f))) return false;
    if (g_.s.next_kick != kTrap || !(g_.ball().peak.y < 1.0f)) return false;
    const Vec3& o = g_.of(other).place;
    if (!(frame < nearest_frame(g_.ball(), o)) && !(level_squared(to_, g_.point(his)) < 0.5625f)) return false;
    const float from_him = direction(o, start());
    if (!(off(g_.s.ball_way, from_him) > 22.5f)) return false;
    way_ = from_him, aside_ = direction(to_, o);
    if (const float turned = math::turn(to_ball_, from_him); turned > 45.0f) way_ = math::wrapped_degrees(to_ball_ + 45.0f);
    else if (turned < -45.0f) way_ = math::wrapped_degrees(to_ball_ - 45.0f);
    return true;
  }
  // The one of the others who is as late as he is. 0x140935000
  int32_t nearest_by_frames() const {
    const float own = g_.board().frames_of(g_.s.player);
    float least = -0.1f;
    int32_t who = kNoPlayer;
    for (int32_t k = 10; k >= 0; --k) {
      const int32_t p = (1 - g_.own_side()) * 11 + k;
      if (!g_.man(p).plays) continue;
      const auto apart = static_cast<float>(static_cast<int32_t>(std::fabs(static_cast<float>(static_cast<int32_t>(own - g_.board().frames_of(p))))));
      if (least < 0.0f || least > apart) least = apart, who = p;
    }
    return who;
  }

  // He turns to where he wants to go with it, and leaves the ball on the other side.
  bool takes_along() {
    bool found = false;
    const auto beside_it = [&](float from, float turned) { aside_ = math::wrapped_degrees(from + (turned >= 0.0f ? -90.0f : 90.0f)), found = true; };
    const auto wide = [](float turned) { return std::fabs(turned) > 22.5f && std::fabs(turned) < 150.0f; };
    const bool goes_there = g_.s.ordered && g_.s.next_action != kAcross;
    if (!goes_there) {
      const float seen = direction(to_, start());
      way_ = r_.way;
      if (const float turned = math::turn(seen, r_.way); wide(turned)) beside_it(seen, turned);
    } else {
      const float up = math::turn(to_ball_, g_.s.up > 0 ? 90.0f : 270.0f), wanted = math::turn(to_ball_, math::wrapped_degrees(direction(place_, g_.s.ordered_to)));
      float least = -30.0f, most = 30.0f;
      if (std::fabs(up) > 30.0f) {
        const float limit = std::fmin(std::fabs(place_.z) / g_.pitch().penalty_area_half_width, 1.0f) * 25.0f + 30.0f;
        (up <= 0.0f ? least : most) = up <= 0.0f ? std::fmax(up, -limit) : std::fmin(up, limit);
      }
      float turned = most <= wanted ? most : wanted;
      if (turned <= least) turned = least;
      way_ = math::wrapped_degrees(to_ball_ + turned);
      if ((r_.turns || wide(turned))) beside_it(to_ball_, turned);
    }
    if (goes_there && found) return true;
    if (level_squared(g_.ball().velocity, {}) >= 1.9290125f || level_squared(start(), place_) >= 2.25f) return found;
    aside_ = math::wrapped_degrees(he_.facing + 180.0f);
    return true;
  }

  Getting& g_;
  const GetBallMemory::Situation& at_;
  GetBallMemory::Stop& r_;
  const BoardPlayer& he_;
  const Vec3 place_, to_;
  float way_ = 0, to_ball_ = 0, aside_ = 0;
};

// The ball hardly moves, or has passed him: he looks at it, and goes a little beside it. 0x140938280
void stop_while_running(Getting& g) {
  GetBallMemory::Stop& r = g.m.stop;
  if (r.watches != 0) return;
  const Vec3& start = g.point(0);
  r.look = g.point(1), r.offset = {};
  r.turns = !(level_squared(g.ball().velocity, {}) >= 25.0f || level_squared(start, g.m.at.place) >= 1.0f);
  if (r.turns) go(r.offset, direction(start, g.he().place), g.s.body_size * 0.75f);
}

}  // namespace

void forget_stop(GetBallMemory& m) { const float way = m.stop.way; m.stop = {}, m.stop.way = way; }
void forget_aside(GetBallMemory& m) { const int32_t has_time = m.aside.has_time; m.aside = {}, m.aside.has_time = has_time; }
void forget_opponent(GetBallMemory& m) { const GetBallMemory::Opponent was = m.opponent; m.opponent = {}, m.opponent.seen = was.seen, m.opponent.to_stand = was.to_stand; }

// How he comes to a stop there: running or with his eyes on the ball, how fast, and whether he would be late.
bool plan_stop(Getting& g) {
  GetBallMemory::Stop& r = g.m.stop;
  const BoardPlayer& he = g.he();
  const Vec3& place = he.place;
  const Vec3 to = stopping_place(g);
  const int32_t frame = g.m.at.frame, soon = g.soonest(), second = static_cast<int32_t>(g.rate());
  Table times(g, to);
  const float far = level_squared(place, to), way = direction(place, to);
  const int32_t beside_him = nearest_frame(g.ball(), place);
  const Vec3& next = g.point(beside_him);
  const auto watches_now = [&] {
    if (level_squared(g.ball().velocity, {}) > 1.9290125f && !(level_squared(place, g.point(2)) <= level_squared(place, g.point(1)))) return false;
    const float across = off(way, math::direction_degrees(g.step(beside_him)));
    const bool lies_right = !((across > 12.0f || static_cast<float>(he.height_cm) / 100.0f + 0.5f <= next.y) && (across > 20.0f || beside_him >= second) && (across > 80.0f || far >= 9.0f));
    if (lies_right) {
      if (beside_him >= soon && r.pace != 4 && beside_him < second) return true;
      if (beside_him != 0 && beside_him < second && r.pace != 4 && level_squared(next, place) < 4.0f && angle(he.facing, g.s.ball_way) > across) return true;
    }
    const auto near_enough = [&] {
      if (times.frames(false, 3, true) < frame - soon || (times.frames(false, 3, true) < frame && times.on_the_way(false, 3))) return true;
      if (!g.slower(frame, 5.0f) && level_squared(g.step(frame), {}) != square(per_frame(5.0f, g.rate())) && ((r.pace == 3 && times.frames(false, 2) < frame - soon) || r.pace == 2)) return true;
      const Vec3 step = step_if_moves(he.step, he.gait, g.rate());
      return square(square(per_frame(18.0f, g.rate())) <= level_squared(step, {}) ? 2.5f : 1.0f) > far || square(g.s.stops.z) + square(g.s.stops.x) > far;
    };
    if (!near_enough()) return false;
    if (off(way, g.s.ball_way) < 22.5f) return true;
    const float against_it = off(he.facing, math::wrapped_degrees(g.s.ball_way + 180.0f));
    if (frame <= g.frames(against_it <= 40.0f ? 1.8f : 1.2f) || far <= 2.25f || level_squared(next, place) <= 2.25f) return true;
    if (frame - times.frames(false, 3, true) > g.frames(0.7f) && far <= 12.25f) return true;
    return std::min(times.frames(false, 3), times.frames(false, 4)) > times.frames(false, 3, true);
  };
  if (r.watches != 1) {
    if (watches_now()) r.watches = true, r.pace = std::min(r.pace, 3);
    else if (r.pace == 4 && far < 25.0f && times.on_the_way(false, 4)) r.pace = 3;
  }
  if (r.watches == 1) {
    if (r.pace > 1 && times.frames(false, 1, true) < frame - soon) r.pace = 1;
    else if (r.pace > 2 && times.frames(false, 2, true) < (times.on_the_way(false, 2, true) ? frame : frame - soon) && far < 5.76f) r.pace = 2;
    r.lets_go = !(level_squared(next, place) < 0.25f || far <= 0.25f || times.frames(false, 3, true) <= frame - static_cast<int32_t>(g.rate() * -0.3f));
    return true;
  }
  if (r.pace == 4) {
    r.lets_go = frame - static_cast<int32_t>(g.rate() * -0.1f) < times.frames(false, 4);
    if (r.lets_go) return true;
  }
  const float speed = level_squared(he.step, {});
  const bool has_time = [&] {
    if (speed > square(per_frame(22.0f, g.rate()))) return frame - times.frames(false, 4) > g.frames(0.5f) && frame - times.frames(false, 3, true) > soon;
    return speed > square(per_frame(13.5f, g.rate())) && far < 5.76f && frame - times.frames(false, 3) > g.frames(0.5f) && frame - times.frames(false, 2, true) > soon;
  }();
  if (has_time) {
    r.pace = speed > square(per_frame(22.0f, g.rate())) ? 3 : 2;
    return true;
  }
  r.lets_go = false;
  if (r.watches != 0) return true;
  if (r.pace == 3) r.lets_go = times.frames(false, 3) > frame;
  else if (r.pace == 4) r.lets_go = !times.on_the_way(false, 4) && times.frames(false, 4) > frame;
  return true;
}

// Whether the opponent he goes at can be left alone, because he himself wants to take the ball somewhere.
bool may_stop(Getting& g) {
  GetBallMemory::Stop& r = g.m.stop;
  r.comes_to_stop = false;
  int32_t n = g.m.at.frame;
  while (n > 0 && !(g.step(n).y >= 0.0f)) --n;
  if (1.5f >= g.point(n).y || g.m.at.whom == kNoPlayer) return false;
  r.comes_to_stop = true;
  return g.s.kick_work == 0 && g.has_wish();
}

// The way he means to take the ball at first, seen from where he means to have it: to the line of the attacked goal, but no more than 45 degrees off the way to the ball. 0x140937FD0
float first_way(const Getting& g) {
  const Vec3& place = g.m.at.place;
  const float to_ball = direction(place, g.point(0)), ahead = direction(place, {static_cast<float>(g.s.up) * g.pitch().goal.line, 0.0f, 0.0f});
  const float off = math::turn(to_ball, ahead);
  if (std::fabs(off) <= 45.0f) return ahead;
  return math::wrapped_degrees(off <= 0.0f ? to_ball - 45.0f : to_ball + 45.0f);
}

bool stop(Getting& g) {
  GetBallMemory::Stop& r = g.m.stop;
  const GetBallMemory::Situation& at = g.m.at;
  const BoardPlayer& he = g.he();
  if (!r.active) r.way = first_way(g);
  else if (r.lets_go) return r.active = false;
  r.active = true;
  Turning(g).look();
  if (r.slows) r.watches = true, r.pace = level_squared(g.step(at.nearest_frame), {}) > square(per_frame(28.0f, g.rate())) ? 2 : 1;   // 0x1409381F0
  else plan_stop(g);
  const auto second = static_cast<int32_t>(g.rate());
  if (at.other_frames >= at.nearest_frame + second && r.watches == 1 && r.pace == 1 && at.nearest_frame <= g.frames(0.5f) && level_squared(at.nearest, he.place) <= square(kSlowing)) r.slows = true;   // 0x140939220
  stop_while_running(g);
  tell(g, r, -1.0f);
  g.m.order.target = stopping_place(g);
  if (r.lets_go) g.m.order.stands = false;
  ++r.frames;
  return true;
}

// --- He steps into the way of a high ball that comes down, and lets it drop before him.

bool has_time_aside(const Getting& g) { return g.he().meets_in >= g.frames(2.0f) && g.he().meets_in - g.he().soon >= static_cast<int32_t>(g.rate()); }

bool aside(Getting& g) {
  GetBallMemory::Aside& r = g.m.aside;
  const GetBallMemory::Situation& at = g.m.at;
  const BallPath& ball = g.ball();
  const Vec3& place = g.he().place;
  const float wanted = g.wanted_way();
  if (r.active) {
    r.active = !(r.mode == 0 || wanted < 0.0f);
  } else {
    r.active = [&] {
      if (ball.bounces.frames[0] < at.frame || level_squared(ball.bounces.position[0], at.place) > 4.0f || ball.peak.y < 3.0f) return false;
      if (g.s.since < g.frames(0.5f) || (g.step(g.frames(0.1f)).y > 0.0f && g.s.since < static_cast<int32_t>(g.rate()))) return false;
      if (angle(direction(g.point(0), place), g.s.ball_way) > 90.0f || !r.has_time || !g.m.order.stands || level_squared(at.place, place) > 9.0f) return false;
      if (wanted < 0.0f) return false;
      const float turned = angle(g.s.ball_way, wanted);
      if (!(turned <= 45.0f || turned >= 135.0f)) return false;
      r.mode = 1;
      return true;
    }();
  }
  if (!r.active) return false;
  r.watches = true, r.pace = g.s.hurries ? 3 : 2;
  r.look = place;
  go(r.look, direction(place, g.point(0)), 5.0f);
  tell(g, r, -1.0f);
  // Two metres further on along its way, where it is not too high for him any more and has not bounced up again.
  Vec3 to = g.point(nearest_frame(ball, place));
  go(to, math::wrapped_degrees(angle(g.s.ball_way, wanted) >= 90.0f ? math::wrapped_degrees(g.s.ball_way + 180.0f) : g.s.ball_way), 2.0f);
  constexpr float kHigh = 2.585f, kLow = 1.46f;   // 0x1406E6A40
  const float up_to = g.s.body_size * (at.other_frames - at.frame <= g.frames(1.5f) ? kHigh : kLow);
  int32_t first = 0;
  while (first < kLast && !(up_to > g.point(first).y)) ++first;   // 0x140A6CF90
  int32_t last = at.frame;
  while (last < BallPath::kPoints && !(g.step(last).y > 0.0f && g.point(last).y > g.s.body_size * kLow)) ++last;
  last = std::min(last, kLast);
  const int32_t n = nearest_frame(ball, to);
  g.m.order.target = n < first ? g.point(first) : n > last ? g.point(last) : to;
  ++r.frames;
  return true;
}

// --- He goes at an opponent who has the ball first.

void way_to_opponent(Getting& g) {
  GetBallMemory::Opponent& r = g.m.opponent;
  const GetBallMemory::Situation& at = g.m.at;
  const Vec3& place = g.he().place;
  const auto up = static_cast<float>(g.s.up);
  if (std::fabs(place.z - at.place.z) < 2.0f && !(up * at.place.x <= up * place.x)) return;
  const float moved = level_squared(r.seen, at.place);
  if (r.seen_in == g.board().frame && !(moved > 0.25f)) return;
  const int32_t his = is_player(at.whom) ? g.of(at.whom).action : 0;
  if (r.frames != 0 && !(moved >= 0.25f && !(sends_ball(his) || kicks_in_play(his) || his == kTrap || his == 18))) return;
  r.fastest = level_squared(place, at.place) >= 10.240001f ? 4 : 3;
  r.closes = at.other_frames - g.frames(0.2f) - r.to_stand[static_cast<size_t>(r.fastest - 3)] >= 0;
  r.seen = at.place, r.seen_in = g.board().frame;
}

bool opponent(Getting& g) {
  GetBallMemory::Opponent& r = g.m.opponent;
  const GetBallMemory::Situation& at = g.m.at;
  const BoardPlayer& he = g.he();
  const Vec3& place = he.place;
  r.active = g.in_play() && at.state == static_cast<int32_t>(GetBallMemory::State::contest);
  if (!r.active) return false;
  way_to_opponent(g);
  // 0x140943040
  if (r.frames > 0 && level_squared(he.aim, at.place) >= 9.0f) r.pace = 4, r.watches = false, r.fastest = 4;
  const WayPoints points = r.frames != 0 ? way_points(g.s.way) : WayPoints{};
  float long_way = 0, rounded = 0;
  if (points.count != 0) {
    Vec3 before = place;
    for (int32_t n = g.s.way.at; n < points.count; ++n) {
      const Vec3& next = points.point[static_cast<size_t>(n)];
      const float part = level(before, next);
      long_way += part, before = next;
      if (n != points.count - 1) rounded += std::fmin(0.3f, part);
    }
  } else {
    long_way = level(place, at.place);
  }
  const float way = direction(place, at.place);
  Vec3 to = place;
  go(to, way, long_way - rounded);
  Table times(g, to);
  for (int32_t pace : {3, 4}) r.to_stand[static_cast<size_t>(pace - 3)] = times.frames(false, pace);
  if (at.frame < g.frames(0.4f)) {
    const float goes = points.count > 2 ? direction(place, next_point(g.s.way)) : way;
    const float wanted = g.wanted_way();
    const bool along = wanted >= 0.0f && off(way, math::wrapped_degrees(wanted)) < 90.0f;
    if (off(math::wrapped_degrees(g.board().kept.goal(static_cast<float>(g.s.up)).ball_way), goes) <= 75.0f && !(g.s.hurries && along)) r.watches = true, r.fastest = std::min(r.fastest, 3);
  }
  const bool watches = (r.seen_in <= 0 || level_squared(r.seen, at.place) < 1.44f) && r.watches == 1;
  r.watches = watches;
  int32_t pace = r.fastest;
  if (watches) {
    pace = std::min(pace, 3);
    if (pace > 2 && off(g.s.ball_way, way) >= 140.0f && level_squared(place, at.place) <= 9.0f && in_lane(g.of(at.whom).place, at.place, direction(at.place, g.point(0)), 1.5f, 4.0f)) pace = 2;
  }
  r.pace = pace;
  if (r.closes) {
    const int32_t later = g.point(at.other_frames).y >= 1.0f ? g.frames(0.5f) : 0, until = -65 * g.soonest() / 100 + at.other_frames;
    for (int32_t k = 1; k <= pace; ++k) {
      if (until > later + times.frames(false, k, watches)) {
        r.pace = k;
        break;
      }
    }
  } else if (off(way, g.s.ball_way) >= 90.0f || long_way <= 5.0f) {
    const bool is_past = !watches && static_cast<float>(g.s.up) * place.x > static_cast<float>(g.s.up) * at.place.x;
    for (int32_t k = pace; k >= 1 && (k > 2 || !is_past); --k) {
      if (at.frame < static_cast<int32_t>(g.rate() * -0.1f) + times.frames(true, k, watches)) {
        r.pace = k;
        break;
      }
    }
  }
  r.look = r.closes && he.action == 3 ? g.point(0) : at.place;   // 0x140943900
  tell(g, r, -1.0f);
  g.m.order.target = at.place + at.offset;
  ++r.frames;
  return true;
}

}  // namespace pes::match::getting
