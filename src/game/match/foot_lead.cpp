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
// Clips in which he stands whatever his action says, also a goalkeeper.
constexpr std::array<int32_t, 10> kStandingClips{1721, 1725, 1779, 1886, 1888, 2871, 3264, 3265, 3266, 3267};
// Of his size: heights of an ankle.
constexpr float kFlat = 0.12f, kNearlyFlat = 0.01f;     // of a foot that stands flat, and what still counts as that
constexpr float kLowestAnkle = 0.11f, kHeelUp = 0.13f;  // a foot that stands is taken to one of these two otherwise
constexpr float kStandsBelow = 0.14f;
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

  // 0x1406FD740; whether the standing foot of the clip decides about both feet in this frame
  bool stand() {
    FootLeads::Standing& s = feet.standing;
    const bool has_place = !info.pivots.of(p.clip).empty();
    const anim::Pivot pivot = info.pivots.at(p.clip);
    const Times t{frame_of(pivot.from), frame_of(pivot.to), frame_of(pivot.planned), frame_of(info.touches.at(p.clip).frame)};
    const size_t right = pivot.right != p.mirrored ? 1 : 0;
    FootLead& leg = feet.legs[right];
    if (s.led && !starts) {
      s.waits = 0;
      if (!leg.leads()) {
        if (leg.state == FootLead::State::going && (!has_place || t.from >= t.touch || played + 1 >= t.touch || t.from <= played)) return true;
        s.led = 0, leg.spot = {};
        return true;
      }
      if (!has_place || t.touch <= 0) end_both();
      if (feet.at_ball.leg == static_cast<int32_t>(right)) {
        s.led = 0;
      } else if (s.done >= 1.0f) {
        stay(leg, right, has_place, pivot.on_toes, t);
      } else {
        go_on(leg);
      }
      return true;
    }
    if (has_place && t.touch > 0 && played < t.touch && body.glide.frame < body.glide.frames) {
      if (t.from >= t.touch) s.waits = 0;
      if (s.waits == 0 || played >= t.from) return end_both(), true;
      const int32_t in = static_cast<int32_t>(rate * (static_cast<float>(t.planned) / rate - before_step()) / speed + 0.5f);
      Vec3 place = performer.size * kCentimetre * from(pivot.place);
      if (p.mirrored) place.x = -place.x;
      return set_out(leg, right, t, place_in(in) + math::turned(place, facing_in(in, t))), true;
    }
    if (s.led) return end_both(), true;
    s.waits = 0;
    return false;
  }

  // 0x1406F19F0
  void plant(const FeetOrder& order) {
    using Way = FootLeads::Planting::Way;
    FootLeads::Planting& s = feet.planting;
    std::array<Seen, 2> seen = see();
    const bool fixed = std::find(kStandingClips.begin(), kStandingClips.end(), p.clip) != kStandingClips.end(), stands = order.at_rest || fixed;
    const Way before = s.way;
    s.way = stands ? order.with_ball ? Way::stands_with_ball : Way::stands
            : crossfades(body, performer) || body.glide.frame < body.glide.frames || body.spin_frame < body.spin_frames ? Way::moves : Way::none;
    for (size_t i = 0; i < 2; ++i) {
      Foot& foot = s.feet[i];
      const bool steps = foot.state >= State::lifts;
      const auto anew = [&](State state) { foot.state = state, foot.place = seen[i].ankle; };
      if (s.way == Way::stands_with_ball && (before == Way::none || before == Way::stands)) anew(State::loose);
      if (s.way == Way::stands && before != Way::stands) anew(steps ? State::lands : foot.state == State::rests ? State::rests : State::loose);
      if (s.way == Way::moves && (before == Way::none || before == Way::stands)) foot.steps = 0;
      if (s.way == Way::moves && before == Way::stands && steps) anew(State::loose);
    }
    if (feet.at_ball.leg >= 0) {
      s.way = Way::none;
      return;
    }
    if (s.way == Way::none) {
      for (size_t i = 0; i < 2; ++i) {
        s.feet[i].state = State::loose;
        if (FootLead& leg = feet.legs[i]; leg.leads()) end(leg, kLetsGoIn, rate), leg.spot = {};
      }
      return;
    }
    for (size_t i = 0; i < 2; ++i) s.way == Way::stands ? rest(i, seen, fixed) : follow_clip(i, seen);
    for (size_t i = 0; i < 2; ++i) {
      Foot& foot = s.feet[i];
      FootLead& leg = feet.legs[i];
      if (s.way == Way::stands) foot.place.y = std::max(kLowestAnkle * performer.size, foot.place.y);
      foot.share = std::clamp(foot.share, 0.0f, 1.0f);
      if (foot.share > 0) {
        if (!leg.leads()) begin(leg, kLetsGoIn, rate);
        leg.spot = {}, leg.target = foot.place, leg.weight = foot.share;
      } else if (leg.leads()) {
        end(leg, kLetsGoIn, rate);
      }
    }
  }

 private:
  using Foot = FootLeads::Planting::Foot;
  using State = Foot::State;
  struct Times {
    int32_t from, to, planned, touch;   // match frames
  };
  // A foot as the last frame left it.
  struct Seen {
    Vec3 ankle;                   // on the pitch
    Vec3 own;                     // from his pelvis, in his axes
    float moved = 0, reach = 0;   // since the frame before; from his pelvis
    bool low = false;             // it was near the ground, also in the frame before
    bool down = false, as_shown = false, soon_up = false;   // it stands in the clip now; anim::Stand::as_shown; not for longer than another frame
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

  std::array<Seen, 2> see() {
    std::array<Seen, 2> seen;
    for (size_t i = 0; i < 2; ++i) {
      Seen& at = seen[i];
      Foot& foot = feet.planting.feet[i];
      at.ankle = ankle(i), at.own = (i == 1 ? body.stance.right_foot : body.stance.left_foot) - body.stance.pelvis;
      at.moved = length(foot.ankle - at.ankle), at.reach = length(at.own);
      at.low = kStandsBelow * performer.size > std::max(at.ankle.y, foot.ankle.y);
      foot.ankle = at.ankle;
    }
    if (!plays(body, p.clip, performer)) return seen;
    const float ends = static_cast<float>(frame_of(info.ends.at(p.clip).blend_out)) / rate;
    float now = seconds + 1.0f / rate * speed;
    if (now >= ends) now -= ends;
    for (const anim::Stand& stand : info.stands.of(p.clip)) {
      const float to = static_cast<float>(stand.to) / 30.0f;
      if (static_cast<float>(stand.from) / 30.0f > now || now > to) continue;
      Seen& at = seen[stand.right != p.mirrored ? 1 : 0];
      at.down = true, at.as_shown = stand.as_shown;
      if (1.5f / rate + now > to) at.soon_up = true;
    }
    return seen;
  }

  // The height at which an ankle is held that the clip has somewhere near the ground.
  float standing_height(float shown) const {
    const float size = performer.size;
    if (kNearlyFlat * size >= std::fabs(shown - kFlat * size)) return shown;
    return (shown > kHeelUp * size ? kHeelUp : kLowestAnkle) * size;
  }

  // He stands: a foot rests at the height of a foot that stands, and steps when the clips draw it away.
  void rest(size_t i, const std::array<Seen, 2>& seen, bool fixed) {
    const Seen& at = seen[i];
    Foot& foot = feet.planting.feet[i];
    const float size = performer.size;
    switch (foot.state) {
      case State::lifts:
        foot.frames = static_cast<int32_t>(rate) / 7;
        [[fallthrough]];
      case State::in_air: {
        --foot.frames;
        foot.place = at.ankle, foot.place.y += 0.03f * size, foot.steps = 1;
        const bool over = at.ankle.y > 0.25f * size || foot.frames < 0;
        foot.share = !over && foot.state == State::lifts ? 0.7f : 0.5f;
        foot.state = over ? State::lands : State::in_air;
        return;
      }
      case State::lands:
        feet.planting.feet[0].place = seen[0].ankle;   // the left one's, whichever foot lands (kept as it is)
        foot.place.y = 0.5f * (at.ankle.y - 0.01f * size + foot.place.y), foot.steps = 0;
        if (foot.share <= 0.1f) foot.state = State::settled;
        foot.share -= 0.1f;
        return;
      case State::loose:
        foot.steps = 0;
        if (!at.low || at.moved > 0.13f || 0.002f * size > at.moved || !(at.down || fixed)) {
          foot.share = 0;
          return;
        }
        [[fallthrough]];
      case State::settled:
      case State::rests: break;
    }
    const float drawn = level(foot.place, at.ankle);
    foot.place = at.ankle;
    if (!at.down || !at.as_shown) foot.place.y = standing_height(at.ankle.y);
    foot.share = foot.state == State::settled ? 0.0f : 0.99f;
    const bool stretched = (!fixed && at.reach > 0.9f * size) || (at.reach > 0.63f * size && at.own.x > 0.5f * size);   // for the right foot too (kept as it is)
    if (foot.state == State::rests) {
      if (drawn < 0.0001f) foot.state = State::settled;
      const State other = feet.planting.feet[1 - i].state;
      const bool may_step = (other != State::lifts && other != State::in_air) || 0.15f * size + seen[1].own.x > seen[0].own.x;
      if (drawn > (stretched ? 0.00075f : 0.0015f) && may_step) foot.state = State::lifts;
    }
    if (foot.state == State::loose) foot.state = State::rests;
    if (foot.state == State::settled && (drawn > 0.03f || !at.down) && at.low) foot.state = State::loose;
  }

  // He moves, or stands at the ball: a foot that stands in the clip stays with it at the height of one that stands, and steps out of the way he makes.
  void follow_clip(size_t i, const std::array<Seen, 2>& seen) {
    const Seen& at = seen[i];
    Foot& foot = feet.planting.feet[i];
    const float size = performer.size, heel_up = kHeelUp * size;
    const Vec3 step = p.position - p.position_before;
    if (foot.state >= State::lifts) {
      Vec3 way = foot.place - at.ankle;
      if (heel_up > at.ankle.y) way.y = 0;
      const float far = length(way), over = std::sqrt(way.x * way.x + way.z * way.z);
      foot.place = foot.steps ? at.ankle + step : at.ankle;
      foot.place.y = std::max(foot.place.y, heel_up);
      if (foot.share >= 0.8f && far > 0.06f) foot.steps = 1;
      if (foot.steps) foot.place.y = 0.2f * size;
      else if (heel_up > at.ankle.y) foot.place.y = (heel_up - at.ankle.y) * (2.0f - foot.share) + heel_up;
      if (!at.down) foot.share = std::max(0.0f, foot.steps ? foot.share - 0.2f : 0.5f * foot.share);
      else if (at.soon_up) foot.share *= 0.5f;
      if ((far >= 0.05f && foot.share > 0.01f) || foot.share > 0.05f) return;
      if (at.low && over < 0.15f && at.down) foot.state = State::settled, foot.place.y = heel_up, foot.steps = 0;
      else foot.state = State::loose;
      return;
    }
    const bool slow = kmh_from(level(step, {}), rate) < 5.0f;
    Vec3 goal = at.ankle;
    if (foot.state == State::loose) {
      foot.steps = 0;
      const bool jumps = at.moved > (slow ? 0.05f : 0.15f);
      if (!at.low || !at.down || (jumps && foot_of(0) != 1 - static_cast<int32_t>(i))) {   // the other foot has to be the one that meets the ball
        foot.share = 0;
        return;
      }
      if (jumps) foot.place = at.ankle + step, foot.place.y = 0.25f * size, foot.steps = 1;
      goal = goal + 0.5f * mean_step(body, 10);
    }
    const Vec3 way = foot.place - goal;
    const float drawn = level(foot.place, goal), out = i == 0 ? at.own.x : -at.own.x;   // to this foot's own side
    foot.place = goal, foot.place.y = standing_height(at.ankle.y);
    foot.share = at.reach <= 0.9f * size && at.reach > 0.63f * size && at.own.z >= -0.4f * size && out >= 0 && out <= 0.5f * size && way.y < 0 ? 0.8f : 0.99f;
    const bool away = (foot.place.y >= heel_up && way.y < -0.00025f) || out < -0.3f * size;
    if (foot.state == State::rests && drawn > (at.down && !away ? 0.1f : 0.0001f)) {
      foot.state = State::lifts, foot.share = 0.8f;
      const bool near = drawn < 0.02f && seen[0].reach < 0.94f * size && !away;   // the left leg's reach for both (kept as it is)
      if (!near && !slow) foot.place = foot.place + step, foot.place.y = 0.15f * size, foot.steps = 1;
      return;
    }
    if (foot.state < State::rests) foot.state = State::rests;
  }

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
  if (leading.stand()) body.feet.planting.way = FootLeads::Planting::Way::none;
  else leading.plant(asked.feet);
}

void show_leads(FootLeads& feet, anim::Pose& pose, const PlayerMovement& motion, const Vec3& place, const Performer& performer) {
  const anim::Skeleton& skeleton = performer.animation.skeleton;
  Vec3 strikes = 0.5f * kCentimetre * from(performer.animation.info.touches.at(motion.clip).offset);
  if (motion.mirrored) strikes.z = -strikes.z;
  for (size_t i = 0; i < feet.legs.size(); ++i) {
    FootLead& leg = feet.legs[i];
    const bool left = i == 0;
    leg.clip_ankle = performer.body * from(anim::foot_point(pose, skeleton, left, {}));
    // What has come or gone completely is still on its way until the next frame.
    if (leg.state == FootLead::State::coming && leg.age >= leg.length) leg.state = FootLead::State::on;
    if (leg.state == FootLead::State::going && leg.age >= leg.length) leg.state = FootLead::State::off;
    float shown = leg.state == FootLead::State::off ? 0.0f : 1.0f;
    if (leg.state == FootLead::State::coming || leg.state == FootLead::State::going) {
      leg.age = std::min(leg.age + 1.0f, leg.length);
      const float share = leg.age / leg.length;
      shown = leg.state == FootLead::State::coming ? share : 1.0f - share;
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
