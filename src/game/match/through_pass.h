// Passes into the way of a team mate, clearances and the short push of the ball.
// Ports 0x14081B950 with its bend 0x14081D460, 0x140810010 and 0x14081B7B0.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <cstdint>
#include <span>

#include "match/ground_pass.h"
#include "match/lofted_pass.h"

namespace pes::match {

// Section "throughpass.o" of the game's constant_player.bin, the part that the kick reads.
struct ThroughPassConstants {
  float adjust_get_speed = 0, adjust_get_speed_fly = 0;  // km/h at the receiver that full power adds
  float base_get_speed = 0, base_get_speed_fly = 0;
  float angle_max = 0;                                   // degrees: the rise from dist_max on
  float dist_max = 0, dist_min = 0;                      // metres
  bool sine_curve = false;                               // of the rise over the distance
};
// Throws std::runtime_error on a truncated section.
ThroughPassConstants decode_through_pass_constants(std::span<const uint8_t> section);

struct ThroughPassSetting {
  const KickSpinSetting& kick;
  const PitchView& pitch;
  const ThroughPassConstants& tuning;
  const GroundPassConstants& ground;
  const LoftedPassConstants& lofted;
  const KickCommand& command;  // its `wish` holds receiver, aim and speed
  int32_t kicker = 0;
  bool by_user = false;
};
KickChoice through_pass(const Kicker& kicker, const ThroughPassSetting& setting, MatchRandom& random);

// High and far, the direction counts. `solving` is what the solver reads besides the record.
KickChoice clearance(const Kicker& kicker, const KickSpinSetting& kick, const KickCommand& command, const KickSetting& solving, MatchRandom& random);

// At most 24 km/h, to a place near by. When the game uses it is not established.
KickRecord push(const Vec3& from, const KickCommand& command, float steps_per_second);

}  // namespace pes::match
