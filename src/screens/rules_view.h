// The original's page "Regulations" of a competition: its headings on the left, on the right what the one with the focus says.
// Evidence: FINDINGS 2026-12-31 (the page "Regulations"); captures of a cup, a league, a farewell match and a promotion playoff.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class RulesView {
 public:
  struct Topic {
    std::string title, text;
    std::string yellow, red;   // instead of `text`: what cautions and dismissals lead to
    bool cards = false;
  };
  RulesView(ui::Library& lib, std::vector<Topic> topics, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  std::vector<Topic> topics_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
