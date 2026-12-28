#include "match/foot_lead.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "anim/animation_data.h"
#include "formats/anim/leg.h"
#include "match/ball_reach.h"
#include "match/player_body.h"
#include "match/player_move.h"

namespace pes::match {
namespace {

constexpr float kLetsGoIn = 0.1f;                       // seconds
constexpr float kStandsUpIn = 6.0f;                     // frames: the standing foot, when its time is over
constexpr float kLeastMiddle = 0.13f;                   // metres: the foot is lifted so high on its way
constexpr float kFastestFoot = 20.0f;                   // km/h
constexpr float kFootBehind = 0.43f, kLongestLeg = 0.9f;  // of his size: where the standing foot is let go after the touch
constexpr float kBallStep = 0.02f;                      // metres in a frame, by which the goal follows the ball
constexpr float kCentimetre = 0.01f;
constexpr Vec3 kToes{0.19f, 0.04f, 0.0f};               // the ball of the foot, in the axes of anim::foot_point
constexpr std::array<Vec3, 2> kSole{{{0.26f, 0.08f, -0.010025f}, {0.13f, -0.08f, 0.01f}}};  // rows 7 and 8 of 0x14344E2E0
constexpr std::array<Vec3, 3> kInstep{{{0.078223f, 0.030871f, -0.140814f}, {0.122493f, 0.098645f, -0.114613f}, {0.122839f, 0.120976f, 0.089643f}}};  // rows 0 to 2

using math::length, math::unit;
Vec3 between(const Vec3& a, const Vec3& b, float share) { return (1.0f - share) * a + share * b; }
Vec3 from(const anim::Point& p) { return {p.x, p.y, p.z}; }
anim::Point point(const Vec3& v) { return {v.x, v.y, v.z}; }

// A smooth path through up to four places, each with its time from 0 to 1. 0x140A94E90, 0x140A94C30, 0x140A94540
class Path {
 public:
  void add(const Vec3& place, float at) { stops_[count_++] = {place, at, {}}; }

  void smooth() {
    for (size_t i = 1; i + 1 < count_; ++i) stops_[i].speed = unit(unit(way(i)) - unit(stops_[i - 1].place - stops_[i].place));
    const auto stops = stops_;
    set_ends(stops);
    for (int n = 0; n < 3; ++n) balance(), slow_down();
  }

  Vec3 at(float time) const {
    if (time <= 0) return stops_[0].place;
    if (time >= 1.0f) return stops_[count_ - 1].place;
    size_t i = 0;
    while (i + 2 < count_ && time > stops_[i + 1].at) ++i;
    const float span = lasts(i), t = (time - stops_[i].at) / span, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * stops_[i].place + (t3 - 2 * t2 + t) * span * stops_[i].speed + (3 * t2 - 2 * t3) * stops_[i + 1].place + (t3 - t2) * span * stops_[i + 1].speed;
  }

 private:
  struct Stop {
    Vec3 place;
    float at = 0;
    Vec3 speed;
  };
  std::array<Stop, 4> stops_;
  size_t count_ = 0;

  Vec3 way(size_t i) const { return stops_[i + 1].place - stops_[i].place; }
  float lasts(size_t i) const { return stops_[i + 1].at - stops_[i].at; }
  Vec3 beside(size_t part, const Vec3& other) const { return 0.5f * (3.0f / lasts(part) * way(part) - other); }  // without a pull at that end of the part

  void set_ends(const std::array<Stop, 4>& old) {
    stops_[0].speed = beside(0, old[1].speed);
    stops_[count_ - 1].speed = beside(count_ - 2, old[count_ - 2].speed);
  }
  void balance() {  // 0x140A94F30
    const auto old = stops_;
    for (size_t i = 1; i + 1 < count_; ++i) {
      const float before = lasts(i - 1), after = lasts(i);
      stops_[i].speed = 1.0f / (before + after) * (after * beside(i - 1, old[i - 1].speed) + before * beside(i, old[i + 1].speed));
    }
    set_ends(old);
  }
  void slow_down() {  // 0x140A94060: where a short part meets a long one
    for (size_t i = 1; i + 1 < count_; ++i) {
      const Vec3 in = way(i - 1), out = way(i);
      const float a = (in.x * in.x + in.y * in.y + in.z * in.z) / lasts(i - 1), b = (out.x * out.x + out.y * out.y + out.z * out.z) / lasts(i);
      stops_[i].speed = 4.0f * a * b / ((a + b) * (a + b)) * stops_[i].speed;
    }
  }
};

// The state of a lead.
void begin(FootLead& leg, float seconds, float rate) {
  if (seconds <= 0) {
    leg.state = FootLead::State::on;
    return;
  }
  const float shown = leg.state == FootLead::State::going ? 1.0f - std::clamp(leg.age / leg.length, 0.0f, 1.0f) : 0.0f;
  leg.length = std::max(seconds * rate, rate / 300.0f);
  leg.age = shown * leg.length, leg.state = FootLead::State::coming;
}
void end(FootLead& leg, float seconds, float rate) {
  if (seconds <= 0) {
    leg.state = FootLead::State::off;
    return;
  }
  const float hidden = leg.state == FootLead::State::coming ? 1.0f - std::clamp(leg.age / leg.length, 0.0f, 1.0f) : 0.0f;
  leg.length = std::max(seconds * rate, rate / 300.0f);
  leg.age = hidden * leg.length, leg.state = FootLead::State::going;
}

}  // namespace

void let_go(FootLeads& feet, float rate) {
  FootLeads::AtBall& b = feet.at_ball;
  if (b.leg >= 0)
    if (FootLead& leg = feet.legs[static_cast<size_t>(b.leg)]; leg.leads()) end(leg, kLetsGoIn, rate);
  b.leg = -1, b.spot = 10;
}

namespace {

// One frame of both leads.
class Leading {
 public:
  Leading(PlayerBody& body, const PlayerMovement& motion, const BodyOrder& asked, const Performer& performer)
      : body(body), feet(body.feet), p(motion), performer(performer), info(performer.animation.info), rate(performer.rate),
        speed(asked.clip ? asked.clip->speed : body.now.speed), seconds(seconds_played(body, motion.clip, performer)),
        starts(asked.clip ? std::optional(asked.clip->from) : std::nullopt),
        played(starts ? static_cast<int32_t>(rate * *starts + 0.5f) - 1 : frames_played(body, motion.clip, performer)) {}

  void obey(const FeetOrder& order) {
    if (order.stands) feet.standing.waits = 1, feet.standing.order = *order.stands;
    if (order.lets_go) let_go(feet, rate);
    if (order.meets) plan(*order.meets);
    if (order.starts && feet.at_ball.leg < 0) start(*order.starts);
    if (order.ball_moves) follow(*order.ball_moves);
  }

  // 0x1406FF2E0
  void to_ball() {
    FootLeads::AtBall& b = feet.at_ball;
    if (b.leg < 0) return;
    const auto touches = info.touches.of(p.clip);
    if (static_cast<size_t>(b.touch) >= touches.size()) return let_go(feet, rate);
    const anim::Touch& meets = touches[static_cast<size_t>(b.touch)];
    const float last = static_cast<float>(frame_of(meets.reach_to)), hits = static_cast<float>(frame_of(meets.frame));
    if (last <= 0) return let_go(feet, rate);
    FootLead& leg = feet.legs[static_cast<size_t>(b.leg)];
    const float step = speed / rate;
    float touch = hits / rate, ends = last / rate;
    // Both happen in a frame.
    float near_touch = 100.0f, near_end = 100.0f;
    for (float t = b.begins; last / rate + step * 1.1f >= t; t += step) {
      if (const float off = std::fabs(rate * t - hits); near_touch > off) touch = t, near_touch = off;
      if (const float off = std::fabs(rate * t - last); near_end >= off) ends = t, near_end = off;
    }
    ends = std::max(ends, touch + 2.0f * step);
    const float higher = std::fabs(b.goal.y - ball_from_body(performer.animation, p.clip, p.mirrored, b.touch, performer.size).y);
    ends = std::max(ends, touch + 0.25f * std::clamp(2.0f * higher, 0.0f, 1.0f));

    const float now = seconds + step;
    if (b.begins >= touch) {
      end(leg, 0, rate), leg.weight = 1.0f;
      return let_go(feet, rate);
    }
    if (b.begins > now) return;
    if (!leg.leads()) begin(leg, 0, rate);
    if (now > ends) {
      end(leg, 0, rate), leg.weight = 1.0f;
      b.leg = -1, b.spot = 10;
      return;
    }
    const bool after = now > touch;
    const float near = after ? 1.0f - (now - touch) / (ends - touch) : (now - b.begins) / (touch - b.begins);  // 1 at the touch
    if (b.swings) {
      const float at_touch = (touch - b.begins) / (ends - b.begins);
      Path path;
      path.add(b.from, 0), path.add(b.middle, 0.5f * at_touch), path.add(b.goal, at_touch), path.add(b.after, 1.0f);
      path.smooth();
      leg.target = path.at((now - b.begins) / (ends - b.begins));
    } else {
      leg.target = between(after ? b.after : b.from, b.goal, near);
    }
    leg.weight = std::clamp(after ? near : (1.0f - b.weight) * near + b.weight, 0.0f, 1.0f);
    leg.spot = near * (b.spot == 10 ? point_of(meets) : on_side(kInstep.at(static_cast<size_t>(b.spot))));
  }

  // 0x1406FD740
  void stand() {
    FootLeads::Standing& s = feet.standing;
    const bool has_place = !info.pivots.of(p.clip).empty();
    const anim::Pivot pivot = info.pivots.at(p.clip);
    const Times t{frame_of(pivot.from), frame_of(pivot.to), frame_of(pivot.planned), frame_of(info.touches.at(p.clip).frame)};
    const size_t right = pivot.right != p.mirrored ? 1 : 0;
    FootLead& leg = feet.legs[right];
    if (s.led && !starts) {
      s.waits = 0;
      if (!leg.leads()) {
        if (leg.state == FootLead::State::going && (!has_place || t.from >= t.touch || played + 1 >= t.touch || t.from <= played)) return;
        s.led = 0, leg.spot = {};
        return;
      }
      if (!has_place || t.touch <= 0) end_both();
      if (feet.at_ball.leg == static_cast<int32_t>(right)) {
        s.led = 0;
      } else if (s.done >= 1.0f) {
        stay(leg, right, has_place, pivot.on_toes, t);
      } else {
        go_on(leg);
      }
      return;
    }
    if (has_place && t.touch > 0 && played < t.touch && body.glide.frame < body.glide.frames) {
      if (t.from >= t.touch) s.waits = 0;
      if (s.waits == 0 || played >= t.from) return end_both();
      const int32_t in = static_cast<int32_t>(rate * (static_cast<float>(t.planned) / rate - before_step()) / speed + 0.5f);
      Vec3 place = performer.size * kCentimetre * from(pivot.place);
      if (p.mirrored) place.x = -place.x;
      return set_out(leg, right, t, place_in(in) + math::turned(place, facing_in(in, t)));
    }
    if (s.led) return end_both();
    s.waits = 0;
  }

 private:
  struct Times {
    int32_t from, to, planned, touch;   // match frames
  };
  PlayerBody& body;
  FootLeads& feet;
  const PlayerMovement& p;
  const Performer& performer;
  const anim::MotionInfo& info;
  const float rate, speed, seconds;
  const std::optional<float> starts;  // a clip starts in this frame: from here. For the standing foot it counts as if it had played before
  const int32_t played;
  float before_step() const { return starts ? *starts - speed / rate : seconds; }

  int32_t frame_of(int32_t clip_frame) const { return anim::match_frames(clip_frame, 1.0f, rate); }
  Vec3 on_pitch(const Vec3& seen) const { return p.position + math::turned(seen, p.facing); }
  Vec3 ankle(size_t right) const { return on_pitch(right ? body.stance.right_foot : body.stance.left_foot); }
  Vec3 on_side(Vec3 spot) const { return {spot.x, spot.y, p.mirrored ? -spot.z : spot.z}; }
  Vec3 point_of(const anim::Touch& touch) const { return on_side(kCentimetre * from(touch.offset)); }
  float body_angle(int32_t touch) const { return info.touches.at(p.clip, static_cast<size_t>(touch)).body_angle * (p.mirrored ? -1.0f : 1.0f); }

  void end_both() {  // 0x1406FAAF0
    for (size_t i = 0; i < feet.legs.size(); ++i)
      if (feet.legs[i].leads() && feet.at_ball.leg != static_cast<int32_t>(i)) end(feet.legs[i], kLetsGoIn, rate);
  }

  // 0x1406FB580
  void plan(const FeetOrder::Meeting& meeting) {
    FootLeads::AtBall& b = feet.at_ball;
    b.touch = meeting.touch, b.next_goal = meeting.ball;
    Vec3 target = performer.size * kCentimetre * from(info.touches.at(p.clip, static_cast<size_t>(b.touch)).reach_target);
    if (p.mirrored) target.x = -target.x;
    const Vec3 way = math::turned(target - ball_from_start(performer.animation, p.clip, p.mirrored, b.touch, performer.size), meeting.facing - body_angle(b.touch));
    b.next_after = b.next_goal + way;
    b.next_after.y = b.next_goal.y - ball_from_body(performer.animation, p.clip, p.mirrored, b.touch, performer.size).y + target.y;
    if (const int32_t right = foot_of(b.touch); meeting.takes_spot && right >= 0) feet.legs[static_cast<size_t>(right)].spot = point_of(info.touches.at(p.clip, static_cast<size_t>(b.touch)));
  }

  int32_t foot_of(int32_t touch) const {  // 0: left, 1: right, -1: he meets the ball with something else
    const uint8_t own = info.touches.at(p.clip, static_cast<size_t>(touch)).part, part = p.mirrored ? anim::mirrored_part(own) : own;
    return part == 3 ? 0 : part == 6 ? 1 : -1;
  }

  // 0x1406FB8A0
  void start(const FeetOrder::Start& order) {
    FootLeads::AtBall& b = feet.at_ball;
    if (foot_of(b.touch) < 0) return;
    const size_t right = static_cast<size_t>(foot_of(b.touch));
    const FootLead& leg = feet.legs[right];
    b.leg = static_cast<int32_t>(right), b.swings = order.swings, b.spot = order.spot;
    b.from = ankle(right), b.goal = b.next_goal, b.after = b.next_after;
    b.begins = order.at.value_or(seconds);
    b.weight = leg.state == FootLead::State::off ? 0.0f : leg.weight;
    if (!order.swings) return;
    const Vec3 hip = on_pitch(leg.hip);
    const float far = 0.5f * (length(b.from - hip) + length(b.goal - hip));
    b.middle = hip + far * unit(0.5f * (b.from + b.goal) - hip);
    b.middle.y = std::max(b.middle.y, 0.05f);
  }

  void follow(const Vec3& ball) {  // 0x1406FA880
    FootLeads::AtBall& b = feet.at_ball;
    const Vec3 way = ball - b.goal;
    const float far = length(way);
    const Vec3 step = far > kBallStep ? kBallStep / far * way : way;
    b.goal = b.goal + step, b.after = b.after + step;
  }

  Vec3 place_in(int32_t frames) const {  // 0x141EB2950
    return p.position + way_on_glide(body.glide, frames);
  }
  float spun_in(int32_t frames) const {  // 0x141EB27B0: without a turn under way it says 0, whatever his front is (kept as it is)
    if (body.spin_frame >= body.spin_frames) return 0;
    return math::wrapped_degrees(body.spin_from + static_cast<float>(std::min(frames, body.spin_frames)) * body.spin_turn / static_cast<float>(body.spin_frames));
  }
  // His front in so many frames, when the foot comes down.
  float facing_in(int32_t frames, const Times& t) const {
    using Turn = FeetOrder::Stand::Turn;
    const FeetOrder::Stand& order = feet.standing.order;
    if (order.turn == Turn::with_spin) return spun_in(frames);
    const auto share = [&](int32_t from) { return from >= t.planned ? 0.0f : t.planned >= t.touch ? 1.0f : static_cast<float>(t.planned - from) / static_cast<float>(t.touch - from); };
    const int32_t turns = frame_of(info.turns.at(p.clip).from);
    const float own = body_angle(0), by_clip = math::wrapped_degrees(p.facing + share(turns < played + 1 && played + 1 < t.touch ? played : turns - 1) * own);
    if (order.turn == Turn::with_spin_and_clip && body.spin_frame < body.spin_frames) return math::wrapped_degrees(by_clip + math::turn(p.facing, spun_in(frames)));
    const float rest = math::turn(math::wrapped_degrees(p.facing + own), order.facing);
    const bool late = order.turn == Turn::with_spin_and_clip && t.touch > turns && t.touch - turns > turns - played;
    return math::wrapped_degrees(by_clip + share(late ? turns : played) * rest);
  }

  Path path() const {
    Path path;
    for (size_t i = 0; i < 3; ++i) path.add(feet.standing.way[i], 0.5f * static_cast<float>(i));
    path.smooth();
    return path;
  }

  void set_out(FootLead& leg, size_t right, const Times& t, const Vec3& goal) {
    FootLeads::Standing& s = feet.standing;
    const Vec3 here = ankle(right);
    s.way = {here, 0.5f * (goal + here), goal};
    s.hurries = s.way[1].y < kLeastMiddle;
    s.way[1].y = std::max(s.way[1].y, kLeastMiddle);
    const float time = static_cast<float>(t.from) / rate - before_step();
    int32_t frames = static_cast<int32_t>(rate * time / speed + 0.5f);
    const float far = length(goal - here - static_cast<float>(frames) * mean_step(body, 1));
    if (far / time * 3.6f > kFastestFoot) frames = static_cast<int32_t>(rate * (far / (kFastestFoot / 3.6f)) + 0.5f);
    frames = std::max(frames, 4);
    s.step = s.done = 1.0f / static_cast<float>(frames), s.dip = 0;
    if (!leg.leads()) begin(leg, static_cast<float>(frames) / rate * (s.hurries ? 0.5f : 1.0f), rate);
    leg.target = path().at(s.done), leg.spot = {};
    leg.weight = std::min(1.0f, 2.0f * s.step + leg.weight);
    s.led = 1, s.waits = 0;
    if (FootLead& other = feet.legs[1 - right]; other.leads()) end(other, kStandsUpIn / rate, rate);
  }

  void go_on(FootLead& leg) {
    FootLeads::Standing& s = feet.standing;
    s.done = std::min(s.done + s.step, 1.0f);
    s.dip = std::min(0.9f * s.dip, leg.sole);
    leg.target = between(on_pitch(leg.clip_ankle), path().at(s.done), s.done);
    leg.target.y -= 2.0f * (0.5f - std::fabs(s.done - 0.5f)) * s.dip;
    leg.weight = std::clamp((s.hurries ? 2.0f : 1.0f) * s.step + leg.weight, 0.0f, 1.0f);
  }

  // The foot has come down.
  void stay(FootLead& leg, size_t right, bool has_place, bool on_toes, const Times& t) {
    if (has_place && t.from < t.touch) {
      if (const Vec3 toes = on_pitch(leg.toes); on_toes && length(leg.spot) == 0 && toes.y < 0.05f) leg.target = {toes.x, std::min(toes.y, 0.04f), toes.z}, leg.spot = kToes;
      if (t.to > 0 && played + 1 >= t.to) end(leg, kStandsUpIn / rate, rate);
    }
    if (played < t.touch) return;
    const Vec3 step = mean_step(body, 1), goal = feet.standing.way[2];
    if (math::turned(goal - on_pitch(body.stance.pelvis) - step, -p.body_facing).z < -kFootBehind * performer.size) end(leg, kStandsUpIn / rate, rate);
    // From the hip of the other leg, as the original has it (kept as it is).
    if (length(goal - on_pitch(feet.legs[1 - right].hip) - step) / performer.size > kLongestLeg) end(leg, kStandsUpIn / rate, rate);
  }
};

}  // namespace

void lead_feet(PlayerBody& body, const PlayerMovement& motion, const BodyOrder& asked, const Performer& performer) {
  Leading leading(body, motion, asked, performer);
  leading.obey(asked.feet);
  leading.to_ball();
  leading.stand();
}

void show_leads(FootLeads& feet, anim::Pose& pose, const PlayerMovement& motion, const Vec3& place, const Performer& performer) {
  const anim::Skeleton& skeleton = performer.animation.skeleton;
  Vec3 strikes = 0.5f * kCentimetre * from(performer.animation.info.touches.at(motion.clip).offset);
  if (motion.mirrored) strikes.z = -strikes.z;
  for (size_t i = 0; i < feet.legs.size(); ++i) {
    FootLead& leg = feet.legs[i];
    const bool left = i == 0;
    leg.clip_ankle = performer.body * from(anim::foot_point(pose, skeleton, left, {}));
    float shown = leg.state == FootLead::State::off ? 0.0f : 1.0f;
    if (leg.state == FootLead::State::coming || leg.state == FootLead::State::going) {
      const float share = std::clamp(++leg.age / leg.length, 0.0f, 1.0f);
      const bool comes = leg.state == FootLead::State::coming;
      shown = comes ? share : 1.0f - share;
      if (share >= 1.0f) leg.state = comes ? FootLead::State::on : FootLead::State::off;
    }
    if (const float share = shown * leg.weight; share > 0)
      anim::lead_foot(pose, skeleton, left, point(1.0f / performer.body * math::turned(leg.target - place, -motion.facing)), point(1.0f / performer.body * leg.spot), share);
    const auto seen = [&](const Vec3& spot) { return performer.body * from(anim::foot_point(pose, skeleton, left, point(1.0f / performer.body * spot))); };
    leg.hip = performer.body * from(anim::hip_of(pose, skeleton, left));
    leg.toes = seen(kToes), leg.strikes = seen(strikes);
    const auto height = [&](Vec3 spot) { return seen({spot.x, spot.y, left ? -spot.z : spot.z}).y; };
    leg.sole = std::min(height(kSole[0]), height(kSole[1]));
  }
}

}  // namespace pes::match
