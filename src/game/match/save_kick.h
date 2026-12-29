// Where the ball goes when a goalkeeper has met it and does not keep it: a catch that he spills, a punch, a ball that he falls on, one that he turns aside, scoops away or
// blocks.
// Source: PES2021.exe 1.01.00, 0x140845BF0 with 0x14074CF30 (what the movement wants), 0x140813010, 0x140815E00, 0x140813330, 0x1408108C0; tables 0x1425EFDD0 to 0x1425F10F0
// (save_kick_table.cpp).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "anim/animation_data.h"
#include "match/ball_path.h"
#include "match/kick_solver.h"
#include "match/pitch_measures.h"
#include "match/save_clips.h"
#include "match/save_order.h"

namespace pes::match {

struct SaveKickSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  const BallWorld& world;
  const PitchMeasures& pitch;
  SaveKind kind = SaveKind::deflects;
  int32_t clip = 0;
  bool mirrored = false;
  int32_t part = 14;             // of the body that meets the ball, as the clip has it for this side
  int32_t touch = 0;             // the number of the clip's touch
  float clip_seconds = 0;
  SaveClass wanted;
  bool drawn = false;            // the ball has been drawn to the part (KickRecord::contested); otherwise it has hit it
  float size = 1.0f;             // height / 180 cm
  int32_t ability_34 = 40, ability_35 = 40;
  // The keeper in this frame,
  Vec3 place, step;
  float facing = 0;
  std::array<Vec3, 2> palms;     // left and right, on the pitch
  // and as the others see him.
  Vec3 seen_place, expected_step;
  float seen_facing = 0;
  Vec3 looks_at;
  float to_own_goal = 0, to_other_goal = 0;   // directions
  // Opponents. The first is the one nearest to the ball; its square of the distance.
  float opponent_squared = 0;
  struct Other { int32_t plays = false; Vec3 place; };
  std::array<Other, 11> others;  // without their goalkeeper
  // How the surface that meets the ball lies and moves.
  Vec3 body_normal, body_velocity;
  float rate = 54.0f;
};

// The way that the movement turns the ball: to the side of his front and up, degrees, and how much of its speed it keeps.
struct SaveWay { float side = 0, lift = 0, power = 0; };
struct SaveWayQuery {
  const BallPath& ball;
  const PitchMeasures& pitch;
  SaveKind kind = SaveKind::deflects;
  int32_t clip = 0;
  bool early = false;            // the ball has come before the touch of the movement he is in
  Vec3 place;                    // of the keeper
  float facing = 0, to_own_goal = 0, to_other_goal = 0;
  int32_t ability_35 = 40;
  float rate = 54.0f;
};
SaveWay way_of_save(const SaveWayQuery& s);
SaveWay way_of_save(const SaveKickSituation& s);

KickRecord save_kick(const SaveKickSituation& s);

// The movements' own rows; `hard`: of the few that treat a hard ball apart.
struct SaveWayRow { int32_t clip; int8_t side, lift, power; };
struct SaveAngles { float from, to; };
std::span<const SaveWayRow> save_way_rows(bool hard);
std::span<const SaveAngles> save_sides();
std::span<const SaveAngles> save_lifts();

}  // namespace pes::match
