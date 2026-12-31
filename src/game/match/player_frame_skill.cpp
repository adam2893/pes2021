#include "match/player_frame_skill.h"

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kSkill = 18;
constexpr int32_t kBadTouch = 13;     // KickRecord::kind, and with it MoveMatch::touch_kind
constexpr float kReachOfFoot = 0.4f;  // metres, 0x1407D8A60
}  // namespace

SkillFrame::SkillFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]), view_{.around = around, .constants = setting.skills} {
  const DribbleAbilities& a = traits.with_ball;
  view_.dribbling = a.dribbling, view_.ball_control = a.ball_control, view_.weak_foot_use = a.weak_foot_use, view_.left_footed = a.left_footed;
  view_.trickster = traits.trickster, view_.skills = traits.kicking.skills, view_.number = traits.number, view_.controls = traits.skill_controls;
  view_.to_goal = std::sqrt(s_.kept.goal_squared(s_.player, s_.attack_side));
  view_.column = action_.dribble.turn_class;
  const auto touches = setting.animation.info.touches.of(motion_.clip);
  if (const auto next = static_cast<size_t>(action_.touch); next < touches.size()) view_.touch = anim::match_frames(touches[next].frame, 1.0f, s_.match.rate);
  if (body_.now.clip >= 0) view_.frames_left = static_cast<int32_t>((length_in_seconds(body_, performer_) - seconds_played(body_, motion_.clip, performer_)) * s_.match.rate + 0.5f);
  if (body_.glide.frame < body_.glide.frames) view_.glide_extra = body_.glide.extra;
  if (action_.kind == kDribbles || action_.by_table) {
    view_.step = action_.by_table ? static_cast<int32_t>(action_.table.step) : static_cast<int32_t>(action_.dribble.step);
    view_.dribble_class = s_.players[static_cast<size_t>(s_.player)].gait;
  }
  if (action_.by_table) view_.hand_over = SkillView::HandOver{.stands_still = action_.table.counts_as_standing != 0, .turns = turns_by_table(action_.table)};
  if (action_.kind == kSkill) view_.step = static_cast<int32_t>(action_.skill.step), view_.last_trick = action_.skill.trick;
  if (is_open_play_kick(action_.kind)) view_.kick_technique = kick_type(action_.kick.type).technique;
}

bool SkillFrame::begins(const SkillOrder& order) {
  const SkillDecision decision = decide(order);
  if (!decision.choice) return false;
  if (action_.kind == kSkill) action_.speed_class = end();
  take_skill(*decision.choice, order.strength, action_.skill);
  return true;
}

bool SkillFrame::may_leave(int32_t action) const { return may_leave_skill(action_.skill, action, motion_, s_); }

int32_t SkillFrame::end() {
  const int32_t speed_class = speed_class_after(action_.skill);
  action_.skill = {};
  return speed_class;
}

PlayerFrame SkillFrame::play(const DribbleSituation& dribbling, const DribbleOrder& next, bool asked_again, std::optional<int32_t>& leaves_for) {
  const int32_t touch = action_.touch;
  SkillResult r = skill_frame(action_.skill, action_.dribble, motion_, {.view = view_, .dribbling = dribbling, .next = next, .asked_again = asked_again}, random_);
  PlayerFrame out{.missing = r.missing};
  leaves_for = r.leaves_for;
  if (r.way) motion_.way = *r.way;
  if (r.clip) motion_.clip = r.clip->clip, motion_.mirrored = r.clip->mirrored, motion_.play_speed = r.clip->speed;
  if (leaves_for != kDribbles && leaves_for != kTableDribble) {
    if (r.clip) switch_at_start(action_.parts, {.action = kSkill});
    r.feet.with_ball = !leaves_for;
    if (leaves_for) r.ends_action();
    move_body(body_, motion_, r, false, performer_);
    if (r.meets) due_ = r.kick, due_touch_ = touch;
    if (r.touch) action_.touch = *r.touch;
  }
  if (leaves_for) action_.speed_class = end();
  return out;
}

// shortcut: a part that meets the ball in a later frame, after the touch was too far off, does nothing; the original touches it then. Hold the record when a recording shows one.
bool SkillFrame::meets_ball() {
  if (!due_) return false;
  const BallTouch touch = ball_touch(state_, s_, performer_, brings_to_ball(body_.shown, motion_, due_touch_, 1.0f, s_.ball.point(1).position, kReachOfFoot, performer_));
  if (touch != BallTouch::none) touch_ball(*due_, touch);
  return touch != BallTouch::none;
}

void SkillFrame::touch_ball(const KickRecord& planned, BallTouch touch) {
  KickRecord& kick = state_.kicks[static_cast<size_t>(s_.player)] = skill_kick(planned, s_.player, motion_.position, s_.ball, s_.match.ball_way, s_.match.rate);
  Kick solved = solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f});
  if (meet_foreign_ball(solved, view_, motion_, body_.now.speed, action_.skill.trick, action_.dribble.way_before_step, s_.match.touch_player, random_)) kick.kind = kBadTouch;
  kick = as_given(kick, solved);
  kick.touches = true, kick.contested = touch == BallTouch::drawn, kick.action = kSkill;
  action_.skill.has_ball = true, action_.skill.took_over = false;
  keep_ball(state_, s_, traits_, kick.kind);
}

}  // namespace pes::match
