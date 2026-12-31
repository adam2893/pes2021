// The fixed tables of the movement rules: which row of the clip table belongs to which movement. They exist only in the executable.
// Source: PES2021.exe 1.01.00, 0x1425DD660 to 0x1425DDF4F and 0x14344E0E0.
#pragma once

#include <array>
#include <cstdint>

namespace pes::match {

// Directions relative to the player, as an index: straight on, 45, 90, 135, 180 degrees to the side of growing angles, then the same to
// the other side.
inline constexpr int kDirections = 10;
inline constexpr std::array<float, kDirections> kDirectionAngle = {0.0f, 45.0f, 90.0f, 135.0f, 180.0f, 0.0f, -45.0f, -90.0f, -135.0f, -180.0f};
inline constexpr std::array<int32_t, kDirections> kDirectionColumn = {9, 11, 13, 15, 17, 8, 6, 4, 2, 0};  // of the clip table

using RowsByPace = std::array<std::array<int32_t, 8>, 4>;  // speed class, then style

inline constexpr RowsByPace kWalkRows = {{{1325, 1325, 1325, 1326, 1331, 1332, 1333, 1351},  // any direction, looking elsewhere
                                          {1337, 1337, 1337, 1338, 1340, 1341, 1342, 1351},
                                          {1345, 1345, 1345, 1346, 1348, 1349, 1350, 1352},
                                          {1345, 1345, 1345, 1346, 1348, 1349, 1350, 1352}}};
inline constexpr std::array<int32_t, 8> kTurnOnTheSpotRows = {1353, 1353, 1354, 1355, 1357, 1358, 1359, 1360};  // by style
inline constexpr RowsByPace kWalkStartRows = {{{1361, 1361, 1362, 1364, 1365, 1366, 1364, 1367},
                                               {1368, 1368, 1369, 1370, 1372, 1373, 1374, 1374},
                                               {1375, 1375, 1376, 1377, 1383, 1384, 1385, 1385},
                                               {1378, 1378, 1379, 1380, 1386, 1387, 1388, 1388}}};
inline constexpr RowsByPace kStopRows = {{{1398, 1398, 1399, 1400, 1401, 1402, 1403, 1403},
                                          {1404, 1404, 1405, 1406, 1407, 1408, 1409, 1409},
                                          {1410, 1410, 1411, 1412, 1413, 1414, 1415, 1415},
                                          {1416, 1416, 1417, 1418, 1419, 1420, 1421, 1421}}};
inline constexpr RowsByPace kWalkStopRows = {{{1422, 1422, 1423, 1424, 1425, 1426, 1427, 1434},
                                              {1428, 1428, 1429, 1430, 1431, 1432, 1433, 1434},
                                              {1428, 1428, 1429, 1430, 1431, 1432, 1433, 1434},
                                              {1428, 1428, 1429, 1430, 1431, 1432, 1433, 1435}}};

// The kinds of running. A run mixes two of a set's clips; the four here stand for it when a single clip is asked for.
enum class RunSet : uint8_t {
  normal, near_ball, sideways, sideways_mirrored, sideways_low, sideways_low_mirrored, guard_side, guard_side_far, adjust, sprint, near_ball_sprint,
  sideways_sprint, sideways_sprint_mirrored, tired, tired_more, relaxed, guard_back, none
};
// He keeps an opponent off while he runs: others are slowed by him, and his arms and the room around him are his own.
constexpr bool guards(RunSet set) { return set == RunSet::guard_side || set == RunSet::guard_side_far || set == RunSet::guard_back; }
inline constexpr std::array<std::array<int32_t, 4>, 17> kRunClips = {{{3633, 3011, 3077, 3133}, {3633, 3011, 2882, 2887}, {3624, 2888, 2898, 2906}, {3624, 2888, 2898, 2906},
                                                                      {3624, 2888, 1716, 2906}, {3624, 2888, 1716, 2906}, {3633, 3011, 2287, 2288}, {3633, 3011, 2287, 2289},
                                                                      {3633, 3144, 3145, 3142}, {3633, 3011, 3077, 3142}, {3633, 3011, 2882, 3142}, {3624, 2888, 2898, 2907},
                                                                      {3624, 2888, 2898, 2907}, {3635, 3031, 3077, 3133}, {3635, 3032, 3077, 3133}, {3635, 3011, 3077, 3141},
                                                                      {2277, 2279, 2285, 2289}}};
inline constexpr std::array<int32_t, 17> kRunBlend = {80, 85, 88, 88, 89, 89, 82, 84, 81, 93, 86, 90, 90, 91, 92, 87, 83};  // of the parametric blend table

}  // namespace pes::match
