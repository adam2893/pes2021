// Answers in the story scenes for careers that run without a person: audits, scripted runs, headless simulations.
// Our automation policy, not behaviour of the original game, which waits at every scene until the manager closes it (ml/scenes.h). A run says
// which policy it uses (MlOptions::scene_answer); the career's own options have none.
#pragma once

#include <map>

#include "ml/scenes.h"

namespace pes::ml {

// The unattended default: the first answer to every question.
SceneAnswer first_answer();
// A script: the answer per scene id, `otherwise` for all others. Throws std::invalid_argument for an answer that is not 0..2.
SceneAnswer scripted_answers(std::map<int, int> by_scene, int otherwise = 0);

// Shows and closes every scene of today's stop with the policy's answers. A scene that dismisses him has its effect only with `dismissal`
// (ManagerPolicy::carries_out_dismissal); SceneReport::dismissals names it either way. Throws std::invalid_argument when an answer is not 0..2.
void run_stop_scenes(World& w, const MlTables& t, const SceneAnswer& answer, bool dismissal, pes::competition::Xorshift128& rng, SceneReport& rep);

}  // namespace pes::ml
