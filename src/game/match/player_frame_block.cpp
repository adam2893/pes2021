#include "match/player_frame_block.h"

#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_dribble.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/player_step_on.h"
#include "match/skill_order.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kDribbles = 4, kTraps = 7, kSkill = 18;
constexpr float kAcross = 45.0f;                          // degrees
constexpr float kRunning = 11.0f, kFast = 13.5f, kFastest = 22.0f;   // km/h
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool stays_down(int32_t clip) { return clip == 85 || clip == 98 || clip == 100; }

}  // namespace

BlockFrame::BlockFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]),
      situation_{.animation = setting.animation, .ball = around.ball, .constants = setting.blocking, .pitch = around.match.pitch, .players = players_} {}

// Whether an opponent is about to have the ball that nobody owns. 0x140457070
// shortcut: the original goes through the first three of each team who can get to the ball, by its times of arrival (slice D); here it is the three opponents nearest to it.
bool BlockFrame::awaited(const std::array<int32_t, 3>& opponents) const {
  const bool settled = s_.match.frame - s_.match.touch_frame > 5;
  for (const int32_t p : opponents) {
    if (!on_pitch(p)) continue;
    const BlockPlayer& him = players_[static_cast<size_t>(p)];
    if (him.touch != 0 && him.frame < him.touch && within(him.action, kDribbles, settled ? 10 : kTraps)) return true;
  }
  const NextPlay& next = state_.next_play;
  return settled && on_pitch(next.player) && level_squared(players_[static_cast<size_t>(next.player)].place, next.place) < 1.0f;
}

void BlockFrame::look(BlockSituation& b) const {
  const MoveMatch& match = s_.match;
  const int32_t own = team_of(s_.player);
  b.player = s_.player, b.opponents = nearest_opponents_to_ball(s_);
  b.owner = on_pitch(match.ball_owner) ? match.ball_owner : 255, b.goalkeeper = match.goalkeepers[static_cast<size_t>(own)];
  b.step = motion_.position - motion_.position_before, b.recent_step = mean_step(body_, 20), b.target = order_.move.target;
  b.gait = s_.players[static_cast<size_t>(s_.player)].gait, b.work = order_.move.kind;
  b.steered = traits_.help.by_user, b.reaction = traits_.reaction, b.height = traits_.height;
  b.side = s_.attack_side, b.own_ball = s_.team_has_ball;
  b.close_only = traits_.help.by_user && traits_.help.level < 3;   // shortcut: it counts for his whole team, but only his own frame knows of the user; tell the others when they defend by themselves
  b.phase = match.phase, b.frame = match.frame, b.rate = match.rate;
  b.touch_kind = match.touch_kind, b.touch_team = on_pitch(match.touch_player) ? team_of(match.touch_player) : 2, b.touch_frame = match.touch_frame;
  b.run_frames = on_pitch(match.ball_owner) ? state_.history.runs.front().frames : match.frame - match.touch_frame;
  b.awaited = !on_pitch(match.ball_owner) && awaited(b.opponents);
}

bool BlockFrame::begins() {
  if (!setting_.blocking.on) return false;
  for (size_t p = 0; p < players_.size(); ++p) {
    if (state_.bodies[p].now.clip < 0) continue;
    const TackleBody him = tackle_body(state_, s_, setting_, static_cast<int32_t>(p));
    const PlayerAction& action = state_.actions[p];
    players_[p] = {.action = him.action, .frame = him.frame, .touch = him.touch, .began = s_.match.frame - action.frames, .ball_use = s_.players[p].ball_use,
                   .feints = him.action == kSkill && action.skill.number == kKickFeint, .facing = him.facing, .kick_way = him.kick_way, .place = him.place, .expected = him.expected};
  }
  look(situation_);
  const std::optional<Block> found = choose_block(situation_, random_);
  if (found) chosen_ = *found;
  return found.has_value();
}

// How much of his clip's way after the touch a dive makes.
float BlockFrame::dive_goes_on() const {
  const float kmh = s_.kmh;
  if (kmh < kRunning || angle(motion_.facing, direction({}, mean_step(body_, 20))) >= kAcross) return math::ramp_up(kmh, 0.0f, kFast) * 0.5f + 1.0f;
  return math::ramp_up(kmh, kFast, kFastest) * 0.5f + 0.5f;
}

// The caller has made it his action already.
void BlockFrame::begin() {
  const anim::AnimationData& data = setting_.animation;
  const float rate = s_.match.rate;
  const BlockMove move = block_move(situation_, chosen_, random_);
  const int32_t frames = move.touch - move.cut;
  action_.block = {.step = 1, .aim = chosen_.aim, .slides_on = move.dives() ? dive_goes_on() : 0.0f};
  action_.touch = 0, action_.dribble.way_before_step = motion_.facing;
  motion_.clip = move.clip, motion_.mirrored = move.mirrored, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = move.clip, .mirrored = move.mirrored, .fade = static_cast<float>(frames) / rate, .from = static_cast<float>(move.cut) / rate};

  const Vec3 aside = math::turned(situation_.step, -motion_.facing);
  const BlockLimits limits = block_limits(move.row, kmh_from(aside.z, rate), kmh_from(aside.x, rate));
  const BallReach wanted{.clip = move.clip, .mirrored = move.mirrored, .ball = chosen_.aim, .turn = move.turn, .frames = frames, .faster = limits.faster, .backwards = limits.backwards,
                         .slower = limits.slower, .to_left = limits.to_left, .to_right = limits.to_right, .sideways_slower = limits.sideways_slower};
  const ReachResult reach = reach_ball(wanted, {motion_.position, motion_.facing, situation_.step, traits_.size(), rate}, data);
  // His last step on the way goes where the clip has it from the way he faces now, not from the one he turns to.
  // shortcut: a ball above the one of the clip lifts him a little further in a jump (0x141EB3830), which kicks and headers do too and the port does not know yet; add it with the headers.
  asked_.glide = BodyOrder::Glide{.to = reach.place, .frames = frames + 1, .first = situation_.step, .last = math::turned(step_at_touch(data, move.clip, move.mirrored, 0, 1.0f, traits_.size(), rate), motion_.facing)};
  asked_.spin = {.to = math::wrapped_degrees(motion_.facing + move.turn), .frames = frames + 1};
  move_body(body_, motion_, asked_, false, performer_);
}

// At the first point where the clip can be left after its touch. At some points the clip has for it he goes on in steps, unless somebody has the ball or play is stopped.
bool BlockFrame::leaves_now() {
  const anim::MotionInfo& info = setting_.animation.info;
  const int32_t clip = motion_.clip, now = s_.clip_frames, over = frame_of(info.ends.at(clip).blend_out);
  if (now >= over) return true;
  if (s_.match.phase == 2 || s_.match.ball_dead) return false;
  const auto cancels = info.cancels.of(clip);
  int32_t leaves = over;
  size_t next = 0;
  if (!cancels.empty()) {
    leaves = frame_of(cancels.front().frame);
    if (leaves < touch() && cancels.size() > 1) leaves = frame_of(cancels[++next].frame);
    for (const auto& step : info.follows.of(clip)) {
      const int32_t from = frame_of(step.frame);
      if (leaves == from) leaves = frame_of(cancels[cancels.size() <= next ? cancels.size() - 1 : std::min(++next, cancels.size() - 1)].frame);
      if (now < from || now >= from + frames_of(4, s_.match.rate) || on_pitch(s_.match.ball_owner) || s_.match.phase != 1) continue;
      const StepOn steps{s_, motion_, order_.move, seconds_played(body_, clip, performer_), body_.now.speed, traits_.help.by_user};
      if (const std::optional<float> way = steps.begin(asked_, 0.3f, 1.0f + 0.1f * math::ramp_up(static_cast<float>(traits_.ball_winning), 40.0f, 99.0f))) {
        motion_.way = *way, action_.block.step = 2;
        return false;
      }
    }
  }
  return now >= leaves;
}

// 0x140728100: from the touch of a dive on.
void BlockFrame::slide_on() {
  const int32_t left = frame_of(setting_.animation.info.ends.at(motion_.clip).blend_out) - s_.clip_frames;
  if (left <= 0) return;
  const Vec3 rest = action_.block.slides_on * way_after_touch(setting_.animation, motion_.clip, motion_.mirrored, traits_.size());
  asked_.glide = BodyOrder::Glide{.to = motion_.position + math::turned(rest, motion_.facing), .frames = left, .first = motion_.position - motion_.position_before, .last = {}};
}

void BlockFrame::play(std::optional<int32_t>& next) {
  const float seconds = seconds_played(body_, motion_.clip, performer_);
  if (action_.block.step == 2) {
    const StepOn steps{s_, motion_, order_.move, seconds, body_.now.speed, traits_.help.by_user};
    if (const StepOn::End over = steps.go_on(asked_); over.now) next = kMoves, action_.speed_class = over.speed_class.value_or(speed_class_ahead(motion_, s_.match.rate));
  } else if (leaves_now()) {
    next = kMoves, action_.speed_class = end();
  } else if (action_.block.step == 1 && action_.block.slides_on > 0.0f && comes_past(touch(), seconds, motion_.play_speed, s_.match.rate)) {
    slide_on();
  }
  if (next) asked_.ends_action();
  if (asked_.clip) motion_.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
  move_body(body_, motion_, asked_, false, performer_);
}

bool BlockFrame::may_leave() const { return action_.block.slides_on == 0.0f && !stays_down(motion_.clip) && s_.clip_frames < touch() / 2; }

int32_t BlockFrame::end() const {
  const float kmh = kmh_from(math::length(motion_.position - motion_.position_before), s_.match.rate);
  return kmh < 5.0f ? 0 : kmh < 8.0f ? 1 : kmh < kFast ? 2 : kmh < kFastest ? 3 : 4;
}

}  // namespace pes::match
