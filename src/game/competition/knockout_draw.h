// ML continental knockout pairing (regs 4 and 6). Port of the drawer's pairing step (confidence probable; address
// in db/seeds), as modelled by src/tools/analysis/kopair28.py.
// fidelity: exact on 4 captured draws (probes 24 and 28). No random draws. The two fallback branches (re-pairing
// an earlier tie, then a forced pairing) are read but no capture reaches them.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

namespace pes::competition {

struct KnockoutTeam {
  uint32_t handle;
  uint32_t group;    // 0xFFFFFFFF = none (clubs dropping in from another competition)
  uint16_t country;  // 0xFFFF when the club has a league
  uint16_t league;   // league regulation id, 0xFFFF when none
};

// a: group winners in group order, then the first half of the extra clubs; b: runners-up, then the rest.
// Two clubs conflict when they share a group, or else a league (country when the first has no league).
// Each round both lists are sorted by conflict count (exchange sort, ascending); b's last club gets the last
// non-conflicting club of a. Returns the pairs in a's original order (a[i], its opponent), or nullopt where the
// game fails (sizes differ, or a slot is filled twice).
std::optional<std::vector<uint32_t>> pair_knockout(std::vector<KnockoutTeam> a, std::vector<KnockoutTeam> b);

}  // namespace pes::competition
