// What many ports are given of the players on the pitch.
#include "port_memory.h"

using namespace pes::match;

// The other players as port_check.py packs them: 22 players (48 bytes), their neighbours, the bearings, the two teams.
PitchView pitch_view(const PortBlock& block) {
  PitchView v;
  const Memory m(block, false);
  for (size_t i = 0; i < v.players.size(); ++i) {
    const Memory at = m.at(48 * i);
    PitchPlayer& p = v.players[i];
    at(0, p.position), at(12, p.velocity), at(24, p.wants_to_go), at(36, p.facing), at(40, p.gait);
    at.as<uint8_t>(44, p.takes_part), at.as<uint8_t>(45, p.in_midfield), at.as<uint8_t>(46, p.cannot_reach), at(47, p.height);
  }
  m(1056, v.near), m(4928, v.bearing);
  for (size_t i = 0; i < v.teams.size(); ++i) {
    const Memory at = m.at(6864 + 20 * i);
    PitchTeam& t = v.teams[i];
    at.as<int32_t>(0, t.side), at(4, t.attack_direction), at(8, t.lines.front), at(12, t.lines.middle), at(16, t.lines.back);
  }
  return v;
}
