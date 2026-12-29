#include "match/gait.h"

#include "anim/animation_data.h"
#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kTraps = 7;
}  // namespace

// Table 0x14344E1F0.
int32_t gait_of(const PlayerMovement& motion, float kmh) {
  static constexpr std::array<uint8_t, 24> kGaits{1, 1, 1, 3, 4, 4, 5, 2, 5, 3, 3, 2, 3, 3, 3, 3, 4, 1, 3, 4, 1, 1, 4, 1};
  if (motion.state == MoveState::entering) return kmh <= 5.0f ? 1 : 3;
  if (motion.state == MoveState::standing && motion.memory.limit > motion.memory.time) return 4;
  return kGaits.at(static_cast<size_t>(motion.state));
}

int32_t gait_of(const TableDribbleMemory& table) {
  if (table.step == TableStep::following) return table.follows_ball ? 3 : 4;
  static constexpr std::array<uint8_t, 8> kGaits{1, 2, 5, 0, 0, 0, 2, 5};
  if (table.pace >= 0 && table.pace < 8 && kGaits[static_cast<size_t>(table.pace)] != 0) return kGaits[static_cast<size_t>(table.pace)];
  return table.to != 0 ? 4 : 3;
}

int32_t gait_of(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate) {
  const PlayerMovement& motion = state.motion[player];
  const PlayerBody& body = state.bodies[player];
  const PlayerAction& action = state.actions[player];
  const float kmh = kmh_from(level(mean_step(body, 1), {}), rate);
  if (action.by_table) return gait_of(action.table);
  switch (action.kind) {
    case 2: case 3: case 6: return gait_of(motion, kmh);
    case kDribbles: {
      const auto touches = animation.info.touches.of(motion.clip);
      const auto next = static_cast<size_t>(action.touch);
      const int32_t touch = next < touches.size() ? anim::match_frames(touches[next].frame, 1.0f, rate) : 0;
      return dribble_class(action.dribble.step, motion, animation, frames_played(body, motion.clip, {animation, 1.0f, rate}), touch, kmh, rate);
    }
    case kTraps: return action.trap.pace_after == 0 ? kGaitSlows : 3;
    default: return 0;
  }
}

}  // namespace pes::match
