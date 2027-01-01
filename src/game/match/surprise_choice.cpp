#include "match/surprise_choice.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/match_random.h"
#include "match/match_state.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::turn;

constexpr int32_t kTraps = 7, kTackles = 13, kSkill = 18;
constexpr int32_t kTrapsOverHim = 1, kTrickOverHim = 26;                 // the kind of trap and the skill move that play the ball over an opponent
constexpr int32_t kStopped = 2324, kTurnsSlow = 2314, kTurnsFast = 2315, kStumbles = 2316, kStumblesOn = 2317, kStumblesFast = 2318;   // rows of the clip table: he has lost the ball
constexpr int32_t kLobbed = 2320, kPlantsFoot = 2321, kPlantsFootRunning = 2322;
constexpr float kFast = 22.0f, kSlow = 13.5f, kRuns = 11.0f;             // km/h
constexpr float kNearBall = 2.25f, kNearHim = 25.0f, kApart = 1.6899998f;   // square metres
constexpr float kFlat = 0.4f;                                            // metres

class Rules {
 public:
  explicit Rules(const SurpriseSituation& s)
      : s_(s), b_(s.board), own_(b_.players[static_cast<size_t>(s.player)]), place_(s.from.position), facing_(s.from.facing), rate_(b_.rate) {}

  bool lost_ball() const;
  std::optional<Surprise> choose(int32_t other, MatchRandom& random) const;
  bool runs_under_it(int32_t other) const;
  int32_t nearest() const { return s_.opponents.front().player; }
  int32_t with_ball_near() const;

 private:
  struct Found { int32_t row; Surprise::Kind kind; float side; };
  Found after_loss(const BoardPlayer& him, const Vec3& aim, int32_t other, MatchRandom& random) const;
  std::optional<Found> beaten(const BoardPlayer& him, const SurpriseSituation::Other& his) const;
  bool tackled_from_front(const BoardPlayer& him, const Vec3& aim) const;
  bool sends_ball_elsewhere(const BoardPlayer& him) const;

  int32_t frames(float of_60) const { return frames_of(of_60, rate_); }
  const Vec3& ball(int32_t ahead) const { return b_.ball.point(ahead).position; }
  Vec3 later(int32_t frames) const { return plus(place_, static_cast<float>(frames), s_.from.step); }
  float to(const Vec3& place) const { return turn(facing_, direction(place_, place)); }
  Vec3 seen(const Vec3& place) const { return math::turned(place - place_, against(facing_)); }
  float ahead_kmh(const Vec3& step) const { return kmh_from(math::turned(step, against(facing_)).z, rate_); }
  float own_way() const { return direction_degrees(s_.from.step); }
  float ball_squared(int32_t player) const { return b_.kept.squared[static_cast<size_t>(player)]; }

  const SurpriseSituation& s_;
  const MatchBoard& b_;
  const BoardPlayer& own_;
  const Vec3 place_;
  const float facing_, rate_;
};

// 0x140784DF0
bool Rules::lost_ball() const {
  const auto rate = static_cast<int32_t>(rate_);
  const auto& [touches, runs, side] = s_.history;
  int32_t since = 0;
  size_t his = 0;
  for (;; ++his) {
    since += runs[his].frames;
    if (runs[his].owner == s_.player) break;
    if (since > rate / 5 || his + 1 >= runs.size()) return false;
  }
  if (runs[his].frames < rate / 10) {   // he had it only for a moment: then a mate must have had it before, or nobody for some time
    int32_t before = 0;
    for (size_t i = 0; i < 3; ++i) {
      const bool known = his + 1 + i < runs.size();   // shortcut: the original remembers more than five; what is older counts as nobody's, for no time
      if (known && is_player(runs[his + 1 + i].owner)) {
        if (side_of(runs[his + 1 + i].owner) != side_of(s_.player)) return false;
        break;
      }
      before += known ? runs[his + 1 + i].frames : 0;
      if (before > rate / 10) break;
    }
  }
  bool own_touch = false, knocked = false;
  for (const BallHistory::Touch& touch : touches) {
    if (b_.frame - touch.frame > since + rate / 2) return false;
    if (touch.player == s_.player) {
      if (touch.kind >= 1 && touch.kind <= 5) return false;
      if (touch.kind == 6 || touch.kind == 7) {
        own_touch = true;
        break;
      }
    } else if (!knocked && is_player(touch.player) && side_of(touch.player) != side_of(s_.player)) {
      knocked = touch.kind == 12 || touch.changed;
    }
  }
  if (!own_touch || !knocked) return false;
  const int32_t rival = b_.kept.nearest(side_of(s_.player) == 0);
  if (ball_squared(rival) == KeptDistances::kNowhere) return true;
  if (ball_squared(s_.player) * 4.0f > ball_squared(rival)) return true;
  if (std::fabs(turn(facing_, b_.kept.to_ball(s_.player))) > 75.0f) return true;
  if (angle(direction(plus(place_, rate_ * 0.15f, s_.from.step), ball(frames(8) + 1)), facing_) > 75.0f) return true;
  return b_.players[static_cast<size_t>(rival)].action == kTackles;
}

// He traps the ball, and it goes, or he turns, across the way he runs.
bool Rules::sends_ball_elsewhere(const BoardPlayer& him) const {
  if (him.action != kTraps || him.touch == 0 || !(static_cast<float>(him.played) > static_cast<float>(him.touch) * 0.5f)) return false;
  const float way = direction_degrees(him.expected);
  if (angle(him.ball_way, way) > 90.0f) return true;
  return him.played > him.touch && angle(s_.ball_way, way) > 67.5f && angle(him.facing, way) > 67.5f;
}

// He stands before him, and his tackle goes to the ball in the middle or on the other side.
bool Rules::tackled_from_front(const BoardPlayer& him, const Vec3& aim) const {
  if (him.action != kTackles) return false;
  const Vec3 place = seen(him.place), there = seen(aim);
  return place.z > 0.0f && place.z < 2.0f && there.z > 0.0f && there.z < 1.5f && (std::fabs(there.x) < 0.5f || place.x * there.x < 0.0f);
}

Rules::Found Rules::after_loss(const BoardPlayer& him, const Vec3& aim, int32_t other, MatchRandom& random) const {
  const float kmh = ahead_kmh(s_.from.step);
  const float most = own_.gait == 1 ? kFast : own_.gait == 2 || own_.gait == 3 ? 0.0f : own_.gait == 5 ? kSlow : kRuns;
  if (kmh <= most && ahead_kmh(s_.recent_step) <= most)
    return {kStopped, Surprise::lost, ball_squared(s_.player) < kNearBall ? turn(facing_, direction(him.place, place_)) : turn(facing_, own_way())};
  const int32_t soon = frames(10);
  int32_t his = frames(6);
  if (angle(facing_, direction(place_, him.place)) < 45.0f) his = sends_ball_elsewhere(him) ? frames(2) : frames(10);
  const float side = to(plus(him.place, static_cast<float>(his), him.expected));
  const bool turns = !tackled_from_front(him, aim) && std::fabs(side) >= 22.5f && level_squared(b_.players[static_cast<size_t>(s_.player)].place, b_.players[static_cast<size_t>(other)].place) >= kApart;
  if (turns) return {kmh <= kFast ? kTurnsSlow : kTurnsFast, Surprise::lost, turn(facing_, direction(later(soon), ball(soon + 1)))};
  if (kmh > kFast) return {kStumblesFast, Surprise::lost, -side};
  return {random.chance(30) ? kStumbles : kStumblesOn, Surprise::lost, -side};
}

std::optional<Rules::Found> Rules::beaten(const BoardPlayer& him, const SurpriseSituation::Other& his) const {
  const float side = turn(facing_, direction(later(20), ball(frames(20) + 1)));
  if ((him.action == kTraps && his.trap == kTrapsOverHim) || (him.action == kSkill && his.trick == kTrickOverHim)) return Found{kLobbed, Surprise::lobbed, side};
  // The ball goes through between his feet, low, and lately played.
  const Vec3 from = plus(ball(0), -3.0f, b_.ball.step(0, rate_)), until = ball(frames(3) + 1);
  const bool between_feet = cross(s_.left_foot, s_.right_foot, from, until) && from.y <= kFlat && until.y <= kFlat && std::fabs(seen(until).x) <= kFlat;
  if (!between_feet || b_.frame - s_.history.touches[0].frame > frames(20)) return {};
  const float across_feet = angle(direction(s_.left_foot, s_.right_foot), s_.ball_way);
  if (!(across_feet >= 22.5f && across_feet <= 157.5f)) return {};
  if (!one_of(him.action, {4, 5, kTraps, kSkill}) || angle(facing_, direction(place_, ball(frames(4) + 1))) <= 67.5f) return {};
  const float off = angle(facing_, direction(from, until)), kmh = ahead_kmh(s_.from.step);
  if (kmh > 8.0f && angle(facing_, own_way()) < 45.0f && off > 45.0f && off < 135.0f) return Found{kPlantsFootRunning, Surprise::nutmegged, side};
  if (kmh < kSlow && off > 112.5f) return Found{kPlantsFoot, Surprise::nutmegged, side};
  return {};
}

std::optional<Surprise> Rules::choose(int32_t other, MatchRandom& random) const {
  if (!is_player(other)) return {};
  const BoardPlayer& him = b_.players[static_cast<size_t>(other)];
  const SurpriseSituation::Other& his = s_.others[static_cast<size_t>(other)];
  const std::optional<Found> found = lost_ball() ? after_loss(him, his.aim, other, random) : beaten(him, his);
  if (!found) return {};
  const int32_t column = closest_column(s_.animation.choices, found->row, found->side);
  const anim::Choice choice = s_.animation.choices.at(found->row, column);
  if (choice.clip < 0) return {};
  return Surprise{found->kind, found->row, column, choice.clip, choice.mirrored};
}

// Of the five nearest opponents within five metres the first who traps the ball, runs with it or does a skill move.
int32_t Rules::with_ball_near() const {
  for (size_t i = 0; i < 5 && s_.opponents[i].distance_squared <= kNearHim; ++i) {
    const int32_t player = s_.opponents[i].player;
    if (!is_player(player)) continue;
    if (const int32_t does = b_.players[static_cast<size_t>(player)].action; does == kTraps || does == kSkill || runs_with_ball(does)) return player;
  }
  return kNoPlayer;
}

// He runs at the other one; by the time he can react the ball is behind him, and it flies above his head.
bool Rules::runs_under_it(int32_t other) const {
  const int32_t blind = std::max(frames(16), s_.reaction);
  const float way = own_way();
  return s_.kmh > kRuns && angle(facing_, way) < 45.0f && angle(way, direction(place_, b_.players[static_cast<size_t>(other)].place)) < 45.0f &&
         angle(facing_, direction(later(blind), ball(blind + 1))) > 90.0f && ball(frames(16) + 1).y > s_.from.body * 1.6f;
}

}  // namespace

bool just_lost_ball(const SurpriseSituation& s) { return Rules(s).lost_ball(); }

std::optional<Surprise> choose_surprise(const SurpriseSituation& s, int32_t other, MatchRandom& random) { return Rules(s).choose(other, random); }

bool is_surprised(const SurpriseSituation& s, int32_t owner, MatchRandom& random) {
  const Rules r(s);
  const int32_t other = is_player(owner) ? owner : r.lost_ball() ? r.nearest() : r.with_ball_near();
  if (!is_player(other) || other == s.player) return false;
  if (level_squared(s.from.position, s.board.players[static_cast<size_t>(other)].place) > kNearHim) return false;
  const std::optional<Surprise> found = r.choose(other, random);
  if (!found) return false;
  switch (found->kind) {
    case Surprise::lost: return s.board.kept.squared[static_cast<size_t>(s.player)] <= kNearBall;
    case Surprise::lobbed: return r.runs_under_it(other);
    case Surprise::nutmegged: return true;
  }
  return false;
}

}  // namespace pes::match
