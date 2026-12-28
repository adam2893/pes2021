#include "match/slide_choice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "match/slide_aim.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::turn;
using math::wrapped_degrees;

enum class Kind { usual, keeping, from_behind, chasing, beside, standing };

struct Try {
  Kind kind = Kind::usual;
  bool other_leg = false;   // the left one; behind an opponent the one on his side; beside an opponent: the opponent is on that side
  bool free_way = true;     // the direction follows the rules of column_way(); otherwise it is the ball's, at most 45 degrees to a side
  bool straight = false;    // he slides ahead, whatever the direction of the ball
};

struct Movement {
  int32_t row = 3045, column = 18, clip = 0;
  bool mirrored = false;
  int32_t frames = 0;
  float turn = 0, limit = 0;
};

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }

// Actions in which a player goes his own way (0x140A6E3F0): neither a kick nor a slide, a tackle or a fall.
bool goes_his_way(int32_t action) {
  constexpr std::array<int8_t, 37> kSuch{0,  2,  3,  4,  5,  6,  7,  16, 18, 20, 21, 22, 23, 24, 26, 30, 34, 40, 44, 45, 46, 47, 48, 49, 52, 53, 55, 62, 67, 70, 71, 73, 74, 87, 88, 89, 91};
  return std::ranges::find(kSuch, action) != kSuch.end();
}

int32_t row_of(const Try& t, bool runs) {
  const int32_t leg = t.other_leg ? 1 : 0;
  switch (t.kind) {
    case Kind::keeping: return 2402;
    case Kind::standing: return 2391;
    case Kind::from_behind: return 2398 + leg;
    case Kind::chasing: return 2396 + leg;
    case Kind::beside: return (runs ? 2400 : 2392) + leg;
    default: return (runs ? 2394 : 2389) + leg;
  }
}

class Search {
 public:
  explicit Search(const SlideSituation& s)
      : s_(s), own_(s.own), other_(s.other), ahead_(kmh_from(std::max(seen_from_own(own_.step).z, 0.0f), s.rate)), kmh_(kmh_from(std::sqrt(level_length_squared(own_.step)), s.rate)),
        aside_(side_of(direction(own_.place, s.aim))), runs_(!(s.constants.runs_from > ahead_)) {}
  Slide run();

 private:
  const SlideSituation& s_;
  const SlideBody& own_;
  const SlideBody& other_;
  const float ahead_, kmh_;   // km/h to his front, and over the ground
  const float aside_;         // degrees from his front to the place he aims at
  const bool runs_;
  float limit_ = 0, play_ = 1.0f;
  Slide best_;

  static float level_length_squared(const Vec3& v) { return v.x * v.x + v.z * v.z; }
  bool has_other() const { return s_.who <= 21; }
  Vec3 seen_from_own(const Vec3& v) const { return math::turned(v, -1.0f * own_.facing); }
  float side_of(float way) const { return turn(own_.facing, way); }
  float side_of_other() const { return side_of(direction(own_.place, other_.place)); }

  bool comes_from_behind(float ball_off) const;
  std::optional<bool> beside() const;
  bool in_line(float ball_off) const;
  float column_way(int32_t row, float way, bool runs) const;
  bool mirrored(int32_t row, int32_t column, bool runs) const;
  float turn_limit(int32_t frames, bool runs) const;
  Movement movement(int32_t row, float way, bool runs, bool free_way) const;
  Movement movement_for(const Try& t, bool runs) const;
  bool attempt(const Try& t, bool runs);
};

// He runs after the opponent, who goes the same way.
bool Search::comes_from_behind(float ball_off) const {
  if (!runs_ || !has_other() || (s_.owner > 21 && !(78.75f > ball_off))) return false;
  const float between = angle(own_.facing, other_.facing);
  if (45.0f > between) return true;
  return 75.0f > between && 45.0f > angle(own_.way, direction(own_.place, s_.aim)) && 20.0f > angle(other_.facing, direction(other_.place, s_.aim));
}

// The opponent is right next to him and faces the same way; which side he is on.
std::optional<bool> Search::beside() const {
  if (!(19.0f > kmh_) || !has_other() || !(45.0f > angle(own_.facing, other_.facing)) || !(1.5f > level(own_.place, other_.place))) return std::nullopt;
  const float across = seen_from_own(other_.place - own_.place).x;
  if (!(0.8f > std::fabs(across))) return std::nullopt;
  return 0.0f > across;
}

// The ball runs away ahead of him and he after it; the opponent, if there is one, is not on the other side of him.
bool Search::in_line(float ball_off) const {
  if (std::fabs(aside_) > 120.0f || angle(direction_degrees(own_.step), direction_degrees(s_.ball_velocity_before)) > 22.5f || ball_off > 22.5f) return false;
  return !has_other() || sign(aside_) == sign(side_of_other());
}

// 0x140787200
float Search::column_way(int32_t row, float way, bool runs) const {
  if (!runs) return way;
  if (row == 2402) return has_other() ? sign(side_of(other_.facing)) * -45.0f : way;
  if (within(row, 2398, 2399)) return has_other() ? sign(side_of_other()) * 45.0f : way;
  const float across = seen_from_own(s_.aim - own_.place).x, far = std::fabs(across);
  if (angle(direction(own_.place, s_.aim), s_.ball_way) > 65.0f) {
    const float least = std::min(far - 0.6f, 1.0f) * 35.0f + 45.0f;
    if (far > 0.6f && least > std::fabs(way)) way = least;
  } else if (within(row, 2396, 2397)) {
    way = has_other() && sign(side_of_other()) != sign(way) ? 0.0f : std::max(22.5f, way);
  }
  return way * sign(across);
}

// 0x140787940
bool Search::mirrored(int32_t row, int32_t column, bool runs) const {
  if (s_.owner > 21 && row == 2402) return side_of(s_.ball_way) >= 0.0f;
  const bool usual = s_.animation.choices.at(row, column).mirrored;
  if (!has_other()) return usual;
  if (within(row, 2396, 2397)) return turn(direction(other_.place, s_.aim), direction(s_.ball, own_.place)) > 0.0f;
  if (!runs || !(within(row, 2389, 2390) || within(row, 2394, 2395)) || !within(column, 7, 10)) return usual;
  const float between = angle(own_.facing, other_.facing);
  if (45.0f > between || between > 140.0f || !(40.0f > angle(own_.way, direction(own_.place, s_.aim)))) return usual;
  return 0.0f > turn(other_.facing, direction(own_.place, other_.place));
}

// 0x140786E50
float Search::turn_limit(int32_t frames, bool runs) const {
  float each = s_.constants.turn;
  const float drift = side_of(direction_degrees(own_.step));
  if (runs && std::fabs(aside_) > 11.25f && std::fabs(drift) > 11.25f && sign(aside_) == sign(drift)) each = std::max(each * 1.5f, each);
  return static_cast<float>(frames) * each;
}

// 0x140788150
Movement Search::movement(int32_t row, float way, bool runs, bool free_way) const {
  Movement m{.row = row, .column = closest_column(s_.animation.choices, row, free_way ? column_way(row, way, runs) : way)};
  m.clip = s_.animation.choices.at(row, m.column).clip;
  m.mirrored = mirrored(row, m.column, runs);
  m.frames = anim::match_frames(s_.animation.info.touches.at(m.clip).frame, play_, s_.rate);
  m.limit = turn_limit(m.frames, runs);
  const Vec3 at_clip = ball_from_start(s_.animation, m.clip, m.mirrored, 0, s_.body);
  m.turn = std::max(-m.limit, std::min(turn(direction_degrees(math::turned(at_clip, own_.facing)), direction(own_.place, s_.aim)), m.limit));
  return m;
}

// 0x1407882A0
Movement Search::movement_for(const Try& t, bool runs) const {
  const int32_t row = row_of(t, runs);
  const bool straight = t.straight || level_squared(own_.place, s_.aim) <= 0.64f;
  const auto at_most_45 = [](float way) { return std::fabs(way) > 45.0f ? sign(way) * 45.0f : way; };
  const float way = straight ? sign(aside_) : t.free_way ? aside_ : at_most_45(aside_);
  const bool free_way = t.free_way && !straight;
  const auto too_far = [&](const Movement& m) { return std::fabs(m.turn) >= m.limit; };
  Movement m = movement(row, way, runs, free_way);
  if (straight) {
    m.turn = 0.0f;
    return m;
  }
  if (!runs || best_.keeps_ball || !too_far(m)) return m;
  // His body cannot turn that far on the way: another direction instead.
  if (free_way) {
    const Movement other = movement(row, way, runs, false);
    if (other.clip != m.clip && !too_far(other)) return other;
  }
  if (has_other() && goes_his_way(s_.other_action) && angle(s_.other_goal_way, direction(own_.place, s_.aim)) > 80.0f && 15.0f > angle(other_.facing, s_.other_goal_way)) return m;
  return movement(row, std::fabs(way) > 60.0f ? sign(way) : at_most_45(way), runs, false);
}

// 0x140785BF0
bool Search::attempt(const Try& t, bool runs) {
  const Movement m = movement_for(t, runs);
  const bool turns_off = !(kmh_ < 11.0f) && !(angle(direction_degrees(own_.step), direction(own_.place, s_.aim)) > 40.0f);
  const float spare = turns_off ? limit_ : std::max(4.0f, limit_), slow = math::ramp_down(ahead_, 13.5f, 28.0f), usual = s_.constants.change;
  const bool beside = t.kind == Kind::beside;
  BallReach wanted{.clip = m.clip, .mirrored = m.mirrored, .ball = s_.aim, .turn = m.turn, .frames = m.frames};
  wanted.faster = runs && spare > usual ? spare - usual * slow : spare;
  wanted.backwards = !runs && beside ? spare * 1.5f : spare;
  wanted.slower = slow * 10.0f + 6.0f;
  wanted.to_left = wanted.to_right = !runs && !beside ? spare * 0.25f : spare;
  wanted.sideways_slower = 7.0f;
  wanted.play_speed = play_;
  const ReachResult found = reach_ball(wanted, {own_.place, own_.facing, own_.step, s_.body, s_.rate}, s_.animation);
  const float before = level_length_squared(best_.change);
  if (before == 0.0f || before > level_length_squared(found.change)) {
    best_ = {.row = m.row, .column = m.column, .clip = m.clip, .mirrored = m.mirrored, .frames = m.frames, .play_speed = play_, .turn = m.turn, .turn_limit = m.limit,
             .keeps_ball = best_.keeps_ball, .aim = s_.aim, .place = found.place, .change = found.change, .reason = found.reason};
  }
  return found.reaches;
}

Slide Search::run() {
  const float ball_off = angle(own_.facing, direction_degrees(s_.ball_velocity_before));
  const float ball_kmh = std::sqrt(level_length_squared(s_.ball_velocity)) * 3.6f;
  bool keeps_ball = s_.keeps_ball || s_.action == 12;
  if (12.25f > level_squared(own_.place, s_.aim) && 78.75f > ball_off && ball_kmh > 10.0f && (s_.owner <= 21 || !has_other())) keeps_ball = true;

  const bool behind = comes_from_behind(ball_off), leg = behind ? 0.0f > side_of_other() : s_.left_footed;
  const std::optional<bool> side = beside();
  const float skill = math::ramp_up(static_cast<float>(s_.ball_winning), 40.0f, 99.0f);
  limit_ = s_.constants.change * math::ramp_down(ahead_, 22.0f, 28.0f) + (skill * skill + skill * skill);
  play_ = slide_play_speed(s_.ball_winning);
  best_.aim = s_.aim, best_.keeps_ball = keeps_ball;

  if (keeps_ball && runs_ && attempt({Kind::keeping, leg}, runs_)) return best_;
  best_.keeps_ball = false;
  if (behind && in_line(ball_off) && attempt({Kind::from_behind, leg}, runs_)) return best_;
  if (behind && (attempt({Kind::chasing, leg}, runs_) || best_.reason == 6 || best_.reason == 12)) return best_;
  if (side && attempt({Kind::beside, *side, false}, runs_)) return best_;
  if (!side && 13.5f > kmh_ && attempt({Kind::standing, leg}, runs_)) return best_;

  // The usual ones; from here on the last one counts, not the closest.
  const auto anew = [&](const Try& t) {
    best_.change = {};
    return attempt(t, runs_);
  };
  Try last{Kind::usual, leg};
  if (anew(last)) return best_;
  const float off = angle(direction(own_.place, s_.target), direction(s_.ball, s_.aim));
  if (s_.action == 2 && off >= 60.0f && 120.0f > off) {
    last.straight = true;
    if (anew(last)) return best_;
  } else if (best_.column == 13 || best_.column == 4) {
    last.free_way = false;
    if (anew(last)) return best_;
  }
  if (runs_ && 16.0f > ahead_ && (best_.reason == 5 || best_.reason == 6 || best_.reason == 11)) {
    const Slide before = best_;
    if (!attempt(last, false) && ahead_ >= 11.0f) best_ = before;
  }
  return best_;
}

}  // namespace

SlideConstants decode_slide_constants(std::span<const uint8_t> section) {
  SlideConstants c;
  const auto number = [&](size_t at) {
    float v = 0;
    if (at + sizeof v <= section.size()) std::memcpy(&v, section.data() + at, sizeof v);
    return v;
  };
  c.change = number(0), c.turn = number(4), c.runs_from = number(8);
  return c;
}

Slide choose_slide(const SlideSituation& situation) { return Search(situation).run(); }

}  // namespace pes::match
