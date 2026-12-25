// From pad to order, without game data: when a command counts, what stays of it, and how fast it asks the player to go.
#include <cmath>
#include <cstdio>

#include "match/player_command.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
Pad stick(float direction, float strength, uint32_t buttons = 0) { return {buttons, {Stick{direction, strength}, Stick{}}}; }
PlayerOrder frame(CommandMemory& m, const Pad& pad, const Commanded& player) { return order_from(command_from(pad, player.with_ball, m), player, m); }
bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
}  // namespace

int main() {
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
