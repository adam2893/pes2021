#include "match/wait_to_react.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

using Phase = WaitMemory::Phase;
constexpr int32_t kRuns = 2, kWatches = 3, kHeldUp = 20, kSprint = 4;        // kinds of action (the third name is a guess); a pace
constexpr int32_t kCovers = 50, kPresses = 52, kSandwiches = 53, kMarks = 54, kToBall = 58, kCoversGoal = 60, kCutsPass = 61;   // tasks
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }

constexpr bool on_foot(int32_t action) { return action == 0 || action == kRuns || action == kWatches; }   // 0x140A6E1E0
constexpr bool falls(int32_t action) { return action == 16 || action == 17; }                              // 0x140A6E090
constexpr bool is_pass(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
constexpr bool meets_something(int32_t touch) { return touch >= 9 && touch <= 14; }                        // 0x140A6CE10
constexpr bool goes_at_ball(int32_t task) { return task == kCovers || task == kPresses || task == kSandwiches || task == kToBall; }
float off(float from, float to) { return std::fabs(math::turn(from, to)); }

Vec3 ahead(const Vec3& place, float way, float metres) {
  Vec3 v = place;
  go(v, math::wrapped_degrees(way), metres);
  return v;
}

struct Waits {
  const WaitSight& s;
  WaitMemory& m;
  const BoardPlayer& he = s.board.players[i(s.player)];
  const Vec3 ball = s.board.ball.point(0).position;
  const bool for_him = is_pass(s.touches[0].kind) && std::abs(s.board.frame - s.touches[0].frame) > 1 && s.receiver == s.player;

  void begin() {
    m.began = he.place;
    m.look = ahead(he.place, he.facing, 5.0f);
    m.action = he.action, m.way = he.ball_way;
    const int32_t pace = s.way.pace_now();
    if (s.way.corners != 0) m.way = direction(he.place, next_point(s.way));
    if (falls(he.action) || (s.plays_now && he.action == kHeldUp)) {
      m.pace = 0;
    } else {
      m.pace = pace > 3 && !for_him ? 3 : pace;
      m.look = ahead(he.place, direction(he.place, he.looks_at), 5.0f);
    }
    m.slows_in = static_cast<int32_t>(s.board.rate * 0.5f);
    if (goes_at_ball(s.task)) m.way = direction(he.place, he.aim);
    if (he.gait == 1) m.look = ahead(he.place, he.facing, 5.0f);
    m.phase = he.gait == 1 || he.gait == 5 ? Phase::stands : Phase::goes_on;
  }

  // Nobody else of his side has played the ball since somebody of it did, a moment ago.
  bool own_side_played() const {
    const int32_t side = side_of(s.player), within = static_cast<int32_t>(s.board.rate + 0.5f);
    for (size_t n = 1; n < s.touches.size(); ++n) {
      const BallHistory::Touch& touch = s.touches[n];
      if (!is_player(touch.player) || side_of(touch.player) != side || std::abs(s.board.frame - touch.frame) > within) return false;
      if (!meets_something(touch.kind)) return true;
    }
    return false;                            // shortcut: the original looks two touches further back; no such row of touches within a second is known
  }

  // Where he goes on to. 0x1409CC210, from his second phase on
  Vec3 goes_on(bool first) {
    const float metres = level(he.place, he.aim);
    Vec3 to = ahead(he.place, m.way, metres);
    if (s.way.pace_now() == kSprint) {
      switch (s.task == 0 && s.next_task == kCovers ? kCovers : s.task) {
        case kCovers: to = ahead(he.place, m.way, 5.0f), m.pace = kSprint; break;
        case kPresses:
        case kSandwiches:
        case kToBall:
        case kCoversGoal:
          to = he.aim;
          if (level(he.place, to) > 1.5f) m.pace = kSprint;
          break;
        case kMarks:
        case kCutsPass:
          to = ahead(he.place, m.way, 5.0f);
          if (off(m.way, direction(he.place, s.covers)) < 90.0f) m.pace = kSprint;
          break;
        default: break;
      }
    }
    if (!first) to = he.aim;
    if (metres < 0.5f && m.pace > 2) m.pace = 0;
    if (own_side_played())
      if (const float squared = level_squared(he.place, ball); squared != 0.0f && squared < 25.0f && off(direction(he.place, ball), direction(he.place, to)) < 60.0f) m.pace = 0;
    if (const std::optional<Vec3> foot = beside(he.place, to, ball); !foot) {
      if (level_squared(he.place, m.began) >= 7.8399997f && angle(he.facing, s.board.kept.to_ball(s.player)) > 75.0f) m.phase = Phase::looks_round;
    } else if (!watches(he.action) && level_squared(he.place, *foot) < 3.2399998f) {
      m.phase = Phase::looks_round;
    }
    if (m.pace == kSprint) m.action = kRuns;
    return to;
  }

  Vec3 place() {
    const bool first = m.phase == Phase::fresh;
    if (first) begin();
    if (!on_foot(he.action)) m.way = m.stepped;
    Vec3 to = he.place;
    if (m.pace != 0) {
      if (m.phase == Phase::goes_on) to = goes_on(first);
      else if (m.phase == Phase::looks_round && he.action != kHeldUp) to = ahead(he.place, m.way, 5.0f);
    }
    if (for_him && static_cast<int32_t>(s.board.rate * 0.2f + 0.5f) < s.task_frames) {
      m.look = s.board.ball.point(static_cast<int32_t>(s.board.rate * 0.1f + 0.5f)).position;
      if (off(direction(he.place, he.meets_ball), direction(he.place, to)) > 60.0f) m.pace = 0;
    }
    return to;
  }
};

}  // namespace

WaitOrder wait_to_react(const WaitSight& s, WaitMemory& m) {
  Waits waits{s, m};
  const BoardPlayer& he = waits.he;
  if (m.slows_in != 0 && --m.slows_in == 0 && m.pace >= 3) --m.pace;
  const bool lost_it = s.since == 0 && !is_player(s.board.owner) && s.had_it == s.player;
  if (m.frames == 0 || lost_it) {
    m.stepped = math::wrapped_degrees(math::direction_degrees(he.expected));
    m.keeps_eyes = s.keeps_eyes, m.facing = he.facing;
  }

  WaitOrder out{.target = waits.place()};
  out.pace = m.pace, out.action = m.action;
  if (m.keeps_eyes) out.action = m.action == kRuns || m.action == kWatches ? m.action : kWatches;
  else if (m.phase != WaitMemory::Phase::looks_round && on_foot(he.action)) out.action = he.action;
  if (out.pace == kSprint) out.action = kRuns;
  out.looks_at = m.look;
  ++m.frames;
  return out;
}

}  // namespace pes::match
