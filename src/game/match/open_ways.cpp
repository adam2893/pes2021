#include "match/open_ways.h"

#include <cmath>

#include "match/pitch_lines.h"
#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

OpenWays open_ways(const PitchView& pitch, int32_t by, const Vec3& from) {
  OpenWays out;
  const auto& others = pitch.near[static_cast<size_t>(by)][by < 11 ? 1 : 0];
  for (size_t n = 0; n < out.open.size(); ++n) {
    const auto way = static_cast<float>(2 * n + 1);
    Vec3 end = from;
    go(end, way, 100.0f);
    bool& open = out.open[n] = true;
    for (const Neighbour& q : others) {
      if (q.player < 0 || q.player >= kPlayersOnPitch || q.distance_squared > 12.25f) break;
      const Vec3& place = pitch.players[static_cast<size_t>(q.player)].position;
      const float off = std::fabs(math::turn(math::wrapped_degrees(direction(from, place)), way));
      if (off < 15.0f || (q.distance_squared < 7.84f && off <= 90.0f && circle_crossings(from, end, place, 0.8f))) {
        open = false;
        break;
      }
    }
  }
  return out;
}

}  // namespace pes::match
