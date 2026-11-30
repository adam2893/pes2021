// The search half of the CPU agents' creation-day club pass (K9): ComAgent_SearchPassClubs (0x140F2B310) over the teams, per club the
// layer-1 search (two processes: FillSquadTo18 with the total quota, TopUpPositions with per-position quotas), over the player search
// index (PlayerSearch_Index_Rebuild / _Refresh / _Include). Its result is the list of (club, player) entries the game hands to
// ComAgent_PlanTransfer, and every generator draw the search makes. Offers and deal execution are not ported.
// fidelity: exact by reading (decompile and disassembly of every function named in the comments); replayed in
// tests/game/clubpass_search_test.cpp against probe 62d's draw log and probe 62c's moves. Read 2026-11-28.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::scout {

// One result entry (0x14 bytes in the game: ref, club handle, process byte, try kind).
struct SearchResult {
  uint32_t club = 0xFFFFFFFFu;  // the searching club's handle
  uint32_t player = 0;          // player index
  uint8_t process = 0;          // 1 = FillSquadTo18's process, 2 = TopUpPositions' (process +0x1D8)
  uint32_t kind = 0;            // the try kind that found him (ctx +0x690)
};

// Team-record fields the search reads that ml::Team does not hold (loaded by the platform, one per team record, in w.teams order): +0x63C raw,
// the three region / regulation shorts +0x664 (a player's region +0x144 and the league regulation are both compared with them), the league
// handles +0x678, and the two handle triples +0x658 and +0x630.
struct TeamSearchFields {
  uint32_t w63c = 0;
  std::array<uint16_t, 3> region3{};
  std::array<uint32_t, 3> league_slot{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  std::array<uint32_t, 3> league_value{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};  // +0x66C: the league values the try kinds 11..13 match
  std::array<uint32_t, 3> link_a{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  std::array<uint32_t, 3> link_b{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  // read by the club pass's offers (scout/club_pass.h), not by the search: +0x598 (a fee figure; -1 in every vanilla record), +0x648 (the
  // fee limit FUN_140F2D1D0 scales; 0 = the tier table's) and the three related-club handles +0x684 (FUN_140F1C740)
  int32_t w598 = -1;
  int32_t w648 = 0;
  std::array<uint32_t, 3> related{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
};

struct ClubSearch {
  size_t team = 0;                   // team index
  std::vector<SearchResult> results;  // process 1's list then process 2's, each sorted by player index and deduplicated
};

// FUN_14151E340: the transfer-window dates, 1 to 31 January and 1 July to 31 August (RefreshIfDue refreshes the index on them).
bool transfer_window_date(uint32_t date);

// ComAgent_SearchPassClubs on today's world (w.date). The index is built as PlayerSearch_BuildLayers builds it (Rebuild, Refresh) and
// refreshed again on a window date. `after_club` runs after each eligible club's results, in the game where ComAgent_PlanTransfer
// takes them (and draws); a caller that has not ported it consumes the draws there. Returns the clubs that found anyone.
using AfterClub = std::function<void(const ClubSearch&, pes::competition::Xorshift128&)>;
std::vector<ClubSearch> search_pass_clubs(const ml::World& w, const std::vector<TeamSearchFields>& team_fields, const ml::MlTables& t,
                                          pes::competition::Xorshift128& rng, const AfterClub& after_club = {});

// PlayerSearch_BuildPool (0x140F97C40) for one context on a freshly built index (Rebuild, Refresh, the window-date refresh): the
// searching club, the try kind (SetKind) and the 13 position ranges [lo, hi]. Kinds 8 to 10 draw (CoinFlipFilter). The players in pool
// order. Used to compare the index with logged game pools (daily_club_pass_test).
std::vector<uint32_t> search_pool(const ml::World& w, const std::vector<TeamSearchFields>& team_fields, const ml::MlTables& t,
                                  pes::competition::Xorshift128& rng, uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo,
                                  const std::array<int8_t, 13>& hi);

// The search state of one agent day, shared by the club pass and the layer pass (they use one index and its marks): the index as the pass
// leaves it, the players already handed out (FUN_140F98D40) and, per layer club, Layer_Select (PlayerSearch_Layer_RunProcesses) over the
// processes of the club's set. Sets 1 to 3 are ported (24 processes defined in the game; ids 1..16 here); set 4 adds an issue and does nothing.
class Searcher {
 public:
  // `world` is the same object as `w`: the sale processes (MarkSaleListed) set Player +0x148 bits 17 and 18 on it.
  Searcher(ml::World& world, const std::vector<TeamSearchFields>& team_fields, const ml::MlTables& t, pes::competition::Xorshift128& rng);
  ~Searcher();
  Searcher(const Searcher&) = delete;
  Searcher& operator=(const Searcher&) = delete;
  // Index_Rebuild, Index_Refresh and, on a window date, Index_RefreshIfDue's refresh: the index the layer pass starts from.
  void prepare();
  void mark_used(uint32_t player);
  // Layer_Select for club `handle` with process set `set` (2..4): the results of its collecting processes in process order; the sale
  // processes' players are marked on the World. Issues (unread branches met) accumulate in issues().
  ClubSearch layer_club(uint32_t handle, int set);
  const std::vector<std::string>& issues() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> p_;
};

}  // namespace pes::scout
