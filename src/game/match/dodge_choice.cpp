#include "match/dodge_choice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/body_height.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::turn;
using math::wrapped_degrees;

// What he does; the numbers are those of the table below.
enum class Kind : int32_t { sidesteps, hops, hops_high, steps_over, swerves, goes_round, unused, squeezes_past, none };

// Rows of the clip table: below 13.5 km/h, below 22, above.
constexpr std::array<std::array<int32_t, 3>, 8> kRows = {{{753, 754, 755}, {757, 757, 757}, {758, 758, 758}, {763, 763, 764}, {765, 765, 766}, {760, 760, 762}, {771, 771, 771}, {769, 767, 767}}};
constexpr std::array<int32_t, 9> kStyles = {9, 9, 9, 5, 5, 5, 7, 8, 11};
constexpr int32_t kTeamMate = 775, kSprints = 767, kBesideBall = 756, kOtherFoot = 761, kSprintsForHisWork = 770;
constexpr int32_t kTackle = 13, kRises = 80, kFalls = 17, kStumbles = 20, kDribbles = 4, kTrap = 7;
constexpr int32_t kTrunk = 7;
constexpr int32_t kWaits = 17;   // a work

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool runs_with_ball(int32_t action) { return within(action, 4, 6); }  // 0x140A6E150
constexpr bool kicks(int32_t action) { return within(action, 8, 10); }          // 0x140A6E340
constexpr bool slides(int32_t action) { return action == 11 || action == 12; }  // 0x140A6E4B0
constexpr bool aims(int32_t action) { return within(action, 11, 13) || within(action, 56, 61) || action == 69; }  // 0x140A6E0D0
constexpr bool plays_ball(int32_t action) { return runs_with_ball(action) || action == kTrap || action == 18; }   // 0x140A6E150, 0x140A6E5E0, 0x140A6E1C0
constexpr float squared(const Vec3& v) { return (v.y * v.y + v.x * v.x) + v.z * v.z; }
constexpr int32_t team(int32_t player) { return within(player, 11, 21); }

class Search {
 public:
  Search(const DodgeSituation& s, MatchRandom& random)
      : s_(s), random_(random), own_(s.own), him_(s.other), kmh_(kmh_from(math::length(own_.step), s.rate)), to_him_(direction(own_.place, him_.place)), him_side_(turn(own_.facing, to_him_)) {}
  Dodge run();

 private:
  int32_t frames(float of_60) const { return frames_of(of_60, s_.rate); }
  float his_kmh() const { return kmh_from(math::length(him_.step), s_.rate); }
  Vec3 in(const Vec3& place, const Vec3& step, float n) const { return {n * step.x + place.x, n * step.y + place.y, n * step.z + place.z}; }
  Vec3 turned_to_own(const Vec3& v) const { return math::turned(v, wrapped_degrees(-1.0f * own_.facing)); }
  Vec3 seen(const Vec3& place, float seconds = 0) const {
    const float n = s_.rate * seconds;
    return turned_to_own({place.x - (n * own_.step.x + own_.place.x), place.y - (n * own_.step.y + own_.place.y), place.z - (n * own_.step.z + own_.place.z)});
  }
  float off_front(float way) const { return angle(own_.facing, way); }
  float off_goal(float way) const { return angle(way, s_.own_goal_way); }
  int32_t clip(int32_t row) const { return row == kNoDodgeRow ? -1 : s_.animation.choices.at(row, kDodgeColumn).clip; }
  int32_t first_touch(int32_t of_clip) const {
    const auto touches = s_.animation.info.touches.of(of_clip);
    return touches.empty() ? 0 : anim::match_frames(touches.front().frame, 1.0f, s_.rate);
  }

  int32_t row_of(Kind kind) const;
  void take(Dodge& dodge, Kind kind) const { dodge.row = row_of(kind), dodge.style = kStyles[static_cast<size_t>(kind)]; }
  bool side_when_pushed(Kind kind);
  bool side_when_tackled() const;

  Kind when_pushed() const;
  Kind past_runner(bool pushed) const;
  bool past_unseen() const;
  Kind over_the_low() const;
  Kind from_tackle();
  bool ball_gets_past(const std::array<Vec3, 4>& area, std::span<const Vec3> limbs) const;
  bool goes_to_ball() const;

  const DodgeSituation& s_;
  MatchRandom& random_;
  const DodgeBody &own_, &him_;
  const float kmh_, to_him_, him_side_;
};

// 0x140739F90. With the ball he takes a slower movement when the faster one would leave the ball behind him.
int32_t Search::row_of(Kind kind) const {
  if (kind >= Kind::none) return kNoDodgeRow;
  const std::array<int32_t, 3>& rows = kRows[static_cast<size_t>(kind)];
  int32_t pace = kmh_ <= 22.0f ? kmh_ > 13.5f : 2;
  if (s_.owner == own_.player) {
    for (; pace >= 0; --pace) {
      const int32_t c = clip(rows[static_cast<size_t>(pace)]);
      if (c < 0 || s_.animation.info.touches.of(c).empty()) break;
      const int32_t touch = first_touch(c);
      const int32_t leaves = s_.animation.info.cancels.of(c).empty() ? 0 : anim::match_frames(s_.animation.info.cancels.at(c, 0).frame, 1.0f, s_.rate);
      if (touch <= 0) break;
      const float ball = seen(s_.ball.point(leaves + 1).position).z;
      const BallReach by_clip{.clip = c, .frames = touch};
      const Vec3 there = seen(place_by_clip(by_clip, {own_.place, own_.facing, own_.step, s_.body, s_.rate}, s_.animation));
      const float share = static_cast<float>(leaves) / static_cast<float>(touch);
      if (there.z * share + 0.3f <= ball) break;
    }
  }
  if (pace < 0) return kNoDodgeRow;
  const int32_t row = rows[static_cast<size_t>(pace)];
  if (row == 760) {
    const Vec3 ball = seen(s_.ball.point(frames(20)).position);
    if (ball.z >= 0.0f && ball.z <= 1.0f && std::fabs(ball.x) < 2.0f) return kBesideBall;
    return (s_.frame & 1) != 0 ? kOtherFoot : row;
  }
  return row == kSprints && own_.work == kWaits ? kSprintsForHisWork : row;
}

// 0x14073A3D0: their bodies were in each other in the last frame.
Kind Search::when_pushed() const {
  if (s_.contact.pushed == 0) return Kind::none;
  const Vec3 soon = in(him_.place, him_.step, static_cast<float>(frames(3)));
  const Vec3 at = seen(soon);
  const float beside = std::fabs(at.x);
  const float to_target = direction(own_.place, own_.target);
  if (at.z > 0.1f && 60.0f > std::fabs(turn(own_.facing, direction(own_.place, soon)))) {
    if (him_.near_ground) {
      if (8.0f > kmh_ || off_front(direction_degrees(own_.step)) > 35.0f) return Kind::none;
      if (him_.action == kRises) return Kind::steps_over;
      if (!(beside > 0.8f && off_front(to_target) > 120.0f)) {
        if (beside > 0.5f) return Kind::goes_round;
        if (beside > 0.3f) return Kind::steps_over;
        return body_part(s_.contact.place.y, s_.body) > 4 ? Kind::hops_high : Kind::hops;
      }
    } else if (s_.contact.part == kTrunk && s_.contact.other_part == kTrunk &&
               (((him_.falls || him_.action == kStumbles) && s_.contact.depth > 0.06f) || (him_.action == kRises && s_.contact.depth > -0.34f))) {
      const float away = direction_degrees(s_.contact.away);
      if (std::fabs(turn(to_target, away)) > 150.0f && off_front(away) > 150.0f && 45.0f > off_front(to_him_) && s_.owner != own_.player && s_.owner != him_.player &&
          level_squared(own_.place, own_.target) > 9.0f)
        return him_.action == kFalls && him_.frame < him_.may_leave ? Kind::goes_round : Kind::swerves;
    }
  }
  if (team(own_.player) == team(him_.player) || him_.falls) return Kind::none;
  return s_.owner == him_.player || plays_ball(him_.action) || kicks(him_.action) ? past_runner(true) : Kind::none;
}

// 0x14073AA20 when their bodies touch, 0x140737710 when they do not: he comes from behind and passes an opponent who runs with the ball.
Kind Search::past_runner(bool pushed) const {
  const bool plays = plays_ball(him_.action) || (pushed && kicks(him_.action));
  const float run_way = him_.action == kTrap || him_.action == kDribbles ? him_.kick_way : him_.facing;
  const float ahead = kmh_from(math::turned(him_.expected, wrapped_degrees(-1.0f * run_way)).z, s_.rate);
  if (pushed) {
    if (s_.contact.part != 1 && s_.contact.part != 4 && s_.contact.part != kTrunk) return Kind::none;
  } else {
    if (team(own_.player) == team(him_.player) || him_.falls || s_.owner == own_.player) return Kind::none;
    if (s_.owner != him_.player && him_.action != kTrap && !runs_with_ball(him_.action)) return Kind::none;
  }
  if (own_.first_at_ball && him_.first_at_ball && (kmh_ <= 16.0f || ahead >= 8.0f) && !plays) return Kind::none;
  if (pushed && off_front(direction(own_.place, s_.contact.place)) > 45.0f) return Kind::none;
  const float ahead_of_him = him_.kmh < s_.constants.slow ? s_.constants.ahead_slow : s_.constants.ahead_fast;
  if (ahead_of_him > angle(him_.facing, direction(him_.place, own_.place))) return !pushed && own_.work == kWaits && past_unseen() ? Kind::squeezes_past : Kind::none;
  if (pushed && kicks(him_.action) && him_.ball_use == 0 && std::fabs(him_.place.y) > 0.01f && kmh_ > 22.0f) return Kind::steps_over;

  const Vec3 soon = in(him_.place, him_.step, static_cast<float>(frames(8)));
  const Vec3 at = seen(soon, pushed ? 0.0f : 0.12f);
  if (!pushed && (off_front(direction(own_.place, soon)) > 80.0f || -0.25f > at.z || at.z > 0.75f)) return Kind::none;
  if (((him_.gait - 1) & ~4) == 0 || !(ahead >= (pushed ? 8.0f : 11.0f) || him_.gait == 2)) return Kind::none;
  if ((him_.action == kDribbles || him_.action == kTrap) && angle(him_.facing, him_.kick_way) > 67.5f) return Kind::none;
  if (off_front(him_.facing) >= 37.0f || !within(him_.gait, 3, 4) || std::fabs(turn(him_.way, own_.way)) > 37.0f) return Kind::none;
  if (std::fabs(at.x) > (pushed ? 0.4f : 0.5f) || ahead > 22.0f || ahead > kmh_) return Kind::none;
  const float to_target = direction(own_.place, own_.target);
  if (90.0f > off_goal(own_.facing) || 90.0f > off_goal(to_target) || std::fabs(turn(wrapped_degrees(to_him_), to_target)) > 30.0f) return Kind::none;
  return pushed && 0.23f - s_.constants.depth_spared > s_.contact.depth ? Kind::none : Kind::squeezes_past;
}

// In front of the runner, waiting for the ball: he lets a slow one pass who is about to run into him before he has taken in what happened to the ball.
bool Search::past_unseen() const {
  const Vec3 soon = in(him_.place, him_.step, static_cast<float>(frames(10)));
  const Vec3 now = seen(him_.place);
  if (const float z = seen(soon, 0.2f).z; !(z >= 0.1f && z <= 0.4f)) return false;
  if (kmh_from(math::length({him_.expected.x, 0, him_.expected.z}), s_.rate) > 11.0f || !(now.z >= 1.0f) || std::fabs(now.x) > 0.6f || std::fabs(seen(soon).x) > 0.8f) return false;
  return static_cast<float>(s_.reaction) / s_.rate >= 0.12f;
}

// He goes towards the place where the ball will be soon.
bool Search::goes_to_ball() const {
  const int32_t n = frames(12);
  return off_front(direction(in(own_.place, own_.step, static_cast<float>(n) * 1.5f), s_.ball.point(n + 1).position)) <= 90.0f;
}

// 0x140A911D0: the ball runs through an area on the ground in the moment in which the nearest of these limbs could be at it, at 50 km/h beside his own step.
bool Search::ball_gets_past(const std::array<Vec3, 4>& area, std::span<const Vec3> limbs) const {
  const Vec3 ball = s_.ball.point(0).position, ball_step = s_.ball.step(0, s_.rate);
  float nearest = level_squared(ball, limbs[0]);
  for (const Vec3& limb : limbs.subspan(1)) nearest = std::min(nearest, level_squared(ball, limb));
  const float size = math::length(him_.expected), fast = per_frame(50.0f, s_.rate);
  const Vec3 way = size != 0.0f ? Vec3{him_.expected.x / size, him_.expected.y / size, him_.expected.z / size} : him_.expected;
  const float x = fast * way.x + him_.expected.x - ball_step.x, z = fast * way.z + him_.expected.z - ball_step.z;
  const float in_frames = std::sqrt(nearest) / std::sqrt(z * z + x * x) + 0.5f;
  const int32_t n = in_frames >= 248.0f ? 248 : static_cast<int32_t>(in_frames);
  Vec3 near = s_.ball.point(n + 1).position;
  near.y = 0;
  Vec3 far = near;
  go(far, direction_degrees(ball_step), 5.0f);
  for (size_t i = 0; i < 4; ++i)
    if (cross(far, near, area[i], area[(i + 1) % 4])) return true;
  return false;
}

// A strip on the ground from `from` on.
std::array<Vec3, 4> strip(const Vec3& from, float way, float half_width, float length) {
  std::array<Vec3, 4> area{from, from, from, from};
  go(area[0], wrapped_degrees(90.0f + wrapped_degrees(way)), half_width), go(area[1], wrapped_degrees(wrapped_degrees(way) - 90.0f), half_width);
  area[2] = area[1], area[3] = area[0];
  go(area[2], way, length), go(area[3], way, length);
  for (Vec3& corner : area) corner.y = 0;
  return area;
}

// 0x140738160: over a slide that is coming, or over somebody who lies there.
Kind Search::over_the_low() const {
  if (off_front(to_him_) > 120.0f) return Kind::none;
  bool comes = false;
  if (!him_.near_ground) {
    if (!slides(him_.action) || him_.touch == 0 || him_.touch < him_.frame || him_.touch - him_.frame > frames(17)) return Kind::none;
    comes = true;
  }
  if (8.0f > kmh_ || off_front(direction_degrees(own_.step)) > 60.0f) return Kind::none;
  const bool owner = s_.owner == own_.player;
  const Kind usual = owner || own_.ball_distance < 6.25f ? Kind::hops : Kind::hops_high;
  const int32_t c = clip(row_of(usual));
  if (c < 0) return Kind::none;
  const std::array<Vec3, 4> limbs = {him_.belly, him_.head, him_.right_foot, him_.left_foot};

  if ((own_.first_at_ball || owner) && !(him_.keeper && him_.ball_distance <= own_.ball_distance)) {
    if (!goes_to_ball()) return Kind::none;
    if (const int32_t in = him_.touch - him_.frame; slides(him_.action) && in >= 0 && in <= static_cast<int32_t>(s_.rate) && level_squared(s_.ball.point(in).position, him_.aim) <= 0.01f)
      return Kind::none;
    const float body = level(him_.belly, him_.head);
    int32_t left = him_.may_leave - him_.frame;
    left = left > frames(60) ? frames(60) : std::max(left, frames(3));
    const float length = math::length(him_.expected) * (static_cast<float>(left) * 1.1f) + (body + body);
    if (ball_gets_past(strip(him_.belly, him_.way, 0.4f, length), limbs)) return Kind::none;
    if (slides(him_.action) && him_.touch != 0 && him_.touch + frames(6) >= him_.frame && him_.frame >= him_.touch - frames(8) && own_.touch != 0 && own_.frame < own_.touch) return Kind::none;
  }

  float room = him_.keeper ? 15.0f : 10.0f, spare = 3.0f;
  const int32_t touch = first_touch(c);
  const Vec3 comes_by = scaled(him_.expected, static_cast<float>(std::min(touch, frames(10))));
  const auto lies = [&](const Vec3& from) { return std::fabs(turn(own_.facing, direction(from, him_.head))); };
  for (size_t i = 0; i < limbs.size(); ++i) {
    Kind kind = usual;
    const bool with_ball = owner || own_.first_at_ball;
    const float across = lies(him_.belly);
    if (across < 30.0f || across > 150.0f) {
      if (i < 2) kind = with_ball ? Kind::goes_round : Kind::steps_over;
      else kind = lies(limbs[i]) > 45.0f && 135.0f > lies(limbs[i]) ? Kind::sidesteps : Kind::steps_over;
    } else if (i >= 2) {
      kind = with_ball ? Kind::goes_round : Kind::steps_over;
    }
    if (comes && i < 2) continue;
    if (him_.falls && off_front(direction(own_.place, limbs[i])) > 60.0f) continue;
    if (i == 3 && squared(limbs[2] - limbs[3]) < 0.04f) return Kind::none;
    if (i > 0) spare *= 0.5f;
    BallReach over{.clip = c, .touch = 0, .ball = {comes_by.x + limbs[i].x, comes_by.y + limbs[i].y, comes_by.z + limbs[i].z}, .frames = touch, .faster = spare, .backwards = spare, .slower = 4.0f};
    over.to_left = over.to_right = over.sideways_slower = i > 0 ? room * 0.25f : room;
    const ReachResult found = reach_ball(over, {own_.place, own_.facing, own_.step, s_.body, s_.rate}, s_.animation);
    if (found.reason == 0 || found.reason == 6) return kind;
    if ((found.reason == 3 || found.reason == 12) && him_.reaches_out) {
      const float limit = (i > 0 ? 0.3f : 1.0f) * (0.0f > him_side_ ? -15.0f : 15.0f);
      if (0.0f > him_side_ ? found.change.x > limit : limit > found.change.x) return kind;
    }
  }
  return Kind::none;
}

// 0x140739190: he has the ball, or is about to have it, and an opponent goes for it on his feet.
Kind Search::from_tackle() {
  const auto balance = static_cast<float>(s_.balance);
  const float slow = 50.0f >= balance ? 1.0f : balance >= 90.0f ? 0.0f : (balance - 90.0f) / -40.0f;
  if (random_.chance(static_cast<int32_t>(slow * slow * slow * 100.0f)) || s_.turns_sharply) return Kind::none;
  if (level_squared(own_.place, him_.place) > 4.0f || (off_front(to_him_) > 120.0f && 60.0f > off_front(him_.facing))) return Kind::none;
  if ((!runs_with_ball(own_.action) && own_.action != kTrap) || !goes_to_ball()) return Kind::none;
  const std::array<Vec3, 2> feet = {him_.left_foot, him_.right_foot};
  bool free = true;
  for (const Vec3& foot : feet) free = !ball_gets_past(strip(foot, direction(him_.place, foot), 0.12f, 1.5f), feet) && free;
  if (him_.touch == 0 || him_.touch + frames(6) < him_.frame || him_.frame < him_.touch - frames(4) || (!free && s_.constants.lets_ball_go)) return Kind::none;
  if (own_.touch != 0 && own_.frame < own_.touch) return Kind::none;

  const Vec3 aim = aims(him_.action) ? him_.aim : him_.place;
  const float n = static_cast<float>(frames(10));
  if (10.0f > off_front(direction(in(own_.place, own_.step, n), in(him_.place, him_.expected, n)))) return Kind::none;
  const auto on_left = [&](const Vec3& place) { return 0.0f > seen(place).x; };
  Kind kind = Kind::goes_round;
  if (turn(own_.facing, direction(own_.place, aim)) * him_side_ >= 0.0f && std::fabs(turned_to_own(aim - own_.place).x) >= 0.05f && (on_left(aim) != on_left(own_.left_foot) || on_left(aim) != on_left(own_.right_foot)))
    kind = Kind::sidesteps;
  if (kind == Kind::goes_round && !s_.fastest) return Kind::none;
  const int32_t steps = (kind == Kind::sidesteps ? 21 : 25) + (kmh_ > 22.0f ? (kind == Kind::sidesteps ? 1 : 4) : 0);
  BallReach away{.clip = steps, .ball = aim, .frames = first_touch(steps), .faster = 3.0f, .backwards = 3.0f, .slower = 4.0f, .to_left = 7.0f, .to_right = 7.0f, .sideways_slower = 7.0f};
  away.steady_kmh = kmh_;
  const ReachResult found = reach_ball(away, {own_.place, own_.facing, own_.step, s_.body, s_.rate}, s_.animation);
  switch (found.reason) {
    case 0: case 6: return kind;
    case 5: case 11:
      if (-0.2f > seen(aim).z) return Kind::none;
      if (found.reason == 5) return kind;
      break;
    case 3: case 12: break;
    default: return Kind::none;
  }
  return (0.0f > him_side_ ? found.change.x > -15.0f : 15.0f > found.change.x) ? kind : Kind::none;
}

bool Search::side_when_pushed(Kind kind) {
  const float way = turn(own_.facing, him_.way);
  switch (kind) {
    case Kind::sidesteps: case Kind::goes_round: break;
    case Kind::steps_over:
      if (45.0f > off_front(direction(own_.place, s_.contact.place)) && him_.kmh > 16.0f && std::fabs(way) > 30.0f && 150.0f > std::fabs(way)) return way > 0.0f;
      break;
    case Kind::swerves: {
      if (30.0f > std::fabs(him_side_) && 45.0f > std::fabs(std::fabs(way) - 90.0f) && his_kmh() > 16.0f) return way > 0.0f;
      const float beside = seen(in(him_.place, him_.step, static_cast<float>(frames(10)))).x;
      if (std::fabs(beside) > 0.5f) return beside > 0.0f;
      return his_kmh() > 11.0f ? way > 0.0f : 0.0f > turned_to_own(s_.contact.away).x;
    }
    default: return random_.below(1000) % 2 == 0;  // also when he does nothing
  }
  return him_side_ > 0.0f;
}

bool Search::side_when_tackled() const {
  const float way = turn(own_.facing, him_.way);
  if (30.0f > std::fabs(him_side_) && 45.0f > std::fabs(std::fabs(way) - 90.0f) && his_kmh() > 16.0f) return way > 0.0f;
  return (22.5f > std::fabs(turn(to_him_, s_.goes)) ? him_side_ : turn(s_.goes, to_him_)) > 0.0f;
}

Dodge Search::run() {
  Dodge dodge;
  if (own_.action == kTackle) return dodge;
  if (s_.contact.pushed != 0 && within(s_.contact.other, 0, 21) && s_.contact.other == him_.player) {
    const Kind kind = when_pushed();
    take(dodge, kind);
    dodge.mirrored = side_when_pushed(kind);
    if (team(own_.player) == team(him_.player) && s_.owner == him_.player && 16.0f > kmh_ && 60.0f > off_front(direction(own_.place, s_.contact.place)))
      dodge = {.row = kTeamMate, .mirrored = him_side_ > 0.0f, .style = 5};
  }
  if (s_.loses_ball || dodge.row != kNoDodgeRow) return dodge;
  if (const Kind kind = over_the_low(); kind != Kind::none) take(dodge, kind), dodge.mirrored = him_side_ > 0.0f;
  if (dodge.row != kNoDodgeRow) return dodge;
  if (him_.action == kTackle && within(him_.limb, 1, 6))
    if (const Kind kind = from_tackle(); kind != Kind::none) take(dodge, kind), dodge.mirrored = side_when_tackled();
  if (dodge.row != kNoDodgeRow) return dodge;
  if (const Kind kind = past_runner(false); kind != Kind::none) take(dodge, kind), dodge.mirrored = him_side_ > 0.0f;
  return dodge;
}

}  // namespace

Dodge choose_dodge(const DodgeSituation& situation, MatchRandom& random) { return Search(situation, random).run(); }

DodgeConstants decode_dodge_constants(std::span<const uint8_t> tackle, std::span<const uint8_t> pes15_test) {
  DodgeConstants c;
  uint32_t anime = 0;
  if (tackle.size() >= 4) std::memcpy(&anime, tackle.data(), 4);
  const auto number = [](std::span<const uint8_t> from, size_t at) {
    float v = 0;
    if (at + 4 <= from.size()) std::memcpy(&v, from.data() + at, 4);
    return v;
  };
  c.slow = number(tackle, anime + 28), c.ahead_slow = number(tackle, anime + 56), c.ahead_fast = number(tackle, anime + 68);
  c.depth_spared = number(pes15_test, 32), c.lets_ball_go = pes15_test.size() > 37 && pes15_test[37] != 0;
  return c;
}

}  // namespace pes::match
