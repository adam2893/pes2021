// The clips that a goalkeeper moves with, and what the game knows about how they lead into each other.
// Source: PES2021.exe 1.01.00: rows 0x1425E4FE0 to 0x1425E5700, links 0x143484B90, places of the feet 0x14345C550 and 0x143484110.
#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace pes::match {

using KeeperRow = std::array<int16_t, 8>;   // clips by direction of the way in his own axes: 0 ahead, 2 to his left, 4 back. 0: no clip

struct KeeperRows {                         // that go with a way of standing
  std::array<KeeperRow, 4> going;           // by gait: 0 slow steps, 1 quick steps, 2 run, 3 sprint
  std::array<KeeperRow, 4> stopping;        // by the class of speed he had
  std::array<KeeperRow, 4> braking;         // the same, but he goes on
  KeeperRow into_run, into_sprint;          // starts, by the direction in which they go
  std::array<KeeperRow, 3> turning_back;    // on the spot, by speed
};
KeeperRows keeper_rows(int32_t style, bool only_ahead);
bool keeper_stops(int32_t clip, size_t direction);     // one of the stops that some upright way of standing has out of a movement (gaits 1 to 3)
bool keeper_sprints(int32_t clip);                     // a sprint of any way of standing, or a start into one

// A clip that joins one gait to another: where he faces and goes at its start, seen from where he faces at its end, and the other way round.
struct KeeperLink {
  int16_t clip = 0;
  uint8_t kind = 0;                  // 0, 1 always; 2, 4 never; 3 only with the ball out of play; 5 only in some ways of standing
  uint8_t from = 0, to = 0;          // gaits: 0 stands, 1 to 3 as above, 4 sprint
  float faces_from = 0, faces_to = 0;
  float turn = 0;                    // of his front, 0 to 360
  float kmh_from = 0, kmh_to = 0;
  float way_from = 0, way_to = 0;    // directions
  float x = 0, z = 0;                // metres he covers
};
inline constexpr size_t kKeeperLinks = 678;
std::span<const KeeperLink, kKeeperLinks> keeper_links();
const KeeperLink* keeper_link(int32_t clip);   // null: no such clip

// Where his feet are in the clip of a link, at ten moments that share its length evenly: x, y, z of the right foot, then of the left one, millimetres from the root.
using KeeperFeet = std::array<std::array<int16_t, 10>, 6>;
const KeeperFeet& keeper_feet(const KeeperLink& link);

}  // namespace pes::match
