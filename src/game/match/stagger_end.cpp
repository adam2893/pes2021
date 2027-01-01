#include "match/stagger_end.h"

#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr float kPressed = 0.46f;

int32_t cancel_frame(const anim::MotionInfo& info, int32_t clip, int32_t number, float rate) {
  return anim::match_frames(info.cancels.at(clip, static_cast<size_t>(number)).frame, 1.0f, rate);
}
int32_t cancels(const anim::MotionInfo& info, int32_t clip) { return static_cast<int32_t>(info.cancels.of(clip).size()); }
bool ended(const Recovery& r, const anim::MotionInfo& info, float rate) { return r.frame >= anim::match_frames(info.ends.at(r.clip).blend_out, 1.0f, rate); }

}  // namespace

bool may_leave_stagger(const Recovery& r, const anim::MotionInfo& info, float rate) {
  if (ended(r, info, rate)) return true;
  if (r.play_stopped) return false;
  const int32_t count = cancels(info, r.clip);
  const auto after = [&](int32_t number, int32_t more) { return r.frame >= cancel_frame(info, r.clip, number, rate) + more; };
  const int32_t first = r.clip == 3257 && !r.by_player ? 1 : 0;
  if (!r.by_player && first < count && level(r.at, r.target) >= 3.0f) return after(first, 0);
  if (r.pushed_depth > kPressed) return false;
  const float strong = math::ramp_up(static_cast<float>(r.recovery), 40.0f, 100.0f);
  const int32_t slow = std::max(0, std::min(5, 6 - static_cast<int32_t>(strong * strong * 6.0f)));
  if (count > 1 && r.place <= 1 && !(r.clip >= 4321 && r.clip <= 4326)) {
    const bool long_one = r.clip == 3240 || r.clip == 3233;
    const bool to_ball = std::fabs(math::turn(r.facing, wrapped_sum(r.way_from_ball, 180.0f))) < 90.0f && level(r.at, r.ball_soon) < 1.5f && !r.other_owns_ball;
    for (int32_t i = long_one ? 2 : 1; i < count; ++i)
      if ((to_ball || (i == count - 1 && r.work != 17 && !long_one)) && after(i, slow)) return true;
    return false;
  }
  for (int32_t i = first; i < count; ++i)
    if (after(i, slow)) return true;
  return false;
}

bool may_leave_fall(const Recovery& r, const anim::MotionInfo& info, float rate) {
  if (ended(r, info, rate)) return true;
  const float low = kBodyHeights[1] * r.size;
  if (r.play_stopped || r.near_ground || low >= r.knees[0] || low >= r.knees[1] || r.pushed_depth > kPressed) return false;
  for (int32_t i = 1; i < cancels(info, r.clip); ++i)
    if (r.frame >= cancel_frame(info, r.clip, i, rate)) return true;
  return false;
}

bool gives_way_to(const OffFeet& now, int32_t action, const anim::MotionInfo& info, float rate) {
  const int32_t count = cancels(info, now.clip), last = anim::match_frames(info.ends.at(now.clip).blend_out, 1.0f, rate);
  if (now.falls) return now.frame >= (count == 0 ? last : cancel_frame(info, now.clip, now.gets_up ? 0 : count - 1, rate));
  int32_t from = count > 0 ? cancel_frame(info, now.clip, 0, rate) : 0;
  const bool blocks = (action >= 56 && action <= 61) || action == 69, kicks = action >= 8 && action <= 10;
  if (blocks && now.clip >= 2053 && now.clip <= 2055) {
    if (const auto jumps = info.jumps.of(now.clip); !jumps.empty()) from = anim::match_frames(jumps.front().to, 1.0f, rate);
  } else if (action == 4) {
    from = count > 1 ? cancel_frame(info, now.clip, count - 1, rate) : last;
  } else if (kicks && (now.clip == 3255 || now.clip == 3259)) {
    return true;
  }
  return from > 0 && now.frame >= from;
}

}  // namespace pes::match
