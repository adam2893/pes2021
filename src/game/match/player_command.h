// From the buttons and sticks of a controller to what a player is to do: pad -> command -> order. The computer's decisions enter at the same
// place: a command, or an order of their own.
// Source: PES2021.exe 1.01.00, the think units FreeMove (0x1408B6EF0, 0x1408B6660) and Dribble (0x1408B6BD0, 0x1408B6460, 0x1408B7160) in
// 0x1408AC500, the message 0x140A66210, its reading 0x140519550, the way planner 0x140A76440 / 0x140A75C40 and the paces of 0x142106110.
// fidelity: exact for moving with and without the ball (docs/me/slice-b.md, B4). Not here yet: kicks, traps and skills of the second stick.
#pragma once

#include <array>
#include <cstdint>

#include "match/player_move.h"

namespace pes::match {

// What a user holds in one frame, as plain values: no device and no camera.
struct Stick {
  float direction = 0;  // on the pitch, degrees: 0 along z, 90 along x
  float strength = 0;   // 0 to 1
};
struct Pad {
  enum Button : uint32_t { steady = 1u << 9, modifier = 1u << 10, sprint = 1u << 11, close = 1u << 21 };  // the original's numbers; names of 10 and 21 probable
  uint32_t buttons = 0;
  std::array<Stick, 2> sticks;
  bool holds(Button b) const { return (buttons & b) != 0; }
};

// Kinds of commands, numbered as in the original. Those a user cannot give come from the computer's decisions.
enum class CommandKind : int32_t {
  none = 0,
  walk = 50, jog = 51, run = 52, sprint = 53,
  walk_watching = 54, jog_watching = 55, run_watching = 56, sprint_watching = 57,  // eyes on the ball
  second_stick = 68,
  dribble = 70, dribble_sprint = 71, dribble_steady = 74
};

struct PlayerCommand {
  CommandKind kind = CommandKind::none;
  int32_t degrees = 0;   // whole ones
  int32_t strength = 0;  // 0 to 127
  bool close = false;
  float share() const { return static_cast<float>(strength) / 127.0f; }
};

// What stays of a user's commands from frame to frame.
struct CommandMemory {
  int32_t with_ball = false, stick = 0;  // stick: 0 at rest, 1 just moved, 2 held, 3 let go
  int32_t second_only = false;
  std::array<float, 2> strength_before{};
  int32_t has_way = false;               // the player is on a way given by the commands before
  int32_t late = 0;                      // frames he has gone on without a command
  Vec3 target;
  int32_t speed = 0;
  float kmh = 0;
};
static_assert(sizeof(CommandMemory) == 6 * sizeof(int32_t) + sizeof(Vec3) + 3 * sizeof(float));

// The command of this frame to the player under the cursor.
PlayerCommand command_from(const Pad& pad, bool with_ball, CommandMemory& memory);

// Around the player who gets a command.
struct Commanded {
  Vec3 place;
  Vec3 ball;
  bool with_ball = false;
  int32_t style = 0;  // MoveOrder::style, for a player without the ball
};

// What a player is to do in a frame, whoever decides it.
struct PlayerOrder {
  int32_t action = 2;  // the original's number: 2 moves, 3 moves with his eyes on the ball, 4 dribbles, 5 dribbles steadily
  MoveOrder move;
  bool close = false;  // keeps the ball close (probable)
};
PlayerOrder order_from(const PlayerCommand& command, const Commanded& player, CommandMemory& memory);

// How a player stands and steps without the ball: more upright the further away it is. `before` is his style so far.
int32_t style_at(float squared_to_ball, int32_t before);

}  // namespace pes::match
