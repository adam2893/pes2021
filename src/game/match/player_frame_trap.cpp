#include "match/player_frame_trap.h"

#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kTraps = 7;
constexpr int32_t kTrapped = 7;   // MoveMatch::touch_kind
constexpr float kBall = 0.10868593f, kReachUpwards = 0.3f;  // metres, 0x140799060
constexpr float kMeets = 1.0f;    // km/h between him and the ball: below that it does not say from where the ball comes

// How far from the clip's place the ball may be for each part of the body, without the ball's own size. 0x140798240
float reach_of(int32_t part) {
  static constexpr std::array<float, 7> kReach{0.15f, 0.25f, 0.25f, 0.3f, 0.25f, 0.25f, 0.3f};
  return kBall + (part >= 0 && part < 7 ? kReach[static_cast<size_t>(part)] : 0.15f);
}

// Clips whose place of the ball is off by so much, in the player's axes. 0x14085C1B0
Vec3 corrected(int32_t clip) {
  switch (clip) {
    case 710: return {0, -0.05f, 0.15f};
    case 3389: return {0, 0.2f, -0.15f};
    case 3487: return {0, -0.25f, 0};
    case 3489: return {0, -0.05f, 0.02f};
    case 3493: return {0, -0.15f, 0};
    case 3516: case 3585: return {0, -0.05f, 0};
    case 3595: return {0, 0.3f, 0};
    default: return {};
  }
}

// TrapView::gait of a player who moves. 0x1406D8BF0, table 0x14344E1F0
uint8_t gait_of(const PlayerMovement& motion, float kmh) {
  static constexpr std::array<uint8_t, 24> kGaits{1, 1, 1, 3, 4, 4, 5, 2, 5, 3, 3, 2, 3, 3, 3, 3, 4, 1, 3, 4, 1, 1, 4, 1};
  if (motion.state == MoveState::entering) return kmh <= 5.0f ? 1 : 3;
  if (motion.state == MoveState::standing && motion.memory.limit > motion.memory.time) return 4;
  return kGaits.at(static_cast<size_t>(motion.state));
}

// TrapView::dribble_class. 0x1407B3D70
int32_t class_of(const PlayerAction& action, const MoveSituation& s, const PlayerMovement& motion, int32_t touch_frame) {
  switch (static_cast<int32_t>(action.dribble.step)) {
    case 1: case 2: case 11: case 18: return 1;
    case 3: case 13: case 21: return 2;
    case 10: return 5;
    case 9: {
      const bool turned = s.clip_frames > anim::match_frames(s.animation.info.turns.at(motion.clip).from, 1.0f, s.match.rate);
      const float off = std::fabs(math::turn(motion.facing, math::direction_degrees(motion.position - motion.position_before)));
      return s.clip_frames >= touch_frame || (turned && (off >= 22.5f || s.kmh <= 11.0f)) ? 5 : 3;
    }
    default: return 3;
  }
}
}  // namespace

TrapFrame::TrapFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_{setting.animation, traits.runner.body, around.match.rate},
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]), view_{.around = around, .constants = setting.trapping} {
  const DribbleAbilities& a = traits.with_ball;
  view_.tight_possession = a.tight_possession, view_.weak_foot_use = a.weak_foot_use, view_.left_footed = a.left_footed;
  view_.usual_dribbling = traits.usual_dribbling, view_.usual_possession = traits.usual_possession, view_.trickster = traits.trickster;
  view_.skills = traits.kicking.skills, view_.number = traits.number, view_.steered = traits.help.by_user;
  view_.facing_before = action_.kick.facing_before, view_.gait = gait_of(motion_, s_.kmh), view_.touch = action_.touch;
  view_.clip_seconds = seconds_played(body_, performer_);
  if (body_.glide.frame < body_.glide.frames) view_.glide_extra = body_.glide.extra;
  const BallReport& ball = state.ball_report.published;
  view_.flight_kind = ball.kick.kind, view_.ball_diverted = ball.collided || ball.hit_goal || ball.kicked;
  for (size_t p = 0; p < view_.others.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    TrapView::Other& him = view_.others[p];
    const PlayerMovement& motion = state.motion[p];
    const Stance& stance = state.bodies[p].stance;
    him.feet = {motion.position + math::turned(stance.left_foot, motion.facing), motion.position + math::turned(stance.right_foot, motion.facing)};
    him.frame = frames_played(state.bodies[p], {setting.animation, 1.0f, s_.match.rate});
    const auto touches = setting.animation.info.touches.of(motion.clip);
    if (const auto next = static_cast<size_t>(state.actions[p].touch); next < touches.size()) him.touch = anim::match_frames(touches[next].frame, 1.0f, s_.match.rate);
  }
  if (action_.kind == kDribbles) view_.dribble_class = class_of(action_, s_, motion_, view_.others[static_cast<size_t>(s_.player)].touch);
}

bool TrapFrame::begins(const TrapOrder& order) {
  const TrapDecision decision = choose_trap(motion_, view_, order);
  if (!decision.choice) return false;
  action_.trap = {};
  action_.trap.looks_again = !order.undecided, action_.trap.undecided = order.undecided;
  take_trap(*decision.choice, action_.trap);
  return true;
}

bool TrapFrame::may_leave(int32_t action) const { return may_leave_trap(action_.trap, action, motion_, view_); }
int32_t TrapFrame::end() const { return speed_class_after(action_.trap, motion_, view_); }

PlayerFrame TrapFrame::play(const DribbleSituation& dribbling, const DribbleOrder& next, const TrapOrder& order, std::optional<int32_t>& leaves_for) {
  const TrapAround around{.view = view_, .dribbling = dribbling, .dribble = action_.dribble, .next = next, .order = order};
  const int32_t touch = action_.touch;
  const TrapResult r = trap_frame(action_.trap, motion_, around, random_);
  PlayerFrame out{.missing = r.missing};
  leaves_for = r.leaves_for;
  if (r.speed_class) action_.speed_class = *r.speed_class;
  if (r.way) motion_.way = *r.way;
  if (r.clip) motion_.clip = r.clip->clip, motion_.mirrored = r.clip->mirrored, motion_.play_speed = r.clip->speed;
  if (leaves_for == kDribbles) return out;
  move_body(body_, motion_, r, false, performer_);
  if (r.meets && reaches_ball(touch)) touch_ball(around, out);
  if (r.touch) action_.touch = *r.touch;
  return out;
}

bool TrapFrame::reaches_ball(int32_t touch) const {
  const anim::Touch meets = s_.animation.info.touches.at(motion_.clip, static_cast<size_t>(touch));
  const float before = motion_.facing - meets.body_angle * (motion_.mirrored ? -1.0f : 1.0f);
  const Vec3 there = motion_.position + math::turned(ball_from_body(s_.animation, motion_.clip, motion_.mirrored, touch, traits_.runner.body), before) + math::turned(corrected(motion_.clip), motion_.facing);
  const Vec3 ball = s_.ball.point(1).position;
  return level(there, ball) < reach_of(meets.part) && std::fabs(there.y - ball.y) < kReachUpwards;
}

TouchBody TrapFrame::body_at_touch() const {
  const Vec3 own = motion_.position - motion_.position_before, ball = s_.ball.point(1).position;
  TouchBody out{.velocity = own, .slide = body_.glide.slide, .settling = body_.glide.settling, .most_change = body_.glide.most_change};
  Vec3 to_ball = own - s_.ball.step(1, s_.match.rate);
  if (kmh_from(math::length(to_ball), s_.match.rate) < kMeets) to_ball = {ball.x - motion_.position.x, 0, ball.z - motion_.position.z};
  if (math::length(to_ball) > 0.0f) out.normal = math::unit(to_ball);
  if (body_.glide.frame < body_.glide.frames) out.glide_step = body_.glide.now;
  if (motion_.spins) out.turned = motion_.facing;
  return out;
}

void TrapFrame::touch_ball(const TrapAround& around, PlayerFrame& out) {
  const TouchBody body = body_at_touch();
  const auto touch = touch_trapped_ball(action_.trap, motion_, {.trap = around, .body = body, .ball = setting_.ball, .world = setting_.world, .weak_foot_accuracy = traits_.with_ball.weak_foot, .never_errs = traits_.number == 2344 && state_.ball_report.published.kicker != s_.player}, random_);
  if (!touch) return void(out.missing = true);
  KickRecord& kick = state_.kicks[static_cast<size_t>(s_.player)] = touch->kick;
  kick.touches = true, kick.action = kTraps;
  note_touch(action_.trap, touch->mistake, touch->lost, s_.match.rate);
  state_.control = {.owner = s_.player, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kTrapped};
  out.touches = true;
}

}  // namespace pes::match
