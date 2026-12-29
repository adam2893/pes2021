// How a goalkeeper saves a ball that he can reach: which way of facing, which step before it, which movement.
// Source: PES2021.exe 1.01.00, 0x14074D000 (flags), 0x140752220 (where he turns to), 0x140751C70 (by how much), 0x140753030 (an opponent near the ball).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/save_clips.h"
#include "match/save_step.h"

namespace pes::match {

// The section gk.o of the game's constant_player.bin.
struct SaveConstants {
  bool given = false;
  float quick_ball = 0;                        // km/h; from here on a low ball near the body is one he can hardly hold (probable)
  float near_angle = 45.0f, near_metres = 3.0f;  // an opponent counts as near the ball within these
  float slow_shot = 0;                         // km/h; he deals with these safely
  float reacts_after = 0;                      // seconds after the last touch, and up to a tenth more for a sure keeper
};
SaveConstants decode_save_constants(std::span<const uint8_t> gk);

// Where the ball is for the keeper in a coming frame. 0x1406F9350
struct SeenBall {
  int32_t why_not = 0;     // 0 he may take it there; 1 too far ahead of him, 2 behind him, 8 too high, 9 no hands there
  Vec3 place;              // in his axes of now
  int32_t part = 12;       // of the body (body_height.h)
  bool marked = false;     // meaning not established: the line from the ball through him against the penalty area
};

struct Rival { Vec3 place, step; };

struct SaveSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  const SaveConstants& constants;
  SaveKind kind = SaveKind::dives;
  // What he was asked for: where and when he meets the ball.
  Vec3 meets;
  int32_t until = 0;                         // frames of the match
  bool close = false, other_close = false;   // two cases of a ball that he has to take at once
  bool penalty = false;                      // the order of kind 72 (name probable)
  bool low_parry = false;                    // +120 of the order: meaning not established. Only parries of low balls look at it
  bool penalty_free = false;                 // +116 of the order: meaning not established. The limits of a penalty do not hold
  int32_t now = 0;                           // +108 of the order, 0 in all that was seen
  // Him.
  Vec3 place, step;                          // on the pitch; of the last frame
  float facing = 0, way = 0;                 // way: as PlayerMovement
  float body = 1.0f;                         // height / 180 cm
  int32_t clip = 0, frame = 0;               // he plays now
  bool near_ground = false;                  // mark 2 of that movement in this frame
  bool saving = false;                       // his action is a save already (56 to 61, 69)
  int32_t sure = 40, quick = 40;             // his abilities 36 and 37, 40 to 99 (names a guess)
  bool on_list = false, special = false;     // list 8 of personal movements; the one player that the original treats apart
  // Around him.
  const SeenBall& seen;                      // the ball in the frame after he meets it, or now if that is too far off
  float ball_flight = 0;                     // where the ball flies; for a ball that hardly moves the direction from it to him
  float from_ball = 0;                       // direction from the ball to him, at the beginning of the frame
  float from_own_goal = 0;                   // direction from the middle of his own goal to him, at the beginning of the frame
  float own_goal = -52.5f;                   // x of his own goal line
  Vec3 head_at;                              // his head on the pitch
  float half_length = 52.5f, goal_half = 3.66f;
  std::optional<Rival> rival;               // the nearest opponent who stands on his feet within SaveConstants::near_angle of his front
  int32_t match_frames = 0, since_touch = 0; // frames of the match; since the last touch
  int32_t touch_kind = 0, restart = 0;       // of that touch
  Vec3 touch_place;
  bool own_touch = false;                    // it was his
  float rate = 54.0f;
};

struct SaveLook {                            // what the first look has settled
  Vec3 place;                                // of the ball when he meets it, in his axes of now
  float from_flight = 0;                     // between his front and the ball's flight, 0 to 180 degrees
  float ball_kmh = 0;                        // when he meets it
  float aside_kmh = 0;                       // his speed to his right
  bool runs_out = false;                     // he breaks off a run for it
};
uint64_t save_flags(const SaveSituation& s, const SaveClass& wanted, const SaveLook& look);

// Where he turns to for the save, and by how much. `ball`: when he meets it, in his axes of now. `at_ball`: straight at it.
struct SaveTurn { float facing = 0, turn = 0; };
float save_facing(const SaveSituation& s);
SaveTurn save_turn(const SaveSituation& s, const Vec3& ball, uint64_t flags, bool at_ball);

// What the search settles, bit by bit.
struct SaveChoice {
  SaveClass wanted;
  int32_t until = 0;
  float from_flight = 0;                     // from his front to where the ball flies, -180 to 180 degrees
  uint64_t flags = 0;
  Vec3 target;                               // on the pitch: where he meets the ball
  Vec3 ball_from_start, ball_turned, ball_after_step;  // in his axes of now; once he has turned; and after the first step
  int32_t manner = 0;                        // 0 to 9: the original's numbers. 0 holds it, 1 not safely, 4 penalty, 7 opponent near (all but the numbers a guess)
  int32_t second = 0;                        // of a catch: 1 with SaveFlag::marked, 2 with an opponent near
  int32_t third = 2;
  FirstStep step;
  float wanted_facing = 0, turn = 0;
  int32_t clip = anim::kNoClip, touch_frame = 0;
  bool cannot = false;
  int32_t nearest = anim::kNoClip, nearest_touch = 0;
  Vec3 off;                                  // from the hands of the nearest one to the ball
  float ahead_kmh = 0, aside_kmh = 0;        // his speed to his front and to his right
};

// The parts of the search, each a rule of its own (save_rules.cpp).
int32_t save_height(float height, float body);                                             // 0x1407515C0
int32_t save_reach(SaveKind kind, float aside, float body, bool slow_aside, bool penalty);  // 0x140752A40
int32_t save_depth(SaveKind kind, float ahead, int32_t height, float kmh, float body, uint64_t flags);
// Puts the class right once the flags and the first step are known. `ball`: in his axes then. 0x140751000
void settle_class(const SaveSituation& s, const Vec3& ball, SaveClass& wanted, uint64_t& flags);
// Does the dive go to his left? 0x1407518C0, 0x140771AB0, 0x140772A50, 0x140772400, 0x140771770
bool save_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball);
// 0x140750B50, 0x140772350. Chance is the match's frame counter against his abilities, no random number.
int32_t save_manner(const SaveSituation& s, const SaveClass& wanted, float ball_kmh, uint64_t flags);

}  // namespace pes::match
