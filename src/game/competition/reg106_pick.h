// Entrant pick of regulation 106 (the 4-club December mini league). Port of FUN_1413598c0 -> FUN_141359A60 (confidence
// probable, read 2026-11-09; addresses in the report, not yet in db/seeds): run on the day of calendar event type 0x34
// (26 December), the season event 7 handler (Competition_Reg106_StoreList, 27 December) then files the list.
// Rule: [user club, when it is the winner of cup 10 or its league's champion] + [winner of cup 10]; then the champions of
// the leagues 29, 67, 161, 120, 162, 167 and 52 whose association differs from the cup winner's and the user's, weakest
// club ranking first; the strongest are taken from the back until `count` clubs, skipping clubs already listed.
// fidelity: probe 45 dump 16 -> 17 gives [1250, 2191, 4094, 2404] in that order (ml_consistency_test).
// shortcut: eligibility (FUN_1415774c0, relocated) is taken as always true; the game's other branch (user league kind 5)
// and the `league champion` test for the user club are not ported (the caller passes the answer).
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
};

std::vector<uint32_t> pick_reg106(const Reg106Input& in);

}  // namespace pes::competition
