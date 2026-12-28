#include "match/match_frame.h"

namespace pes::match {

void begin_frame(MatchState& state) {
  ++state.frame;
  state.ball_path.publish();
  state.ball_report.publish();
  state.kicks.fill({});
  state.ball.resting = state.held_ball.held;  // as the last frame left it (0x1408724A0), before the players say more
}

void finish_ball_frame(MatchState& state, const Stadium& stadium, const AroundBall& around) {
  Ball& ball = state.ball;
  const BallPath& path = state.ball_path.published;
  begin_ball_frame(ball);
  advance_ball(ball, state.ball_path.next, stadium.ball, stadium.world, around.pace, around.controlled);

  // The original's list has the newest contact first.
  std::vector<Contact> contacts(around.bodies.begin(), around.bodies.end());
  const std::vector<Contact> rods = find_body_contacts(state.ball_body, ball.now.position, around.rods, stadium.world.steps_per_second);
  const std::vector<Contact> obstacles = find_contacts(state.ball_body, ball.now.position, stadium.solids);
  state.ball_body = ball.now.position;
  contacts.insert(contacts.end(), rods.begin(), rods.end());
  contacts.insert(contacts.end(), obstacles.rbegin(), obstacles.rend());
  resolve_contacts(ball, {.path = state.ball_path.next, .world = stadium.world, .goal = stadium.pitch.goal, .contacts = contacts, .limbs = around.limbs,
                          .match_runs = around.play_step >= kPlay, .holder = around.holder,
                          .holder_action = around.holder == kNoPlayer ? uint8_t{0} : around.players[static_cast<size_t>(around.holder)].action});
  // shortcut: the original's physics engine lets its own copy of the ball bounce, a few centimetres from here. Only the search of the next frame
  // sees that; port the bounce when such a frame matters.
  if (!obstacles.empty() || !rods.empty()) state.ball_body = ball.now.position;
  if (around.in_scene) state.ball_body = *around.in_scene;   // put there, not moved there

  follow_goal_line(ball, path, state.ball_report.published, stadium.pitch, stadium.net, stadium.world.steps_per_second);
  if (around.play_step == kSceneRunsOut && !around.scene_moves_ball) state.held_ball = {};  // forgotten with the landings
  if (rest_of_frame_runs(state.ball_path.next, around.play_step, around.scene_moves_ball, around.stopped)) {
    const TouchSetting touch{.path = path, .constants = stadium.ball, .world = stadium.world, .kicks = state.kicks, .players = around.players, .last = around.last_touch,
                             .match_frame = state.frame, .first_team = around.first_team, .late_touches = around.late_touches};
    BallFrameSetting rest{.touch = touch, .pitch = stadium.pitch, .situation = around.situation, .surface = stadium.surface, .in_scene = around.in_scene};
    if (state.held_ball.held) rest.in_hands = state.held_ball.place;
    control_ball(ball, state.ball_path.next, state.ball_report.next, rest);
    // The original does this while it draws the ball (0x14086D570), and the next frame goes on from there.
    if (around.play_step != kBallAtNewPlace && !around.ball_hidden) ball.now.rotation = normalised(ball.now.rotation);
  }
}

}  // namespace pes::match
