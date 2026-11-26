// The CPU player search's club layers (FUN_140F9AB20, from the setup's PlayerSearch_BuildLayers pass): four lists of clubs, one per band
// of the club-ranking byte (table PlayerSearch_LayerRows: [8, 9], [6, 7], [3, 5], [0, 2]), each in team-record order then shuffled with
// Random_ShuffleMsvc, with a cursor at 0. PlayerSearch_Layer_NextClubBatch hands them out later; the setup's batches draw nothing.
// fidelity: exact on probe 65b's emulated setup (tests/game/scout_test.cpp: the four lists before and after the shuffle, 550 draws).
// The lists are the agent's runtime state (heap), not EditData.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::scout {

struct SearchLayer {
  int layer = 0;
  std::vector<uint32_t> clubs;  // team handles, shuffled
  uint32_t cursor = 0;          // layer object +0x20
};

// One layer's list in team-record order, before the shuffle: agent clubs (club_plan.h agent_club) whose ranking byte (ranking_byte) lies in
// the row's band; in the Master League game kind (9) the user-controlled club (+0x41D == 0) is left out.
std::vector<uint32_t> layer_clubs(const ml::World& w, const ml::SearchLayerTables& t, int layer);

// FUN_140F9AB20 for layers 0..3 in order, each list shuffled as it is built.
std::array<SearchLayer, 4> build_search_layers(const ml::World& w, const ml::SearchLayerTables& t, pes::competition::Xorshift128& rng);

}  // namespace pes::scout
