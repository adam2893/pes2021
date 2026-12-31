// A player's first touch of a ball that comes to him: which movement he takes it with, where he then stands and which way he goes on.
// Source: PES2021.exe 1.01.00, 0x14079A470 (the usual trap) with what it calls; the choice of a movement is the class CTrapAnimeInfo.
// fidelity: see docs/me/slice-b.md, B7. The other kinds of traps of the original (0x14079A310, 0x14079B3D0, 0x14079AAE0: behind him, with a
// lift, with a slide...) are not ported.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_parts.h"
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
  // How long after the touch he waits before another action takes over. Off in the game's own file.
  struct Leaving {
    int32_t from_touch = 0;            // counts from the touch, else from the frame in which the clip may be left
    float kicks = 0, others = 0;       // seconds
    int32_t applies = 0;
  };
  // The later end of the movement for a player with little tight possession, 60ths of a second.
  struct GoingOn {
    int32_t later = 0, latest = 0;     // added at most, and the latest after the touch
    int32_t to = 0, from = 0;          // abilities: with the first one nothing is added, with the second one all of it
  };
  TrapRelease release;
  float fade = 0, fade_share = 0;      // of the time to the touch: the crossfade into long movements and into the others,
  int32_t fixed_fade = 0;              // if this is set
  Leaving leaving;
  int32_t leaves_jump = 0;             // 60ths of a second after he has jumped during which he may still leave
  GoingOn going_on;
  // For so many seconds after the last touch nobody takes the ball (take_ball.cpp): a mate's pass, a shot, one above 80 km/h, any other touch.
  // `owned`: for so long an opponent leaves it to the player who has it.
  struct Waiting { float owned = 0, after_mate = 0, after_shot = 0, after_fast_shot = 0, after_others = 0; } waiting;
  // The ball has just come off somebody else and is not slow: he stops it, unless he looks where he wants to go (trap_order.cpp).
  struct Rebound {
    float seconds = 0;                 // since that touch
    int32_t passes_too = 0;            // also after a pass of his own team
    float running_degrees = 0;         // meant for one who runs fast. Without effect: the original compares metres in a frame with 48.6 (0x1409FBE84)
    float degrees = 0;                 // how far off his front the way may be; less than 0 in the game's own file, so that he always stops it
    int32_t applies = 0;
  } rebound;
  // Where the touch sends the ball (trap_touch.cpp).
  struct Touch {
    // Metres, for a player who stands or walks, runs, sprints; each for one who runs on, stays, goes on (TrapChoice::pace_after 2, 0, 1).
    struct ByPace { float runs_on = 0, stays = 0, goes_on = 0; };
    float control = 1.0f;              // share of his ability that counts for his mistake
    float weak_foot_loss = 0;          // of tight possession, for the weaker foot with the worst accuracy
    int32_t later = 0;                 // 60ths of a second after the movement's end at which the ball is to be at the place
    ByPace sprinting, walking, running;
    struct Single { float asked_long = 0, asked_runs_on = 0, metres = 0; int32_t applies = 0; } single;  // one length for all paces. Off in the game's own file
    struct Factor { float most = 0, least = 0, share = 1.0f; } asked_long, asked_runs_on;               // the length times this, within these limits
    ByPace chasing;                    // when he goes for the ball at once
  } after_touch;
  // When an opponent who has the ball at his feet keeps another from taking it with a trap (self_tackle.cpp): it hardly rises or falls, is lower than this, and further away than that.
  struct Contested { float height = 0, metres = 0, kmh_up = 0; int32_t applies = 0; } contested;
  bool wide_sides = false;             // see TrapRules::ball_range
  bool strict_sides = false;           // the ball has to come from about the direction the movement is made for. Off in the game's own file
  float reach_kmh = 0;                 // meaning not established
  int32_t reaches = 0;                 // whether it counts
  float juggle_seconds = 0;            // without a touch that long ago he does not juggle
  JuggleLimits after_deflection, after_opponent, after_mate;  // the first one: after touches of the kinds 9 to 14
  int32_t judges_juggling = 0;
  int32_t always_reaches = 0;          // draws a foot to the ball also in a movement without a touch
  float low_ball = 0;                  // metres
  int32_t most_skipped = 0;            // 60ths of a second that a movement may leave out at its beginning,
  int32_t short_skipped = 0;           // and one whose touch comes earlier than that
};
TrapConstants decode_trap_constants(std::span<const uint8_t> section);

// Beside the movement itself (MoveSituation), what the match and the player's data say.
struct TrapView {
  const MoveSituation& around;
  const TrapConstants& constants;
  uint8_t ball_control = 0;            // ability 24
  uint8_t weak_foot_use = 0;           // 53, 0 to 3
  uint8_t usual_dribbling = 0, usual_control = 0;  // abilities 23 and 24 as the player's data have them, without his form on the day
  bool trickster = false;              // a playing style of his data (name probable)
  bool left_footed = false;            // 52
  uint64_t skills = 0;                 // a bit for each Skill
  uint32_t number = 0;                 // his number in the game's data: some players have movements of their own
  float facing_before = 0;             // his front when he took the present movement (DribbleMemory::way_before_step)
  uint8_t gait = 0;                    // of his present movement: 1 and 5 stand for one without speed (probable)
  int32_t touch = 0;                   // number of the touch that is next in his present clip
  bool steered = false;                // by a controller
  int32_t request_mode = 0;            // of the action request (+20); 5 forbids one of the movements that juggle. Meaning not established
  int32_t dribble_class = 0;           // in a dribble: how fast he is in it, 1 to 5 (0x1407B3D70)
  float clip_seconds = 0;              // his present clip has played
  int32_t task = 0, task_variant = 0;  // of the action request: a KickTask and others
  std::optional<Vec3> glide_extra;     // DribbleSituation::glide_extra
  Vec3 push;                           // how far others have pushed him in the last frame
  int32_t flight_kind = 0;             // KickRecord::kind of the kick the ball comes from
  bool ball_diverted = false;          // Ball::collided, hit_goal or kicked: it is on another way than in the frame before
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
  bool steady = false;                 // asked for with the button for a steady dribble
  bool aimed = false;                  // a direction is asked for
  float highest = 0;                   // metres: only a ball that is lower than this; 0 any
  // While he waits for the ball:
  int32_t kind = 0;                    // of trap; 0 and 2 the usual one, the others are not ported
  bool keeps = false;                  // no other movement any more (+1869 of the request)
  bool undecided = false;              // TrapMemory::undecided
};

// A movement for the touch, as the search fills it in.
struct TrapChoice {
  static constexpr int32_t kNoRow = 3045, kNoColumn = 18, kNobody = 255;
  int32_t kind = 14;
  bool from_above = false, from_below = false;     // the ball meets him steeply; see TrapRules::rise_fits
  bool from_above_only = false;        // of a movement found only with wider limits; the original has that search (0x140857CB0, 0x140857930), but nobody asks for it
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
  bool stops = false, settled = false, steady = false, aimed = true;          // TrapOrder
  float since_touch = 0;               // seconds
  bool own_touch = true;               // the last one
  int32_t list = 0;                    // of the lists of rows
  struct Again {                       // set when it is to replace the movement he is in
    float facing = 0;                  // his front when he began that one
    float off = 0;                     // degrees by which the way he wants has changed since
  };
  std::optional<Again> again;
};

// The usual first touch: the movement he takes the ball with, or why there is none (TrapMiss). 0x14079A470
// Not ported: a touch out of a stagger (action 16), which has movements of its own (0x14079AFD0).
struct TrapDecision {
  std::optional<TrapChoice> choice;
  int32_t reason = 0;
};
TrapDecision choose_trap(const PlayerMovement& motion, const TrapView& view, const TrapOrder& order);

}  // namespace pes::match
