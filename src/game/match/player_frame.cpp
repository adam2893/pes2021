#include "match/player_frame.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/ball_reach.h"
#include "match/kick_choice.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kDribblesSteadily = 5;
constexpr int32_t kMostFrames = 255;  // of an action, as the original counts them
constexpr float kReachOfFoot = 0.4f, kReachOfChangedStep = 0.62f, kReachUpwards = 0.5f;  // metres

// 0x1434A2E10: a share of the highest pace for each class of MoveOrder::speed.
constexpr std::array<float, 5> kSpeeds = {0.0f, 0.3f, 0.3f, 0.6f, 1.0f};

// The state of play with what the ball does in this frame.
MoveMatch with_ball(MoveMatch match, const MatchState& state) {
  match.ball_velocity = state.ball_path.published.velocity;
  match.ball_way = direction({}, match.ball_velocity);
  match.ball_owner = state.control.owner;
  match.touch_player = state.control.touch_player, match.touch_frame = state.control.touch_frame;
  return match;
}

// The players as the rules of one of them see them, his nearest opponent first. Who plays no clip is not on the pitch. Left at their defaults: what the
// decisions and duels of the others say (work, holds_up, lunges, down).
void look_around(MoveSituation& s, const MatchState& state) {
  const size_t me = static_cast<size_t>(s.player);
  size_t seen = 0;
  for (size_t p = 0; p < s.players.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    const PlayerMovement& motion = state.motion[p];
    MoveNeighbour& n = s.players[p];
    n.position = motion.position, n.step = motion.position - motion.position_before, n.facing = motion.facing;
    n.kmh = std::max(kmh_from(length(n.step), s.match.rate), MoveNeighbour::kStandingKmh);
    n.way = direction({}, n.expected_step(s.match.rate));
    n.action = state.actions[p].kind, n.clip = motion.clip;
    if ((p < s.opponents.size()) != (me < s.opponents.size()))
      s.opponents[seen++] = {.player = static_cast<int32_t>(p), .distance_squared = level_squared(state.motion[me].position, n.position), .way = direction(state.motion[me].position, n.position)};
  }
  std::sort(s.opponents.begin(), s.opponents.begin() + static_cast<std::ptrdiff_t>(seen), [](const MoveOpponent& a, const MoveOpponent& b) { return a.distance_squared < b.distance_squared; });
}

MoveSituation around(const MatchState& state, int player, const PlayerOrder& order, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const PlayerMovement& motion = state.motion[static_cast<size_t>(player)];
  const PlayerBody& body = state.bodies[static_cast<size_t>(player)];
  const PlayerAction& action = state.actions[static_cast<size_t>(player)];
  MoveSituation s{setting.animation, setting.moving, match, state.ball_path.published};
  s.player = player, s.runner = traits.runner, s.height = traits.height;
  s.runner.work = order.action, s.action = action.kind, s.last_action = action.before, s.speed_class = action.speed_class;
  s.clip_frames = frames_played(body, {setting.animation, traits.runner.body, match.rate});
  if (body.now.run_set != RunSet::none) s.playing_pace = motion.memory.pace;
  s.kmh = kmh_from(level(mean_step(body, 1), {}), match.rate);
  s.attack_side = player < 11 ? 1.0f : -1.0f;
  s.other_goal = direction(motion.position, {s.attack_side * match.pitch.goal.line, 0, 0}), s.own_goal = direction(motion.position, {-s.attack_side * match.pitch.goal.line, 0, 0});
  s.to_line = s.other_goal;
  s.heads_for = order.move.target;
  s.recent_step = mean_step(body, 10);
  const auto placed = [&](const Vec3& joint) { return motion.position + math::turned(joint, motion.facing); };
  s.left_foot = placed(body.stance.left_foot), s.right_foot = placed(body.stance.right_foot), s.head = placed(body.stance.head);
  look_around(s, state);
  return s;
}

void begin_action(PlayerAction& action, int32_t kind, PlayerMovement& motion) {
  action.before = action.kind, action.kind = kind, action.frames = 0;
  if (kind == kDribbles) action.dribble.step = DribbleStep::entering;
  else motion.state = MoveState::entering;
}

// What he is asked to do takes over when the present action lets go of him. Only the owner of the ball dribbles, and he ends that by himself.
void take_action(PlayerAction& action, int32_t asked, PlayerMovement& motion, const MoveSituation& s) {
  if (action.kind == kDribbles) return;
  if (asked == kDribbles || asked == kDribblesSteadily) {
    if (s.match.ball_owner == s.player && may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate)) begin_action(action, kDribbles, motion);
  } else if (asked != action.kind) {   // the ways to move pass into each other
    action.before = action.kind, action.kind = asked;
  }
}

DribbleOrder dribble_order(const PlayerOrder& order) {
  return {.target = order.move.target, .look_at = order.move.look_at, .speed = kSpeeds.at(static_cast<size_t>(order.move.speed)), .work = order.action, .kind = kDribbles};
}

// The foot meets the ball where it is at the end of this frame.
bool reaches_ball(const PlayerMovement& motion, const PlayerAction& action, int32_t touch, const MoveSituation& s) {
  const Vec3 there = motion.position + math::turned(ball_from_body(s.animation, motion.clip, motion.mirrored, touch, s.runner.body), action.dribble.step_way);
  const Vec3 ball = s.ball.point(1).position;
  return level(there, ball) < (action.dribble.step == DribbleStep::changed_step ? kReachOfChangedStep : kReachOfFoot) && std::fabs(there.y - ball.y) < kReachUpwards;
}

PlayerFrame dribble_frame(MatchState& state, const DribbleOrder& order, const PlayerTraits& traits, const MoveSituation& s, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(s.player);
  const float rate = s.match.rate;
  PlayerMovement& motion = state.motion[i];
  PlayerBody& body = state.bodies[i];
  PlayerAction& action = state.actions[i];
  const Performer performer{setting.animation, traits.runner.body, rate};

  DribbleSituation d{.around = s, .constants = setting.dribbling, .abilities = traits.with_ball};
  d.clip_seconds = seconds_played(body, performer), d.clip_speed = body.now.speed, d.touch = action.touch, d.pace = s.playing_pace;
  d.to_goal = level(motion.position, {s.attack_side * s.match.pitch.goal.line, 0, 0});
  d.action_frames = action.frames, d.frames_since = {kMostFrames, kMostFrames};
  d.crossfades = crossfades(body, performer);
  if (body.glide.frame < body.glide.frames) d.glide_extra = body.glide.extra;

  const int32_t touch = action.touch;
  const DribbleResult r = dribble(order, action.dribble, motion, d, state.random[i]);
  PlayerFrame out{.missing = r.missing};
  if (r.leaves_for) {
    action.speed_class = speed_class_after(action.dribble, setting.animation, motion.clip, s.clip_frames, s.kmh, rate);
    begin_action(action, *r.leaves_for, motion);
  }
  if (r.pace) motion.memory.pace = *r.pace;
  if (r.clip) {
    motion.clip = r.clip->clip, motion.mirrored = r.clip->mirrored, motion.play_speed = r.clip->speed, action.touch = 0;
    if (r.clip->run_set != RunSet::none) motion.memory.run_set = r.clip->run_set;
  }
  if (r.shown_clip) motion.clip = *r.shown_clip;
  if (r.touch) action.touch = *r.touch;
  move_body(body, motion, r, false, performer);

  if (r.meets && r.kick && reaches_ball(motion, action, touch, s)) {
    const BallPath& path = s.ball;
    KickRecord kick = dribbled_kick(*r.kick, action.dribble.series, s.player, motion.position, path, s.match.ball_way, rate);
    kick = as_given(kick, solve_kick(kick, {path, setting.ball, setting.world, traits.height / 100.0f}));
    kick.touches = true, kick.action = kDribbles;
    action.dribble.touched = 1;
    draw_next_foot(traits.with_ball.weak_foot_use, traits.with_ball.left_footed, state.random[i]);
    state.kicks[i] = kick;
    state.control = {.owner = s.player, .touch_player = s.player, .touch_frame = s.match.frame + 1};  // the original dates it when the ball has taken it
    out.touches = true;
  }
  return out;
}
}  // namespace

PlayerFrame move_player_frame(MatchState& state, int player, const PlayerOrder& order, const PlayerTraits& traits, const MoveMatch& around_ball, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  PlayerMovement& motion = state.motion[i];
  PlayerAction& action = state.actions[i];
  const MoveMatch match = with_ball(around_ball, state);
  MoveSituation s = around(state, player, order, traits, match, setting);
  take_action(action, order.action, motion, s);
  s.action = action.kind, s.last_action = action.before;

  PlayerFrame out;
  if (action.kind == kDribbles) {
    out = dribble_frame(state, dribble_order(order), traits, s, setting);
  } else {
    const MoveResult asked = move_player(order.move, motion, s, state.random[i]);
    move_body(state.bodies[i], motion, asked, true, {setting.animation, traits.runner.body, match.rate});
  }
  action.frames = std::min(action.frames + 1, kMostFrames);
  if (action.dribble.long_touch_rest != 0) --action.dribble.long_touch_rest;
  return out;
}

PlayerFrame command_player_frame(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder* order) {
  const size_t i = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[i];
  const Vec3 ball = state.ball.now.position;
  Commanded around{.place = motion.position, .ball = ball, .with_ball = state.control.owner == player};
  around.style = style_at(level_squared(motion.position, ball), motion.memory.now.style);
  const PlayerOrder asked = order_from(command, around, state.commands[i]);
  if (order) *order = asked;
  return move_player_frame(state, player, asked, traits, match, setting);
}

PlayerFrame steer_player_frame(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder* order) {
  const PlayerCommand command = command_from(pad, state.control.owner == player, state.commands[static_cast<size_t>(player)]);
  return command_player_frame(state, player, command, traits, match, setting, order);
}

}  // namespace pes::match
