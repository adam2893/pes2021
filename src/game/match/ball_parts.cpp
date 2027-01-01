#include "match/ball_parts.h"

#include "match/kick_motion.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"
#include "match/save_order.h"

namespace pes::match {
namespace {

constexpr int32_t kDribbles = 4, kDribblesSteadily = 5, kTraps = 7, kTackles = 13, kBlocks = 14, kSkill = 18, kKeeps = 20, kCatches = 56, kDuel = 72;
constexpr int32_t kHitBody = 13;            // MoveMatch::touch_kind
constexpr int32_t kPelvis = 0, kBelly = 7, kChest = 8, kNeck = 10, kUpperArm = 11, kOtherUpperArm = 15;   // Contact::part
constexpr int32_t kOnePlaysNoBall = 2685;   // a clip of a kick
constexpr int32_t kHeel = 8, kKeepsTrunk = 7;   // KickType::technique; the second one: meaning not established

bool slides(int32_t action) { return action == 11 || action == 12; }
bool dribbles(int32_t action) { return action == kDribbles || action == kDribblesSteadily; }
bool kicks(int32_t action) { return action >= 8 && action <= 10; }

}  // namespace

int32_t touching_part(const anim::MotionInfo& info, const PlayedClip& now) {
  const uint8_t part = info.touches.at(now.clip, static_cast<size_t>(now.touch)).part;
  return now.mirrored ? anim::mirrored_part(part) : part;
}

void let_go_after_touch(BallParts& parts, int32_t action, int32_t duel_step, int32_t technique) {
  constexpr uint32_t kLegs = BallParts::kLegs, kArms = BallParts::kArms, kAbove = BallParts::kTrunk | kArms;
  if (dribbles(action) || (saves(action) && action != kCatches)) parts.let_through(kLegs | kArms);
  else if (action == kCatches || action == 27 || action == 28 || action == 68 || action == 69) parts.let_through(kAbove);
  else if (action == kTraps || slides(action) || action == kSkill || action == 65 || action == 66) parts.let_through(kLegs | kAbove);
  else if (kicks(action)) parts.let_through(kLegs | (technique <= 1 ? kAbove : 0));
  else if (action == kTackles || in(action, 31, 33) || in(action, 36, 39) || in(action, 41, 43) || action == 25 || action == 50 || action == 51 || action == 54 || action == 63 || action == 64) parts.let_through(kLegs);
  else if (action != kDuel) parts = {};
  else if (duel_step == 14 || duel_step == 15) parts.let_through(kLegs | kArms);
}

void forget_after_touch(BallParts& parts, int32_t player, int32_t action, const MoveMatch& match) {
  const int32_t since = match.frame - match.touch_frame;
  if (since < 0) return;   // a touch of this very frame: the ball takes it in the next one
  const bool of_another = match.touch_player != player;
  if ((match.touch_kind == kHitBody && since < frames_of(2, match.rate)) || (since < frames_of(12, match.rate) && of_another)) parts.takes = 0;
  const float soon = match.rate * 0.06f;
  if (of_another && action != kKeeps && !saves(action) && static_cast<float>(since) < soon + 1.0f && !(slides(match.touch_kind) && static_cast<float>(since) < soon)) parts.through = 0;
}

void switch_at_touches(BallParts& parts, const PartsOfAction& doing, const PlayedClip& now, const TrapRelease& release, const anim::MotionInfo& info) {
  const bool in_challenge = doing.action == kTackles || slides(doing.action);
  if (in_challenge || doing.action == kBlocks) parts.let_through(BallParts::kArms);
  if (dribbles(doing.action) && now.clip >= 0) parts.let_through(BallParts::kLegs | BallParts::kArms);
  const auto touches = info.touches.of(now.clip);
  if (touches.empty()) return;
  const auto comes_by = [&](size_t touch, int32_t later) { return comes_past(anim::match_frames(touches[touch].frame, 1.0f, now.rate) + later, now.seconds, now.speed, now.rate); };
  const auto next = static_cast<size_t>(now.touch);
  const int32_t part = touching_part(info, now);

  if (in_challenge) {
    if (doing.on_the_way && comes_by(0, -2)) parts.take_with(part_bit(part));
    if (!doing.on_the_way && comes_by(0, 2)) parts.takes &= ~part_bit(part);
  } else if (kicks(doing.action)) {
    if ((comes_by(0, 3) || (touches.size() > 1 && comes_by(1, 3))) && parts.takes_with(part)) parts = {}, parts.let_through(BallParts::kArms);
    const int32_t ahead = touches.size() > 1 || doing.technique == kHeel ? 0 : frames_of(2, now.rate);
    const bool header = doing.technique <= 1;
    if (now.clip != kOnePlaysNoBall && !(header && doing.misses) && !doing.too_late && comes_by(0, -ahead)) {
      if (header && doing.pushed_off) parts = {};
      else parts.take_with(part_bit(part));
      if (!(header && doing.pushed_off) && (part == kUpperArm || part == kOtherUpperArm)) parts.take_with(part_bit(kChest) | part_bit(kNeck));
    }
    if (touches.size() > 1 && comes_by(1, -ahead)) parts.take_with(part_bit(part));
  } else if (doing.action == kTraps) {
    if (comes_by(touches.size() - 1, frames_of(static_cast<float>(release.after_touch + 1), now.rate))) {
      parts = {};
      if (next < touches.size()) return;   // the last touch has not come about
      const auto lets = [&](bool passes, int32_t of_leg) { if (passes) parts.let_through(part_bit(of_leg) | part_bit(of_leg + 3)); };
      lets(release.feet, 3), lets(release.shins, 2), lets(release.thighs, 1);
      parts.let_through(BallParts::kArms);
    }
  } else if (dribbles(doing.action) || doing.action == kSkill) {
    if (next < touches.size() && comes_by(next, 0)) parts.take_with(part_bit(part) | (part <= 6 ? whole_leg(part) : 0));
  }
}

void take_at_trap(BallParts& parts, int32_t part, int32_t height) {
  if (parts.takes_with(part)) return;
  constexpr uint32_t kUpperArms = part_bit(11) | part_bit(12) | part_bit(15) | part_bit(16);
  parts.take_with(part_bit(part) | part_bit(kBelly) | (height > 3 ? kUpperArms : part <= 3 ? part_bit(1) | part_bit(2) : part_bit(4) | part_bit(5)));
}

void switch_at_start(BallParts& parts, const PartsAtStart& starts) {
  constexpr uint32_t kAll = BallParts::kLegs | BallParts::kArms | BallParts::kTrunk;
  if (kicks(starts.action)) {
    const bool trunk = starts.runs_up ? starts.has_ball : starts.technique != kKeepsTrunk;
    parts.let_through(BallParts::kLegs | BallParts::kArms | (trunk ? BallParts::kTrunk : 0));
    if (starts.runs_up) return;
    if (starts.technique <= 1) parts.through &= ~(part_bit(kChest) | part_bit(kBelly)), parts.takes &= ~(part_bit(kChest) | part_bit(kBelly));
    if (in(starts.type, 14, 16) || in(starts.type, 135, 142)) parts.let_through(part_bit(kPelvis));
  } else if (starts.action == kTraps || starts.action == kSkill) {
    parts.let_through(kAll);
  }
}

}  // namespace pes::match
