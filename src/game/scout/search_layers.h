// The CPU player search's club layers (FUN_140F9AB20, from the setup's PlayerSearch_BuildLayers pass): four lists of clubs, one per band
// of the club-ranking byte (table PlayerSearch_LayerRows: [8, 9], [6, 7], [3, 5], [0, 2]), each in team-record order then shuffled with
// Random_ShuffleMsvc, with a cursor at 0. PlayerSearch_Layer_NextClubBatch hands them out later; the setup's batches draw nothing.
// fidelity: exact on probe 65b's emulated setup (tests/game/scout_test.cpp: the four lists before and after the shuffle, 550 draws).
// The lists live in the agent component (heap), and the game's save carries them with their cursors and sets (reload_search_layers).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::scout {

using ml::SearchLayer;

// One NextClubBatch result: the clubs and the process set (2..4) they are searched with.
struct ClubBatch {
  std::vector<uint32_t> clubs;
  int set = 0;
};

// PlayerSearch_Layer_NextClubBatch (0x140F9ADD0): batch = row byte 2 + difficulty (EditData +0x1789485) of the layer's row; hands out
// clubs[cursor, min(cursor + batch, n)) with the set as it was, advances the cursor and, once it has reached the end, shuffles the list
// (Random_ShuffleMsvc), moves to the next set (4 wraps to 2) and rewinds. Fidelity: exact by reading (probe 69 check 1).
ClubBatch next_club_batch(SearchLayer& layer, const ml::SearchLayerTables& t, uint8_t difficulty, pes::competition::Xorshift128& rng);

// One layer's list in team-record order, before the shuffle: agent clubs (club_plan.h agent_club) whose ranking byte (ranking_byte) lies in
// the row's band; in the Master League game kind (9) the user-controlled club (+0x41D == 0) is left out.
std::vector<uint32_t> layer_clubs(const ml::World& w, const ml::SearchLayerTables& t, int layer);

// FUN_140F9AB20 for layers 0..3 in order, each list shuffled as it is built.
std::array<SearchLayer, 4> build_search_layers(const ml::World& w, const ml::SearchLayerTables& t, pes::competition::Xorshift128& rng);

// The layers at a career load (MLNegotiations_LoadSaveBlock 0x140F6DA40): the save holds the four lists as one (layer 0's clubs first) and
// each layer's cursor and set. Every layer takes from that one list, in its order, the clubs whose ranking byte lies in the layer's band now
// (0x140F9BF00), and keeps its cursor and set. Nothing is shuffled or drawn, so with unchanged ranking bytes the layers come back as saved;
// a club whose byte has moved to another band since the lists were built changes layer here and nowhere else.
// Not reproduced: the save's one list ends at 700 clubs (0x140F717B0). The original database stays below that; the port sets no limit.
std::array<SearchLayer, 4> reload_search_layers(const ml::World& w, const ml::SearchLayerTables& t, const std::array<SearchLayer, 4>& saved);

}  // namespace pes::scout
