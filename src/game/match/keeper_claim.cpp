#include "match/keeper_claim.h"

#include "match/action_groups.h"
#include "match/save_decision.h"

namespace pes::match {
namespace {

constexpr int32_t number(KeeperTask task) { return static_cast<int32_t>(task); }
// Works of players of the field, which he can have, too; the names after the actions that belong to them.
constexpr int32_t kGetsBall = 2, kDribbles = 3, kKeepsBall = 4, kPasses = 18;

// He has gone for it: does he still?
bool goes_on(const KeeperClaimView& v) {
  const bool to_come = v.played < v.touch;
  if (saves_or_picks_up(v.action) && (to_come || leaves_untouched(v.clip) || v.action == static_cast<int32_t>(SaveKind::snaps_under))) return true;
  if (sends_ball(v.action)) return to_come;
  switch (v.work) {
    case kDribbles: return v.owner != v.keeper;
    case kKeepsBall: case kPasses: case kPasses + 2: case kPasses + 4: case kPasses + 6: case number(KeeperTask::clears): case number(KeeperTask::presses_outside): case number(KeeperTask::presses): return true;
    case kGetsBall: case number(KeeperTask::gets_pass): case number(KeeperTask::saving_move): return v.first_there == v.keeper;
    default: return false;
  }
}

}  // namespace

bool claims_ball(bool claims, const KeeperClaimView& v) {
  if (!is_player(v.keeper) || v.phase != 1 || v.first == v.keeper) return false;
  if (claims) claims = goes_on(v);
  else if (v.side_has && v.work != number(KeeperTask::presses_outside) && v.work != number(KeeperTask::presses) && v.work != number(KeeperTask::saving_move)) return false;
  return claims || v.weighed;
}

}  // namespace pes::match
