// The pages about a club's money that have a layout of their own: the breakdown of one line of the club account balance (layout payment) and the budget report
// of the month that was settled last (layout budgetReport). The balance itself and the budget settings are settings_view.h.
// Evidence: FINDINGS 2026-12-30 (the club's money).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct MoneyRow { std::string name, amount; };

class BreakdownView {
 public:
  struct Content {
    std::string title, help, total;
    std::vector<MoneyRow> rows;   // none: "No content available" stands there
  };
  BreakdownView(ui::Library& lib, Content content, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<MoneyRow> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

class BudgetReportView {
 public:
  struct Budget {
    std::string name, value, difference;     // difference: what the month changed; empty when nothing did
    std::string headline;                    // over what changed it
    std::vector<MoneyRow> rows;              // up to six
  };
  BudgetReportView(ui::Library& lib, std::string help, const std::array<Budget, 2>& budgets);   // transfers, salaries

  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
