// Passes through the air and crosses.
// Ports the lofted pass (0x140814640, with its gauge 0x14080EBA0) and the cross (0x14080FA80).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/kick_command.h"
#include "match/kick_spin.h"

namespace pes::match {

// Section "flypass.o" of the game's constant_player.bin. The gauge is the pass a player asks for with direction and power alone.
struct LoftedPassConstants {
  // The highest point of the flight in metres, over the distances dist_min and dist_max. Poor and good: by the kicker's ability.
  struct Heights {
    float dist_min = 0, dist_max = 0;
    float near_good = 0, near_poor = 0, far_good = 0, far_poor = 0;
  } usual;
  float near_by_skill = 0, far_by_skill = 0;  // for a player with the low lofted pass
  struct {
    float dist_min = 0, dist_max = 0, near = 0, far = 0;
  } high;
  bool gauge_manual_test = false;
  float gauge_max = 0, gauge_min = 0, gauge_curve = 0;                        // metres for full and for the least power
  std::array<float, 4> manual_rate_max{}, manual_rate_strong{}, manual_rate_weak{};  // the gauge's share in the pass, by help level
  float manual_para_max_add = 0, manual_threshold = 0;
  int32_t assist_level = 0;                                                   // for tests; -1: the player's own setting
};
// Throws std::runtime_error on a truncated section.
LoftedPassConstants decode_lofted_pass_constants(std::span<const uint8_t> section);

// Where a pass of this direction and power goes without help.
Vec3 lofted_gauge(const Vec3& from, float power, float heading, const LoftedPassConstants& constants, float factor = 1.0f);

struct LoftedPassSetting {
  const KickSpinSetting& kick;
  const PitchView& pitch;
  const LoftedPassConstants& tuning;
  const SetPieceSetting& set_piece;  // for the spin of a pass from a restart
  const KickCommand& command;        // its `wish` holds receiver and aim
  int32_t kicker = 0;
  PassHelp help;
  float least_power = 0;             // of a pass without help. Where it comes from is not established
  bool to_goalkeeper = false;        // the receiver is the own goalkeeper
  bool set_play = false;             // the match phase of a restart
};
KickChoice lofted_pass(const Kicker& kicker, const LoftedPassSetting& setting, MatchRandom& random);

// Section "centering.o": what is added to the speed at the target, km/h.
struct CrossConstants {
  float adjust_speed = 0, adjust_speed_high = 0;
  float more_rise = 0, more_rise_high = 0;
};
CrossConstants decode_cross_constants(std::span<const uint8_t> section);

// What the order of a cross asks besides its target: the speeds, the rise, the height at which it arrives and whether he may bend it.
// 0x140981970 with 0x14069B350, 0x14069AE40, 0x14069B240 and 0x140981360.
struct CrossAsked {
  Vec3 ball;
  float facing = 0, attack_way = 0;
  float receiver_height = 0;          // metres; 0: nobody is meant to get it
  float steps_per_second = 30.0f;
};
void ask_for_cross(KickCommand& command, const CrossAsked& from, const CrossConstants& constants);

// The command's `wish` holds the target and, for a cross that is not low, the speeds and the rise. `place`: the kicker's in the player data, which
// can differ from the one his action works with.
KickChoice cross(const Kicker& kicker, const Vec3& place, const KickSpinSetting& kick, const KickCommand& command, const CrossConstants& constants, MatchRandom& random);

}  // namespace pes::match
