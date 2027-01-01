// Which movement a goalkeeper saves a ball with: the rows of the game's table that fit the place, by how far, how high and how far ahead of him the ball is.
// Source: PES2021.exe 1.01.00, 0x14081FF70 (the pick), 0x140820C80, 0x140820CF0, 0x14081FF10 (a clip's row), table 0x14348DAC0 (save_table.cpp).
// fidelity: exact against the original function run in the emulation oracle, with made-up places.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "formats/anim/motion_info.h"
#include "match/pitch_math.h"

namespace pes::match {

// Where a ball is for a goalkeeper, in steps.
struct SaveClass {
  int32_t reach = 0;   // to his side: 0 at his body, up to 5 as far as he can dive
  int32_t height = 0;  // part of the body (body_height.h)
  int32_t depth = 0;   // 0 behind him, 1 beside him, 2 ahead (names probable)
  bool stretched() const { return reach >= 2; }   // the original marks his action with it (flag 0x10)
  bool operator==(const SaveClass&) const = default;
};

struct SaveClip {
  int32_t clip;
  uint8_t group;                       // 1 to 52: what kind of save. Only the numbers are known
  uint8_t reach, height, depth;        // as SaveClass
  float near_x, near_z, far_x, far_z;  // where the ball may be, metres in his axes for a player of 180 cm
  std::array<int8_t, 3> hands_apart;   // from his other hand to the one the movement means, 1/80 metre in his axes, not mirrored
  uint8_t ends;                        // how it ends, 0 to 8: SaveFrame::ending. Read by 0x14081FC20
};
std::span<const SaveClip> save_clips();
const SaveClip* save_clip(int32_t clip);  // its first row
int32_t save_ends(int32_t clip);          // SaveClip::ends, or what the original has for this movement instead; 8 for one that is no save
bool is_down_clip(int32_t clip);          // a movement on the ground or up from it (probable). 0x14081FEE0

// What the search has found out about the save (save_choice.h). The numbers are the original's bits; the names say how the rules use them.
enum class SaveFlag : int32_t {
  high_ahead = 2,      // a high ball that he meets more than two body lengths ahead of him
  late_block = 3,         // the work "block late", number 72: a shot from so near that he can only throw himself at it (probable)
  moves = 4,           // faster than 8 km/h
  special = 5,         // a hardly moving high ball early in the match, or one certain player. Meaning not established
  quick_ball = 6,      // low, at the body and quicker than the limit of the game's constants
  very_slow_ball = 7,  // below 20 km/h
  opponent_near = 8,   // when he meets the ball
  mirrored = 10,       // the dive goes to his left
  marked = 11,         // SeenBall::marked
  at_his_feet = 12,    // the ball has just been played, straight at him
  on_list = 13,
  on_his_way = 15,     // hardly turns
  sidesteps = 16,
  runs_across = 17,    // fast to one side
  turns_first = 18,    // to a new facing. Such a dive is never of the longest kind
  slow_aside = 19,
  slanting = 20,       // the ball comes from ahead but is met between 30 and 60 degrees off his front
  at_feet = 21,        // breaks off a run to throw himself at the ball
  out_of_run = 22,     // breaks off a run for the save
  goes_on = 23,        // the save grows out of the movement he is in, on the same side
  parries_low = 24,    // only from the ground, SaveSituation::low_parry
  from_ground = 25,    // he is still down after something else
  close = 28,          // the ball is to be taken at once
  no_time = 29,
  ball_behind = 31,
  turns_away = 33,     // there is time to turn first
  looks_away = 34,     // his trunk is turned more than 60 degrees away from his front
  found = 35,
  faces_own_goal = 36,
  slow_ball = 37,      // below 40 km/h
};
constexpr uint64_t bit(SaveFlag f) { return uint64_t{1} << static_cast<int32_t>(f); }
constexpr bool has(uint64_t flags, SaveFlag f) { return (flags & bit(f)) != 0; }

struct SaveQuery {
  const anim::MotionInfo& info;
  int32_t group = 0;
  SaveClass wanted;
  Vec3 place;              // of the ball when he meets it, metres in his axes
  float ball_ahead = 0;    // of him now, metres
  float body = 1.0f;       // height / 180 cm
  uint64_t flags = 0;
  int32_t frames = 0;      // of the match until he meets it
  bool late_block = false;    // the last kick was one (restart kind 6; name probable)
  float rate = 54.0f;
};
struct SavePick {
  std::optional<SaveClip> clip;  // whose room holds the ball
  int32_t nearest = anim::kNoClip;     // the one whose hands come closest, also without the room; the same as `clip` if there is one
  Vec3 off;                      // from its hands to the ball, metres for a player of 180 cm
};
SavePick pick_save(const SaveQuery& query);

}  // namespace pes::match
