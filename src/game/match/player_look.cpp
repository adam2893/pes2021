#include "match/player_look.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/clip_times.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {
// Clips with a trunk of their own (0x140A6E4D0, 0x140A6E290, 0x140A6E2E0, 0x140A6E260 and single numbers in 0x1406F0C20).
constexpr std::array<int32_t, 25> kStillWaist{2236, 2246, 2247, 2251, 2254, 2255, 2256, 2257, 2895, 3017, 3040, 3045, 3047, 3049, 3056, 3080, 3081, 3082, 3085, 3086, 3087, 3089, 3090, 3091, 3093};
constexpr std::array<int32_t, 2> kStillWaistToo{3130, 3131};

template <size_t N>
bool one_of(int32_t clip, const std::array<int32_t, N>& clips) { return std::find(clips.begin(), clips.end(), clip) != clips.end(); }
}  // namespace

std::optional<Vec3> turns_moving(const std::optional<Vec3>& gaze, const PlayerMovement& motion) {
  if (one_of(motion.clip, kStillWaist) || one_of(motion.clip, kStillWaistToo) || static_cast<int32_t>(motion.state) == 20) return {};
  return gaze;
}

std::optional<Vec3> turns_dribbling(const std::optional<Vec3>& gaze, const PlayerMovement& motion, DribbleStep step, int32_t clip_frames, const MoveSituation& s) {
  const auto place_of = [&](int32_t player) { return s.players[static_cast<size_t>(player)].position; };
  const float rate = s.match.rate;
  switch (step) {
    case DribbleStep::received:
      if (nearest_opponent(s, motion.facing, 7.5f, 0.0f, 78.75f) <= 21) return {};
      break;
    case DribbleStep::close_step: {
      const ClipTimes times(motion, s, motion.clip);
      if (clip_frames < (times.cancels() > 0 ? times.cancel_frame(times.cancels() - 1) : times.blend_out())) return {};
      break;
    }
    case DribbleStep::catching_up:
      if (const Vec3 ball = s.ball.point(1).position; angle(direction(motion.position, ball), motion.facing) > 90.0f) return ball;
      break;
    case DribbleStep::received_moving:
      if (const int32_t other = nearest_opponent(s, motion.facing, 12.0f, 0.0f, 112.5f); other <= 21) return place_of(other);
      break;
    default:
      if (s.match.frame - s.match.touch_frame < frames_of(18.0f, rate) && s.match.touch_player != s.player) return {};
  }
  return gaze;
}

}  // namespace pes::match
