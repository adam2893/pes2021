// The CPU agents' creation-day club pass (K9), whole: the window status that opens it (FUN_14150D990 through FUN_140F2EAF0), the search
// (scout/player_search.h), per found player ComAgent_PlanTransfer (0x140F29A50) with its offers, their checks and the fee, then the deal
// flush (FUN_140F30BF0 -> TransferManager_ExecuteDealList -> TransferManager_ExecuteDeal_Mode0) that moves the players before
// Competition_Season_BuildSeason. Read from the decompiles and disassembly of every function named below (2026-11-28; the rules are
// summarised in the comments of club_pass.cpp).
// fidelity: exact by reading on the paths a CPU buyer takes; each branch that needs an unread function (the user club as seller, the
// a World without a calendar) is reported in ClubPassReport::issues instead of guessed.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "scout/player_search.h"
#include "scout/search_layers.h"

namespace pes::scout {

// ComAgent_Player_Unsignable (FUN_140F2D520): the record's +0x13C bit 26 is set, its age (field 0x2D) is 45 or more, or its state nibble
// is 4. Shared by the club pass's offer check and the user branch of ComAgent_Offer_Check (ml/user_answer.h).
inline bool player_unsignable(const ml::Player& p) { return (p.w13c >> 26 & 1) || (p.age & 0xFF) >= 45 || (p.w13c & 0xF) == 4; }

using PassDeal = ml::PassDeal;  // ml/pass_deal.h (moved for World::agents.deal_queue, A7 I2b)

struct ClubPassReport {
  int window_status = 0;                // FUN_14150D990 at creation (2 runs the pass)
  bool ran = false;
  std::vector<ClubSearch> searches;     // the search's clubs with results
  std::vector<PassDeal> deals;          // accepted, in queue order (the order they are executed in); after a flush, the executed ones
  size_t planned = 0;                   // PlanTransfer calls
  size_t refused = 0;                   // deals the flush's re-check refused (not executed)
  std::vector<ml::AgentPlanEntry> plans;  // diagnostic: every PlanTransfer call (outcome 0 queued / 1 refused)
  std::vector<std::string> issues;      // unread branches met; the World is not trustworthy when non-empty
};

// The pass on the World at the end of the creation job (today's date w.date), drawing from `rng` as the game does, then the deals
// executed on `w` in queue order. Rating tables from t.development.rating.
ClubPassReport run_creation_club_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// ComAgent_DailyWork's club pass (0x140F2E190, on an in-season day with calendar event 3 or 6, after ComAgent_RenewContracts): the
// same ComAgent_SearchPassClubs and PlanTransfer, with no window-status gate. The deals are only planned (rep.deals, in queue order):
// the agent's queue is flushed later in the day (ComAgent_DailyClubPass), after the layer passes have added theirs.
ClubPassReport run_daily_club_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// One layer club of ComAgent_SearchPassLayers: the layer, the process set it runs and the club handle. `before` runs before its
// Layer_Select (a test seeds the generator there), `after` once its results have gone through PlanTransfer.
struct LayerClubEvent {
  int layer = 0;
  int set = 0;
  uint32_t club = 0xFFFFFFFFu;
};
struct LayerPassHooks {
  std::function<void(const LayerClubEvent&, pes::competition::Xorshift128&)> before;
  std::function<void(const LayerClubEvent&, const std::vector<SearchResult>&, pes::competition::Xorshift128&)> after;
};

// ComAgent_SearchPassLayers (0x140F28240) on the day's World: the World's persistent index (World::agents.index; built first if it is
// not, then RefreshIfDue) with `used` marked as handed out (for a World loaded from a dump; the agent day passes none, the club pass
// having marked its players in the same index), then for each of the four layers NextClubBatch (batch from `difficulty`, EditData +0x1789485) and, per club, Layer_Select
// over the set's processes and ComAgent_PlanTransfer per result with the set's plan kind (set 1: 2, set 2: 1, sets 3 and 4: 0). The
// sale processes mark players on `w`. Deals are only planned (rep.deals).
ClubPassReport run_layer_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng,
                              std::array<SearchLayer, 4>& layers, uint8_t difficulty, const std::vector<uint32_t>& used,
                              const LayerPassHooks& hooks = {});

// ComAgent_DailyClubPass (0x140F2EAF0, the last daily component) -> ComAgent_FlushDeals (0x140F30BF0): the day's queued deals (the
// club pass's, then the layer passes', in queue order) executed on `w` as at creation (TransferManager_ExecuteDeal_Mode0). In season
// each deal goes through the agents' negotiation messages (ComAgent_RunDealStep, ComAgent_ProcessDeal, ContractStation) first; that
// chain draws nothing, and on probe 69's 1 July 2022 step every accepted layer deal (29 of 29) was executed that step with the offer's
// contract (behavioural: its refusal and counter-offer branches are not read). Returns the issues (unported branches met).
// Each deal's offers are re-checked (ComAgent_Offer_Check with agent +0xAE8 = its plan kind) on the World as the earlier deals left it,
// and a refused deal is not executed (Pass::flush in club_pass.cpp). Returns the executed deals, the refusals and the issues.
ClubPassReport flush_deals(ml::World& w, const ml::MlTables& t, const std::vector<PassDeal>& deals);

struct AgentDayReport {
  bool ran = false;                // `date` is a transfer-window date
  bool club_pass = false;          // a day with calendar event 3 or 6 (FUN_141576950)
  size_t planned = 0;              // PlanTransfer calls (club passes and layers)
  bool second_pass = false;        // the clubs searched again after the flush (day status 2)
  size_t second_planned = 0;       // its PlanTransfer calls, counted in `planned` too
  std::vector<PassDeal> deals;     // executed, in queue order
  size_t refused = 0;              // planned deals the flush's re-check refused
  size_t posted_incoming = 0;      // A7 I2b: queued offers for user players the shared flush posted to the user club
  std::vector<ml::AgentPlanEntry> plans;  // diagnostic: PlanTransfer calls (outcome 0 / 1), then the executed deals (outcome 2)
  std::vector<std::string> issues;
};

// The CPU agents' transfer work of one in-season day (`date`): ComAgent_DailyWork (0x140F2E190) when its gate holds (FUN_141571900:
// in season +0x178947C is 1 in every dump, so a transfer-window date, 1..31 January and 1 July..31 August; with +0x1789488 clear also
// ml::first_window_open): the club pass on a day with event 3 or 6, the four layer passes (w.agents). Then ComAgent_DailyClubPass, which has no such gate: the flush and, on a day of
// window status 2, one more club pass with its flush. The renewals that DailyWork runs
// first on those days are the caller's (the season and winter switches). The World is dated `date` while the agents run.
// Not reproduced: ComAgent_DailyClubPass on a day outside the windows. No capture shows a club short of players there, or joining one.
AgentDayReport run_agents_day(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng, uint32_t date);

// The agents' part of MLDay_TrackerComponentsStep (0x140F67E10, in ML_DayDriver after the user club's scouts), for a step that starts on a day
// the game stopped on for the user (day status 2; the game has stored today in +0x1789474 by then). First 0x140F2E230: the club search while
// ComAgent_DailyWork's gate holds, and on a window's last day (calendar event 5 or 8, a stop day too). Then ComAgent_DailyClubPass a second
// time that day. On any other day this part does nothing. A search does something only for a club still short of players, for example after a
// refused offer in the day's first pass.
// exact: probe 115's career 3, where club 1595 takes players 7511 and 7958 on 1 August 2020 (season_start_club_pass_test).
AgentDayReport run_agents_driver_step(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// FUN_14150D990 at creation in game kind 9 (no match in the day table yet, +0x17B5788 = 0; +0x1789480 is World::transfer_stops): today's calendar events
// in slot order through its switch until one gives 2, then 2 becomes 1 when the August-start flag is set.
// A World without a calendar adds an issue and gives 0.
int creation_window_status(const ml::World& w, std::vector<std::string>* issues);

}  // namespace pes::scout
