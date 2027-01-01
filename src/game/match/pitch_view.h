// What a player's decisions read of the others on the pitch. The match keeps these values per frame; the modules for players, positions and team
// play will fill them, until then they are an input.
#pragma once

#include <array>
#include <cstdint>

#include "match/pitch_math.h"

namespace pes::match {
using math::Vec3;

inline constexpr int kPlayersOfTeam = 11, kPlayersOnPitch = 22;  // team 0 has the numbers 0 to 10, team 1 the numbers 11 to 21
constexpr bool on_pitch(int32_t player) { return player >= 0 && player < kPlayersOnPitch; }
constexpr int team_of(int32_t player) { return player / kPlayersOfTeam; }
constexpr float attack_sign(int32_t player) { return team_of(player) == 0 ? 1.0f : -1.0f; }   // the way his side attacks, along x

// The present movement of a player, as far as a pass to him depends on it.
struct PlayerMotion {
  float kmh = 0, direction = 0;     // of the movement; degrees
  bool runs = false;                // free to run where he wants
  bool in_special_action = false;   // on_his_feet() of his action
  bool sprints = false;             // he is sent at more than 22 km/h
  uint16_t frames = 0;              // since the movement began
  float may_leave = 0;              // seconds from its beginning to the first frame out of which another may follow (0x1406AFA00); 0: there is none
  Vec3 step_when_leaving;           // metres of one frame at that moment (0x141AFDF10). From the animation
};

struct PitchPlayer {
  Vec3 position, velocity;     // metres, metres per frame
  Vec3 wants_to_go;            // metres, from the own position: BallPlan::stops
  float facing = 0;            // degrees
  int32_t gait = 0;            // MoveNeighbour::gait
  bool takes_part = true;      // is on the pitch
  bool in_midfield = false;    // of the formation
  bool cannot_reach = false;   // he staggers or falls and cannot go for a ball
  uint8_t height = 0;          // centimetres
  PlayerMotion motion;

  Vec3 expected_step(float rate) const { return match::expected_step(velocity, facing, gait, rate); }
};

// Lines of a team across the pitch, as x: from its most advanced one to its last.
struct TeamLines {
  float front = 0, middle = 0, back = 0;
  float offside = 0;           // of the second last man, his body and limbs counted
};
struct PitchTeam {
  int8_t side = 1;             // 1 or -1: the half with the goal it attacks
  float attack_direction = 0;  // degrees
  TeamLines lines;
};

struct Neighbour {
  int32_t player = 255;
  float distance_squared = 0;
};
using Neighbours = std::array<std::array<Neighbour, kPlayersOfTeam>, 2>;  // of both teams, the nearest first

struct PitchView {
  std::array<PitchPlayer, kPlayersOnPitch> players;
  std::array<Neighbours, kPlayersOnPitch> near;                                 // of each player
  std::array<std::array<float, kPlayersOnPitch>, kPlayersOnPitch> bearing{};    // degrees, from the first player to the second
  std::array<PitchTeam, 2> teams;

  float distance_squared(int32_t from, int32_t to) const {
    for (const Neighbour& n : near[from][team_of(to)])
      if (n.player == to) return n.distance_squared;
    return 0;
  }
};

}  // namespace pes::match
