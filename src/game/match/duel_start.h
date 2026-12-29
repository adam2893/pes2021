// Two players who struggle for the ball without a tackle: when a player begins it, and how. One of them shields the ball with his body, the other leans in or gets around him.
// Source: PES2021.exe 1.01.00, 0x140776BF0 with 0x140775AD0 (what the two do), 0x14077B7D0, 0x14077BD00, 0x14077A240, 0x140779770, 0x14077BEF0 (the five occasions),
// 0x140780870 (the beginning), 0x1407780D0, 0x140777B60, 0x140777E00, 0x1407787A0 (leaning in), 0x140776E10 (the clip of the one between), 0x140776570, 0x140777740 (where he goes), 0x140778E90, 0x14077AF00 (the other in the way), 0x1407792D0 (who shields). The switches come from pairAnime.o of constant_team.
// fidelity: compared with the original's function (duel_check.py). Not ported: shielding by a button of its own (off in the game's files).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/match_random.h"
#include "match/tackle_choice.h"

namespace pes::match {

// The step of a duel. The names say what the movement is for; 9 and 10 are never begun by an order.
enum class DuelStep : int32_t { leans = 1, leans_running = 2, ahead = 4, ahead_running = 5, gets_between = 6, leans_on_owner = 7, leans_and_runs = 8, shields_still = 11, shields = 12, meets = 13, breaks_away = 15, none = 16 };
constexpr int32_t kDuel = 72;  // number of the action

struct DuelConstants {
  std::array<bool, 5> by_itself{};  // protectAuto 1 to 5
  bool by_button = false;           // he shields while a button is held: off in the game's file and not supported here
  int32_t touches = 0;              // that the one who shields may make: protectDribbleTouchNum
  bool any() const { return by_itself != std::array<bool, 5>{}; }
};
DuelConstants decode_duel_constants(std::span<const uint8_t> section);

// One of the two, as the match published him.
struct DuelBody : TackleBody {
  int32_t player = 255;
  int32_t duel_step = 0;             // of action 72
  int32_t kind = 0;                  // of the tackle or kick he is in, or that he wants
  int32_t ball_use = 13;             // as MoveNeighbour
  int32_t asked = 0;                 // the action his decision asks for (probable)
  int32_t before = 0;                // the action before the present one
  int32_t closed_frames = 0;         // for how long he held an opponent off in his last duel, less the frames since it ended (probable)
  int32_t close_frames = 0;          // for how long he has held him off in this duel, or in the last one (probable)
  int32_t physical_contact = 0;      // his ability
  bool mirrored = false;
  bool in_contact = true;            // his body was in another one's in the last frame (PlayerData +1633)
  bool chest_up = true;              // not lying or bent low
  bool falls = false;                // or is about to
  float body_facing = 0;
  float pushed_way = 0;              // the way his last contact with another player pushed him (PlayerData +1600)
  float ball_way = 0;                // from the ball to him
  float ball_distance = 0;           // squared, as the match orders the players by it
  bool nearest = false;              // of his team, to the ball
  bool first_at_ball = false;        // of his team, as the decisions work it out (probable)
  int32_t contact = 255;             // who he touches
  Vec3 right_foot, left_foot, hand, other_hand, belly;   // which hand is which is not established
  Vec3 target;                       // where he is going, as he published it
};

struct DuelSituation {
  const BallPath& ball;
  const DuelConstants& constants;
  DuelBody own, other;
  Vec3 wanted;                       // where the own player is to get: by his order, or by what he works on
  std::span<const DuelBody> others;  // the opponents of the own player, nearest first
  int32_t owner = 255;               // of the ball
  int32_t last_touch = 255;          // who touched it last
  bool pressed = false;              // he is asked to shield
  bool hurries = false;              // he is asked for the fastest pace
  int32_t since_duel = 0;            // frames since his last duel, a byte (probable)
  float body = 1.0f;                 // his height / 180 cm
  float rate = 54.0f;
  float half_length = 52.5f, half_width = 34.0f, half_goal = 3.66f;
};

// Where the one who presses gets between the ball and the owner; `there`: he can be there `frames` frames from now.
Vec3 place_between(const DuelSituation& situation, int32_t frames, bool& there);
// Where the one who shields stands between the ball and the opponent.
Vec3 place_shielding(const DuelSituation& situation, int32_t frames, bool& there);

// Whether the other stands in his way to that place; `turn`: how far he has to turn from there to the ball.
bool in_the_way(const DuelSituation& situation, float& turn);
bool in_the_way_of_shielding(const DuelSituation& situation, float& turn);

// Whether the action he is in may end in a duel at all. `lets_go`: what that action says of itself. 0x14077C310
bool may_begin_duel(const DuelSituation& situation, bool lets_go);
// `none`: no duel. `way`: which of the five ways of shielding, 4 when it does not matter.
DuelStep first_duel_step(const DuelSituation& situation, int32_t& way);

// A clip of the duel, and the step it stands for; `none` with clip -1: he stays in the clip he is in.
struct DuelMove {
  DuelStep step = DuelStep::none;
  int32_t clip = -1;
  bool mirrored = false;
  float fade = 0.2f;                 // seconds
  float play_speed = 1.0f;
};

// `other` is here the nearest one who is not on the ground. Where the one who leans in goes: to the side of the owner, a little behind the ball. `runs_on`: the ball is on its way past them, he goes for it.
Vec3 leaning_place(const DuelSituation& situation, bool& runs_on);
DuelMove leaning_move(const DuelSituation& situation, const Vec3& place, bool begins, MatchRandom& random);
// Between the ball and the opponent, for the step he is in or begins. `missed`: he looked for a touch away from the opponent and found none.
DuelMove shielding_move(const DuelSituation& situation, const anim::AnimationData& animation, const Vec3& place, DuelStep step, bool& missed);
// `destination`: the place of his order; `wanted` is another one while he works on something else.
DuelMove begin_duel(const DuelSituation& situation, const Vec3& destination, const anim::AnimationData& animation, MatchRandom& random);

// Some clips of leaning in are the same movement in several versions; a new round of it takes any of them. Other clips stay what they are.
int32_t any_version(int32_t clip, MatchRandom& random);

// He is further from the place than a metre, or a quarter of that when his work ends there.
bool still_on_the_way(const DuelBody& body, const Vec3& place);

}  // namespace pes::match
