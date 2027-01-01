// What a player, or the computer for him, asks of a kick.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "match/kick_solver.h"
#include "match/pitch_view.h"

namespace pes::match {

struct KickCommand {
  float direction = 0;    // degrees: 0 along z, 90 along x
  float lift = 0;         // -1 to 1
  float power = 0;        // 0 to 1
  float curl = 0;         // -1 to 1, the stick's two axes
  float forward = 0;
  uint8_t loft = 0;       // 3: high and slow. A cross with 0 stays low; what sets 1 and 2 apart is not established
  uint8_t through = 0;    // the way of a through pass: 2 through the air. The other values are not established
  bool as_aimed = false;  // nobody helps with direction and length
  bool chip = false;
  bool turned = false;    // a pass while he looks elsewhere (KickWish::turned_pass; meaning not established)
  bool no_spin = false;   // asked for; needs less than full power
  std::array<uint8_t, 2> unused{};  // no padding: part of the match state
  KickRecord wish;        // what else is wanted from the kick

  bool high() const { return loft == 3; }
  bool through_air() const { return through == 2; }
};
static_assert(offsetof(KickCommand, wish) == 5 * sizeof(float) + 6 + sizeof(KickCommand::unused));

// The kick that a player means to do. The solver makes speed and spin of it, then comes the error.
struct KickChoice {
  KickRecord record;
  bool with_the_ball = false;  // see kick_speed.h
};

// How much the game helps a user with a pass.
struct PassHelp {
  bool by_user = false;
  int32_t level = 0;  // of the user who controls the player: 0 none to 3 full
  static constexpr int32_t kAssisted = 2;
  int32_t for_shots = 0;   // the same user's setting for shots: kAssisted rules out badly met balls
};
inline constexpr int32_t kNoHelp = 0, kFullHelp = 3;  // the computer's players always have full help
// `tuned`: the constants' own level, -1 for none.
inline int32_t help_level(const PassHelp& help, const KickCommand& command, int32_t receiver, int32_t tuned) {
  if (command.as_aimed || !on_pitch(receiver)) return kNoHelp;
  if (!help.by_user) return kFullHelp;
  const int32_t level = tuned != -1 ? tuned : help.level;
  return level < kNoHelp ? kNoHelp : level < kFullHelp ? level : kFullHelp;
}
// The part of the length that is the user's own (`gauge`) and not the way to the receiver (`aimed`).
struct LengthBlend {
  float rate = 0, ability_adds = 0, threshold = 0;  // at help level 2 a difference below the threshold does not count
};
inline float own_length_share(int32_t help, float aimed, float gauge, float ability, const LengthBlend& b) {
  if (help == kNoHelp) return 1.0f;
  if (help == kFullHelp || (help == 2 && b.threshold > std::fabs(aimed - gauge))) return 0.0f;
  return ability * b.ability_adds + b.rate;
}

}  // namespace pes::match
