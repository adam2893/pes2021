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

using ml::TeamSearchFields;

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
std::vector<ClubSearch> search_pass_clubs(const ml::World& w, const ml::MlTables& t,
                                          pes::competition::Xorshift128& rng, const AfterClub& after_club = {});

// PlayerSearch_BuildPool (0x140F97C40) for one context on a freshly built index (Rebuild, Refresh, the window-date refresh): the
// searching club, the try kind (SetKind) and the 13 position ranges [lo, hi]. Kinds 8 to 10 draw (CoinFlipFilter). The players in pool
// order. Used to compare the index with logged game pools (daily_club_pass_test).
std::vector<uint32_t> search_pool(const ml::World& w, const ml::MlTables& t,
                                  pes::competition::Xorshift128& rng, uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo,
                                  const std::array<int8_t, 13>& hi);

// The agent's search over the World's persistent index (World::agents.index), shared by the club pass and the layer pass of every day: the
// buckets of its last rebuild, the players already handed out (FUN_140F98D40) until the next rebuild and, per layer club, Layer_Select
// (PlayerSearch_Layer_RunProcesses) over the processes of the club's set. Sets 1 to 4 are ported (the game's 24 processes);
// a branch not read adds an issue.
class Searcher {
 public:
  // `world` is the same object as `w`: the sale processes (MarkSaleListed) set Player +0x148 bits 17 and 18 on it.
  Searcher(ml::World& world, const ml::MlTables& t, pes::competition::Xorshift128& rng);
  ~Searcher();
  Searcher(const Searcher&) = delete;
  Searcher& operator=(const Searcher&) = delete;
  // A pass's start: the index built (Rebuild, Refresh) if it is not yet, then Index_RefreshIfDue's refresh on a window date.
  void prepare();
  // PlayerSearch_Index_RebuildStep (ComAgent_DailyWork on an event-6 or event-3 day): Rebuild from today's World.
  void rebuild_index();
  // PlayerSearch_BuildLayers' index part (Rebuild, Refresh; no draws), as ComAgentComponent_Ctor runs it at a career load or the setup.
  void build_index();
  // ComAgent_SearchPassClubs over the persistent index (RefreshIfDue, then layer 1's processes per club, as search_pass_clubs).
  std::vector<ClubSearch> club_pass(const AfterClub& after_club = {});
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
