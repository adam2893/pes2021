// A7 path I stage I2a (docs/a7-path-i-criteria-2026-12-12.md 7.2 / 7.3): the player event's club pick and valuation, as pure functions
// over the World. Reading: private-reference/t7/a7/notes.md "Session 121" / "Session 122" (Windows decompiles, PS4 twins agree on the
// call shape and the draws). fidelity: behavioural, static (probable); nothing here is verified against a capture yet, and the
// integration (the record's five clubs, Roll's hit order, save) is the main session's.
//
//   event_valuation  PlayerEvent_OfferValue 0x140F646B0 (+ the draw gate 0x140F65E70, the trait factor 0x1415394A0)
//   pick_candidates  PlayerEvent_PickClubs_Candidates 0x140F635B0 (+ the manager's lists 0x140F632E0 all clubs, 0x140F62C00 excluded)
//   pick_clubs       PlayerEvent_PickClubs 0x140F66610: passes A-D, the Below(|C|) fill, then finish_pick (0x140F66D30)
//   event_valid      sub_140F65FD0, the validity test after the pick
//
// Randomness: `rng` is the game's Random_Xorshift128 (below = Random_Xorshift128_Below, next = the shuffle's step). Every bound the
// functions draw goes through rng.below, so a test sets rng.trace to record the exact sequence of arguments (a shuffle step shows as 0).
//
// Not ported, explicit (an issue is appended where a result depends on it, never a silent substitute):
//   - game kind 10 (Become a Legend) filters of PickClubs (sub_140F61760, sub_140F61830): not Master League;
//   - story scene 71 (World::scenes) of a World without scene records, as one loaded from a capture: read as not shown (issue);
//   - the tracker slot byte +12 of the validity test: no port command writes it, so `tracker_flag12` stays false (valid, no valuation call);
//   - Team_GetReserveLink (team +0x62C) of the manager's club in the all-clubs list: invalid on all 659 vanilla teams (probes 58 / 60),
//     the World does not hold it, so it never excludes a club.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "scout/day_calendar.h"

namespace pes::ml {

constexpr size_t kPickRecordClubs = 5;  // the pending record's team handles +8..+24

// The fields of a pending record (0x2C bytes in the game) the pick and the valuation read or write.
struct PickRecord {
  uint32_t player = 0xFFFFFFFFu;  // player index (>= players.size(): SquadRef_Invalid)
  int type = 0;                   // +0x1C
  std::array<uint32_t, kPickRecordClubs> clubs{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};  // +8..+24
  int32_t value = 0;              // +0x24: UserOffer_FeeCap(player, manager club), written at the roll hit
  uint32_t club0() const { return clubs[0]; }  // sub_140F16C40 / sub_140EE22F0(record): the first handle
};

// The PlayerEvent_Manager's two per-step club lists (manager +144 excluded, +168 all clubs; built when empty, cleared by ResetStep
// 0x140F622A0). Per daily step, not saved. The game's test is emptiness, which the builders use; the flags record that a build ran.
struct PickManagerLists {
  std::vector<uint32_t> all, excluded;
  bool all_built = false, excluded_built = false;
};
void reset_manager_lists(PickManagerLists& l);
// Roll's hit order (0x140F62770): every valid club of the record is appended to the excluded list (sub_140F626D0 = push_back).
void append_excluded(PickManagerLists& l, const PickRecord& r);

// ComAgent_ClubPlan for one club as the pick reads it: the plan's tier byte (+4) and the flags of `player` in it (sub_140F5D270 / the
// squad entry, plan_flags_of). The default takes the agent's plan (scout::club_plan).
struct PlanFacts { int tier = 0; uint32_t flags = 0; };

struct PickContext {
  const World& w;                         // the user club = w.manager_club (EditData_FindTeamByKind kind 3)
  const MlTables& t;
  const scout::DayCalendar& cal;
  competition::Xorshift128& rng;
  PickManagerLists& lists;
  const std::vector<std::array<uint32_t, kPickRecordClubs>>& pending;  // every pending record's clubs, record order (the excluded list)
  std::vector<std::string>& issues;
  std::function<PlanFacts(uint32_t team, uint32_t player)> plan_facts;  // null: club_plan + plan_flags_of
  uint32_t today = 0;                     // Date_Today: the roll's date (PlayerEventDay::today)
};

// sub_140F632E0 / sub_140F62C00: built when empty, then returned.
const std::vector<uint32_t>& manager_all_clubs(PickContext& c);
const std::vector<uint32_t>& manager_excluded_clubs(PickContext& c);

// sub_140F646B0. 0 for an invalid player or an early exit (the player's tracker entry state != 0 and (event 8 passed this season or event 5
// not): the port's World::deals.entry_state holds the 40-slot states). One Below(10000) only when the draw gate holds. nullopt (issue
// appended) when UserOffer_FeeCap is not decidable (a dump-loaded World's entries), the trait table is not loaded or the calendar is.
std::optional<int32_t> event_valuation(PickContext& c, const PickRecord& r);

// PlayerEvent_ValueDrawGate (0x140F65E70), without a draw: the club would pay more than UserOffer_FeeCap and stands above the manager's club.
// nullopt (issue) when the cap is not decidable. Also asked by story scene 71 (ml/scene_tests.cpp).
std::optional<bool> event_draw_gate(PickContext& c, const PickRecord& r);
// 0x140EE8420: a type of event whose club the player would leave for, and an offer worth more than the manager may ask.
std::optional<bool> club_tempts(const World& w, const MlTables& t, uint32_t today, const PendingEvent& e);
// The earlier of the two days a club's loan offer may end on: the day before the window after the next one opens.
std::optional<uint32_t> short_loan_offer_end(const World& w, uint32_t today);

// PickClubs_Candidates: the candidate list C (team handles, the all-clubs list's order). nullopt when the valuation is unsupported. May draw
// (the valuation).
std::optional<std::vector<uint32_t>> pick_candidates(PickContext& c, const PickRecord& r);

// PickClubs_Finish: sort P by handle & 0x3FFF (the MSVC introsort), std::unique on the whole handle, Random_ShuffleMsvc only when more than
// `need` remain, then the first min(need, |P|, 5) go into r.clubs (full handle).
void finish_pick(std::vector<uint32_t> p, size_t need, PickRecord& r, competition::Xorshift128& rng);

// PickClubs: fills r.clubs. false (issue appended) when the candidates are unsupported; true otherwise, also when C is empty (the record
// keeps its invalid clubs, and Roll drops it).
bool pick_clubs(PickContext& c, PickRecord& r);

// sub_140F65FD0: the validity test after the pick. `tracker_flag12`: the player's tracker slot byte +12 (unresolved, see above). Without it
// the record is valid and no valuation is made. With it: valid when the valuation is 0 or equals the fee cap, or when the player's value is
// below the valuation; invalid otherwise (decompile and PS4 twin 0x1243A30 agree; the session 121 note words the last two cases the other way).
// nullopt when a needed value is not decidable.
std::optional<bool> event_valid(PickContext& c, const PickRecord& r, bool tracker_flag12 = false);

// A7 I2b (docs/a7-path-i-criteria-2026-12-12.md 8.1): the generator of PlayerEvent_DailyStep_ML (0x140F2F350) for a record whose maturity
// roll hit. Static (probable), notes "Session 120" / "Session 123".
//
// PlayerEvent_OnMatured 0x140F63EE0: the offer's loan end. Date_Invalid (no draw) for a type whose row byte +0x1E is clear. Else v12 =
// NextWindowStart(NextContractWindowEnd(today - 1)) - 1 day, v23 = NextWindowStart(v12 + 1 day) - 1 day (days stepped on the no-leap
// month table, as the game's helpers; `today - 1` on the same table is a guess), and the player's tracker entry's contract end E: no
// entry -> draw; E before v12 -> Date_Invalid (the loan type becomes a transfer offer); E on or after v23 -> draw; else v12. Draw:
// Below(100) < 70 -> v23, else v12 (one draw at most). nullopt (issue) when the entries are unknown or a window date is not held.
std::optional<uint32_t> event_offer_date(PickContext& c, const PickRecord& r);

// The offer itself, in the game's order: OnMatured, the valuation (event_valuation, may draw), the row's flag (byte +0x20), the
// TeamContract's fee (0x140F2A2B0: the valuation, or Transfer_OfferFee(player, club0, user club, loan = date valid, check 1) when it is
// 0), Offer_Check (user branch), and for a transfer (date invalid) ComAgent_BuildContractOffer (ComAgent_ContractLength draws; wage
// MLSetup_PlayerWage; offer value Finance_Player_OfferValue) and Offer_Check. Outer nullopt (issue): not decidable. Inner nullopt: an offer
// was refused (the record is dropped). Otherwise the deal to queue (seller the user club, buyer club0, plan_kind = the flag).
std::optional<std::optional<PassDeal>> build_event_offer(PickContext& c, const PickRecord& r);

}  // namespace pes::ml
