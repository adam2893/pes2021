#include "match/player_frame.h"

namespace pes::match {

void move_player_frame(MatchState& state, int player, const MoveOrder& order, const PlayerTraits& traits, const MoveMatch& match, const MoveSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  PlayerMovement& motion = state.motion[i];
  PlayerBody& body = state.bodies[i];
  const Performer performer{setting.animation, traits.runner.body, match.rate};

  MoveSituation s{setting.animation, setting.constants, match, state.ball_path.published};
  s.player = player, s.runner = traits.runner, s.height = traits.height;
  s.action = s.last_action = s.runner.work = 2;
  s.clip_frames = frames_played(body, performer);
  if (body.now.run_set != RunSet::none) s.playing_pace = motion.memory.pace;
  s.kmh = speed_of_pace(motion.memory.pace, s.runner.body) * 3.6f;
  s.attack_side = player < 11 ? 1.0f : -1.0f;
  s.other_goal = direction(motion.position, {s.attack_side * match.pitch.goal.line, 0, 0}), s.own_goal = direction(motion.position, {-s.attack_side * match.pitch.goal.line, 0, 0});
  s.to_line = s.other_goal;
  s.heads_for = order.target;
  s.recent_step = recent_step(body);
  s.left_foot = s.right_foot = motion.position;
  s.head = motion.position + Vec3{0, traits.height / 100.0f, 0};

  const MoveResult asked = move_player(order, motion, s, state.random[i]);
  move_body(body, motion, asked, true, performer);
  motion.body_facing = motion.facing;
}

PlayerOrder steer_player_frame(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const MoveSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[i];
  const Vec3 ball = state.ball.now.position;
  Commanded around{.place = motion.position, .ball = ball, .with_ball = match.ball_owner == player};
  around.style = style_at(level_squared(motion.position, ball), motion.memory.now.style);
  const PlayerCommand command = command_from(pad, around.with_ball, state.commands[i]);
  const PlayerOrder order = order_from(command, around, state.commands[i]);
  move_player_frame(state, player, order.move, traits, match, setting);
  return order;
}

}  // namespace pes::match
