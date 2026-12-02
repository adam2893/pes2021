// Entrant pick of regulation 106 (the 4-club December mini league). Port of FUN_1413598c0 -> FUN_141359A60 (confidence
// probable, read 2026-11-09; addresses in the report, not yet in db/seeds): run on the day of calendar event type 0x34
// (26 December), the season event 7 handler (Competition_Reg106_StoreList, 27 December) then files the list.
// Rule: [user club, when it is the winner of cup 10 or its league's champion] + [winner of cup 10]; then the champions of
// the leagues 29, 67, 161, 120, 162, 167 and 52 whose association differs from the cup winner's and the user's, weakest
// club ranking first; the strongest are taken from the back until `count` clubs, skipping clubs already listed.
// fidelity: probe 45 dump 16 -> 17 gives [1250, 2191, 4094, 2404] in that order (ml_consistency_test).
// The user club and the cup winner need Competition_Team_Reg106Eligible (0x1415774C0; `eligible`, null = always); the
// league champions do not. The user club's champion test is the caller's (ml::day_competitions, Competition_Reg106_PickRanked
// 0x141359A60 read 2026-12-02). An empty `champions` slot is skipped (the game falls back from position 0xD to 0).
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace pes::competition {

struct Reg106Input {
  uint32_t user = 0xFFFFFFFFu;
  bool user_is_league_champion = false;
  uint32_t cup_winner = 0xFFFFFFFFu;               // winner of regulation 10
  std::vector<uint32_t> champions;                  // leagues 29, 67, 161, 120, 162, 167, 52 (0xFFFFFFFF when none)
  std::function<int32_t(uint32_t)> association;     // Competition_Team_AssociationKey
  std::function<uint32_t(uint32_t)> rank;           // club ranking position, smaller is stronger
  size_t count = 4;                                 // regulation +0x30C & 0x7F
  std::function<bool(uint32_t)> eligible;           // Competition_Team_Reg106Eligible; null = every club
};

std::vector<uint32_t> pick_reg106(const Reg106Input& in);

}  // namespace pes::competition
