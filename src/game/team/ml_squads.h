// Master League start-of-game squads: loan loading and expired-loan returns.
// Ports the ML loan loader (read 2026-11-05) and MLTransfer_LoanReturns_Run. fidelity: approximate: the exe sorts
// in its in-memory player record order (not derivable from files yet); with file order 1010 of 1021 loads match
// offline, with the dumped memory order 1017 of 1021. The user-club option (owner = user club) is not ported.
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

constexpr size_t kMlRosterCap = 40;  // owner squad + loaned-out players
constexpr size_t kMlOwnMin = 11;     // a club keeps at least 11 own players

MlResult build_ml_squads(const MlInput& in);

}  // namespace pes::team
