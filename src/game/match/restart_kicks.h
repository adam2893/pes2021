// The restarts with rules of their own: penalty, throw-in, kick-off, goal kick, a free kick at a chosen height.
// Ports 0x140815BE0 with 0x140815960, 0x14081C640, 0x1408145B0, 0x140810840 with 0x1408101D0, 0x140810510 and the ball at rest 0x140816C80.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <cstdint>
#include <span>

#include "match/pitch_view.h"
#include "match/set_piece.h"

namespace pes::match {

// Section "penaltykick.o" of the game's constant_player.bin, the part that the kick reads. Speeds in km/h.
struct PenaltyConstants {
  float chip_speed = 0;
  float least_speed = 0, power_adds = 0, height_adds = 0;  // at full power, at the crossbar
  float power_from = 0, power_to = 0;
  float ability_adds = 0, ability_from = 0, ability_to = 0;  // for a taker with a strong kick, over this part of the power
  float aim_from_bar = 0, aim_from_post = 0;  // how close to them a user can aim, in radii of the ball
};
// Throws std::runtime_error on a truncated section.
PenaltyConstants decode_penalty_constants(std::span<const uint8_t> section);
// A chipped penalty leaves everything in `record` that it does not set, as the original does.
void penalty(KickRecord& record, const KickCommand& command, uint8_t kicking_power, const Vec3& ball, float goal_height, const PenaltyConstants& constants,
             float steps_per_second);

// Section "throwin.o" of constant_match.bin, the part about speed.
struct ThrowInConstants {
  float dist_min = 0, dist_max = 0;        // metres
  float adjust_speed = 0;                  // km/h more at dist_max
  float least_speed = 0, most_speed = 0;   // km/h at dist_min
};
ThrowInConstants decode_throw_in_constants(std::span<const uint8_t> section);
// Not harder than needed: the ball arrives together with the receiver.
KickRecord throw_in(const PitchView& pitch, int32_t thrower, const KickCommand& command, bool long_throw, const ThrowInConstants& constants, float steps_per_second);

// A first touch of 6 to 10 km/h, half as far to the side as aimed. Used by action 25, probably the kick-off.
KickRecord kick_off(const KickCommand& command);

// The ball stays where it is.
KickRecord keep_still(const KickCommand& command, const Vec3& ball);

// `own_power`: a value of section "setplayGuideCommon.o" of constant_match.bin. Without it, or without a power, the distance to the aim sets the power.
KickRecord goal_kick(const KickCommand& command, bool own_power, const SetPieceSetting& setting);

// A direct free kick of the computer, which aims at a height.
KickRecord free_kick_at_height(const KickCommand& command, const SetPieceSetting& setting);

}  // namespace pes::match
