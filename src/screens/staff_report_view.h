// The original's letter of the staff (layout staffReport): what a deal did to the club's budgets. Content from outside; nothing here knows the career.
// Evidence: FINDINGS 2026-12-30 (the player's menu, second part), 2026-12-31 (the last day of the transfer window).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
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

// What the staff explains, over a page (layout staffReportDialog, 0x140CB7330): six lines, and a bar beside them when there are more.
class StaffLetterView {
 public:
  StaffLetterView(ui::Library& lib, const std::string& text, uint32_t team);
  bool move(ui::Step step);   // up and down, when there are more lines than places
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;   // with the veil over the page

 private:
  void show();

  ui::Scene scene_;
  std::vector<std::string> lines_;
  size_t first_ = 0;
};

// The letter of a deal on the last day of the transfer window: a clock in place of the title, and a text.
class DeadlineLetterView {
 public:
  DeadlineLetterView(ui::Library& lib, const std::string& text, uint32_t team);
  // What the clock shows so many seconds after the letter was opened: it begins five seconds before the hour is over and goes on into the next one
  // (0x142182D70); the last hour stops at zero (0x140B3DCD0).
  static std::string time(uint32_t hours, uint32_t seconds);
  void clock(uint32_t hours, uint32_t seconds) { scene_.part("main/window/banner/lastDay/lastDay_timeLeft").text = time(hours, seconds); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
