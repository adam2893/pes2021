// IA2 scripted user policy for the five-season audit (docs/ia2-scripted-user-criteria-2026-12-14.md). Test code only.
// plan() sees a const World and no generator (RNG isolation by construction); apply() is the only place that drives the game, and only
// through the public command entry points (run_user_command, run_user_reoffer). Stage IA2a: none, renewals, purchases, incoming_counter.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace ia2 {

enum class Scenario { None, Renewals, Purchases, IncomingCounter };
std::optional<Scenario> parse_scenario(const std::string& name);  // nullopt: unknown or not in IA2a
const char* scenario_name(Scenario s);

struct Action {
  enum class Kind { Offer, Reoffer, AcceptPurchase, AcceptOffer } kind = Kind::Offer;
  uint32_t player = 0, seller = 0;                       // Offer
  int list = 0;                                          // Reoffer
  size_t slot = 0;                                       // Reoffer, AcceptPurchase
  std::optional<int32_t> fee;                            // Reoffer
  uint16_t contract_a = pes::ml::kNoContract, contract_b = pes::ml::kNoContract;  // AcceptPurchase
};

// What plan() needs beyond the World. Held by the driver (not in the World, not touched by the resume leg).
struct ScriptState { int64_t last_offer_week = -1; };

std::vector<Action> plan(const pes::ml::World& w, const pes::ml::MlTables& t, Scenario s, const ScriptState& st);

// Counts by name, before / after UserDeals::first_unsupported is set.
struct ScriptCounts {
  std::map<std::string, std::array<size_t, 2>> n;
  bool after = false;  // the boundary has been seen (updated by ScriptWatch::sync)
  std::string boundary_text;
  std::map<std::string, std::string> reasons;  // first issue text of each command kind and non-Done result
  void add(const std::string& k, size_t v = 1) { n[k][after ? 1 : 0] += v; }
};

// IA2-2 status transitions of registered contracts, kept by (id, serial). Legal: unchanged, forward (old < new), closing (1, 3 or 4 -> 2,
// UserClubTracker_CloseSlot), anything to unregistered; 2 / 6 / 7 only go to 7. Every other move is a violation. `histogram` holds the
// "old>new" counts (the spec's strict set 1>2, 1>3, 3>4 is a subset of the legal moves; the others are ported paths, see the spec doc).
struct StatusWatch {
  std::map<std::pair<uint16_t, uint32_t>, uint8_t> prev;
  std::map<std::string, size_t> histogram;
  size_t violations = 0;
  std::string first;  // description of the first violation
  void check(const pes::ml::World& w);
};

// Read-only observation of the scenario's effects: CPU answers, executions, renewals, rounds, expiries, the boundary.
struct ScriptWatch {
  ScriptCounts counts;
  ScriptWatch();
  void observe(const pes::ml::World& w, const pes::ml::DayReport* day);  // after a driver step
  // Updates the before / after phase: when the World's boundary (first_unsupported) has just been set, the phase flips and the last of
  // `texts` (the issue text of the step or command) is kept as the boundary text.
  void sync(const pes::ml::World& w, const std::vector<std::string>* texts);
  void note_deals(const pes::ml::DealsReport& d);
 private:
  std::map<std::pair<int, std::pair<uint16_t, uint32_t>>, bool> slots_;  // (list, identity) -> was agreed at the last look
  std::set<std::pair<uint16_t, uint32_t>> long_;                          // negotiations already counted at >= 3 rounds
  void scan(const pes::ml::World& w);
};

// Applies the actions with the game generator; counts every command by kind and result and the CPU answers its reports carry.
void apply(pes::ml::World& w, const pes::ml::MlTables& t, pes::competition::Xorshift128& gen, const std::vector<Action>& acts, ScriptState& st,
           ScriptWatch& watch);

}  // namespace ia2
