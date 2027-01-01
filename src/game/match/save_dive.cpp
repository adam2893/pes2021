#include "match/save_dive.h"

#include <cmath>

#include "match/pitch_math.h"

namespace pes::match {
namespace {

float sign(float a) { return a >= 0.0f ? 1.0f : -1.0f; }

// He looks at one point of the flight after another, with nothing asked of him yet.
class Flight {
 public:
  Flight(const SaveSituation& s, const SaveJudgeView& v) : s_(s), v_(v) { static_cast<SaveOrder&>(s_) = {}; }
  const Vec3& ball(int32_t n) const { return s_.ball.point(n).position; }
  SaveTrial ask(SaveKind kind, int32_t n) {
    s_.kind = kind, s_.meets = ball(n), s_.until = n - 1, s_.seen = seen_ball(v_.sight, ball(n));
    return try_save(s_, v_.trial);
  }

 private:
  SaveSituation s_;
  const SaveJudgeView& v_;
};

int32_t first_frame(const SaveSituation& s) { return static_cast<int32_t>(s.rate / 6.0f - 1.0f); }

}  // namespace

Vec3 dive_point(const MatchBoard& b, const BoardPlayer& he, float way, bool all_the_way) {
  const GoalFrame& goal = b.pitch.goal;
  const bool at_right = way >= 180.0f ? he.place.x >= 0.0f : !(he.place.x > 0.0f);
  Vec3 to{(goal.line - 1.0f) * sign(he.place.x), goal.height * 0.5f, goal.half_width - (at_right ? 0.7f : 1.0f)};
  if (way >= 90.0f && way < 270.0f) to.z = -to.z;
  // The original compares the square with metres.
  if (const float most = static_cast<float>(he.height_cm) * 0.01f / 1.8f * 1.9749999f; !all_the_way && level_squared(he.place, to) > most) {
    const float there = direction(he.place, to);
    to.x = he.place.x, to.z = he.place.z;
    go(to, there, most);
  }
  return to;
}

std::optional<int32_t> meets_on_dive(const SaveSituation& s, const SaveJudgeView& v, float way, bool surely) {
  constexpr float kFast = 70.0f, kAtHim = 0.73f;   // km/h; metres
  constexpr int32_t kOverIt = 1620;                // a movement; from 1617 on he stays between the ball and the middle
  const MatchBoard& b = v.board;
  const BoardPlayer& he = b.players.at(static_cast<size_t>(v.player));
  const GoalFrame& goal = b.pitch.goal;
  Flight flight(s, v);
  if (surely && ball_kmh(s, 0) > kFast) return {};
  const int32_t last = surely ? 24 * static_cast<int32_t>(s.rate) / 48 : BallPath::kPoints;
  const float far = surely ? 2.0f : 4.0f, size = static_cast<float>(he.height_cm) * 0.01f / 1.8f, middle = goal.height * 0.5f, line = sign(flight.ball(0).x) * goal.line;
  const Vec3 side = dive_point(b, he, way, false);
  const float side_way = math::direction_degrees({side.z, 0.0f, side.y - middle});
  const bool reaches_post = (size * 0.9f - size * 0.45f) * 85.0f / 100.0f + size * 0.45f >= goal.half_width - 0.7f - std::fabs(he.place.z);
  int32_t clip = anim::kNoClip;
  for (int32_t n = first_frame(s); n < last; ++n) {
    const Vec3& there = flight.ball(n);
    if (surely && std::fabs(there.x) > goal.line - 0.8f) return {};
    bool saves = false;
    if (reaches_post) {
      const SaveTrial trial = flight.ask(surely ? SaveKind::catches : SaveKind::deflects, n);
      if (trial.clip != anim::kNoClip) clip = trial.clip;
      const bool has = trial.can || (!surely && trial.why_not == 0 && trial.spare > 0);
      saves = has && trial.wanted.reach <= 0 && (clip < 1617 || clip > kOverIt || sign(there.z - he.place.z) * sign(he.place.z) >= 0.0f);
    }
    const float ball_way = math::direction_degrees({there.z - he.place.z, 0.0f, there.y - middle});
    if (!(std::fabs(there.x - line) <= 1.2f) || !(std::fabs(math::turn(side_way, ball_way)) < 90.0f || saves) || (reaches_post && clip == kOverIt)) continue;
    const float aside = he.place.z - there.z, below = he.place.y - there.y;
    if (far * far > below * below + aside * aside && (std::fabs(aside) > kAtHim || reaches_post)) return n;
  }
  return {};
}

DiveParry parries_on_dive(const SaveSituation& s, const SaveJudgeView& v) {
  Flight flight(s, v);
  std::optional<int32_t> late;
  int32_t spare = -1;
  for (int32_t n = first_frame(s), last = static_cast<int32_t>(s.rate * 1.1f); n < last; ++n) {
    const SaveTrial trial = flight.ask(SaveKind::deflects, n);
    if (trial.can) {
      if (trial.spare >= 0) return {n, spare};
    } else if (trial.why_not == 0) {
      if (!late && trial.spare == -1) late = n;
      else if (trial.spare > 0) spare = trial.spare;
    }
  }
  return {late, spare};
}

}  // namespace pes::match
