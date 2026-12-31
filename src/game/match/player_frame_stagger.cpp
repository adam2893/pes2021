#include "match/player_frame_stagger.h"

#include <cmath>

#include "match/player_contacts.h"
#include "match/player_dribble.h"
#include "match/player_step_on.h"
#include "match/stagger_end.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kFalls = 17, kDribbles = 4, kMoves = 2;
constexpr int32_t kHitBody = 13;                             // MoveMatch::touch_kind
constexpr int32_t kGetsUp = 1724, kGetsUpAfterBlock = 1748;  // rows of the clip table

}  // namespace

StaggerFrame::StaggerFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      contact_(state.contacts[static_cast<size_t>(around.player)]) {}

bool StaggerFrame::may_begin(bool falls) const {
  const Interrupted now{.action = action_.kind, .clip = motion_.clip, .frame = s_.clip_frames, .step = action_.stagger.step, .kick = &action_.kick,
                        .pushed_depth = contact_.pushed != 0 ? contact_.depth : 0.0f, .dives = action_.block.slides_on > 0.0f,
                        .reaches_with = limb_at_ball(setting_.animation.info, motion_, action_.touch), .in_the_air = action_.in_the_air != 0, .head = s_.head.y, .size = traits_.size()};
  return may_be_upset(now, falls, setting_.animation.info, s_.match.rate);
}

bool StaggerFrame::gives_way_to(int32_t action) const {
  return match::gives_way_to({action_.kind == kFalls, action_.stagger.step == 2, motion_.clip, s_.clip_frames}, action, setting_.animation.info, s_.match.rate);
}

// The caller has made it his action already.
void StaggerFrame::begin(const StaggerSituation& hit) {
  StaggerSituation s = hit;
  s.own.action = action_.kind, s.own.action_before = action_.before;
  s.gait = s_.players[static_cast<size_t>(s_.player)].gait;
  s.slow_fade = slow_fade(motion_, s_, {action_.since_stagger, action_.since_duel}, 0.2f);
  const StaggerStart start = begin_stagger(s, setting_.animation, state_.random[static_cast<size_t>(s_.player)]);
  action_.stagger.step = 1, action_.stagger.by_player = s.has_other, action_.stagger.place = start.blow.place, action_.stagger.by[s.falls] = s.has_other ? s.met.other : kNoPlayer;
  // 0x1407302B0: the ball gets past him when the one he has met has played it last. shortcut: the original also lets it pass for some tackles that have not (a flag of
  // the action, not established); add it when a recording shows the case.
  if (const BallControl& control = state_.control; s.has_other && control.touch_player == s.met.other && control.touch_kind != kHitBody) action_.parts.let_through(BallParts::kLegs);
  action_.touch = 0;
  motion_.clip = start.clip, motion_.mirrored = start.mirrored, motion_.play_speed = start.speed;
  asked_.clip = ClipStart{.clip = start.clip, .mirrored = start.mirrored, .fade = start.fade, .speed = start.speed};
  if (start.turns) asked_.spin = {.to = start.turns_to, .frames = frames_of(12, s_.match.rate)};
  // Hit in the air, he comes down while the clip of his fall does.
  asked_.lift = LiftOrder{.height = motion_.position.y, .until = anim::match_frames(setting_.animation.info.jumps.at(start.clip).to, 1.0f, s_.match.rate)};
  move_body(body_, motion_, asked_, false, performer_);
}

bool StaggerFrame::ended() const { return s_.clip_frames >= anim::match_frames(setting_.animation.info.ends.at(motion_.clip).blend_out, 1.0f, s_.match.rate); }

bool StaggerFrame::may_leave(const PlayerOrder& order) const {
  const int32_t owner = s_.match.ball_owner;
  const Recovery r{.falls = action_.kind == kFalls, .clip = motion_.clip, .frame = s_.clip_frames, .by_player = action_.stagger.by_player != 0, .place = action_.stagger.place,
                   .play_stopped = s_.match.phase == 2 || s_.match.ball_dead, .pushed_depth = contact_.pushed != 0 ? contact_.depth : 0.0f,
                   .at = motion_.position, .target = order.move.target, .ball_soon = s_.ball.point(frames_of(10, s_.match.rate)).position, .facing = motion_.facing,
                   .way_from_ball = s_.kept.from_ball[static_cast<size_t>(s_.player)], .other_owns_ball = on_pitch(owner) && owner != s_.player, .recovery = traits_.balance, .work = order.move.kind,
                   .near_ground = near_ground(motion_, body_, traits_.size()), .knees = {motion_.position.y + body_.stance.left_knee.y, motion_.position.y + body_.stance.right_knee.y},
                   .size = traits_.size()};
  return r.falls ? may_leave_fall(r, setting_.animation.info, s_.match.rate) : may_leave_stagger(r, setting_.animation.info, s_.match.rate);
}

// 0x14072C5C0: with the ball near he is quickly up again.
bool StaggerFrame::rises_into_steps(const PlayerOrder& order) const {
  if (action_.kind != kFalls || s_.match.phase == 2 || s_.match.ball_dead) return false;
  if (level(motion_.position, s_.ball.point(frames_of(60, s_.match.rate)).position) > 10.0f && order.move.speed != 4 && !s_.goalkeeper) return false;
  const auto cancels = setting_.animation.info.cancels.of(motion_.clip);
  if (cancels.empty()) return false;
  const int32_t from = anim::match_frames(cancels.front().frame, 1.0f, s_.match.rate);
  return s_.clip_frames >= from && s_.clip_frames <= from + frames_of(4, s_.match.rate);
}

void StaggerFrame::get_up(const PlayerOrder& order) {
  const float head = math::turn(motion_.facing, direction(motion_.position, s_.head_before));
  const int32_t row = (action_.stagger.place == 4 ? kGetsUpAfterBlock : kGetsUp) + (head < 0.0f);
  const float way = direction(motion_.position, order.move.target);
  const anim::ClipChoices& choices = setting_.animation.choices;
  const anim::Choice next = choices.at(row, closest_column(choices, row, math::turn(motion_.facing, way)));
  asked_.clip = ClipStart{.clip = next.clip, .mirrored = next.mirrored, .fade = 0.3f};
  asked_.glide = carried_on(motion_, s_.match.rate);
  motion_.way = way;
  action_.stagger.step = 2;
}

void StaggerFrame::play(const PlayerOrder& order, std::optional<int32_t>& next) {
  const StepOn steps{s_, motion_, order.move, seconds_played(body_, motion_.clip, performer_), body_.now.speed, traits_.help.by_user};
  if (action_.stagger.step == 2) {
    if (const StepOn::End end = steps.go_on(asked_); end.now) {
      next = kMoves, action_.speed_class = end.speed_class.value_or(this->end());
    }
  } else if (ended()) {
    if (near_ground(motion_, body_, traits_.size())) get_up(order);
    else next = kMoves;
  } else {
    const float strong = math::ramp_up(static_cast<float>(traits_.balance), 40.0f, 100.0f);
    const std::optional<float> way = rises_into_steps(order) ? steps.begin(asked_, 0.3f, (1.0f - strong) * 0.95f + strong * 1.1f) : std::nullopt;
    if (way) motion_.way = *way, action_.stagger.step = 2;
    else if (may_leave(order)) next = s_.match.ball_owner == s_.player ? kDribbles : kMoves;
  }
  if (next && action_.stagger.step != 2) action_.speed_class = end();
  if (next == kDribbles) return;   // the dribble moves him in this frame
  if (next) asked_.ends_action();
  if (asked_.clip) motion_.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
  move_body(body_, motion_, asked_, false, performer_);
}

int32_t StaggerFrame::end() const { return speed_class_ahead(motion_, s_.match.rate); }

int32_t speed_class_ahead(const PlayerMovement& motion, float rate) {
  const Vec3 step = motion.position - motion.position_before;
  const float ahead = kmh_from(math::turned(step, -motion.facing).z, rate);
  return ahead <= 3.5f ? 0 : ahead <= 8.0f ? 1 : ahead <= 13.5f ? 2 : ahead <= 22.0f ? 3 : 4;
}

}  // namespace pes::match
