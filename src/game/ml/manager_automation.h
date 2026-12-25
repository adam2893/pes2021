// What the manager does about his posts in a career that runs without a person: audits, scripted runs, headless simulations.
// Our automation policy, not behaviour of the original game, which leaves every offer to the manager and does not go on without a choice of his after a
// dismissal (ml/manager_posts.h). The career's own options have no policy.
#pragma once

#include <cstdint>
#include <functional>
#include <map>

namespace pes::ml {

struct World;

struct ManagerPolicy {
  // False: a scene that dismisses him is closed without its effect and only reported (SceneReport::dismissals), so that a long run keeps its club.
  bool carries_out_dismissal = false;
  // Called once at every stop, after its scenes: he may choose, drop or ask for an offer (ml/manager_offers.h). Null: every offer passes.
  std::function<void(World&)> acts;
};

// He is dismissed when the game says so and then takes the first club that offers him a post, on the last day he can. He lets all other offers pass.
ManagerPolicy job_changes();
// The same, and on the dates of the script he takes the offer of the team it names; a team of -1 withdraws the choice of a club. Throws
// std::invalid_argument when that team makes no offer on the day.
ManagerPolicy job_changes(std::map<uint32_t, uint32_t> team_by_date);

}  // namespace pes::ml
