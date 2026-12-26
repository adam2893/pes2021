// A player's first touch of a ball that comes to him: which movement he takes it with, where he then stands and which way he goes on.
// Source: PES2021.exe 1.01.00, 0x14079A470 (the usual trap) with what it calls; the choice of a movement is the class CTrapAnimeInfo.
// fidelity: see docs/me/slice-b.md, B7. The other kinds of traps of the original (0x14079A310, 0x14079B3D0, 0x14079AAE0: behind him, with a
// lift, with a slide...) are not ported.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/kick_motion.h"
#include "match/player_move.h"
#include "match/trap_tables.h"

namespace pes::match {

// From the section "trap.o" of the game's constant_player.bin.
struct TrapConstants {
  struct Limit { float kmh = 0, seconds = 0; };
  // When a player may take the ball with a movement that juggles: it is slower than this, and that long ago somebody has touched it. For a flight that rises above
  // his knees, then for a low one; each for the best and for the worst tight possession.
  struct JuggleLimits {
    Limit high_best, high_worst, low_best, low_worst;
    int32_t applies = 0;
  };
  float fade = 0, fade_share = 0;      // seconds; meaning of the second one not established
  int32_t fixed_fade = 0;
  bool wide_sides = false;             // see TrapRules::ball_range
  bool strict_sides = false;           // the ball has to come from about the direction the movement is made for. Off in the game's own file
  float reach_kmh = 0;                 // meaning not established
  int32_t reaches = 0;                 // whether it counts
  float juggle_seconds = 0;            // without a touch that long ago he does not juggle
  JuggleLimits after_deflection, after_opponent, after_mate;  // the first one: after touches of the kinds 9 to 14
  int32_t judges_juggling = 0;
  float low_ball = 0;                  // metres
  int32_t most_skipped = 0;            // 60ths of a second that a movement may leave out at its beginning,
  int32_t short_skipped = 0;           // and one whose touch comes earlier than that
};
TrapConstants decode_trap_constants(std::span<const uint8_t> section);

// Beside the movement itself (MoveSituation), what the match and the player's data say.
struct TrapView {
  const MoveSituation& around;
  const TrapConstants& constants;
  uint8_t tight_possession = 0;        // ability 24
  uint8_t weak_foot_use = 0;           // 53, 0 to 3
  uint8_t usual_dribbling = 0, usual_possession = 0;  // abilities 23 and 24 as the player's data have them, without his form on the day
  bool trickster = false;              // a playing style of his data (name probable)
  bool left_footed = false;            // 52
  uint64_t skills = 0;                 // a bit for each Skill
  uint32_t number = 0;                 // his number in the game's data: some players have movements of their own
  uint8_t gait = 0;                    // of his present movement: 1 and 5 stand for one without speed (probable)
  int32_t touch = 0;                   // number of the touch that is next in his present clip
  bool steered = false;                // by a controller
  int32_t request_mode = 0;            // of the action request (+20); 5 forbids one of the movements that juggle. Meaning not established
  int32_t dribble_class = 0;           // in a dribble: how fast he is in it, 1 to 5 (0x1407B3D70)
  float clip_seconds = 0;              // his present clip has played
  int32_t task = 0, task_variant = 0;  // of the action request: a KickTask and others
  std::optional<Vec3> glide_extra;     // DribbleSituation::glide_extra
  int32_t flight_kind = 0;             // KickRecord::kind of the kick the ball comes from
  struct Other {                       // what each player is about; the entry of the player himself is not read
    std::array<Vec3, 2> feet;
    int32_t frame = 0, touch = 0;      // of his present clip: played, and of its next touch
    bool blocked = false;              // in a kick: an opponent is in its way
    int32_t frames_to_ball = 9999;     // until he can be at it, as the match estimates it (0x140928120)
    uint8_t height_cm = 180, jump = 0; // abilities 49 and 44
  };
  std::array<Other, 22> others{};

  bool has(Skill skill) const { return (skills >> static_cast<int>(skill) & 1) != 0; }
};

// What the player wants from the touch.
struct TrapOrder {
  float aim = 0;                       // direction he wants to go on, degrees
  int32_t pace_after = 0;              // 0 to 4, as the action request has it
  bool stops = false;                  // he wants to stand with the ball
  bool settled = false;                // a flag of the request; without it he always goes on when he has been running. Name from its use
  bool steady = false, steady_aim = false;         // asked for with the button for a steady dribble; the second one: and into a direction (probable)
  float highest = 0;                   // metres: only a ball that is lower than this; 0 any
};

// A movement for the touch, as the search fills it in.
struct TrapChoice {
  static constexpr int32_t kNoRow = 3045, kNoColumn = 18, kNobody = 255;
  int32_t kind = 14;
  bool from_above = false, from_below = false;     // the ball meets him steeply; see TrapRules::rise_fits
  bool from_above_only = false;        // of kind 2
  bool runs_on = false;                // asked for
  float way_after = 0;
  bool may_juggle = true;
  int32_t row = kNoRow, column = kNoColumn;        // of the clip table
  bool mirrored = false;
  float facing = 0;                    // at the start
  int32_t skipped = 0;                 // of the clip, in 60ths of a second
  std::optional<Vec3> place;           // where he has to be at the touch, when the clips' own way does not lead there
  float turn = 0;                      // of the body beyond the clip's own
  float play_speed = 1.0f, faster = 0; // the clip plays at the sum
  Vec3 step;                           // at the touch
  int32_t contact = 10;                // how the touch meets the ball (TrapRules::meets)
  int32_t pace = 5, pace_after = 3;    // 0 to 4; 0 stays, 1 goes on, 2 runs on
  BallComes comes = BallComes::unknown;
  int32_t height = 6;                  // class of the ball's height, 1 to 5
  bool left = false;                   // the foot the movement is looked for
  float wanted_turn = 0;               // from his front to the way he wants to go on
  float turn_through = 0;              // the same turn taken over the side the ball comes from
  int32_t set = 1;                     // which collection of movements
  float ball_side = 0;                 // from his front to where the ball comes from
  int32_t ball_position = 7;           // where he stands to its way: 0, 1 it comes from behind, 2, 3 from a side, 4 to 6 from ahead
  float ball_kmh = 0;                  // over the ground
  float aim = 0;
  int32_t asked_after = 3;
  Vec3 own_step;                       // in his axes
  float step_share = 1.0f;             // what a movement may keep of it
  float highest = 10.0f;               // metres of the ball at the touch
  struct Opponent {                    // the nearest one, seen from the place of the touch
    int32_t player = kNobody;
    float distance = -1.0f, seconds = -1.0f;
    float side = 0, facing = 0, own_side = 0;
    Vec3 position;
    bool near(float within) const { return player <= 21 && seconds < within; }
  } opponent;
  bool stops = false, settled = false, steady = false, steady_aim = true;          // TrapOrder
  float since_touch = 0;               // seconds
  bool own_touch = true;               // the last one
  int32_t list = 0;                    // of the lists of rows
};

// The usual first touch: the movement he takes the ball with, or why there is none (TrapMiss). 0x14079A470
// Not ported: a touch out of a stagger (action 16), which has movements of its own (0x14079AFD0).
struct TrapDecision {
  std::optional<TrapChoice> choice;
  int32_t reason = 0;
};
TrapDecision choose_trap(const PlayerMovement& motion, const TrapView& view, const TrapOrder& order);

}  // namespace pes::match
