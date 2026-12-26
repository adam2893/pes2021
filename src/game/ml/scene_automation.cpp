#include "ml/scene_automation.h"

#include <stdexcept>
#include <utility>

#include "ml/ml_day.h"

namespace pes::ml {

SceneAnswer first_answer() { return scripted_answers({}); }

SceneAnswer scripted_answers(std::map<int, int> by_scene, int otherwise) {
  const auto valid = [](int a) { return a >= 0 && a <= 2; };
  bool ok = valid(otherwise);
  for (const auto& [id, a] : by_scene) ok &= id >= 0 && id < int(kSceneCount) && valid(a);
  if (!ok) throw std::invalid_argument("story scenes: an answer is 0, 1 or 2");
  return [by_scene = std::move(by_scene), otherwise](const World&, int id, const SceneRecord&) {
    const auto it = by_scene.find(id);
    return it == by_scene.end() ? otherwise : it->second;
  };
}

void run_stop_scenes(World& w, const MlTables& t, const SceneAnswer& answer, bool dismissal, pes::competition::Xorshift128& rng, SceneReport& rep) {
  for (int id; (id = next_scene(w, t, rep)) >= 0;) {
    const std::optional<int> given = scene_asks(t.scenes, id) ? std::optional<int>(answer(w, id, w.scenes[size_t(id)])) : std::nullopt;
    if (scene_dismisses(id)) {
      rep.dismissals.push_back(id);
      if (!dismissal) {
        w.scene_wait.open.erase(w.scene_wait.open.begin());
        continue;
      }
    }
    if (!close_scene(w, t, given, rng)) throw std::invalid_argument("story scenes: the policy's answer to scene " + std::to_string(id) + " is not 0, 1 or 2");
  }
}

}  // namespace pes::ml
