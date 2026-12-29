#include "match/save_kick.h"

#include <algorithm>
#include <cmath>

#include "match/ball_launch.h"
#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

using math::length;
using math::ramp_up;
using math::table_sine;
using math::wrapped_degrees;

constexpr int32_t kLeftHand = 14;
constexpr int32_t kOffKeeper = 10, kPunched = 9;   // KickRecord::kind
constexpr float kBall = 0.21737187f, kBallRadius = 0.10868593f;   // metres
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }

Vec3 turned_by(const Vec3& v, float by) { return math::turned(v, wrapped_degrees(by)); }
Vec3 at_length(const Vec3& v, float wanted) {
  const float now = length(v);
  return now == 0.0f ? v : scaled({v.x / now, v.y / now, v.z / now}, wanted);
}
float way(const Vec3& v) { return math::direction_degrees(v); }

void give(KickRecord& kick, const Vec3& velocity) { kick.method = KickMethod::Given, kick.given_velocity = velocity; }
void give_spin(KickRecord& kick, float roll, float side) { kick.has_roll = kick.has_side_spin = true, kick.roll = roll, kick.side_spin = side; }

class SaveKick {
 public:
  explicit SaveKick(const SaveKickSituation& s)
      : s_(s), goal_(s.pitch.goal), now_(s.ball.point(0).position), next_(s.ball.point(1).position), speed_(length(s.ball.velocity) / s.rate), kmh_(kmh_from(speed_, s.rate)),
        skill_(ramp_up(static_cast<float>(s.ability_35), 40.0f, 99.0f)), sideways_(180.0f - sign(next_.x) * 90.0f) {}

  KickRecord spilled(const SaveWay& w) const;
  KickRecord punched(const SaveWay& w) const;
  KickRecord fallen_on() const;
  KickRecord turned_aside(const SaveWay& w, bool up) const;

 private:
  Vec3 aimed(const SaveWay& w) const {   // of length 1 on the pitch, and as much up as the angle says
    Vec3 v;
    go(v, wrapped_degrees(w.side), 1.0f);
    v.y = table_sine(w.lift, 1.0f);
    return v;
  }
  // The ball's flight and the way from him to it, half of each.
  float between(float from_him, float flight) const { return turned_towards(from_him, flight, std::fabs(turn_between(from_him, flight)) * 0.5f); }
  float over_ground(const Vec3& v) const { return kmh_from(std::sqrt(v.z * v.z + v.x * v.x), s_.rate); }
  // An opponent, but for the goalkeeper, within `aside` degrees of that direction.
  bool in_the_way(const Vec3& from, float direction, float aside, float least, float most, bool edge) const {
    return std::any_of(s_.others.begin(), s_.others.end(), [&](const SaveKickSituation::Other& o) {
      if (!o.plays) return false;
      const float x = o.place.x - from.x, z = o.place.z - from.z, squared = z * z + x * x;
      if (!(squared < most * most) || !(least * least < squared)) return false;
      const float off = std::fabs(turn_between(direction, match::direction(from, o.place)));
      return edge ? off <= aside : off < aside;
    });
  }

  struct Crossing { bool leaves = false; int32_t frame = BallPath::kPoints - 1; Vec3 place; };   // of the goal line, by the ball as it flies
  Crossing crossing() const;
  struct Hand { bool left = false, meets = false; };
  Hand hand_at_ball() const;
  Vec3 first_velocity(const SaveWay& w, bool up) const;
  void follow_ball(Vec3& v, const Crossing& out, bool meets, float asked, float flight, float turns) const;
  bool tips_over(const Vec3& v, bool meets) const;
  bool turns_behind(KickRecord& kick, Vec3& v, const Crossing& out) const;
  void lifts_over(KickRecord& kick, const Vec3& v, const Crossing& out, float squared) const;
  Vec3 past_post(const Vec3& v, const SaveWay& w, bool up, bool meets) const;
  void bounces_off(KickRecord& kick, const Vec3& v) const;

  bool strong() const { return one_of(s_.clip, {1449, 1451}); }
  bool over() const { return s_.clip >= 1569 && s_.clip <= 1572; }
  bool hard() const { return over() || one_of(s_.clip, {1450, 1568, 1575, 1576, 1582, 1590, 1591, 1593, 1594, 1636, 1637, 1638, 1639, 2034, 2036}); }

  const SaveKickSituation& s_;
  const GoalFrame& goal_;
  const Vec3 now_, next_;
  const float speed_, kmh_;    // the ball's
  const float skill_, sideways_;   // sideways_: the direction along the pitch to the nearer goal
};

// 0x140813010
KickRecord SaveKick::spilled(const SaveWay& w) const {
  const float keeps = 0.3f - ramp_up(static_cast<float>(s_.ability_34), 0.0f, 99.0f) * 100.0f * 0.21000001f / 100.0f;
  const float kmh = std::max(now_.y < 0.3f ? 3.0f : 10.0f, kmh_ * keeps);
  KickRecord kick;
  kick.kind = kOffKeeper;
  give(kick, scaled(at_length(aimed(w), 1.0f) + s_.expected_step, per_frame(kmh, s_.rate)));
  return kick;
}

// 0x140815E00
KickRecord SaveKick::punched(const SaveWay& w) const {
  Vec3 v = aimed(w), on;
  go(on, between(match::direction(s_.seen_place, now_), match::direction(now_, next_)), speed_);
  v = v + on;
  float speed = skill_ * 1.3f * (speed_ * w.power);
  const float to = way(v), goal = 180.0f - sign(now_.x) * 90.0f;
  if (std::fabs(turn_between(goal, to)) > 98.0f) {
    int32_t near = 0;
    float by = 0;
    if (in_the_way(s_.seen_place, wrapped_degrees(to - 8.0f), 8.0f, 0.0f, 15.0f, true)) by = 8.0f, ++near;
    if (in_the_way(s_.seen_place, wrapped_degrees(to + 8.0f), 8.0f, 0.0f, 15.0f, true)) by += -8.0f, ++near;
    v = turned_by(v, by);
    const float left = 1.0f - ramp_up(kmh_from(speed, s_.rate), 40.0f, 120.0f);
    if (v.y <= 0.0f) v.y = left * (near >= 2 ? 0.7f : near == 1 ? 0.6f : 0.45f);
  }
  if (kmh_from(speed, s_.rate) < 25.0f && kBodyHeights[4] * s_.size > now_.y) speed = speed + speed;
  const bool own_speed = one_of(s_.clip, {1936, 1937});
  const float least = s_.clip >= 1941 && s_.clip <= 1943 ? 60.0f : 50.0f, most = own_speed ? std::max(kmh_, 50.0f) : 80.0f, kmh = kmh_from(speed, s_.rate);
  if (kmh > most) speed = per_frame(most, s_.rate);
  else if (least > kmh) speed = per_frame(least, s_.rate);
  KickRecord kick;
  kick.kind = kPunched;
  give(kick, at_length(v, speed)), give_spin(kick, 0.0f, 0.0f);
  kick.contact.spin_transfer = 0.5f;
  return kick;
}

// 0x140813330
KickRecord SaveKick::fallen_on() const {
  const float body = s_.size * 180.0f * 0.01f;
  // Where the movement has the ball in the end.
  Vec3 aim = s_.place + math::turned(way_to_exit(s_.animation, s_.clip, s_.mirrored, s_.size) - clip_way(s_.animation, s_.clip, s_.mirrored, 0, s_.size), s_.facing);
  float to = match::direction(s_.seen_place, s_.looks_at);
  if (std::fabs(turn_between(s_.facing, to)) > 45.0f) to = turned_towards(s_.facing, to, 45.0f);
  float ahead = body * 0.5f;
  switch (s_.clip) {
    case 1604: case 1605: ahead = body * 1.2f; break;
    case 1606: ahead = body + body; break;
    case 1657:
      ahead = body * 1.1f;
      if (std::fabs(turn_between(s_.facing, to)) > 20.0f) to = turned_towards(s_.facing, to, 20.0f);
      break;
    case 1658: case 1659: ahead = body * 0.65f; break;
    case 1660: ahead = body * 0.8f; break;
    case 1679: ahead = (ramp_up(kmh_, 60.0f, 100.0f) * 100.0f * 0.3f / 100.0f + 0.4f) * body; break;
    case 1680: case 1681: ahead = (ramp_up(kmh_, 60.0f, 100.0f) * 100.0f * 0.2f / 100.0f + 0.8f) * body; break;
    default: break;
  }
  go(aim, wrapped_degrees(to), ahead);
  aim.y = body * 0.6f;

  KickRecord kick;
  kick.kind = kOffKeeper, kick.note.aim = aim;
  const int32_t rate = static_cast<int32_t>(s_.rate);
  if (!one_of(s_.clip, {1621, 1657, 1678, 1689})) {
    kick.method = KickMethod::DropAtTime, kick.drop_frames = one_of(s_.clip, {1606, 1625, 1660, 1681}) ? 3 * rate / 4 : rate / 2;
    return kick;
  }
  Vec3 v;
  if (s_.clip == 1657) {
    go(v, wrapped_degrees(to), body * 0.01f);
  } else {
    if (s_.clip == 1621) go(v, wrapped_degrees(s_.facing), body * 0.01f);
    else v = s_.clip == 1678 ? scaled(s_.step, 0.5f) : s_.step;
    if (std::fabs(s_.rate * v.x + now_.x) > goal_.line) v.x = 0.0f;
  }
  give(kick, v);
  kick.has_side_spin = true, kick.side_spin = turn_between(s_.facing, match::direction(s_.seen_place, now_)) > 0.0f ? 4.0f : -4.0f;
  return kick;
}

SaveKick::Crossing SaveKick::crossing() const {
  Crossing out;
  const auto behind = [&](int32_t n) { return std::fabs(s_.ball.point(n).position.x) > goal_.line; };
  if (behind(out.frame)) {
    for (int32_t n = 0; n < BallPath::kPoints && !out.leaves; ++n)
      if (behind(n)) out.leaves = true, out.frame = n;
  }
  out.place = s_.ball.point(out.frame).position;
  return out;
}

// Which hand is at the ball, and whether it is behind the ball and not beside it.
SaveKick::Hand SaveKick::hand_at_ball() const {
  const Vec3 &left = s_.palms[0], &right = s_.palms[1];
  const float to_left = level(left, next_), to_right = level(right, next_);
  Hand hand;
  if (to_left > kBall && to_right < kBallRadius) hand.left = false;
  else if (to_right > kBall && to_left < kBallRadius) hand.left = true;
  else if (s_.part == 14 || s_.part == 18) hand.left = s_.part == 14;
  else if (length(left - right) > 0.45f) hand.left = level(left, s_.seen_place) > level(right, s_.seen_place);
  else hand.left = to_right > to_left;
  if (s_.clip == 1473) return hand;
  const Vec3& palm = hand.left ? left : right;
  const float far = hand.left ? to_left : to_right;
  if (far < 0.05f && std::fabs(palm.y - next_.y) < 0.11f) {
    hand.meets = true;
  } else if (far < 0.3f) {
    const auto squared = [&](const Vec3& p) { return (square(s_.seen_place.y - p.y) + square(s_.seen_place.x - p.x)) + square(s_.seen_place.z - p.z); };
    hand.meets = squared(next_) > squared(palm);
  }
  return hand;
}

// The way that the movement wants, the way the ball flies, and his own speed; not below and not above certain speeds.
Vec3 SaveKick::first_velocity(const SaveWay& w, bool up) const {
  const Vec3 wanted = at_length(aimed(w), speed_);
  Vec3 on;
  go(on, between(match::direction(s_.seen_place, next_), match::direction(now_, next_)), speed_);
  const float share = w.power > 1.0f ? 1.0f : std::max(0.7f, w.power), rest = 1.0f - share;
  Vec3 v{(wanted.x * share + rest * on.x) * w.power, (share * wanted.y + rest * 0.0f) * w.power, (wanted.z * share + rest * on.z) * w.power};
  if (!up) {
    const Vec3& own = s_.expected_step;
    v = length(own) > length(v) * 0.9f ? scaled(own, 0.9f) + v : v + own;
  }
  float rises = 1.1f;
  if (hard() || up || strong()) {
    const float kmh = over_ground(v);
    float wanted_kmh = std::max(strong() ? 50.0f : 25.0f, kmh * 0.9f);
    if (!strong() && wanted_kmh > 40.0f) rises = (kmh - 40.0f) / 40.0f + 1.1f, wanted_kmh = 40.0f;
    v = at_length(v, per_frame(wanted_kmh, s_.rate));
  } else if (over_ground(v) * 0.9f < 15.0f) {
    v = at_length(v, per_frame(25.0f, s_.rate));
  }
  if (s_.ball.velocity.y > 0.0f) v.y = v.y * rises;
  if (!up) return v;
  if (next_.y > kBodyHeights[8] * s_.size) {
    if (v.y < 0.2f) v.y = v.y + 0.05f;
    v = {v.x * 0.9f, std::min(v.y, 0.2f), v.z * 0.9f};
  }
  if (hard()) v.y = v.y + 0.05f;
  return v;
}

// A hard ball that he hardly gets to goes on more the way it came. `turns`: from the way between him and the ball to the ball's flight.
void SaveKick::follow_ball(Vec3& v, const Crossing& out, bool meets, float asked, float flight, float turns) const {
  const int32_t reach = s_.wanted.reach, height = s_.wanted.height;
  if ((s_.clip == 1459 || reach <= 1) && s_.clip != 1614) {
    v = turned_by(v, (turns < 0.0f ? -1.0f : 1.0f) * (std::fabs(turns) * 0.4f * (ramp_up(kmh_, 50.0f, 110.0f) * 100.0f) / 100.0f));
    if (s_.clip == 1455) v = scaled(v, 0.1f);
    return;
  }
  if (!meets) return;
  if (kmh_ > 90.0f && reach <= 3 && height >= 8) {
    v = s_.ball.step(0, s_.rate);
    v.y = v.y * 1.1f;
    if (goal_.half_width + 0.5f >= std::fabs(out.place.z) && goal_.height + 0.5f >= out.place.y) v.y = v.y + (skill_ * 100.0f * 0.09f / 100.0f + 0.09f);
    if (const float most = speed_ * 0.65f; length(v) > most) v = at_length(v, most);
  } else if (reach >= 4 || (reach >= 2 && height >= 8)) {
    const float by = std::fabs(turn_between(asked, flight)) * (ramp_up(kmh_, 0.0f, 100.0f) * 100.0f) / 100.0f;
    v.y = s_.ball.step(0, s_.rate).y;
    v = turned_by(v, (turns < 0.0f ? -1.0f : 1.0f) * by);
  }
}

// The movements that are meant to bring the ball over the bar.
bool SaveKick::tips_over(const Vec3& v, bool meets) const {
  if (one_of(s_.clip, {1569, 1570, 1602, 1607, 1614, 1616, 1650})) return true;
  if (s_.clip == 1668) return v.y < 0.0f && std::fabs(next_.x) > goal_.line - 2.0f;
  return s_.clip == 1501 && meets;
}

// Near his goal: the ball is to come down behind the line. False when it is there too late for that.
bool SaveKick::turns_behind(KickRecord& kick, Vec3& v, const Crossing& out) const {
  Vec3 to = out.place, lands = s_.ball.drops.position[0];
  if (lands.y < 0.0f) {
    int32_t low = 0;
    while (low < BallPath::kPoints - 1 && !(s_.ball.point(low).position.y < kBallRadius)) ++low;
    lands = low <= 3 * static_cast<int32_t>(s_.rate) ? s_.ball.point(low).position : out.place;
  }
  const float there = match::direction(next_, lands);
  to.x = lands.x, to.z = lands.z;
  if (goal_.line + 0.8f > std::fabs(lands.x)) {
    to.x = out.place.x, to.z = out.place.z;
    if (std::fabs(turn_between(sideways_, there)) <= 90.0f) go(to, wrapped_degrees(there), 0.8f);
    to.x = to.x + sign(to.x) * 0.8f;
  }
  to.y = goal_.height - 0.3f;
  if (over()) to.y = to.y + 0.8f;
  const float aside = ramp_up(std::fabs(turn_between(there, there <= 180.0f ? 90.0f : 270.0f)), 0.0f, 90.0f);
  // The original means up to a fifth more time, but cuts the factor to a whole number.
  int32_t frames = static_cast<int32_t>(aside * 100.0f * 0.20000005f / 100.0f + 1.0f) * static_cast<int32_t>(s_.rate);
  if (s_.clip == 1569 || s_.clip == 1570) {
    frames = static_cast<int32_t>(static_cast<float>(frames) * 1.2f);
    if (std::fabs(to.x) > 55.0f) to.x = sign(to.x) * 55.0f;
  }
  if (!(s_.rate > static_cast<float>(out.frame))) {
    v = {v.x * 1.2f, v.y * 1.2f * 1.2f, v.z * 1.2f};
    return false;
  }
  kick.method = KickMethod::BounceInTime, kick.bounces = 0, kick.note.aim = to, kick.bounce_frames = std::max(frames, out.frame);
  kick.has_roll = true, kick.roll = 4.0f;
  return true;
}

void SaveKick::lifts_over(KickRecord& kick, const Vec3& v, const Crossing& out, float squared) const {
  if (squared < 42.25f) {
    kick.method = KickMethod::Lob, kick.lob_peak = goal_.height + 1.5f, kick.note.aim = out.place;
    kick.lob_least_speed = kmh_from(speed_ * 0.5f, s_.rate), kick.lob_most_speed = kmh_from(speed_ * 0.9f, s_.rate);
    kick.has_roll = true, kick.roll = 5.0f;
    return;
  }
  float side = 0.0f;
  if (s_.clip == 1569) {
    give(kick, {v.x * 0.1f, 0.2f, v.z * 0.1f});
  } else if (s_.clip == 1501) {
    give(kick, {v.x, v.y * 1.1f, v.z});
  } else {
    give(kick, turned_by(v, s_.part == kLeftHand ? 80.0f : -80.0f));
    if (s_.part == kLeftHand) side = -0.0f;
  }
  give_spin(kick, -1.0f, side);
}

// The ball is not to go into his own goal, nor to an opponent.
Vec3 SaveKick::past_post(const Vec3& v, const SaveWay& w, bool up, bool meets) const {
  const float to = way(v), side = sign(next_.x), percent = skill_ * 100.0f;
  const float little = percent * 24.0f / 100.0f + 1.0f, most = hard() ? percent * 55.0f / 100.0f + 15.0f : little;
  float back = most;   // how far he may turn it back to his front; away from it only `most`
  const float changed = std::fabs(turn_between(w.side, to));
  if (s_.clip == 1645) back = (changed + 100.0f - 15.0f) * percent / 100.0f + 15.0f;
  else if ((s_.clip >= 2025 && s_.clip <= 2030) || (s_.clip >= 1610 && s_.clip <= 1613) || (s_.clip >= 1646 && s_.clip <= 1649) ||
           one_of(s_.clip, {1454, 1456, 1457, 1466, 1467, 1468, 1470, 1473, 1475, 1553, 1643, 1644}))
    back = (changed + 50.0f - 15.0f) * percent / 100.0f + 15.0f;

  const float off_front = meets && s_.wanted.reach >= 2 ? turn_between(s_.seen_facing, match::direction(s_.seen_place, next_)) : math::turn(s_.seen_facing, to);
  // The post on that side; the other one, if the ball is on its way there.
  Vec3 post{side * goal_.line, 0.0f, sign(off_front) * side * goal_.half_width};
  float there = match::direction(next_, post);
  if (std::fabs(turn_between(there, to)) > 150.0f) {
    const Vec3 other{post.x, 0.0f, post.z * -1.0f};
    const float to_other = match::direction(next_, other);
    if (std::fabs(turn_between(to_other, to)) < 30.0f) post = other, there = to_other;
  }
  if (there < 45.0f || (there > 135.0f && there < 225.0f) || there > 315.0f) post.x = post.x - side;
  else post.z = sign(post.z) * (s_.clip >= 2025 && s_.clip <= 2030 ? 4.0f : 1.0f) + post.z;
  const float beside = match::direction(next_, post), to_goal = match::direction(next_, {goal_.line * side, 0.0f, 0.0f});

  float by = turn_between(to, beside);
  const float past = std::fabs(turn_between(to_goal, beside));
  if (std::fabs(turn_between(to_goal, to)) >= past || turn_between(to, w.side) * by < 0.0f) {
    by = 0.0f;
    if (std::fabs(turn_between(sideways_, to)) > 100.0f) {
      int32_t near = 0;
      const float least = static_cast<float>(static_cast<int32_t>(s_.rate) / 10);   // a number of frames, taken for metres
      if (in_the_way(next_, wrapped_degrees(to - little), little, least, 15.0f, false)) by = little, ++near;
      if (in_the_way(next_, wrapped_degrees(to + little), little, least, 15.0f, false)) by = by - little, ++near;
      if (near >= 2) by = sign(off_front) * little;
      if (std::fabs(turn_between(sideways_, wrapped_sum(to, by))) <= std::fabs(turn_between(sideways_, beside))) by = turn_between(to, beside);
    }
  }
  if (up && hard() && over()) by = side * sign(off_front) * 10.0f;
  const float limit = turn_between(s_.seen_facing, to) * sign(by) < 0.0f ? back : most;
  if (std::fabs(by) > limit) by = limit * sign(by);
  return turned_by(v, by);
}

// A ball that has only been drawn to a hand at full stretch: the original lets it bounce off the hand to a part.
void SaveKick::bounces_off(KickRecord& kick, const Vec3& v) const {
  give(kick, v);
  BodyContact& contact = kick.contact;
  contact.deflection = contact.spin_transfer = 1.0f;
  const Vec3 off = velocity_off_body({.body_normal = s_.body_normal, .body_velocity = s_.body_velocity}, s_.ball, s_.world);
  if (length(off) == 0.0f) {
    if (now_.y > kBall) contact.spin_transfer = 0.9f, contact.deflection = 0.5f;
    if (s_.opponent_squared < 121.0f) contact.deflection = contact.spin_transfer = 1.0f - skill_;
    return;
  }
  if (angle(way(v), way(off)) > 100.0f) {
    contact.deflection = 0.0f;
    return;
  }
  Vec3 on;
  go(on, wrapped_degrees(way(off)), 20.0f);
  on = on + now_;
  const float line = sign(now_.x) * goal_.line, across = on.x - now_.x;
  if (std::fabs(across) < 0.00000011920929f) return;
  if (std::fabs((line - now_.x) / across * (on.z - now_.z) + now_.z) < goal_.half_width + kBall) contact.deflection = contact.spin_transfer = (1.0f - skill_) * 0.7f;
}

// 0x1408108C0. `up`: scooped, or a movement of the group for that.
KickRecord SaveKick::turned_aside(const SaveWay& w, bool up) const {
  KickRecord kick;
  kick.kind = kOffKeeper;
  Vec3 v = first_velocity(w, up);
  const Crossing out = crossing();
  const bool meets = hand_at_ball().meets;
  const float flight = match::direction(now_, next_);
  follow_ball(v, out, meets, way(v), flight, turn_between(match::direction(s_.seen_place, next_), flight));

  const float squared = out.leaves ? level_squared(s_.seen_place, out.place) : square(goal_.line - std::fabs(s_.seen_place.x));
  bool settled = false;
  if (tips_over(v, meets)) {
    if ((kmh_ >= 75.0f && !over()) || !(squared < 42.25f)) {
      lifts_over(kick, v, out, squared);
      return kick;
    }
    if (turns_behind(kick, v, out)) return kick;
    settled = true;
  }
  if (!settled) v = past_post(v, w, up, meets);
  v = scaled(v, skill_ * 0.2f + 0.9f);

  if (s_.drawn && s_.wanted.reach >= 4 && kmh_ > 20.0f && !meets) {
    bounces_off(kick, v);
    return kick;
  }
  float side = turn_between(s_.seen_facing, match::direction(s_.seen_place, next_)) > 0.0f ? -4.0f : 4.0f, roll = 0.0f;
  if (meets && s_.wanted.height >= 8) roll = 2.0f, side = side * 0.5f;
  give(kick, v), give_spin(kick, roll, side);
  return kick;
}

}  // namespace

// 0x140845BF0
SaveWay way_of_save(const SaveWayQuery& s) {
  constexpr int32_t kAlongSide = 10, kAround = 40;   // two rows of the sides with rules of their own
  const auto row_of = [&](bool hard) -> const SaveWayRow* {
    const auto rows = save_way_rows(hard);
    const auto found = std::find_if(rows.begin(), rows.end(), [&](const SaveWayRow& r) { return r.clip == s.clip; });
    return found == rows.end() ? nullptr : &*found;
  };
  SaveWay out;
  const SaveWayRow* row = row_of(false);
  if (row == nullptr) {
    out.power = s.kind == SaveKind::deflects ? 0.2f : 0.6f;
    return out;
  }
  const float kmh = kmh_from(length(s.ball.velocity) / s.rate, s.rate), skill = ramp_up(static_cast<float>(s.ability_35), 60.0f, 99.0f);
  const SaveWayRow* const for_hard = row_of(true);
  bool hard = kmh > skill * 12.0f + 80.0f;
  if (hard && for_hard) row = for_hard;
  hard = hard || s.early;
  const bool slow = (row->lift == 2 ? skill * 10.0f + 30.0f + 10.0f : skill * 10.0f + 30.0f) > kmh;
  if (slow) hard = false;

  int32_t side = row->side;
  if (!for_hard && hard) side = side == 4 ? 5 : side == 24 ? 26 : side >= 26 && side <= 28 ? side + 1 : side;
  else if (slow && side == 11) side = 12;
  const SaveAngles sides = save_sides()[static_cast<size_t>(side)], lifts = save_lifts()[static_cast<size_t>(row->lift)];
  const auto from_to = [](const SaveAngles& a, float from, float to) { return a.from * from + a.to * to; };

  out.side = (sides.from + sides.to) * 0.5f;
  if (slow) {
    out.side = side >= 10 && side <= 12 ? from_to(sides, 0.2f, 0.8f) : from_to(sides, 0.8f, 0.2f);
    if (std::fabs(s.ball.point(0).position.z) > s.pitch.goal.half_width + 0.43474373f) out.side = from_to(sides, 0.9f, 0.1f);
    if (side == kAlongSide) {
      const float off_own = std::fabs(turn_between(s.facing, s.to_own_goal)), off_other = std::fabs(turn_between(s.facing, s.to_other_goal));
      if (off_own > 45.0f && off_other > 45.0f && off_other < 110.0f) out.side = turned_towards(out.side, 0.0f, std::fabs(out.side) * 0.7f);
    }
  } else if (hard) {
    out.side = from_to(sides, 0.2f, 0.8f);
  }
  if (s.clip == 1465 && s.pitch.goal.line - 2.0f > std::fabs(s.place.x)) out.side = turned_towards(out.side, 0.0f, 80.0f);
  out.lift = hard ? from_to(lifts, 0.2f, 0.8f) : (lifts.to + lifts.from) * 0.5f;
  out.power = static_cast<float>(row->power) / 5.0f;
  if (hard) {
    out.power = out.power * 0.9f;
  } else if ((side == kAround || side == kAlongSide) && kmh < 50.0f) {
    out.power = out.power * 1.2f;
    if (kmh < 30.0f && out.power < 1.0f) out.power = (out.power + 1.0f) * 0.5f;
  }
  if (row->power <= 2 && out.side < 130.0f) out.power = skill * 0.15f + out.power;
  return out;
}

SaveWay way_of_save(const SaveKickSituation& s) {
  const float touch = static_cast<float>(s.animation.info.touches.at(s.clip, static_cast<size_t>(s.touch)).frame) / 30.0f;
  return way_of_save({.ball = s.ball, .pitch = s.pitch, .kind = s.kind, .clip = s.clip, .early = touch - 1.0f / s.rate * 0.8f >= s.clip_seconds, .place = s.place, .facing = s.facing,
                      .to_own_goal = s.to_own_goal, .to_other_goal = s.to_other_goal, .ability_35 = s.ability_35, .rate = s.rate});
}

KickRecord save_kick(const SaveKickSituation& s) {
  const SaveKick kick(s);
  if (s.kind == SaveKind::snaps_under) return kick.fallen_on();
  SaveWay w = way_of_save(s);   // 0x14074CF30
  w.side = s.facing + (s.mirrored ? w.side * -1.0f : w.side);
  constexpr uint8_t kScoops = 24;
  switch (s.kind) {
    case SaveKind::catches: return kick.spilled(w);
    case SaveKind::punches: return kick.punched(w);
    default: break;
  }
  const SaveClip* const row = save_clip(s.clip);
  return kick.turned_aside(w, s.kind == SaveKind::scoops_out || (row != nullptr && row->group == kScoops));
}

}  // namespace pes::match
