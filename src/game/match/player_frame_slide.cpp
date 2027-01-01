#include "match/player_frame_slide.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/player_step_on.h"
#include "match/slide_choice.h"
#include "match/slide_touch.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2;
constexpr int32_t kSlid = 11;             // KickRecord::kind and MoveMatch::touch_kind
constexpr float kReachOfFoot = 0.21737187f;  // metres, 0x140787C00
constexpr float kSettles = 0.4f;          // share of the frames from the touch until he can be up
constexpr float kKeptHeight = 0.10868593f;   // metres: the ball he keeps rolls on

}  // namespace

SlideFrame::SlideFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      slide_(action_.slide) {}

SlideOpponent seen_as_opponent(const MatchState& state, const MoveSituation& s, const PlayerSetting& setting, int32_t player) {
  const TackleBody body = tackle_body(state, s, setting, player);
  const MoveNeighbour& him = s.players[static_cast<size_t>(player)];
  return {.action = him.action, .frame = body.frame, .touch = body.touch, .asked_way = him.asked_way, .goal_way = him.action_way, .place = him.position, .step = him.step};
}

int32_t opponent_at_ball(const MatchState& state, const MoveSituation& s, const PlayerSetting& setting, int32_t work) {
  const int32_t owner = s.match.ball_owner;
  if (on_pitch(owner)) return team_of(owner) != team_of(s.player) ? owner : kNoPlayer;
  const int32_t first = state.next_play.first[static_cast<size_t>(1 - team_of(s.player))];
  return on_pitch(first) && is_at_ball(seen_as_opponent(state, s, setting, first), state.motion[static_cast<size_t>(s.player)].position, work, s.ball, s.match.rate) ? first : kNoPlayer;
}

int32_t SlideFrame::aim() {
  const int32_t at_ball = opponent_at_ball(state_, s_, setting_, s_.runner.work), last = s_.match.touch_player;
  // Who is to play it next: also an opponent who is not at the ball yet that his team touched last.
  int32_t player = s_.match.ball_owner;
  if (!on_pitch(player) && on_pitch(last) && team_of(last) != team_of(s_.player)) player = state_.next_play.first[static_cast<size_t>(1 - team_of(s_.player))];
  std::optional<SlideOpponent> one, other;
  if (on_pitch(at_ball)) one = seen_as_opponent(state_, s_, setting_, at_ball);
  if (on_pitch(player)) other = seen_as_opponent(state_, s_, setting_, player);
  const float ahead = kmh_from(math::turned(motion_.position - motion_.position_before, -motion_.facing).z, s_.match.rate);
  const SlideAim found = aim_slide({.animation = setting_.animation, .ball = s_.ball, .ball_way = s_.match.ball_way, .from_ball = s_.kept.from_ball[static_cast<size_t>(s_.player)], .ball_moves = math::length(s_.match.ball_velocity) != 0.0f,
                                    .opponent = one ? &*one : nullptr, .player = other ? &*other : nullptr, .nobody = !one, .place = motion_.position, .target = s_.heads_for,
                                    .moves = action_.kind == kMoves && level_squared(s_.heads_for, motion_.position) > 0.0f, .runs = !(setting_.sliding.runs_from > ahead),
                                    .ball_winning = traits_.ball_winning, .own_goal_way = s_.attack_side > 0.0f ? 270.0f : 90.0f, .touch_seen = setting_.tackling.touch_seen, .rate = s_.match.rate});
  slide_ = {.keeps_ball = found.keeps_ball, .aim = found.place};
  return found.keeps_ball ? kSlidesAndKeepsBall : kSlides;
}

void SlideFrame::begin() {
  const float rate = s_.match.rate;
  const auto body_of = [&](int32_t player) {
    const MoveNeighbour& seen = s_.players[static_cast<size_t>(player)];
    return SlideBody{.place = seen.position, .step = seen.step, .facing = seen.facing, .way = seen.way};
  };
  const int32_t who = opponent_at_ball(state_, s_, setting_, s_.runner.work);
  // shortcut: the ball's velocity of the frame before is not kept, the present one stands for it; matters in the frame after a touch or a bounce.
  SlideSituation t{.animation = setting_.animation, .constants = setting_.sliding, .own = body_of(s_.player), .other = on_pitch(who) ? body_of(who) : SlideBody{}, .who = who,
                   .owner = s_.match.ball_owner, .action = action_.kind, .keeps_ball = slide_.keeps_ball != 0, .aim = slide_.aim, .target = s_.heads_for, .ball = s_.ball.point(0).position,
                   .ball_velocity = s_.match.ball_velocity, .ball_velocity_before = s_.match.ball_velocity, .ball_way = s_.match.ball_way,
                   .from_ball = s_.kept.from_ball[static_cast<size_t>(s_.player)]};
  if (on_pitch(who)) t.other_action = s_.players[static_cast<size_t>(who)].action, t.other_goal_way = s_.players[static_cast<size_t>(who)].action_way;
  t.left_footed = traits_.kicking.left_footed, t.ball_winning = traits_.ball_winning, t.body = traits_.size(), t.rate = rate;
  const Slide found = choose_slide(t);

  const anim::MotionInfo& info = setting_.animation.info;
  const float side = found.mirrored ? -1.0f : 1.0f, facing = math::wrapped_degrees(motion_.facing + info.touches.at(found.clip).body_angle * side + found.turn);
  const Vec3 step = motion_.position - motion_.position_before;
  slide_ = {.step = 1, .missed = found.reason != 0, .keeps_ball = found.keeps_ball || slide_.keeps_ball,
            .aim = found.place + math::turned(ball_from_body(setting_.animation, found.clip, found.mirrored, 0, traits_.size()), motion_.facing + found.turn)};
  action_.touch = 0;
  motion_.clip = found.clip, motion_.mirrored = found.mirrored, motion_.play_speed = found.play_speed;
  motion_.way = math::wrapped_degrees(facing + static_cast<float>(info.turns.at(found.clip).angle) * side);

  asked_.clip = ClipStart{.clip = found.clip, .mirrored = found.mirrored, .fade = static_cast<float>(std::clamp(found.frames, 1, frames_of(12, rate))) / rate, .speed = found.play_speed};
  asked_.spin = {.to = facing, .frames = found.frames + 1};
  const int32_t rest = 1 - frame_of(info.touches.at(found.clip).frame) + frame_of(info.cancels.at(found.clip, 0).frame);
  // shortcut: on some pitches (0x140A3F560, probably wet ones) he slides on for the whole rest; the pitch's state is not known here yet.
  BodyOrder::Glide glide{.to = found.place, .frames = found.frames + 1, .first = step};
  glide.last = found.play_speed * math::turned(step_at_touch(setting_.animation, found.clip, found.mirrored, 0, 1.0f, traits_.size(), rate), facing);
  glide.settle = std::clamp(static_cast<int32_t>(static_cast<float>(rest) * kSettles), frames_of(2, rate), frames_of(30, rate));
  asked_.glide = glide;
  move_body(body_, motion_, asked_, false, performer_);
}

bool SlideFrame::comes_past(int32_t frame) const { return match::comes_past(frame, seconds_played(body_, motion_.clip, performer_), motion_.play_speed, s_.match.rate); }

// At the first points where the clip can be left only into steps that lead on, at the last one or its end into plain movement.
void SlideFrame::get_up(const PlayerOrder& order, std::optional<int32_t>& next) {
  const anim::MotionInfo& info = setting_.animation.info;
  const auto cancels = info.cancels.of(motion_.clip);
  const bool had_touch = !info.touches.of(motion_.clip).empty(), goes_on = level_squared(order.move.target, {}) > 0.0f && level_squared(order.move.target, motion_.position) > 0.0f;
  bool over = s_.clip_frames >= frame_of(info.ends.at(motion_.clip).blend_out);
  for (size_t i = 0; i < cancels.size(); ++i) {
    if (!comes_past(frame_of(cancels[i].frame))) continue;
    if (i + 1 == cancels.size()) {
      over = true;
    } else if (goes_on && had_touch && !state_.held_ball.held && s_.match.phase == 1) {
      const float strong = math::ramp_up(static_cast<float>(traits_.ball_winning), 40.0f, 99.0f);
      const StepOn steps{s_, motion_, order.move, seconds_played(body_, motion_.clip, performer_), body_.now.speed, traits_.help.by_user};
      if (const std::optional<float> way = steps.begin(asked_, 0.3f, strong * 1.1f + (1.0f - strong))) {
        motion_.way = *way, slide_.step = 4;
        motion_.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
        return;
      }
    }
  }
  if (!over) return;
  next = kMoves, action_.speed_class = had_touch ? speed_class_ahead(motion_, s_.match.rate) : 3;
}

void SlideFrame::play(const PlayerOrder& order, std::optional<int32_t>& next) {
  if (slide_.step == 4) {
    const StepOn steps{s_, motion_, order.move, seconds_played(body_, motion_.clip, performer_), body_.now.speed, traits_.help.by_user};
    if (const StepOn::End end = steps.go_on(asked_); end.now) next = kMoves, action_.speed_class = end.speed_class.value_or(speed_class_ahead(motion_, s_.match.rate));
  } else if (slide_.step != 1) {
    get_up(order, next);
  } else if (comes_past(frame_of(setting_.animation.info.touches.at(motion_.clip).frame))) {
    slide_.step = 3, comes_ = !state_.held_ball.held || state_.held_ball.player == s_.player;
  }
  if (next) asked_.ends_action();
  move_body(body_, motion_, asked_, false, performer_);
}

bool SlideFrame::meets_ball() {
  const BallTouch touch = ball_touch(state_, s_, performer_, comes_ && brings_to_ball(body_.shown, motion_, action_.touch, 0.5f, s_.ball.point(1).position, kReachOfFoot, performer_));
  if (touch != BallTouch::none) touch_ball(touch);
  return touch != BallTouch::none;
}

void SlideFrame::touch_ball(BallTouch how) {
  const SlideTouch touch = touch_by_slide({.animation = setting_.animation, .clip = motion_.clip, .mirrored = motion_.mirrored, .keeps_ball = slide_.keeps_ball != 0, .facing = motion_.facing,
                                           .goal_way = motion_.way, .ball_way = s_.match.ball_way, .ball = s_.ball.point(0).position, .rate = s_.match.rate});
  KickRecord kick;
  kick.kind = kSlid, kick.action = action_.kind;
  if (touch.kept) {
    kick.receiver = s_.player, kick.method = KickMethod::ReachInTime, kick.note.aim = touch.kept->to, kick.frames = touch.kept->frames, kick.rise = 1.0f, kick.arrival_height = kKeptHeight;
  } else {
    kick.method = KickMethod::Given, kick.given_velocity = touch.velocity;
    kick.contact.spin_transfer = 1.0f, kick.contact.real_kick_only = touch.real_kick_only, kick.contact.body_velocity = motion_.position - motion_.position_before;
    const Vec3 ball = s_.ball.point(1).position, to_ball{ball.x - motion_.position.x, 0, ball.z - motion_.position.z};   // shortcut: as for the standing tackle
    if (math::length(to_ball) > 0.0f) kick.contact.body_normal = math::unit(to_ball);
  }
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  kick.touches = true, kick.contested = how == BallTouch::drawn;
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  state_.control = {.owner = kNoPlayer, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kSlid};
  draw_next_foot(traits_.with_ball.weak_foot_use, traits_.with_ball.left_footed, state_.random[static_cast<size_t>(s_.player)]);
  slide_.step = 2, slide_.missed = false;
}

}  // namespace pes::match
