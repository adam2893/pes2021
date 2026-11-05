// Master League start-of-game squads: loan loading (cap 40 per owner) and expired-loan returns.
// Ports the effect of the new-ML squad build seen in probes 22/23 (FINDINGS 2026-11-05) and
// MLTransfer_LoanReturns_Run. fidelity: approximate: loader order not read; 1010 of 1021 loads reproduced offline.
// Pure logic on plain data: no game structs, no addresses.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <vector>

namespace pes::team {

struct MlPlayer {
  uint32_t id = 0;
  uint32_t owner = 0;     // owning club team id, 0 = no loan
  uint32_t loan_end = 0;  // decimal YYYYMMDD
  uint8_t value = 0;      // player_rating truncated to a byte
};

struct MlInput {
  std::map<uint32_t, std::vector<uint32_t>> rosters;  // team -> ordered player ids (file rosters)
  std::vector<MlPlayer> players;                      // in Player.bin record order
  std::function<bool(uint32_t)> is_ml_team;
  std::function<bool(uint32_t)> is_national;
  uint32_t ml_date = 0;                               // YYYYMMDD
};

struct MlResult {
  std::map<uint32_t, std::vector<uint32_t>> rosters;  // after returns
  std::set<uint32_t> loaded;                          // player ids whose loan was loaded
  std::set<uint32_t> returned;                        // loaded loans that expired before ml_date
};

constexpr size_t kMlRosterCap = 40;

MlResult build_ml_squads(const MlInput& in);

}  // namespace pes::team
