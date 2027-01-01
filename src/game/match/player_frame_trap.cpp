#include "match/player_frame_trap.h"

#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/body_parts.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kTraps = 7;
constexpr int32_t kTrapped = 7;   // MoveMatch::touch_kind: the kind of the kick
constexpr float kBall = 0.10868593f, kReachUpwards = 0.3f;  // metres, 0x140799060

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

}  // namespace

TrapFrame::TrapFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]), view_{.around = around, .constants = setting.trapping} {
  const DribbleAbilities& a = traits.with_ball;
  view_.ball_control = a.ball_control, view_.weak_foot_use = a.weak_foot_use, view_.left_footed = a.left_footed;
  view_.usual_dribbling = traits.usual_dribbling, view_.usual_control = traits.usual_control, view_.trickster = traits.trickster;
  view_.skills = traits.kicking.skills, view_.number = traits.number, view_.steered = traits.help.by_user;
  view_.facing_before = action_.dribble.way_before_step, view_.gait = static_cast<uint8_t>(s_.players[static_cast<size_t>(s_.player)].gait), view_.touch = action_.touch;
  view_.clip_seconds = seconds_played(body_, motion_.clip, performer_);
  if (body_.glide.frame < body_.glide.frames) view_.glide_extra = body_.glide.extra;
  if (const ContactMemory& met = state.contacts[static_cast<size_t>(around.player)]; met.pushed != 0) view_.push = met.shift;
  const BallReport& ball = state.ball_report.published;
  view_.flight_kind = ball.kick.kind, view_.ball_diverted = ball.collided || ball.hit_goal || ball.kicked;
  for (size_t p = 0; p < view_.others.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    TrapView::Other& him = view_.others[p];
    const PlayerMovement& motion = state.motion[p];
    const Stance& stance = state.bodies[p].stance;
    him.feet = {motion.position + math::turned(stance.left_foot, motion.facing), motion.position + math::turned(stance.right_foot, motion.facing)};
    him.frame = frames_played(state.bodies[p], state.motion[p].clip, {setting.animation, 1.0f, s_.match.rate});
    him.frames_to_ball = state.plans[p].soon;
    const auto touches = setting.animation.info.touches.of(motion.clip);
    if (const auto next = static_cast<size_t>(state.actions[p].touch); next < touches.size()) him.touch = anim::match_frames(touches[next].frame, 1.0f, s_.match.rate);
  }
  if (action_.kind == kDribbles || action_.by_table) view_.dribble_class = view_.gait;
}

bool TrapFrame::begins(const TrapOrder& order) {
  const TrapDecision decision = choose_trap(motion_, view_, order);
  if (!decision.choice) return false;
  action_.trap = {};
  action_.trap.undecided = order.undecided;
  take_trap(*decision.choice, action_.trap);
  return true;
}

bool TrapFrame::may_leave(int32_t action) const { return may_leave_trap(action_.trap, action, motion_, view_); }
int32_t TrapFrame::end() const { return speed_class_after(action_.trap, motion_, view_); }

PlayerFrame TrapFrame::play(const DribbleSituation& dribbling, const DribbleOrder& next, const TrapOrder& order, std::optional<int32_t>& leaves_for) {
  TrapAround around{.view = view_, .dribbling = dribbling, .dribble = action_.dribble, .next = next, .order = order};
  const TouchBody body = body_at_touch();
  const TouchAround touching{.trap = around, .body = body, .ball = setting_.ball, .world = setting_.world, .weak_foot_accuracy = traits_.with_ball.weak_foot,
                             .never_errs = traits_.number == 2344 && state_.ball_report.published.kicker != s_.player};
  around.touch = &touching;
  const int32_t touch = action_.touch;
  TrapResult r = trap_frame(action_.trap, motion_, around, random_);
  PlayerFrame out{.missing = r.missing};
  leaves_for = r.leaves_for;
  if (r.kick) state_.kicks[static_cast<size_t>(s_.player)] = *r.kick, take_at_trap(action_.parts, limb_at_ball(s_.animation.info, motion_, touch), action_.trap.height);
  if (r.speed_class) action_.speed_class = *r.speed_class;
  if (r.way) motion_.way = *r.way;
  if (r.clip) motion_.clip = r.clip->clip, motion_.mirrored = r.clip->mirrored, motion_.play_speed = r.clip->speed;
  if (leaves_for == kDribbles) return out;
  if (r.clip) switch_at_start(action_.parts, {.action = kTraps});
  r.feet.with_ball = !leaves_for, r.feet.at_rest = !leaves_for && !s_.goalkeeper && action_.trap.pace_after == 0;   // his gait in a trap: 0x14079DBB0
  if (leaves_for) r.ends_action();
  move_body(body_, motion_, r, false, performer_);
  if (r.meets) drawn_to_ = touch;
  if (r.touch) action_.touch = *r.touch;
  return out;
}

bool TrapFrame::reaches_ball(int32_t touch) const {
  const auto place = touch_place(body_.shown, motion_, touch, traits_.size() * touch_spot(s_.animation.info, motion_.clip, 0), performer_);   // the first one's spot also at a later touch
  if (!place) return false;
  const int32_t part = limb_at_ball(s_.animation.info, motion_, touch);
  const Vec3 there = place->at + math::turned(corrected(motion_.clip), motion_.facing), ball = s_.ball.point(1).position;
  return level(there, ball) < reach_of(place->on_joint ? part : part + 1) && std::fabs(there.y - ball.y) < kReachUpwards;
}

TouchBody TrapFrame::body_at_touch() const {
  const int32_t part = limb_with_ball(s_.animation.info, motion_);
  TouchBody out{.normal = part_at_ball({body_, performer_, s_.goalkeeper}, part, s_.ball.point(1).position).normal, .velocity = limb_step(state_.limbs[static_cast<size_t>(s_.player)], part),
                .slide = body_.glide.slide, .settling = body_.glide.settling, .most_change = body_.glide.most_change};
  if (body_.glide.frame < body_.glide.frames) out.glide_step = body_.glide.last;
  if (motion_.spins) out.turned = motion_.facing;
  return out;
}

bool TrapFrame::meets_ball() {
  const BallTouch touch = ball_touch(state_, s_, performer_, drawn_to_ && reaches_ball(*drawn_to_));
  if (touch == BallTouch::none) return false;
  KickRecord& kick = state_.kicks[static_cast<size_t>(s_.player)];
  kick.touches = true, kick.contested = touch == BallTouch::drawn, kick.action = kTraps;
  finish_touch(action_.trap, action_.touch == static_cast<int32_t>(s_.animation.info.touches.of(motion_.clip).size()) - 1);
  ++action_.touch;
  keep_ball(state_, s_, traits_, kTrapped);
  return true;
}

}  // namespace pes::match
