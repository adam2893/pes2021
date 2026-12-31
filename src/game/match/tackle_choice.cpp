#include "match/tackle_choice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::turn;
using math::wrapped_degrees;

struct Row {
  int32_t row, distance;  // of the clip table; 0 near, 1 middle, 2 far
};
using Rows = std::span<const Row>;

constexpr Row kHoldStanding[] = {{2445, 0}};
constexpr Row kHoldWalking[] = {{2456, 0}, {2446, 0}, {2448, 0}, {2451, 0}, {2452, 0}, {2453, 0}, {2454, 0}, {2447, 0}, {2449, 0}};
constexpr Row kHoldRunning[] = {{2446, 0}, {2450, 0}, {2455, 0}, {2449, 0}, {2452, 0}, {2453, 0}, {2454, 0}};
constexpr Row kShoulder[] = {{2435, 0}, {2436, 0}, {2437, 0}};
constexpr Row kShortShoulderStanding[] = {{2440, 0}}, kShortShoulder[] = {{2439, 0}};
constexpr Row kStepInStanding[] = {{2414, 0}}, kStepIn[] = {{2425, 0}};
constexpr Row kBehindStanding[] = {{2412, 0}, {2411, 0}, {2418, 1}, {2421, 2}}, kBehindWideStanding[] = {{2413, 0}, {2419, 1}, {2422, 2}};
constexpr Row kBehind[] = {{2424, 0}, {2429, 1}};
constexpr Row kStanding[] = {{2416, 0}, {2410, 0}, {2415, 1}, {2420, 2}};
constexpr Row kWalking[] = {{2423, 0}, {2430, 1}, {2427, 1}, {2432, 2}, {2431, 2}};
constexpr Row kRunning[] = {{2423, 0}, {2430, 1}, {2428, 1}, {2432, 2}, {2431, 2}};
constexpr Row kClose[] = {{2465, 0}, {2466, 0}, {2467, 0}, {2468, 0}};

// 0x14078FE90. speed: 0 standing, 1 walking, 2 running.
Rows rows_of(int32_t kind, int32_t speed, bool pressing) {
  switch (kind) {
    case 1: return speed == 0 ? Rows(kHoldStanding) : speed == 1 ? Rows(kHoldWalking) : Rows(kHoldRunning);
    case 2: return kShoulder;
    case 3: return speed == 0 ? Rows(kShortShoulderStanding) : Rows(kShortShoulder);
    case 4: return speed == 0 ? Rows(kStepInStanding) : Rows(kStepIn);
    case 5: return speed == 0 ? Rows(kBehindStanding) : Rows(kBehind);
    case 6: return speed == 0 ? Rows(kBehindWideStanding) : Rows(kBehind);
    case 8: return kClose;
    default:
      if (speed == 0) return pressing ? Rows(kStanding).subspan(1) : Rows(kStanding);
      const Rows all = speed == 1 ? Rows(kWalking) : Rows(kRunning);
      return pressing ? all.first(4) : all;
  }
}

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool shoulder(int32_t row) { return within(row, 2435, 2438); }
constexpr bool short_shoulder(int32_t row) { return within(row, 2439, 2440); }
constexpr bool hold(int32_t row) { return within(row, 2445, 2456); }
constexpr bool step_in(int32_t row) { return row == 2414 || row == 2425 || row == 2426; }
constexpr bool close_by(int32_t row) { return within(row, 2465, 2468); }

// Rows that give way to another one when the ball leaves him to the front. 0x14078FF70
int32_t row_for(int32_t row, float aside, float off) {
  const bool ahead = 135.0f > std::fabs(off);
  switch (row) {
    case 2411: return ahead ? 2413 : row;
    case 2416: return aside > 0.0f ? 2417 : row;
    case 2418: return ahead ? 2419 : row;
    case 2421: return ahead ? 2422 : row;
    case 2423: return ahead ? 2426 : row;
    default: return row;
  }
}

constexpr float kPastOpponent = 0.15f;  // metres
constexpr bool kicks(int32_t action) { return within(action, 4, 6) || action == 7; }  // 0x140A6E150, 0x140A6E5E0; of the outfield

float squared_length(const Vec3& v) { return v.z * v.z + v.x * v.x; }
float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }
// The body's own axes: x to the side, z ahead.
Vec3 seen_from(float facing, const Vec3& v) { return math::turned(v, -1.0f * facing); }

class Search {
 public:
  Search(const TackleSituation& situation, Tackle& tackle) : s_(situation), c_(situation.constants), own_(situation.own), other_(situation.other), best_(tackle) {}
  bool run();

 private:
  const TackleSituation& s_;
  const TackleConstants& c_;
  const TackleBody& own_;
  const TackleBody& other_;
  Tackle& best_;

  bool has_other() const { return s_.who <= 21; }
  bool other_owns() const { return has_other() && s_.owner == s_.who; }
  int32_t frames(float of_60) const { return frames_of(of_60, s_.rate); }
  int32_t part_of_second(float share) const { return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(s_.rate)) * share); }
  const Vec3& ball_in(int32_t frames) const { return s_.ball.point(frames).position; }
  float ball_kmh() const { return kmh_from(level(ball_in(2), ball_in(1)), s_.rate); }  // over the ground; 0x140A57650
  float to_other() const { return direction(own_.place, other_.place); }
  float side_of(float way) const { return turn(own_.facing, way); }
  float skill() const { return math::ramp_up(static_cast<float>(s_.ball_winning), 40.0f, 99.0f); }
  float speed_ahead() const { return kmh_from(std::max(seen_from(own_.facing, own_.step).z, 0.0f), s_.rate); }
  bool runs() const { return own_.kmh >= c_.enter_speed; }

  bool runs_beside() const;
  bool at_his_side() const;
  bool slow_beside() const;
  bool can_hold() const;
  bool ball_goes() const;
  uint32_t kinds(bool beside, bool side, bool slow, bool holds) const;
  uint32_t distances(int32_t kind) const;

  bool try_row(const Row& row, int32_t speed, int32_t kind);
  bool reaches(const Vec3& to, Row row, float off, float aside, int32_t cut, int32_t time, float spare, bool may_miss, int32_t kind);
  bool turns_round(bool running, float aside) const;
  int32_t cut_of(const Row& row) const;
  int32_t time_of(int32_t speed, const Row& row) const;
  Vec3 meeting_place(int32_t frames, int32_t row) const;
  float way_off(const Vec3& to) const;
  bool fits(int32_t row, const Vec3& to, float off, bool runs_ahead) const;
  int32_t column_of(int32_t row, float aside, const Vec3& to) const;
  bool mirrored(int32_t row, int32_t column, const Vec3& to, float off, float aside) const;
  float body_angle(anim::Choice clip) const { return (clip.mirrored ? -1.0f : 1.0f) * s_.animation.info.touches.at(clip.clip).body_angle; }  // 0x1406B00D0
  float turn_of(int32_t row, int32_t column, anim::Choice clip, const Vec3& to, int32_t time, bool& limited) const;
  float sideways_limit(int32_t clip, int32_t time) const;
};

// Both run the same way, side by side. 0x140790D30
bool Search::runs_beside() const {
  return other_owns() && own_.kmh >= 13.5f && angle(own_.way, other_.way) <= 112.5f && angle(own_.facing, other_.facing) <= 90.0f &&
         angle(own_.facing, other_.second_way) <= 45.0f && other_.kmh >= 11.0f && angle(own_.facing, s_.ball_way) <= 90.0f && angle(own_.facing, own_.way) <= 90.0f;
}

// 0x140790960
bool Search::at_his_side() const {
  if (!other_owns()) return false;
  const bool slow = own_.kmh < 11.0f;
  if ((!slow && angle(own_.way, other_.way) > 90.0f) || angle(own_.facing, other_.facing) > 90.0f || angle(own_.facing, s_.ball_way) > 90.0f) return false;
  if (!slow && angle(own_.facing, own_.way) > 90.0f) return false;
  if (other_.touch > 0 && other_.frame >= other_.touch - frames(6) && other_.frame <= other_.touch) return false;
  const float his = level(other_.place, ball_in(1));
  return his >= 1.0f || !(level(own_.place, ball_in(1)) > his + 1.0f);
}

// 0x140791000
bool Search::slow_beside() const {
  return !s_.pressing && other_owns() && speed_ahead() <= 16.0f && angle(own_.facing, other_.facing) <= 67.5f && level(own_.place, other_.place) <= 1.5f;
}

// 0x140790000
bool Search::can_hold() const {
  return !s_.pressing && other_owns() && speed_ahead() >= 11.0f && angle(own_.facing, other_.facing) <= 56.25f && std::fabs(side_of(to_other())) <= 112.5f &&
         level(own_.place, other_.place) <= 2.5f;
}

// The opponent plays the ball before a pressing player could be there.
bool Search::ball_goes() const {
  const int32_t left = other_.touch - other_.frame;
  if (!s_.pressing || !has_other() || !(kicks(other_.action) || other_.action == 18) || other_.touch == 0) return false;
  const int32_t early = frames(4);
  const float distance = level(plus(own_.place, static_cast<float>(early), own_.step), ball_in(early));
  int32_t reserve = part_of_second(s_.aggressive == 1 ? 0.125f : s_.aggressive == 2 ? 0.15f : 0.1f);
  if (own_.work == 52 && distance < 1.5f) reserve += part_of_second(0.15f);
  return left > 0 && (left <= frames(16) - reserve || (s_.rate * 0.2f >= static_cast<float>(left) && distance > 1.5f));
}

// The kinds that may be tried, one bit each. 0x14078E5A0
uint32_t Search::kinds(bool beside, bool side, bool slow, bool holds) const {
  const bool may_hold = !s_.pressing && holds && c_.holds;
  if (slow) return (may_hold ? 2u : 0u) | 0x100u;
  const bool alike = has_other() && (angle(own_.facing, other_.facing) < 67.5f || angle(own_.second_way, other_.second_way) < 67.5f);
  const int32_t reaction = static_cast<int32_t>(s_.rate * ((1.0f - skill()) * 6.0f) / 60.0f + 0.5f) + frames(8);
  const bool quiet = !s_.pressing || s_.frame > s_.last_touch + reaction, open = quiet && !ball_goes(), rolls = ball_kmh() > 5.0f;
  uint32_t result = 0;
  if (open) result = (!s_.pressing || !alike ? 0x80u : 0u) | (rolls ? 0x60u : 0u);
  if (!has_other()) return result;
  if (s_.pressing) {
    if (rolls && !ball_goes()) result |= 0x60u;
  } else {
    if (may_hold) result |= 2u;
    if (beside && own_.kmh > 5.0f) result |= 4u;
    if (side && !c_.shoulder_only) result |= 8u;
  }
  if (beside) {
    if ((s_.steered ? c_.shoulder_steered : c_.shoulder_computer) && own_.kmh > 5.0f) result |= 4u;
    if (open && (!c_.shoulder_only || s_.pressing) && side && (s_.steered ? c_.step_in_steered : c_.step_in_computer)) result |= 8u;
  }
  const float ball_from_him = ball_in(1).y > 0.43474373f ? 0.09f : 1.44f;
  if (level_squared(other_.place, ball_in(1)) > ball_from_him && angle(other_.facing, direction(other_.place, own_.place)) < 135.0f &&
      angle(own_.facing, to_other()) < 36.0f && angle(other_.facing, other_.way) < 36.0f)
    result |= 0x10u;
  return result;
}

// How far a movement may go, one bit for each distance. 0x14078F290
uint32_t Search::distances(int32_t kind) const {
  if (!s_.pressing || kind == 5 || kind == 6) return ~0u;
  const bool close = has_other() && math::ramp_down(static_cast<float>(s_.aggression), 40.0f, 99.0f) + 0.8f > level(other_.place + other_.step, ball_in(1));  // the ball is near the opponent
  const bool marks = within(own_.work, 52, 53);
  if (s_.charges) return 1u | 2u | (marks && !close && c_.steps_far ? 4u : 0u);
  if (marks) return 1u | 2u | (close ? 0u : 4u);
  return s_.pace == 3 && angle(own_.facing, direction_degrees(own_.step)) > 60.0f ? 3u : 1u;
}

// 60ths of a second. 0x14078FDB0
int32_t Search::cut_of(const Row& row) const {
  if (close_by(row.row)) return 0;
  if (shoulder(row.row) || short_shoulder(row.row)) return c_.shoulder_cut;
  if (hold(row.row)) return 4;
  if (row.row == 2432) return s_.ball_winning < 65 ? 0 : s_.ball_winning >= 85 ? 2 : 1;
  if (step_in(row.row)) return 0;
  return row.distance == 0 ? c_.near_cut : row.distance == 1 ? c_.middle_cut : c_.far_cut;
}

// Frames of the match until the touch. 0x14078F6C0
int32_t Search::time_of(int32_t speed, const Row& row) const {
  int32_t time = speed == 0 && row.distance != 2 ? 16 : 20;
  if (close_by(row.row)) time = 24;
  else if (short_shoulder(row.row)) time = 16;
  else if (shoulder(row.row)) time = 12;
  else if (row.row == 2432) time = 16;
  return static_cast<int32_t>(s_.rate * static_cast<float>(time - cut_of(row)) / 60.0f);
}

// Where he meets the ball, or the opponent. 0x14078EDF0
Vec3 Search::meeting_place(int32_t time, int32_t row) const {
  Vec3 ball = ball_in(time + 1);
  if (!has_other()) return ball;
  const int32_t kick = other_.touch - (other_.frame + 1);
  if (shoulder(row)) {
    const float ahead = static_cast<float>(time) * 0.7f + 1.0f;
    const auto mixed = [&](float step, float place, float at_ball) { return (ahead * step + place) * 0.9f + at_ball * 0.1f; };
    Vec3 to{mixed(other_.step.x, other_.place.x, ball.x), mixed(other_.step.y, other_.place.y, ball.y), mixed(other_.step.z, other_.place.z, ball.z)};
    go(to, direction(own_.place, to), kPastOpponent);
    return to;
  }
  if (hold(row)) {
    const float n = static_cast<float>(time + 1);
    return {n * other_.step.x + other_.place.x, n * other_.step.y + other_.place.y, n * other_.step.z + other_.place.z};
  }
  if (!s_.ball_moves || !kicks(other_.action) || within(other_.clip, 1203, 1208) || kick < 0 || kick >= time) return ball;
  if (!(11.25f > angle(other_.kick_way, s_.ball_way))) return ball;
  if (s_.pressing && c_.touch_seen >= static_cast<float>(other_.frame + 1) / static_cast<float>(other_.touch)) return ball;
  ball = ball_in(kick + 1);
  const float rest = 1.0f - static_cast<float>(kick) / static_cast<float>(time);
  float metres;
  if (other_.gait == 5 && kick < frames(6)) metres = 0.2f - rest * 0.2f;
  else metres = (math::ramp_down(angle(other_.kick_way, own_.facing), 67.5f, 90.0f) * 0.6f + 0.8f) * rest;
  if (other_.action == 5) metres *= 0.8f;
  go(ball, other_.kick_way, metres);
  return ball;
}

// The way the ball goes from now to there, against his front; 180 when it stays. 0x14078E360
float Search::way_off(const Vec3& to) const {
  const Vec3 moves = to - ball_in(0);
  return squared_length(moves) <= square(0.6944444f / s_.rate) ? 180.0f : side_of(direction_degrees(moves));
}

// Whether he rather turns round first. 0x14078B6C0
bool Search::turns_round(bool running, float aside) const {
  if (std::fabs(aside) < 75.0f) return false;
  if (running) return std::fabs(aside) > 90.0f;
  const float across = seen_from(own_.facing, own_.step).x;
  return kmh_from(std::fabs(across), s_.rate) > 5.0f && across * aside < 0.0f;
}

bool Search::fits(int32_t row, const Vec3& to, float off, bool runs_ahead) const {
  switch (row) {
    case 2411: case 2412: case 2418: case 2421: case 2424: case 2429: return !runs_ahead && !(135.0f > std::fabs(off));
    case 2413: case 2419: case 2422: return !runs_ahead && !(std::fabs(off) > 157.5f);
    case 2414: case 2425: {
      if (!has_other()) return true;
      const float tenth = s_.rate * 0.1f;
      return !(level(plus(own_.place, tenth, own_.expected), plus(other_.place, tenth, other_.expected)) > 2.0f);
    }
    case 2415: case 2420: return !(ball_kmh() > 8.0f && 45.0f > angle(s_.ball_way, direction(own_.place, to)) && s_.pressing);
    case 2430: case 2432: {
      if (!has_other()) return false;
      const float between = std::fabs(side_of(other_.facing));
      if (between > 90.0f || 22.5f > between || 5.0f > ball_kmh() || std::fabs(turn(s_.ball_way, other_.facing)) > 90.0f) return false;
      const float tenth = s_.rate * 0.1f;
      const Vec3& ball = ball_in(frames(10) + 1);
      const float his = level(plus(other_.place, tenth, other_.expected), ball);
      if (his > level(plus(own_.place, tenth, own_.expected), ball) && his > 2.0f) return false;
      return row != 2430 || !(1.25f > his);
    }
    default: return true;
  }
}

// 0x14078A640
bool Search::try_row(const Row& row, int32_t speed, int32_t kind) {
  const float between = has_other() ? side_of(other_.facing) : 0.0f;
  const bool runs_ahead = has_other() && std::fabs(between) < 90.0f && other_.kmh > 11.0f && std::fabs(side_of(other_.way)) < 90.0f;
  const int32_t time = time_of(row.row == 2415 ? 0 : speed, row);
  const Vec3 to = meeting_place(time, row.row);
  best_.ball_step = ball_in(1) - ball_in(0);
  const float off = way_off(to);
  float aside = side_of(direction(own_.place, to));
  Row taken = row;
  const auto fail = [&] {
    if (best_.reason == 0) best_.tried = to;
    best_.reason = 3;
    return false;
  };
  bool odd = false;
  if (!s_.pressing || own_.work == 17) {
    if (turns_round(speed != 0, aside)) taken.row = speed != 0 ? 2434 : 2433;
    else odd = own_.work == 17 && !shoulder(row.row);
  }
  const int32_t cut = cut_of(row);
  if ((shoulder(taken.row) || short_shoulder(taken.row)) && has_other()) {
    if (sign(aside) == sign(between)) return fail();
    aside = between;
  }
  const int32_t final_row = row_for(taken.row, aside, off);
  bool good = !odd;
  if (s_.pressing && !shoulder(final_row)) {
    const float distance = level(to, own_.place);
    if (distance > math::ramp_up(static_cast<float>(s_.aggression), 60.0f, 95.0f) * 3.0f + 1.5f || distance > 2.0f) good = false;
  }
  if (!fits(final_row, to, off, runs_ahead)) good = false;
  if (!good) return fail();
  float spare = speed != 0 || shoulder(row.row) || short_shoulder(row.row) ? final_row == 2415 ? 1.0f : c_.limit_move : c_.limit_idle;
  spare += square(skill());
  if (own_.work == 2 && s_.pressing) spare = 0.0f;
  const bool reached = reaches(to, taken, off, aside, cut, time, spare, !s_.pressing || own_.work == 52, kind);
  best_.tried = best_.ball;
  return reached;
}

// The direction in which he goes, as a column of the clip table. 0x14078DE80
int32_t Search::column_of(int32_t row, float aside, const Vec3& to) const {
  const anim::ClipChoices& choices = s_.animation.choices;
  int32_t column = closest_column(choices, row, aside);
  if (shoulder(row)) return closest_column(choices, row, side_of(direction(own_.place, to)));
  if (short_shoulder(row)) {
    float side = side_of(other_.facing);
    if (11.25f > std::fabs(side) && sign(side) == sign(side_of(to_other()))) side = -side;
    return closest_column(choices, row, side);
  }
  if (within(column, 8, 9)) return column;
  if (s_.owner_place && choices.at(row, 9).clip >= 0 && 30.0f > std::fabs(aside) && sign(aside) != sign(side_of(direction(own_.place, *s_.owner_place)))) column = 9;
  if (!within(row, 2427, 2428)) return column;
  const float across = std::fabs(seen_from(own_.facing, to - own_.place).x);
  return closest_column(choices, row, across > 0.7f ? sign(aside) * 67.5f : across > 0.2f ? sign(aside) * 22.5f : aside);
}

// 0x14078F7A0
bool Search::mirrored(int32_t row, int32_t column, const Vec3& to, float off, float aside) const {
  if (shoulder(row)) return aside > 0.0f;
  if (hold(row)) return (has_other() ? turn(other_.facing, direction(own_.place, to)) : aside) < 0.0f;
  if (short_shoulder(row) || !within(column, 8, 9)) return s_.animation.choices.at(row, column).mirrored;
  const float way = direction(own_.place, to), owner = s_.owner_place ? direction(own_.place, *s_.owner_place) : 0.0f;
  const float side = s_.owner_place ? turn(way, wrapped_degrees(owner)) : side_of(way);
  switch (row) {
    case 2411: case 2412: case 2418: case 2421: case 2424: case 2426: case 2429: return side < 0.0f;
    case 2413: case 2419: case 2422: case 2430: case 2432: return off > 0.0f;
    case 2414: case 2425: return side_of(wrapped_degrees(owner)) > 0.0f;
    case 2465: case 2466: case 2467: case 2468: return side > 0.0f;
    default: return aside > 0.0f;
  }
}

// How far the body turns on the way. 0x14078D660
float Search::turn_of(int32_t row, int32_t column, anim::Choice clip, const Vec3& to, int32_t time, bool& limited) const {
  const float limit = std::clamp(runs() ? c_.turn_move : c_.turn_idle, 0.0f, 180.0f);
  float left = -33.75f, right = 33.75f;
  const float ball_side = turn(0.0f, direction_degrees(ball_from_body(s_.animation, clip.clip, clip.mirrored, 0, s_.body)));
  if (!within(column, 8, 9)) (0.0f > ball_side ? left : right) = 0.0f > ball_side ? -limit : limit;
  const float between = side_of(other_.facing), aside = side_of(direction(own_.place, to));
  const auto from_start = [&] { return direction_degrees(ball_from_start(s_.animation, clip.clip, clip.mirrored, 0, s_.body)); };
  float side;
  if (hold(row)) {
    side = between, left = -45.0f, right = 45.0f;
  } else {
    switch (clip.clip) {
      case 3295: case 3296: return 0.0f;
      case 3286: case 3291: {
        const float n = static_cast<float>(time + 1);
        const Vec3 there{n * other_.step.x + other_.place.x, n * other_.step.y + other_.place.y, n * other_.step.z + other_.place.z};
        side = side_of(wrapped_degrees(direction(to, there) + body_angle(clip)));
        break;
      }
      case 3304: case 3943: case 3944: side = between, left = -45.0f, right = 45.0f; break;
      case 3309: case 3310: side = side_of(wrapped_degrees(other_.way)) / 3.0f; break;
      case 3825: case 3826: case 3827: case 3828: side = turn(from_start(), wrapped_degrees(aside)), left = -67.5f, right = 67.5f; break;
      case 4339: case 4340: case 4341:
        side = ball_kmh() > 13.5f && 45.0f > angle(other_.facing, s_.ball_way) ? side_of(s_.ball_way) : between;
        left = -67.5f, right = 67.5f;
        break;
      case 3272: case 3280: case 3288: (0.0f > ball_side ? right : left) = 0.0f; [[fallthrough]];
      default: side = turn(from_start(), wrapped_degrees(aside));
    }
  }
  limited = left > side || side > right;
  return left > side ? left : side > right ? right : side;
}

float Search::sideways_limit(int32_t clip, int32_t time) const {  // 0x14078FB40
  const float all_kmh = ((s_.rate * 60.0f) * 60.0f) / 1000.0f;
  if (within(clip, 3309, 3310)) return all_kmh * (0.65f / static_cast<float>(time));
  if (clip == 3311 || within(clip, 3313, 3314)) return all_kmh * ((square(skill()) * 0.1f + c_.step_in_slide) / static_cast<float>(time));
  const float more = clip == 3286 || clip == 3291 ? 7.0f : clip == 3290 ? 3.0f : within(clip, 4339, 4341) ? 8.0f : 0.0f;
  const float length = math::length(own_.step);
  const Vec3 way = length != 0.0f ? Vec3{own_.step.x / length, own_.step.y / length, own_.step.z / length} : own_.step;
  return (std::fabs(seen_from(own_.facing, way).x) * 4.0f + 3.0f) + more;
}

// 0x140789F70
bool Search::reaches(const Vec3& to, Row row, float off, float aside, int32_t cut, int32_t time, float spare, bool may_miss, int32_t kind) {
  const int32_t final_row = row_for(row.row, aside, off), column = column_of(final_row, aside, to);
  anim::Choice clip = s_.animation.choices.at(final_row, column);
  clip.mirrored = mirrored(final_row, column, to, off, aside);
  if (clip.clip < 0) return false;
  bool limited = false;
  const float turned = turn_of(final_row, column, clip, to, time, limited);
  spare = (clip.clip == 3293 ? 3.0f : within(clip.clip, 3309, 3310) || within(clip.clip, 4339, 4341) ? 4.0f : 0.0f) + spare;
  BallReach wanted{.clip = clip.clip, .mirrored = clip.mirrored, .ball = to, .turn = turned, .frames = time, .faster = spare, .backwards = c_.back_limit};
  wanted.slower = final_row == 2430 || clip.clip == 3290 ? 10.0f : shoulder(final_row) || short_shoulder(final_row) ? 15.0f : std::max(4.0f, spare);
  wanted.to_left = wanted.to_right = sideways_limit(clip.clip, time);
  wanted.sideways_slower = std::max(7.0f, wanted.to_left);
  if (hold(final_row)) wanted.faster = 1.5f, wanted.slower = wanted.to_left = wanted.to_right = wanted.sideways_slower = 5.0f;
  ReachResult found = reach_ball(wanted, {own_.place, own_.facing, own_.step, s_.body, s_.rate}, s_.animation);
  if (limited && found.reason == 6) found.reason = 12;
  const float room = std::sqrt(squared_length(ball_from_body(s_.animation, clip.clip, clip.mirrored, 0, s_.body))) - level(to, found.place);

  const float before = squared_length(best_.change);
  const auto closer = [&] {
    if (before == 0.0f || before > squared_length(found.change)) return true;
    if (best_.distance >= row.distance) return false;
    return best_.reason == 5 || best_.reason == 11 || ((0.0f > best_.spare || best_.spare > room) && room > 0.0f);
  };
  bool keep = found.reaches;
  if (!keep) {
    switch (row.row) {
      case 2414: case 2416: case 2417: case 2425: case 2426: break;
      case 2433: case 2434: keep = !(best_.reason == 4 || best_.reason == 6 || best_.reason == 10 || best_.reason == 12); break;
      default: keep = closer();
    }
  }
  if (keep) {
    best_ = {.row = final_row, .column = column, .clip = clip.clip, .mirrored = clip.mirrored, .turn = turned + body_angle(clip), .frames = time, .cut = cut, .play_speed = 1.0f, .ball = to,
             .tried = best_.tried, .ball_step = best_.ball_step, .who = s_.who, .distance = row.distance, .kind = kind, .reason = found.reason, .place = found.place, .change = found.change,
             .spare = room};
  }
  return (found.reason == 0 || (found.reason == 6 && may_miss)) && squared_length(best_.change) > 0.0f;
}

bool Search::run() {
  const bool beside = runs_beside(), side = at_his_side(), slow = slow_beside(), holds = can_hold();
  const uint32_t wanted = kinds(beside, side, slow, holds);
  if (wanted == 0) {
    best_.reason = 7;
    return false;
  }
  // 0x14078F4F0: standing, walking or running, and one more class when he is close to its limit.
  const float speed = speed_ahead(), from = side ? 11.0f : c_.enter_speed;
  int32_t first = 0, last = from <= speed + 3.0f ? 1 : 0;
  if (speed >= from) first = speed >= 22.0f && speed - 3.0f >= 22.0f ? 2 : 1, last = speed >= 22.0f || speed + 3.0f >= 22.0f ? 2 : 1;
  for (int32_t now = first; now <= last; ++now) {
    for (int32_t kind = 1; kind <= 8; ++kind) {
      if ((wanted >> kind & 1u) == 0) continue;
      const uint32_t far = distances(kind);
      for (const Row& row : rows_of(kind, now, s_.pressing))
        if ((far >> row.distance & 1u) != 0 && try_row(row, now, kind)) {
          best_.kind = kind;  // also when an earlier, closer movement stays
          return true;
        }
    }
  }
  return false;
}

}  // namespace

TackleConstants decode_tackle_constants(std::span<const uint8_t> section) {
  TackleConstants c;
  // The values for the movements are a block of their own, "anime"; its offset comes first.
  uint32_t anime = 0;
  if (section.size() < 28) return c;
  std::memcpy(&anime, section.data(), 4);
  if (anime > section.size() || section.size() - anime < 100) return c;
  const std::span<const uint8_t> movements = section.subspan(anime);
  const auto number = [](std::span<const uint8_t> from, size_t at) {
    float v;
    std::memcpy(&v, from.data() + at, 4);
    return v;
  };
  const auto whole = [&](size_t at) {
    int32_t v;
    std::memcpy(&v, movements.data() + at, 4);
    return v;
  };
  const auto flag = [&](size_t at) { return movements[at] != 0; };
  c.back_limit = number(movements, 0), c.limit_idle = number(movements, 4), c.limit_move = number(movements, 8), c.turn_idle = number(movements, 12), c.turn_move = number(movements, 16);
  c.shoulder_computer = flag(20), c.step_in_computer = flag(21), c.step_in_steered = flag(22), c.shoulder_steered = flag(23);
  c.enter_speed = number(movements, 28), c.far_cut = whole(32), c.holds = flag(36), c.middle_cut = whole(40), c.near_cut = whole(44), c.shoulder_cut = whole(80);
  c.step_in_slide = number(movements, 84), c.shoulder_only = flag(88), c.steps_far = flag(96), c.touch_seen = number(section, 24);
  c.at_most_paces = section[4] != 0, c.near_own_line = number(section, 12), c.deep = number(section, 16), c.at_second_pace = section.size() > 32 && section[32] != 0;
  std::memcpy(&c.running, section.data() + 28, section.size() >= 32 ? 4 : 0);
  c.past_him = flag(24), c.front_slow = number(movements, 56), c.front_fast = number(movements, 68);
  return c;
}

int32_t soonest_tackle(const Vec3& step, float facing, const TackleConstants& constants, float rate, int32_t distance) {
  const float kmh = kmh_from(std::fmax(math::turned(step, wrapped_degrees(-facing)).z, 0.0f), rate);
  const int32_t cut = distance == 0 ? constants.near_cut : distance == 1 ? constants.middle_cut : constants.far_cut;
  const int32_t touch = kmh < constants.enter_speed && distance != 2 ? 16 : 20;   // 60ths of a second in the clips; without what is left out at their start
  return static_cast<int32_t>(rate * static_cast<float>(static_cast<uint16_t>(touch - cut)) / 60.0f);
}

bool choose_tackle(const TackleSituation& situation, Tackle& tackle) { return Search(situation, tackle).run(); }

bool may_tackle_by_himself(const TackleSituation& s, float sends_way, const std::function<bool(float half_width)>& somebody_between, Tackle& tackle) {
  constexpr int32_t kNotFromThere = 3, kTooHigh = 8, kOthersThere = 16, kDuel = 72;   // as Tackle::reason
  constexpr float kOverhead = 2.0f, kForFeet = 0.3260578f, kNextForFeet = 0.9781734f;   // metres
  const TackleConstants& c = s.constants;
  const TackleBody& him = s.other;
  const Vec3& ball = s.ball.point(1).position;
  tackle = {};
  if (s.pressing) {
    float limit = s.aggressive == 1 ? 135.0f : s.aggressive == 2 ? 157.5f : him.kmh < 11.0f ? c.front_slow : c.front_fast;
    const float near = math::ramp_down(level_squared(him.place, s.own.place), 0.010000001f, 2.25f);
    limit = std::max(limit - near * near * (limit * 0.4f), 0.0f);
    const float from = direction(him.place, s.own.place), sends = him.action != kDuel && him.touch != 0 && him.frame >= him.touch >> 1 ? sends_way : him.facing;
    const bool past_him = c.past_him && math::ramp_up(static_cast<float>(s.ball_winning), 79.0f, 95.0f) * 22.5f + 112.5f > std::fabs(turn(from, direction(him.place, ball)));
    if ((std::fabs(turn(him.facing, wrapped_degrees(from))) > limit || std::fabs(turn(sends, wrapped_degrees(from))) > limit) && !past_him) return tackle.reason = kNotFromThere, false;
    if (ball.y < kOverhead && somebody_between(s.aggressive == 1 ? 0.4f : s.aggressive == 2 ? 0.3f : 0.5f)) return tackle.reason = kOthersThere, false;
  }
  choose_tackle(s, tackle);
  if (!hold(tackle.row) && tackle.row != 2414 && tackle.row != 2425 && (tackle.ball.y > kForFeet || ball.y > kNextForFeet)) tackle.reason = kTooHigh;
  return tackle.reason == 0;
}

}  // namespace pes::match
