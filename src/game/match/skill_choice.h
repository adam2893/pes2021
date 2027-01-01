// A player's skill moves with the ball: which movement answers what is asked of him, the step-overs, turns, drags and flicks. Numbers below 44 are
// commands, as the controls give them; the others are the movements themselves ("tricks", 44 to 150), as the computer asks for them.
// Source: PES2021.exe 1.01.00, 0x1407DDD10 with what it calls.
// fidelity: see docs/me/slice-b.md, B8.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

#include "match/kick_motion.h"
#include "match/player_move.h"

namespace pes::match {

inline constexpr int32_t kNoTrick = 151, kFirstTrick = 44, kNoTrickRow = 3045;

// From the section "feint.o" of the game's constant_player.bin; the second flag of "dribble.o" beside them.
struct SkillConstants {
  bool strict = false;        // more is asked of him before some movements, and three commands are off (names from the use); also the switch of the dribble by the table (player_table_dribble.h)
  bool everyone_special = false;  // every player has the movements that one player has for himself
  bool plain_passing = false;     // of dribble.o: passing an opponent is not looked for
};
SkillConstants decode_skill_constants(std::span<const uint8_t> feint, std::span<const uint8_t> dribble);

// What is asked of him.
struct SkillOrder {
  int32_t command = 0;           // the number as the message had it
  int32_t number = kNoTrick;     // to be done: a command or a trick
  bool other_side = false;
  bool undirected = false;       // no direction was given with it
  std::array<uint8_t, 2> unused{};  // no padding: part of the match state
  float aim = 0;
  float strength = 0.5f;
  int32_t touch = 0;             // match frames until the touch; 0: as the clip has it
  int32_t skip_least = 0, skip_most = 0;  // frames that the movement may leave out at its beginning; both 0: by the rules
};

static_assert(std::is_trivially_copyable_v<SkillOrder> && sizeof(SkillOrder) == 32);

// How he moves when it begins; the row of the clip table goes by it.
enum class SkillPace : int32_t { standing = 0, running = 1, sprinting = 2, turning = 3 };

struct SkillChoice {
  int32_t trick = kNoTrick;
  int32_t number = kNoTrick;     // what it answers: the command, or what a combination has drawn for it
  float turn = 0;                // from his front to where it leads
  SkillPace pace = SkillPace::standing;
  int32_t row = kNoTrickRow, column = 0;
  int32_t skipped = 0;           // match frames at the beginning
  float aim = 0;                 // the direction asked for
  int32_t clip = -1;
  bool mirrored = false;
};

// The last combination a command has drawn. Given again in the same direction it brings the same again.
struct SkillDraw {
  int32_t command = 8;           // 0 to 7
  int32_t number = kNoTrick;
  uint8_t other_side = false;
  int8_t column = 18;
  std::array<uint8_t, 2> unused{};  // no padding: part of the match state
};
static_assert(std::is_trivially_copyable_v<SkillDraw> && sizeof(SkillDraw) == 12);

// Beside the movement itself (MoveSituation), what the match and the player's data say.
struct SkillView {
  const MoveSituation& around;
  const SkillConstants& constants;
  uint8_t dribbling = 0;               // ability 23
  uint8_t ball_control = 0;            // 24
  uint8_t weak_foot_use = 0;           // 53, 0 to 3
  bool left_footed = false;            // 52
  bool trickster = false;              // a playing style of his data (name probable)
  uint64_t skills = 0;                 // a bit for each Skill
  uint32_t number = 0;                 // his number in the game's data: some players have movements of their own
  float to_goal = 0;                   // metres to the goal he attacks
  int32_t controls = -1;               // the setting of his controller for skill moves, 0 or 1; -1 without a controller
  // The action he is in.
  int32_t column = 9;                  // of its movement in the clip table
  int32_t step = 0;                    // of that action
  int32_t touch = 0;                   // match frame of its clip in which he plays the ball
  int32_t frames_left = 0;             // of the match, until its clip is over
  int32_t dribble_class = 0;           // in a dribble: how fast he is in it, 1 to 6 (0x1407B3D70, 0x1407C5A40)
  int32_t kick_technique = 13;         // of a kick (KickType::technique); 13 without one
  int32_t last_trick = kNoTrick;       // of the last skill move
  // Action 93 carries the movement and stands in for the action that `around` names.
  struct HandOver {
    bool stands_still = false;         // TableDribbleMemory::counts_as_standing (+3101)
    bool turns = false;                // turns_by_table()
  };
  std::optional<HandOver> hand_over;
  std::optional<Vec3> glide_extra;     // DribbleSituation::glide_extra

  bool has(Skill skill) const { return (skills >> static_cast<int32_t>(skill) & 1) != 0; }
};

// Why there is none, numbered as in the original; from 3 on also the reasons of the fit (ReachResult).
enum SkillMiss : int32_t { kSkillFits = 0, kSkillNotNow = 1, kSkillNoClip = 7, kSkillBlocked = 8, kSkillTooLate = 9, kSkillUntried = 17 };

struct SkillDecision {
  std::optional<SkillChoice> choice;
  int32_t reason = kSkillUntried;
  float play_speed = 1.0f;
  bool goes_on = false;                // no other movement: the step-overs he is in simply go on
};
// `draw` changes also when nothing comes of it.
SkillDecision choose_skill(const SkillOrder& order, const PlayerMovement& motion, const SkillView& view, SkillDraw& draw, MatchRandom& random);

}  // namespace pes::match
