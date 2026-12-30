// The original's letter of the staff (layout staffReport): what a deal did to the club's budgets. Content from outside; nothing here knows the career.
// Evidence: FINDINGS 2026-12-30 (the player's menu, second part).
#pragma once
#include <cstdint>
#include <string>

#include "ui/scene.h"

namespace pes::screens {

struct StaffReport {
  struct Budget { std::string title, value, change; };   // change: empty when there is none
  std::string title, text;   // text: at most five lines
  Budget transfer, salary;
  uint32_t team = 0;         // whose emblem closes the letter
};

class StaffReportView {
 public:
  StaffReportView(ui::Library& lib, const StaffReport& content);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
