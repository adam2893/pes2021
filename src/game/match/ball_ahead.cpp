#include "match/ball_ahead.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

// Rows that this search passes over. 0x140851520
constexpr bool left_out(int32_t row) { return row >= 2602 && row <= 2641 && row != 2608 && !(row >= 2616 && row <= 2620) && row != 2622 && !(row >= 2628 && row <= 2640); }

BallComes comes_to(const PlayerMovement& motion, const BallPath& ball, const Vec3& place) {   // 0x140798900
  if (level_squared(ball.velocity, {}) < 1.9290125f) return BallComes::slow;
  const float turned = math::turn(direction(motion.position, place), direction(place, ball.point(0).position));
  return std::fabs(turned) < 50.0f ? BallComes::ahead : turned > 0.0f ? BallComes::to_side_9 : BallComes::to_side_7;
}

// 0x14071C490
Vec3 ahead_of_kick(const PlayerMovement& motion, const TrapView& view, const AheadQuestion& q) {
  struct Kick { int16_t clip; bool mirrored; };
  // By the turn to where the ball is to go, in steps of 45 degrees from the one side to the other, for a right foot; and by the ball's height.
  static constexpr std::array<std::array<Kick, 3>, 7> kKicks{{{{{2540, true}, {2554, true}, {2559, true}}}, {{{2535, true}, {2553, true}, {2558, true}}}, {{{2542, false}, {2555, false}, {2560, false}}},
    {{{2520, false}, {2549, false}, {2556, false}}}, {{{2527, false}, {2551, false}, {2557, false}}}, {{{2535, false}, {2553, false}, {2558, false}}}, {{{2540, false}, {2554, false}, {2559, false}}}}};
  constexpr std::array<float, 5> kKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};
  const MoveSituation& s = view.around;
  const float rate = s.match.rate, body = s.height / 180.0f;
  const int32_t turned = std::clamp(static_cast<int32_t>((math::turn(motion.facing, q.kick_way) * (view.left_footed ? -1.0f : 1.0f) + 157.5f) / 45.0f), 0, 6);
  const size_t high = q.height > 78.5f ? 2 : q.height > 33.775f ? 1 : 0;   // these are centimetres against metres: the original's own slip
  Kick kick = kKicks[static_cast<size_t>(view.left_footed ? 6 - turned : turned)][high];
  if (view.left_footed) kick.mirrored = !kick.mirrored;
  float runs = 0.0f;
  if (q.pace >= 1 && q.pace <= 4) runs = static_cast<float>(anim::match_frames(s.animation.info.touches.at(kick.clip).frame, 1.0f, rate)) * per_frame(kKmh[static_cast<size_t>(q.pace)], rate) * 0.9f;
  Vec3 ahead = ball_from_body(s.animation, kick.clip, kick.mirrored, 0, body);
  ahead.z += runs;
  const Vec3& place = s.ball.point(std::min(q.frame + 1, BallPath::kPoints - 1)).position;
  const Vec3 stands = place - math::turned(ahead, direction(motion.position, place));
  const float off = math::turn(motion.facing, direction({stands.x, 0.0f, stands.z}, place));
  return std::fabs(off) > 15.0f ? math::turned(ahead, math::wrapped_degrees(-((off - (off >= 0.0f ? 1.0f : -1.0f) * 15.0f) * 0.5f))) : ahead;
}

}  // namespace

// The first movement for the situation that he may use; without one the choice keeps the first row. 0x140856AA0
bool TrapRules::take_first_allowed(TrapChoice& c) const {
  const auto rows = trap_rows(c.comes, c.left, c.set, c.pace, c.pace_after, c.height)[c.list];
  c.mirrored = c.left;
  for (const int16_t row : rows) {
    c.row = row;
    if (const anim::Choice clip = clip_of(c); !left_out(row) && clip.clip >= 0 && allowed(c, clip)) return true;
  }
  c.row = rows.empty() ? TrapChoice::kNoRow : rows.front();
  return false;
}

// 0x140797EE0
float TrapRules::metres_ahead(const AheadQuestion& q) const {
  constexpr int32_t kLeast = 0, kGoesOn = 1, kRunsOn = 2;       // TrapChoice::pace_after
  const int32_t comes_with = q.pace >= 2 && q.pace <= 4 ? q.pace : 0;
  TrapOrder order{.aim = q.way, .pace_after = q.pace_after};
  TrapChoice c = fill(order, comes_with, std::min(q.frame, 248), comes_to(p, s.ball, ball_at(q.frame)), comes_with == 3);
  c.height = std::min(height_class(q.height), 5);
  // 0x140849450: only for some of the situations there are movements; the nearest of those.
  if (c.comes == BallComes::ahead) {
    if (c.pace == 2) c.pace = 0;
    else if (c.pace == 4 && c.pace_after == kLeast) c.pace_after = kGoesOn;
  } else if (is_aside(c.comes)) {
    if (c.pace == 2 || (c.pace == 4 && c.pace_after == kGoesOn)) c.pace = 3;
    c.comes = BallComes::to_side_9;
  } else if (c.comes == BallComes::slow && (c.pace == 2 || c.pace == 3)) {
    c.pace = 3;
    if (c.pace_after == kLeast) c.pace_after = kGoesOn;
  }
  if (c.height != 1 && ((c.pace == 0 && c.pace_after == kRunsOn) || ((c.pace == 3 || c.pace == 4) && c.pace_after == kLeast))) c.pace_after = kGoesOn;
  c.left = false, c.set = 1;
  if (!take_first_allowed(c)) {
    bool found = false;
    if (c.pace == 3 && c.pace_after == kRunsOn) c.pace_after = kGoesOn, c.comes = BallComes::ahead, found = take_first_allowed(c);
    if (!found) c.wanted_turn = 0, c.column = 9;
    if (!take_first_allowed(c)) {
      c.comes = BallComes::ahead;
      if (c.pace == 4 && c.pace_after == kRunsOn && c.height > 1) c.pace = 3, c.pace_after = kGoesOn;
      take_first_allowed(c);
    }
  }
  const int32_t clip = clip_of(c).clip;
  if (clip < 0) return 0.5f;
  const float metres = clip == 602 ? 1.75f : ball_from_start(animation, clip, false, 0, body()).z;
  if (c.pace != 3) return metres;
  return comes_with == 4 ? metres + 10.0f * per_frame(12.0f, rate()) : comes_with == 2 ? metres + 20.0f * (-5000.0f / (rate() * 3600.0f)) : metres;
}

std::optional<Vec3> ball_ahead(const PlayerMovement& motion, const TrapView& view, int32_t action, const AheadQuestion& question) {
  if (action >= 8 && action <= 10) return ahead_of_kick(motion, view, question);
  if (action != 7) return {};
  const float metres = TrapRules(motion, view).metres_ahead(question);
  return metres != 0.0f ? std::optional(Vec3{0.0f, 0.0f, metres}) : std::nullopt;
}

}  // namespace pes::match
