// Master League start-of-game squads: loan loading and expired-loan returns.
// Ports the ML loan loader (MLSetup_LoadLoans, read 2026-11-05) and MLTransfer_LoanReturns_Run. The loader is exact when
// `players` is in the career's creation record order (ml::creation_population), which ml::build_creation_squads passes:
// career_squads_test, probe 52, 1,021 of 1,021 loans and every loan field equal. The user-club option is drop_owner.
// build_ml_squads is approximate: callers that pass Player.bin order (platform compute_team_keys) see 1,010 of 1,021
// loads (probe 22 offline), and its returns use the file ends (see below).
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
  // Master League Original Lineup (EditData +0x17893F4 = 0): MLSetup_LoadLoans drops every loan this team owns before the squad-size
  // fixes (the player stays at his club without a loan); 0 = none (Club Team Lineup)
  uint32_t drop_owner = 0;
};

struct MlResult {
  std::map<uint32_t, std::vector<uint32_t>> rosters;  // after returns
  std::set<uint32_t> loaded;                          // player ids whose loan was loaded
  std::set<uint32_t> returned;                        // loaded loans that expired before ml_date
};

constexpr size_t kMlRosterCap = 40;  // owner squad + loaned-out players
constexpr size_t kMlOwnMin = 11;     // a club keeps at least 11 own players

// The loader alone: `rosters` are the file rosters unchanged and `returned` is empty (ml_date is not read). The Master League
// constructor runs it, then the returns on the normalised loan ends (ml/career_squads.h return_expired_loans).
MlResult load_ml_loans(const MlInput& in);
// The loader, then the returns of loaded loans whose file end (YYYYMMDD) is before ml_date. shortcut: the game returns on the loan
// ends after MLSetup_NormalizeLoanEnds, which needs the contracts (docs/k7-stage3-2026-11-25.md); the team-key computation
// (platform/pc/team_keys.cpp) still uses the file ends.
MlResult build_ml_squads(const MlInput& in);

}  // namespace pes::team
