// Whether a player gets out of the way of another one, and how: he gives way when he is run into, hops over a slide or a man on the ground, evades a standing tackle with the ball, or
// squeezes past an opponent who runs with the ball.
// Source: PES2021.exe 1.01.00, 0x140735E10 with 0x14073A3D0 and 0x14073AA20 (run into), 0x140738160 (slides and men on the ground), 0x140739190 (standing tackles), 0x140737710 (an opponent
// who runs), 0x140739F90 (the row of the clip table), 0x140735870; 0x14073B490 with 0x14073B3F0 (the other one gets the ball).
// fidelity: compared with the original's function (dodge_check.py). Not ported: the answer to a handball of the other one.
#pragma once

#include <cstdint>
#include <span>

#include "match/contact_memory.h"
#include "match/duel_start.h"
#include "match/match_random.h"

namespace pes::match {

constexpr int32_t kDodge = 21;       // number of the action
constexpr int32_t kNoDodgeRow = 3045;
constexpr int32_t kDodgeColumn = 9;  // of the clip table, for all of them

struct DodgeConstants {
  float slow = 0;                            // km/h of the other one from which the second angle counts
  float ahead_slow = 0, ahead_fast = 0;      // degrees from the front of the other one within which a player is not behind him
  float depth_spared = 0;                    // metres
  bool lets_ball_go = false;                 // he does not evade a tackle that gets to the ball
  bool any() const { return ahead_slow != 0; }
};
// The sections tackle.o of constant_player.bin and pes15Test.o of constant_match.bin.
DodgeConstants decode_dodge_constants(std::span<const uint8_t> tackle, std::span<const uint8_t> pes15_test);

struct DodgeBody : DuelBody {
  int32_t limb = 19;                 // that is to touch the ball in his clip, 19: none
  int32_t may_leave = 0;             // the frame from which his clip may be left
  bool near_ground = false;          // lies or is bent very low
  bool reaches_out = false;          // with a leg that brings others down
  bool keeper = false;               // the goalkeeper of his team
  Vec3 head;
  Vec3 aim;                          // of a tackle or a slide: where he wants to meet the ball
};

struct DodgeSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  const DodgeConstants& constants;
  DodgeBody own, other;              // other: whom he may have to evade
  ContactMemory contact;             // the last one of the own player
  int32_t owner = 255;               // of the ball
  bool turns_sharply = false;        // with the ball, in the movement he is in
  float goes = 0;                    // the way he is about to go in a walk, a dribble or a trap; else his facing
  bool loses_ball = false;           // gets_ball_first
  int32_t reaction = 0;              // match frames before he may answer to the last touch of the ball (reaction_time.h)
  bool fastest = false;              // he is asked for the fastest pace, and no kick is to follow
  uint8_t balance = 40;              // ability 41
  float own_goal_way = 0;            // from him to the middle of his own goal, as the match keeps it
  float body = 1.0f, rate = 54.0f;   // body: height / 180 cm
  int32_t frame = 0;                 // of the match
};

struct Dodge {
  int32_t row = kNoDodgeRow;
  bool mirrored = false;
  int32_t style = 11;                // what his steps do afterwards: 5, 7, 8 or 9
};
// He takes a number at random when somebody runs into him, and one more when he is being tackled.
Dodge choose_dodge(const DodgeSituation& situation, MatchRandom& random);

}  // namespace pes::match
