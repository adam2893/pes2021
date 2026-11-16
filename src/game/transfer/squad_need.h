// Squad-composition thresholds the CPU clubs' player search works to (Track C). Game-evidenced (probable: read from the decompiles, FINDINGS
// 2026-11-15 "CPU transfer search criteria setters", db/seeds/transfer_search1.tsv; not replayed):
//   PlayerSearch_Quota_FillSquadTo18 (0x140FB2870): a squad under 18 gets a total quota of 18 - count;
//   ComAgent_TopUpPositions (0x140FB28A0): counts the squad by registered position: no goalkeeper -> quota 1 at position 0; defenders (positions
//     1..3) under 4, midfielders (4..8) under 5, forwards (9..12) under 3 -> one quota unit per missing player at a position drawn in the group;
//   PlayerSearch_Quota_GoalkeeperMin3 (0x140FB2AF0, guess: the list read is the goalkeepers): under 3 -> quota 3 - count.
// Not game-evidenced (ours, calibrated to the dumps, transfer_model.cpp): the size a squad grows to.
#pragma once

namespace pes::transfer {

enum class PosGroup { GK, DF, MF, FW };

// Registered position (getter 0: 0 goalkeeper, 1..3 defenders, 4..8 midfielders, 9..12 forwards) to its group.
inline PosGroup pos_group(int regpos) {
  return regpos <= 0 ? PosGroup::GK : regpos <= 3 ? PosGroup::DF : regpos <= 8 ? PosGroup::MF : PosGroup::FW;
}

constexpr int kSquadFloor = 18;   // FillSquadTo18
constexpr int kMinGoalkeepers = 3;  // GoalkeeperMin3 (guess); TopUpPositions itself asks for one
constexpr int kMinDefenders = 4;  // TopUpPositions
constexpr int kMinMidfielders = 5;
constexpr int kMinForwards = 3;

}  // namespace pes::transfer
