// How a goalkeeper's arms and trunk give way to the ball in a save, and what his arms do just before it.
// Source: PES2021.exe 1.01.00, 0x140763FE0 (arms), 0x1407606F0 (trunk), 0x140757FB0 (the trunk on its way back), 0x140750020 and 0x14074FE90 (from frame to frame).
// fidelity: behavioural, compared with recorded saves (docs/me/slice-c.md).
#pragma once

#include <cstdint>

#include "formats/anim/bends.h"
#include "match/match_random.h"
#include "match/pitch_math.h"
#include "match/save_clips.h"
#include "match/save_order.h"

namespace pes::match {

// Part of SaveMemory. Shares go from 0 to 1 and change by so much in a frame.
struct SaveRecoil {
  enum class Arms : int32_t { nothing = 0, draw_in = 1, stretch = 2, give_way = 3 };
  enum class Side : int32_t { undecided = -2, none = -1, left = 0, right = 1 };
  float trunk = 0, trunk_change = 0;
  enum class Leans : int32_t { far = 0, turning = 1, less = 2 };   // turning: less, and he turns to the side
  Leans leans = Leans::far;
  Arms arms_way = Arms::nothing;
  Side side = Side::undecided;  // the arm at the ball
  float arms = 0, arms_change = 0, arms_most = 0;
};

// What the rules read of a frame.
struct RecoilSituation {
  SaveKind kind = SaveKind::catches;
  SaveClass wanted;
  int32_t clip = 0;
  int32_t part = 0;              // of the body, which the movement touches the ball with: 14 the left hand, 18 the right one
  int32_t manner = 0;            // SaveChoice::manner
  bool late_block = false;
  int32_t since_touch = 1000;    // frames since he touched the ball himself
  int32_t touched = 0;           // and with what (BallControl::touch_part)
  float to_touch = 0;            // seconds of the movement until its touch; below 0: afterwards
  float planned = 0;             // seconds until the touch as planned at the beginning, at the present speed
  bool passes_him = false;       // the last shot is about to fly past behind him: 0x1407606F0 lets him look round after it
  float higher = 0;              // metres by which his hands have to be higher than the movement has them (SaveStart::place)
  Vec3 head, belly;              // on the pitch
  float to_post = 0;             // metres from his head to the nearest post, over the ground
  bool behind_line = false;      // his head
  Vec3 meets;                    // where he means to have the ball, from his place and front
  Vec3 off_palm;                 // the ball in the next frame from the palm at the ball, along his front
  float ball_height = 0, ball_kmh = 0;
  bool ball_goes_along = false;  // it flies within 45 degrees of the way he goes
  float size = 1.0f;             // of his body
  float rate = 54.0f;
};

void move_trunk(SaveRecoil& recoil, const RecoilSituation& s, MatchRandom& random);
void move_arms(SaveRecoil& recoil, const RecoilSituation& s, MatchRandom& random);
// After the touch. `left`: frames until his movement may end; `ends`: it does now.
void trunk_comes_back(SaveRecoil& recoil, const RecoilSituation& s, int32_t left, bool ends);
// Once at the end of every frame of a save.
void next_bends(SaveRecoil& recoil, int32_t clip, bool mirrored, anim::Bends& bends);   // changes only the angles that it uses

}  // namespace pes::match
