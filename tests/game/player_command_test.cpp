// From pad to order, without game data: when a command counts, what stays of it, and how fast it asks the player to go.
#include <cmath>
#include <cstdio>

#include "match/pitch_math.h"
#include "match/player_command.h"
#include "match/player_dribble.h"
#include "match/skill_choice.h"
#include "match/skill_gestures.h"
#include "match/skill_order.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
Pad stick(float direction, float strength, uint32_t buttons = 0) { return {buttons, {Stick{direction, strength}, Stick{}}}; }
PlayerOrder frame(CommandMemory& m, const Pad& pad, const Commanded& player) { return order_from(command_from(pad, player.with_ball, m), player, m); }
bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

// Two made-up gestures: the second stick pushed to one side and back while the steady button is held (both sides), and the stick turned half a round.
void gestures() {
  using Gesture = SkillGesture;
  using Kind = Gesture::Kind;
  const SkillGestures list{{{17, true, {{.buttons = Pad::steady, .kind = Kind::press}, {.stick = 1, .kind = Kind::push_pull, .most_frames = 16, .way = -90, .low = -60, .high = 60, .strength = 0.8f}}},
                            {20, false, {{.stick = 1, .kind = Kind::circle_begins, .low = -50, .high = 50, .strength = 0.8f}, {.stick = 1, .kind = Kind::circle_left, .most_frames = 60, .way = 180, .low = -45, .high = 45, .strength = 0.8f}}}},
                           {}};
  PadHistory held;
  SkillSearch search;
  SkillMoment moment{.facing = 30, .ball_near = true};
  const auto second = [&](float direction, float strength, uint32_t buttons = 0) {
    held.add({buttons, {Stick{}, Stick{direction, strength}}});
    return skill_command_from(held, list, moment, {}, search);
  };
  for (int n = 0; n < 20; ++n) CHECK(!second(0, 0, Pad::steady));
  for (int n = 0; n < 4; ++n) CHECK(!second(300, 1, Pad::steady));   // 90 degrees to the side; the stick has to come back
  auto found = second(0, 0, Pad::steady);
  CHECK(found && found->kind == CommandKind::skill && found->skill == 17 && !found->other_side && found->degrees == 300 && found->strength == 127);
  CHECK(!second(0, 0, Pad::steady));                                 // once
  for (int n = 0; n < 4; ++n) CHECK(!second(120, 1, Pad::steady));
  found = second(0, 0, Pad::steady);
  CHECK(found && found->skill == 17 && found->other_side && found->degrees == 120);
  for (int n = 0; n < 17; ++n) CHECK(!second(300, 1, Pad::steady));
  CHECK(!second(0, 0, Pad::steady));                                 // out for too long
  const auto fresh = [&] {
    held = {}, search = {};
    for (int n = 0; n < 20; ++n) CHECK(!second(0, 0));
  };
  const auto round = [&](float eighth) {
    fresh();
    for (int n = 0; n <= 4; ++n) CHECK(!second(pes::math::wrapped_degrees(30 + eighth * static_cast<float>(n)), 1));
    return second(0, 0);
  };
  fresh();
  for (int n = 0; n < 4; ++n) CHECK(!second(300, 1));
  CHECK(!second(0, 0));                                              // without the button

  found = round(45);
  CHECK(found && found->skill == 20 && found->degrees == 210);       // the way is where the stick was last
  found = second(0, 0);
  CHECK(found && found->skill == 20);                                // it counts until its time is over
  CHECK(!round(-45));                                                // the wrong way round
  moment.left_footed = true;
  found = round(-45);
  CHECK(found && found->skill == 20 && !round(45));                  // mirrored for the left foot
}

// An order for a kick or a skill move waits for the ball: does he go on as he runs, or does the stick count?
void waiting() {
  BallPath ball;
  const auto lies_at = [&](const Vec3& place, const Vec3& speed) {
    ball.velocity = speed;
    for (size_t n = 0; n < ball.points.size(); ++n) ball.points[n].position = place + (static_cast<float>(n) / 54.0f) * speed;
  };
  lies_at({1.5f, 0.11f, 0}, {4, 0, 0});
  WaitingOwner player{.step = {0.06f, 0, 0}, .facing = 90, .height = 1.8f, .on_way = true};
  CHECK(goes_on_waiting(player, ball, 54));
  player.on_way = false;
  CHECK(goes_on_waiting(player, ball, 54));                          // the ball rolls away from him
  lies_at({1.5f, 0.11f, 0}, {-4, 0, 0});
  CHECK(!goes_on_waiting(player, ball, 54));                         // and towards him
  player.on_way = true, player.facing = 60, player.slows_down = true;
  CHECK(!goes_on_waiting(player, ball, 54));                         // slows down across his facing
  player.slows_down = false, player.in_skill_move = true;
  CHECK(!goes_on_waiting(player, ball, 54));
  player.in_skill_move = false, lies_at({0.8f, 0.9f, 0}, {1, 0, 0});
  CHECK(!goes_on_waiting(player, ball, 54));                         // a slow ball in the air beside him

  PlayerOrder order{.action = 2, .close = true, .manner = 2};        // on his way: 5 m along it, at a run or a sprint
  constexpr PitchMeasures kPitch{.goal = {.line = 52.5f, .half_width = 3.66f}, .half_width = 34};
  ask_to_go_on(order, {1, 0, 2}, 90, false, kPitch);
  CHECK(order.action == 4 && !order.close && order.manner == 2 && order.move.speed == 3 && near(order.move.kmh, 16) && near(order.move.target.x, 6) && near(order.move.target.z, 2));
  ask_to_go_on(order, {1, 0, 2}, 0, true, kPitch);
  CHECK(order.move.speed == 4 && near(order.move.kmh, 28) && near(order.move.target.x, 1) && near(order.move.target.z, 7));

  CHECK(style_at(4, 1, false, false) == 1 && style_at(17, 1, false, false) == 1 && style_at(17, 2, false, false) == 2 && style_at(37, 1, false, false) == 2 && style_at(60, 1, true, false) == 1);
  CHECK(style_at(82, 2, false, false) == 3 && style_at(82, 2, true, false) == 2 && style_at(50, 3, false, false) == 3 && style_at(50, 2, false, false) == 2);
  CHECK(style_at(24, 2, false, true) == 0 && style_at(25, 2, false, true) == 2 && style_at(30, 1, true, true) == 1);   // out of a press

  // His side defends the goal at -52.5; the ball is 10 m in front of him, further up the pitch.
  Watcher w{.place = {0, 0, 0}, .target = {-5, 0, 0}, .ball = {10, 0, 0}, .ball_soon = {10, 0, 0}, .next_play = {10, 0, 0}, .owned = true, .near = 10};
  CHECK(watches_ball(w) == Watches::yes);                      // back, between the ball and his goal
  w.target = {5, 0, 0};
  CHECK(watches_ball(w) == Watches::yes);                      // towards a ball that is near
  w.ball = w.ball_soon = w.next_play = {11, 0, 0};
  CHECK(watches_ball(w) == Watches::no);                       // and towards one further away
  w.target = {0, 0, 5};
  CHECK(watches_ball(w) == Watches::unsettled);                // across the pitch
  w.place = {20, 0, 0}, w.target = {15, 0, 0};
  CHECK(watches_ball(w) == Watches::unsettled);                // back, but the ball is nearer to the goal than he
  w.next_play = {5, 0, 0}, w.ball_soon = {10.5f, 0, 0}, w.side = -1, w.target = {15, 0, 0};
  CHECK(watches_ball(w) == Watches::no);                       // up the pitch for the other side, too far from the next play
  w.place = {0, 0, 0}, w.target = {5, 0, 0}, w.ball_soon = {11.5f, 0, 0}, w.next_play = {20, 0, 0};
  CHECK(watches_ball(w) == Watches::no);                       // after a ball that runs away from him

  // Into a goal and off the pitch. The circle behind a post reaches half a metre in front of the line.
  const auto sent = [&](Vec3 from, float way) { Vec3 to = from; go(to, way, 5); return kept_out_of_goals(from, to, kPitch); };
  const auto is = [](const Vec3& a, float x, float z) { return std::fabs(a.x - x) < 0.01f && std::fabs(a.z - z) < 0.01f; };
  CHECK(is(sent({30, 0, 0}, 90), 35, 0) && is(sent({51, 0, 20}, 90), 54, 20) && is(sent({0, 0, -33}, 180), 0, -35.5f));
  CHECK(is(sent({49, 0, 3.66f}, 90), 52, 3.66f) && is(sent({-49, 0, 3.66f}, 270), -52, 3.66f));   // straight at the middle of the circle: he stops at its edge
  CHECK(is(sent({53, 0, 3.66f}, 90), 53, 3.66f));                    // inside it he goes no further,
  CHECK(is(sent({53, 0, 3.66f}, 140), 53, -1.34f));                  // or along the line,
  CHECK(is(sent({53, 0, 3.66f}, 270), 48, 3.66f));                   // or out of it

  CHECK(clip_of_run(RunSet::adjust, 0.2f) == 3144 && clip_of_run(RunSet::adjust, 0.3f) == 3145 && clip_of_run(RunSet::adjust, 0.9f) == 3133);
  CHECK(clip_of_run(RunSet::near_ball_sprint, 0.5f) == 2882 && clip_of_run(RunSet::near_ball_sprint, 1) == 3142 && clip_of_run(RunSet::normal, 0.5f) == 3077);

  CHECK(!skill_order_ends({.number = 17}, {.action = 4, .own_touch = true}) && skill_order_ends({.number = 17}, {.action = 18, .trick = 63}) && skill_order_ends({.number = 3}, {.action = 4, .own_trap = true}));
  CHECK(!skill_order_ends({.number = 14}, {.action = 4}) && skill_order_ends({.number = 14}, {.action = 4, .own_touch = true}) && skill_order_ends({.number = 16}, {.action = 4, .walks_on = false}));
}
}  // namespace

int main() {
  gestures();
  waiting();
  CommandMemory m;
  Commanded player{.place = {10, 0, 0}};
  PlayerOrder o = frame(m, stick(90.9f, 1), player);
  CHECK(o.action == 2 && o.move.kind == 2 && o.move.speed == 3 && near(o.move.kmh, 18) && near(o.move.target.x, 15) && !o.move.look_elsewhere);
  o = frame(m, stick(90, 0.6f), player);
  CHECK(o.move.speed == 2 && near(o.move.kmh, 12.375f));
  o = frame(m, stick(90, 0.6f, Pad::sprint), player);
  CHECK(o.move.speed == 4 && near(o.move.kmh, 31));
  o = frame(m, stick(90, 1, Pad::steady), player);
  CHECK(o.action == 3 && o.move.look_elsewhere && near(o.move.kmh, 18));

  player.place.x += 0.03f;  // the target stays until it would lie 3.75 cm further
  CHECK(near(frame(m, stick(90, 1), player).move.target.x, 15));
  player.place.x += 0.03f;
  CHECK(near(frame(m, stick(90, 1), player).move.target.x, 15.06f));
  for (int i = 0; i < 4; ++i) CHECK(frame(m, {}, player).move.speed == 3);  // goes on for four frames after the stick is let go
  o = frame(m, {}, player);
  CHECK(o.move.speed == 0 && near(o.move.target.x, player.place.x));

  player.with_ball = true;  // the first frame of a dribble gives nothing, and he stops at once
  CHECK(frame(m, stick(0, 1), player).move.speed == 0);
  o = frame(m, stick(0, 0.2f), player);
  CHECK(o.action == 4 && o.move.kind == 3 && o.move.style == 7 && near(o.move.kmh, 16) && near(o.move.target.z, 5));
  CHECK(near(frame(m, stick(0, 1, Pad::sprint | Pad::close), player).move.kmh, 28) && command_from(stick(0, 1, Pad::close), true, m).close);
  CHECK(frame(m, {}, player).move.speed == 0);
  Pad second{0, {Stick{}, Stick{45, 1}}};
  CHECK(command_from(second, true, m).kind == CommandKind::dribble_steady && command_from(second, true, m).degrees == 45);
  second.buttons = Pad::steady;  // with that button the second stick does not move him
  CHECK(command_from(second, true, m).kind == CommandKind::none);

  std::printf("player_command: %s\n", fails ? "FAILED" : "passed");
  return fails != 0;
}
