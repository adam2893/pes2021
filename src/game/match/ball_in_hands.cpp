#include "match/ball_in_hands.h"

#include <algorithm>
#include <array>

#include "anim/animation_data.h"
#include "match/body_parts.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
constexpr int32_t kLeftHand = 14, kRightHand = 18;   // Contact::part
constexpr int32_t kStyleWithBall = 7;                // MoveOrder::style
constexpr float kFadeIn = 0.05f, kFadeOut = 0.1f;    // seconds

// The hold of the present clip, his first, has the ball.
void hold_with(CaughtBall& caught, const PlayerMovement& motion) { caught.hold = 0, caught.clip = motion.clip, caught.mirrored = motion.mirrored; }
}  // namespace

int32_t holding_part(const anim::MotionInfo& info, int32_t clip, bool mirrored, int32_t hold) {
  const uint8_t part = info.holds.at(clip, static_cast<size_t>(hold)).part;
  return mirrored ? anim::mirrored_part(part) : part;
}

void take_in_hand(CaughtBall& caught, const PlayerMovement& motion, const anim::MotionInfo& info) {
  const int32_t part = holding_part(info, motion.clip, motion.mirrored != 0, caught.hold);
  if (part == kLeftHand || part == kRightHand) caught.hand = part, caught.clip = motion.clip, caught.mirrored = motion.mirrored;
}

void order_arms(const ArmsOrder& order, CaughtBall& caught, PlayerBody& body, float rate) {
  if (order.what == ArmsOrder::nothing) return;
  if (order.what == ArmsOrder::begins) start_arms(body, kPassesOver, order.mirrored, PlayerBody::Arms::only_arms, kFadeIn, rate);
  else end_arms(body, kFadeOut, rate);
  caught.passes = order.what == ArmsOrder::begins ? 0 : -1;
}

bool passes_over(const CaughtBall& caught, const PlayerBody& body) { return caught.passes >= 0 && body.arms.clip == kPassesOver && body.arms.change >= 0; }

ArmsOrder walk_with_ball(CaughtBall& caught, const PlayerBody& body, const PlayerMovement& motion, const Performer& performer) {
  const bool passes = passes_over(caught, body);
  if (motion.memory.now.style != kStyleWithBall) {
    caught.hand = 0;
    return {.what = passes ? ArmsOrder::ends : ArmsOrder::nothing};
  }
  const auto left = joint_of(body.shown, kLeftHand, performer), right = joint_of(body.shown, kRightHand, performer);
  if (!left || !right) return {};
  const float apart = length(left->at - right->at);
  if (!walks_with_ball(motion.clip)) {
    if (apart < 0.32f * performer.size && !(body.arms.clip >= 0 && body.arms.change >= 0)) hold_with(caught, motion), caught.hand = motion.mirrored ? kRightHand : kLeftHand;
    return {.what = passes ? ArmsOrder::ends : ArmsOrder::nothing};
  }
  if (passes) ++caught.passes;
  const anim::MotionInfo& info = performer.animation.info;
  const int32_t next = holding_part(info, motion.clip, motion.mirrored != 0, 0);
  if (apart < 0.35f * performer.size && static_cast<float>(caught.passes) / performer.rate > kPassTime) {
    hold_with(caught, motion), caught.hand = next != kLeftHand && (next == kRightHand || motion.mirrored) ? kRightHand : kLeftHand;
    return {.what = ArmsOrder::ends};
  }
  const bool same_hand = holding_part(info, caught.clip, caught.mirrored != 0, caught.hold) == next;
  if (same_hand && caught.clip != motion.clip) hold_with(caught, motion);
  if (same_hand || passes || body.arms.clip == kPassesOver) return {};
  return {.what = ArmsOrder::begins, .mirrored = (caught.hand == kLeftHand) != (motion.mirrored != 0)};
}

std::optional<BodyOrder::Glide> stays_in_area(const PlayerAction& action, const PlayerMovement& motion, const Vec3& ball, const PitchMeasures& pitch, float from_line) {
  if (action.caught.hand == 0 || ball.z > 95.0f) return {};
  const float x = std::fabs(ball.x), side = ball.x < 0 ? -1.0f : 1.0f, end = pitch.goal.line - (from_line + kBallRadius), begin = pitch.penalty_area_x + kBallRadius, width = pitch.penalty_area_half_width - kBallRadius;
  float inner = std::fmin(x, std::fabs(motion.position.x)), wide = std::fmax(std::fabs(ball.z), std::fabs(motion.position.z));
  if ((motion.clip >= 1366 && motion.clip <= 1368) || motion.clip == 1428 || motion.clip == 1429) inner = x, wide = std::fabs(ball.z);
  float out = 0, across = 0;   // towards the goal line and the touchline
  if (begin > inner) {
    out = begin - inner;
    if (x > pitch.penalty_area_x) out = std::fmin(out, kBallRadius);
  } else if (x > end) {
    out = end - x;
    if (pitch.goal.line > x) out = action.kind == kPunt || action.kind == kKeeperThrow ? 0.0f : std::fmax(out, -kBallRadius);
  }
  if (wide > width) across = width - wide;
  if (out == 0 && across == 0) return {};
  return BodyOrder::Glide{.to = motion.position + Vec3{out * side, 0, across * (ball.z < 0 ? -1.0f : 1.0f)}, .frames = 1};
}

bool gives_up_ball(int32_t action, const Vec3& place, const MoveMatch& match) {
  const PitchMeasures& pitch = match.pitch;
  const float x = std::fabs(place.x), z = std::fabs(place.z);
  if (match.phase_frames != 0 && pitch.half_width - 1.0f > z && (pitch.penalty_area_x - 1.0f > x || z > pitch.penalty_area_half_width + 1.0f || x > pitch.goal.line + 3.0f)) return true;
  return (action == 0 || action == 2 || action == 3) && match.frame - match.touch_frame > 10 * static_cast<int32_t>(match.rate);   // none, moves, watches
}

void carry_ball(MatchState& state, int player, const PlayerTraits& traits, const anim::AnimationData& animation, float rate) {
  const size_t i = static_cast<size_t>(player);
  const PlayerBody& body = state.bodies[i];
  const PlayerMovement& motion = state.motion[i];
  const CaughtBall& caught = state.actions[i].caught;
  if (caught.hand == 0) {
    if (state.held_ball.player == player) state.held_ball = {};
    return;
  }
  const Performer performer = traits.performer(animation, rate);
  int32_t hand = caught.hand;
  Vec3 spot = hand == kRightHand ? Vec3{0.10039222f, -0.00043896f, -0.11666356f} : Vec3{0.10039335f, -0.00044028f, 0.11666183f};
  if (const auto holds = animation.info.holds.of(caught.clip); static_cast<size_t>(caught.hold) < holds.size()) {
    const anim::Hold& hold = holds[static_cast<size_t>(caught.hold)];
    hand = holding_part(animation.info, caught.clip, caught.mirrored != 0, caught.hold);
    spot = traits.size() * 0.01f * Vec3{hold.offset.x, hold.offset.y, caught.mirrored ? -hold.offset.z : hold.offset.z};
  }
  const bool walks = walks_with_ball(motion.clip);
  constexpr std::array kWalks{1718, 1720, 1727, 1731, 1735};
  if (!walks && (walks_with_ball(caught.clip) || std::ranges::any_of(kWalks, [&](int32_t clip) { return plays(body, clip, performer); }))) spot.y *= 0.5f;
  const auto now = joint_of(body.shown, hand, performer), before = joint_of(body.shown_before, hand, performer);
  if (!now) return;
  Vec3 place = now->with(spot);
  if (walks) {   // it follows the hand softly: at once when the hand is near it or he runs
    const Vec3& ball = state.ball_path.published.point(0).position;
    const float off = length(ball - place), kmh = kmh_from(level(mean_step(body, 1), {}), rate);
    const float near = off <= 0.03f ? 1.0f : off < 0.25f ? (off - 0.25f) / -0.22f : 0.0f, runs = kmh <= 5.0f ? 0.0f : kmh < 8.0f ? (kmh - 5.0f) / 3.0f : 1.0f;
    place = plus(ball, std::clamp(near + 0.8f * runs, 0.5f, 1.0f), place - ball);
  }
  const anim::Rotation turn = anim::after(now->turned, anim::inverse(before->turned));   // since the last frame
  state.held_ball = {.player = player, .held = true, .place = {place, {turn.x, turn.y, turn.z, turn.w}}};
}

}  // namespace pes::match
