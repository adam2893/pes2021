// Passes along the ground.
// Ports the window of the rise (0x14071CDE0), the speed at the receiver (0x1406DBB30) and the pass itself (0x140819200).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/kick_command.h"
#include "match/kick_spin.h"
#include "match/passing_lanes.h"

namespace pes::match {

// Section "grounderpass.o" of the game's constant_player.bin. The gauge is the pass a player asks for with direction and power alone; the aimed
// pass is the one to a team mate.
struct GroundPassConstants {
  float angle_for_dist_max = 0, angle_for_dist_min = 0;  // degrees
  float dist_max = 0, dist_min = 0;                      // metres
  float receive_add_max = 0, receive_add_min = 0, receive_dec_max = 0, receive_dec_min = 0;  // metres between gauge and aimed pass
  bool gauge_manual_test = false;
  LobConstants lob;
  float gauge_max = 0, gauge_min = 0;  // metres for full and for the least power
  std::array<float, 4> manual_rate_strong{}, manual_rate_weak{};  // the gauge's share in the pass, by assist level
  float manual_para_max_add = 0, manual_threshold = 0;
  float para_max_speed_rate = 0, para_min_speed_rate = 0;
  int32_t assist_level = 0;                // for tests; -1: the player's own setting
  std::array<float, 6> receive_speed{};    // km/h, by the surface of the pitch
};
// Throws std::runtime_error on a truncated section.
GroundPassConstants decode_ground_pass_constants(std::span<const uint8_t> section);

// Where a pass of this direction and power goes without help. 0x14080ECE0
Vec3 gauge_point(const Vec3& from, float power, float heading, const GroundPassConstants& constants);

// The rise of a pass over the distances `near` and `far`, in between in proportion.
struct PassRise {
  float near = 0, far = 0;              // metres
  float least_rise = 0, most_rise = 0;  // degrees
};
// `lofted`: a kick that is meant to leave the ground a little. The part of `kick` that is read is what kick_ability reads.
PassRise pass_rise(const Kicker& kicker, const KickSpinSetting& kick, bool lofted, float distance, const GroundPassConstants& constants, MatchRandom& random);

struct PassReceiving {
  int32_t kicker = 0, receiver = 255;
  Vec3 from, target;
  float aimed = 0, gauge = 0;  // metres
  uint8_t assist_level = 0;    // 0 none, 1 and 2, 3 the computer's players
  bool adjusts = false;        // to the opponents near the way and the receiver
  bool manual = false;         // full speed, whatever the ability
};
// km/h with which the ball should reach the target.
float receive_speed(const Kicker& kicker, const KickSpinSetting& kick, const PitchView& pitch, const PassReceiving& pass, const GroundPassConstants& constants);

struct GroundPassSetting {
  const KickSpinSetting& kick;
  const PitchView& pitch;
  const GoalFrame& goal;
  const GroundPassConstants& tuning;
  const KickCommand& command;        // its `wish` holds receiver and aim
  int32_t kicker = 0;
  PassHelp help;
  bool to_nearest_mate = false;      // whoever is nearest gets the ball
  bool set_play = false;             // a match phase in which the receiver's marking does not matter. Which one is not established
  bool rolls_only = false;           // a first touch of 15 km/h, probably the kick-off
  float receiver_distance_squared = 0;  // from the ball to the receiver, as the match keeps it
};
KickChoice ground_pass(const Kicker& kicker, const GroundPassSetting& setting, MatchRandom& random);

}  // namespace pes::match
