#include "match/player_frame_penalty.h"

#include "match/body_parts.h"
#include "match/clip_times.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2;                          // PlayerAction::kind
constexpr int32_t kStays = 1, kOtherStay = 123;        // MoveOrder::kind; of the second only that it counts like the first
constexpr float kFar = 5.0f;                           // metres
// The steps of the action, in KickMemory::step.
constexpr KickStep kRunsUp = static_cast<KickStep>(1), kStrikes = static_cast<KickStep>(2);

}  // namespace

PenaltyFrame::PenaltyFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting, KickFrame& kick)
    : traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)), motion_(state.motion[static_cast<size_t>(around.player)]),
      body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]), kick_(kick) {}

void PenaltyFrame::takes_order(const KickOrder& order) { action_.kick = {.command = order.command, .aim_kind = order.aim_kind}; }

void PenaltyFrame::begins_movement(int32_t clip, bool mirrored, float fade) {
  motion_.clip = clip, motion_.mirrored = mirrored, motion_.play_speed = 1.0f, action_.touch = 0;
  asked_.clip = ClipStart{.clip = clip, .mirrored = mirrored, .fade = fade};
  action_.kick.step_before = action_.kick.step;
}

PlayerFrame PenaltyFrame::play(int32_t work, std::optional<int32_t>& next) {
  bool meets = false;
  if (action_.kind == kWaitsAtPenalty) wait(next);
  else if (action_.kick.step == KickStep::entering) begins_movement(penalty_clip(setting_.animation, taker_of(traits_), true), motion_.mirrored != 0, 0.2f), action_.kick.step = kRunsUp;
  else if (action_.kick.step == kRunsUp) meets = run_up(next);
  else meets = follow_through(work, next);
  if (next) action_.speed_class = 0, asked_.ends_action();
  move_body(body_, motion_, asked_, false, performer_);
  return {.touches = meets && kick_.takes_penalty()};
}

void PenaltyFrame::wait(std::optional<int32_t>& next) {
  if (action_.kick.step != KickStep::entering) {
    if (s_.match.phase == 1) next = kMoves;
    return;
  }
  const PenaltyTaker taker = taker_of(traits_);
  begins_movement(penalty_clip(setting_.animation, taker, false), taker.left_footed, 0.0f), action_.kick.step = kRunsUp;
}

bool PenaltyFrame::meets_now(int32_t touch) const { return comes_past(touch, seconds_played(body_, motion_.clip, performer_), motion_.play_speed, s_.match.rate); }

bool PenaltyFrame::run_up(std::optional<int32_t>& next) {
  const ClipTimes now(motion_, s_, motion_.clip);
  if (now.played() < (now.cancels() != 0 ? now.cancel_frame(0) : 0) - now.frames(5.0f)) return false;
  if (strike()) return false;
  const int32_t touch = now.touch_frame(now.touches() - 1);
  if (now.played() > touch) next = kMoves;
  return meets_now(touch);
}

bool PenaltyFrame::strike() {
  const ReachStart from{motion_.position, motion_.facing, mean_step(body_, 1), traits_.size(), s_.match.rate};
  const bool mirrored = motion_.mirrored != 0;
  const PenaltyStrike to = penalty_strike(setting_.animation, action_.kick.command, traits_.penalty_style, s_.ball.point(0).position, from, mirrored);
  if (!to.reaches) return false;
  begins_movement(to.clip, mirrored, 0.2f), action_.kick.step = kStrikes;
  motion_.way = from.facing;
  asked_.glide = BodyOrder::Glide{.to = to.place, .frames = to.touch + 1, .first = from.step, .last = to.last_step};
  asked_.spin = {.to = to.facing, .frames = to.touch + 1};
  action_.parts.take_with(part_bit(limb_at_ball(setting_.animation.info, motion_, 0)));
  action_.kick.direction = to.way;
  return true;
}

bool PenaltyFrame::follow_through(int32_t work, std::optional<int32_t>& next) {
  const ClipTimes now(motion_, s_, motion_.clip);
  const int32_t touch = now.touch_frame(now.touches() - 1), played = now.played();
  const bool stays = work == kStays || work == kOtherStay;
  const auto left_behind = [&] { return played > touch + now.frames(30.0f) && level(motion_.position, now.ball_in(now.frames(10.0f))) < kFar; };
  if (played >= now.blend_out()) next = kMoves;
  else if (now.cancels() != 0 && played > now.cancel_frame(now.cancels() - 1) && !s_.match.staged && (!stays || left_behind())) next = kMoves;
  return meets_now(touch);
}

}  // namespace pes::match
