#include "match/match_frame.h"

#include "match/block_choice.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_tackle.h"

namespace pes::match {

void begin_frame(MatchState& state) {
  ++state.frame;
  state.ball_path.publish();
  state.ball_report.publish();
  state.kicks.fill({});
  state.ball.resting = state.held_ball.held;  // as the last frame left it (0x1408724A0), before the players say more
}

int32_t kind_of_contact(int32_t part, int32_t action, int32_t limb) {
  constexpr int32_t kBlocked = 10, kSlid = 11, kTackled = 12, kHit = 13;
  if (part < 1 || part > 6) return kHit;
  if (slides(action)) return kSlid;
  const bool with_it = limb >= 1 && limb <= 6 && (limb <= 3) == (part <= 3);
  return with_it && action == kTackles ? kTackled : with_it && action == kBlock ? kBlocked : kHit;
}

int32_t touched_part(const Ball& ball, const BallControl& control) {
  constexpr int32_t kCaught = 8;
  if (control.touch_kind == kCaught || !on_pitch(control.touch_player)) return BallControl::kNoPart;
  return ball.body_player == control.touch_player ? ball.body_detail : 0;
}

namespace {
// Who or what the ball has met in this frame touched it last. 0x140A17B30
// Level speed, km/h, of a velocity as the record of a touch keeps it: in sixteenths of a metre per second. 0x140A6CC80, 0x140A6CBD0
float recorded_speed(const Vec3& velocity) {
  const auto kept = [](float v) { return static_cast<float>(static_cast<int32_t>(std::clamp(v * 16.0f, -32768.0f, 32767.0f))) * 0.0625f; };
  return std::sqrt(square(kept(velocity.x)) + square(kept(velocity.z))) * 3.6f;
}

void note_contact(MatchState& state, const AroundBall& around) {
  constexpr int32_t kSlid = 11, kObstacle = 14;
  const BallReport& ball = state.ball_report.next;
  if (ball.cause != FlightCause::Contact || !ball.collided) return;
  BallControl& control = state.control;
  const int32_t now = static_cast<int32_t>(state.frame) + 1;
  int32_t kind = kObstacle;
  if (on_pitch(ball.body_player)) {
    const PlayerAtBall& him = around.players[static_cast<size_t>(ball.body_player)];
    kind = kind_of_contact(ball.body_detail, him.action, him.limb);
    if (control.touch_player == ball.body_player && control.touch_kind == kind && (kind == kSlid || now - control.touch_frame < 3)) return;   // still the same touch
  }
  control.touch_player = ball.body_player, control.touch_frame = now, control.touch_kind = kind;
  control.touch_change = std::fabs(recorded_speed(state.ball_path.next.velocity) - recorded_speed(ball.last_velocity));
}
}  // namespace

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
    // The original does the next while it draws the ball (0x14086D570), and the next frame goes on from there.
    if (on_pitch(ball.body_player)) state.ball_report.next.at_hips = at_hips(contacts, ball.body_player, around.hips[static_cast<size_t>(ball.body_player)]);
    note_contact(state, around);
    if (state.control.touch_frame == static_cast<int32_t>(state.frame) + 1) state.control.touch_part = touched_part(ball, state.control);
    if (around.play_step != kBallAtNewPlace && !around.ball_hidden) ball.now.rotation = normalised(ball.now.rotation);
  }
}

}  // namespace pes::match
