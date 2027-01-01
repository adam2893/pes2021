// How a goalkeeper carries out the save that he has chosen (save_choice.h): how fast the movement plays, how far he turns in it, and where that brings him.
// Source: PES2021.exe 1.01.00, 0x1407601D0 (the movement), 0x140759DC0 (turn and place), 0x140751FF0 (skill), 0x140752C10 (how fast he can).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <cstdint>

#include "match/body_lift.h"
#include "match/save_choice.h"
#include "match/save_hands.h"
#include "match/save_recoil.h"

namespace pes::match {

// How good he is at this kind of save, 40 to 99. `manner`: SaveChoice::manner. 0x140751FF0
int32_t save_skill(const SaveSituation& s, int32_t manner);

struct SaveStart {
  int32_t clip = anim::kNoClip;
  int32_t mirrored = false;
  float play_speed = 1.0f;
  // Frames of the match.
  int32_t touch = 0;                  // from the beginning of the movement until his hands are at the ball
  int32_t whole = 0;                  // that and the step before it
  int32_t jumps_from = 0, lands = 0;  // from the beginning of the movement
  // Him at the touch.
  float turn = 0, facing_before = 0;  // how far he has turned by then, and from where
  Vec3 place;                         // on the pitch, as close to the wanted one as he gets. y: how much higher or lower his hands have to be than the movement has them
  Vec3 hands;                         // on the pitch
  Vec3 own_place;                     // where the movement alone would bring him
  Vec3 last_step;                     // of that frame, metres, in the axes he has at the beginning of the movement
  int32_t reaches = false;
  int32_t reason = 0;                 // why not: ReachResult::reason, or 8 too high or too low for him
};

// How fast the movement has to play for the touch to come when the ball does, and how fast and slow he can play it. 1: as recorded.
struct SavePace { float wanted = 1, least = 1, most = 1; };
SavePace save_pace(const SaveSituation& s, const SaveChoice& c);

// `c`: with a movement; the step before it is SaveChoice::step.
SaveStart start_save(const SaveSituation& s, const SaveChoice& c);

// How far the whole of him goes up or down in the movement, for his hands to be as high as the ball. `body`: his size, 1 at 180 cm. 0x14075BDB0
std::optional<LiftOrder> lift_in_save(SaveKind kind, const SaveClass& wanted, const SaveStart& start, const anim::MotionInfo& info, float body, float rate);

// What he keeps of a save from frame to frame.
struct SaveMemory {
  int32_t step = 0;                   // 1 the step before it, 2 the movement, 3 the ball has come, 4 gets up with it, 5 has pulled out, 6 lets the movement end
  int32_t began = 0, touched = 0;     // match frames: the save, and the last touch of the ball before it
  int32_t ended = -2;                 // match frame in which he gave it up or was through with it
  Vec3 meets;                         // where he means to have the ball
  SaveClass wanted;
  FirstStep before;
  SaveStart start;
  float cut = 0, fade = 0.2f;         // seconds: left out of the movement's beginning; until it shows fully
  int32_t left = 0;                   // frames of the movement until the touch, without what is cut
  int32_t waits = 0;                  // frames until the movement he gets up with goes on; below 0: it does
  // Of the search (SaveFlag), and what has happened since.
  int32_t late_block = false, found = false, at_feet = false, out_of_run = false;
  int32_t may_give_up = false, shows = false, slides = false, hurries = false;
  int32_t changed = false, run_over = false;   // RiseSituation
  int32_t aimed_anew = false, turned_once = false;   // SaveChange
  int32_t long_dive = false;
  int32_t from_ground = false, close = false, no_time = false, opponent_near = false;
  int32_t late = false;               // after the touch he stays down to the end of the movement
  int32_t is_to_play = false;         // a user has pressed a kick button while he had the ball in his hands
  int32_t in_peace = false;           // no need to get up quickly: he lies as long as his movement lets him
  int32_t skill = 40;                 // save_skill()
  float later = 0;                    // seconds: where the movement he gets up with goes on from
  float turn_to = 0;                  // where that movement ends up facing, by a turn on top of its own,
  int32_t turn_frames = 0;            // in so many frames; 0: by its own alone
  int32_t manner = 0;                 // SaveChoice::manner
  int32_t until = 0;                  // SaveOrder::until
  int32_t may_hold = false;           // a ball that his hands meet stays in them
  int32_t arms_pass = false;          // he has played the ball: it does not meet his arms again
  int32_t hands_apart = false;        // they have been, since he caught it (share_finer_bodies)
  SaveRecoil recoil;
  SaveHands hands;
  SaveCrouch crouch;
};
// Where he means to have the ball, if that movement has only begun and is still open for another save. `frame`: of the movement. Of 0x1407550E0
std::optional<Vec3> could_go_elsewhere(const SaveMemory& save, int32_t frame, float rate);

static_assert(sizeof(SaveMemory) == 37 * sizeof(int32_t) + sizeof(SaveRecoil) + sizeof(SaveHands) + sizeof(SaveCrouch) + sizeof(Vec3) + sizeof(SaveClass) + sizeof(FirstStep) + sizeof(SaveStart));
static_assert(sizeof(FirstStep) == 7 * sizeof(int32_t) + sizeof(Vec3) && sizeof(SaveStart) == 11 * sizeof(int32_t) + 4 * sizeof(Vec3));

}  // namespace pes::match
