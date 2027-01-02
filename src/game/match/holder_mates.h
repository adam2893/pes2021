// What the man with the ball sees of his team: who can get a pass now, and how free the way to each of them is.
// Source: PES2021.exe 1.01.00, 0x142117C30 (all of them), 0x1421174F0 (the way to one) and 0x142118700 (one of the others near it); the names are probable.
// fidelity: exact against the original functions in a recorded match (holder_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/holder_sight.h"

namespace pes::match {

// How free the way is, from nobody on it to nobody anywhere.
enum class Lane : int32_t { closed, narrow, half_open, open, wide, empty };
// Of a direction: the first three from that of the attack, the other ones from that he looks.
enum class Turn : int32_t { forwards, backwards, sideways, before_him, beside_him, behind_him, none };

struct PassWay {
  Lane lane = Lane::closed;
  Turn goes = Turn::none, turns = Turn::none;
  Vec3 to;
  struct Near {
    int32_t player = kNobodyInShape;
    float distance = 0;
  };
  std::array<std::array<Near, kShapeMen>, 2> near{};   // of both sides, who will be near there, the nearest first
  std::array<int32_t, 2> near_count{};
  float way = 0, from_attack = 0, from_sight = 0;      // degrees
  float metres = 0;
  float trouble = 0;                         // what makes the kick harder: a ball that comes fast or high, a run, a turn
  float openness = 0;                        // 0 to 150: how much room the others leave, in percent of what the pass needs
};

enum class MateIs : int32_t { nobody, absent, himself, unused, leaves_pitch, takes_restart, offside, saves, staggers, hurt, out_of_play, free };
struct Mates {
  std::array<int32_t, 6> lanes{}, turns{};   // how many he has seen of each since he is the one: the original never begins them again, probably a fault
  int32_t line_frames = 0;                   // the offside line is that of so many frames later,
  float line = 0;                            // as x on the pitch
  int32_t frames = 0;                        // until the ball can be played
  std::array<MateIs, kShapeMen> is{};
  std::array<PassWay, kShapeMen> to_him;     // to where he will be then
  std::array<PassWay, kShapeMen> into_space; // to a place before him, where his run takes him
};
// Renews a part of it: `to_him`, `into_space`. Of one man only, or of all.
void look_at_mates(Mates& mates, const HolderSight& sight, const Holder& he, const HolderMoment& moment, bool to_him, bool into_space, int32_t only = kNobodyInShape);

// The pass of a ball that is played in `frames` from where he has it. `ahead`: into space.
PassWay pass_way(const HolderSight& sight, const Holder& he, const HolderMoment& moment, const Vec3& to, int32_t frames, bool ahead);
// Metres from there to the edge of the pitch; -1: it does not come to one. 0x140A4DDC0
float metres_to_edge(const PitchMeasures& pitch, const Vec3& from, float way);

}  // namespace pes::match
