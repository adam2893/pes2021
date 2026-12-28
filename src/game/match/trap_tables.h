// The movements for a first touch: which rows of the clip table belong to which situation, and what is particular to single clips. The numbers exist only in
// the executable; everything else about the clips comes from the game's files (formats/anim/motion_info.h).
// Source: PES2021.exe 1.01.00, see trap_tables.cpp, which src/tools/me/trap_tables.py writes.
// fidelity: exact, read from or run in the original. The names are ours.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace pes::match {

// How the ball comes to the player (+108 of the original's choice of a movement).
enum class BallComes : int32_t {
  ahead = 0,        // towards his front or from behind along his way
  fast = 4,         // the last chance to stop a hard ball
  to_side_7 = 7, to_side_9 = 9,  // across his way, passing on one side or the other
  slow = 11,        // hardly moves, or moves with him
  dribble = 14,     // of the dribble's own touches, not ported
  unknown = 21
};

// The rows of the clip table that fit, in lists to be tried one after the other.
class TrapRowLists {
 public:
  TrapRowLists() = default;
  TrapRowLists(int32_t group, int32_t height) : group_(group), height_(height) {}
  int32_t size() const;
  std::span<const int16_t> operator[](int32_t list) const;  // the first one when there is none with this number

 private:
  int32_t group_ = -1, height_ = 0;
};
// `left`: the foot he is to take it with; `set` 0 to 2: three collections, of which 1 is the usual one; `pace` 0 to 4 of the player, `pace_after` 0 stays, 1 goes on, 2 runs on; `height` 0 to 5 of the
// ball, 0 any. 0x140854A70
TrapRowLists trap_rows(BallComes comes, bool left, int32_t set, int32_t pace, int32_t pace_after, int32_t height);

// Properties of single clips. The names say how the rules use them.
enum class TrapClipFlag : int32_t {
  juggles,                // 0x140852850: only when a flag of the situation allows it
  not_from_above,         // 0x1408522C0 (inverted): not when the ball falls steeply
  needs_skill,            // 0x140851980: only for players with skill 4
  needs_room,             // 0x140852240 (inverted): not with an opponent nearer than one second
  stands,                 // 0x140851BE0
  stretches,              // 0x1408514C0
  ball_from_above, ball_level, ball_from_below  // 0x1408530E0 to 0x140854080: how the touch meets a ball that rises or falls
};
bool is_trap_clip(int32_t clip, TrapClipFlag flag);

// How far off the ball may be at the touch, metres, of clips that have their own: two to the sides (they change places in a mirrored clip), above, below
// (probable), ahead, behind. 0x140849D70
std::optional<std::array<float, 6>> trap_ball_margins(int32_t clip);
// How much his speed may change for the clip, km/h: to the sides (they change places), sideways slower, ahead slower, faster, backwards (order probable).
// 0x140864720
std::optional<std::array<float, 6>> trap_pace_margins(int32_t clip);
struct TrapTurnRange {
  float left = 0, right = 0;  // most degrees to turn beyond the clip; they change places in a mirrored clip
};
std::optional<TrapTurnRange> trap_turn_range(int32_t clip);  // 0x140854BE0
struct TrapLength {
  enum class When : uint8_t { always, not_in_dribble, in_dribble };
  When when = When::always;
  float metres = 0;
  bool alone = false;         // the length itself; otherwise added to the general one
};
std::optional<TrapLength> trap_length(int32_t clip);         // 0x140855230

}  // namespace pes::match
