#include "screens/money_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr uint32_t kNothing = 13500685, kBreakdownTotal = 1901100, kReport = 1901338, kNoChange = 17891752;
constexpr size_t kPlaces = 8;
constexpr float kPageWidth = 1422;
const std::string kList = "main/window/page";

ui::Library& opened(ui::Library& lib, const char* package) {
  lib.open(package);
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

// The head and the box with the text of both pages: 1142 wide with a text of 1070 in the movie, as wide as the page here.
void head(ui::Scene& scene, std::string title, std::string help) {
  scene.part("fullHDChecker").visible = false;
  ui::headline(scene, "main/window/headline", std::move(title), kPageWidth);
  scene.part("main/window/helpBox/main/plate").widen = kPageWidth / 1142;
  ui::Part& words = scene.part("main/window/helpBox/main/text");
  words.text = std::move(help);
  words.widen = (kPageWidth - 72.5f) / 1070;   // of its width only the whole pixels count, 1350: a longer line is made narrower
  words.move.second = 22;
}

}  // namespace

BreakdownView::BreakdownView(ui::Library& lib, Content content, uint32_t now) : rows_(std::move(content.rows)), scene_(opened(lib, "common/menu/general/payment.bin"), "payment") {
  head(scene_, std::move(content.title), std::move(content.help));
  scene_.part("main/window/total/total_item").text = text(lib, kBreakdownTotal);
  scene_.part("main/window/total/total_value").text = std::move(content.total);
  if (rows_.empty()) rows_.push_back({text(lib, kNothing), ""});
  show(now);
}

bool BreakdownView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kPlaces)) return false;
  show(now);
  return true;
}

void BreakdownView::show(uint32_t) {
  at_.show(kPlaces);
  ui::scroll_bar(scene_, kList + "/scroll", rows_.size(), kPlaces, at_.first);
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kList + "/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = row < rows_.size();
    scene_.part(c).visible = there;
    if (!there) continue;
    scene_.part(c + "/list_item").text = rows_[row].name;
    scene_.part(c + "/list_value").text = rows_[row].amount;
  }
}

BudgetReportView::BudgetReportView(ui::Library& lib, std::string help, const std::array<Budget, 2>& budgets) : scene_(opened(lib, "common/menu/general/budgetReport.bin"), "budgetReport") {
  head(scene_, text(lib, kReport), std::move(help));
  scene_.part("main/window/helpBox/main/plate").stretch = 180.0f / 225;   // the plate has 225; as in the capture
  for (size_t i = 0; i < budgets.size(); ++i) {
    const Budget& b = budgets[i];
    const std::string side = i ? "salary" : "transfer", budget = "main/window/d_budget_" + side, balance = "main/window/d_balance_" + side;
    scene_.part(budget).label = b.difference.empty() ? "difference_off" : "difference_on";
    scene_.part(budget + "/budget_headline").text = b.name;
    scene_.part(budget + "/budget_value").text = b.value;
    scene_.part(budget + "/budget_difference").text = b.difference;
    scene_.part(balance).label = "numInfo_" + std::to_string(b.rows.size());
    scene_.part(balance + "/balance_headline").text = b.headline;
    scene_.part(balance + "/balance_item_empty").text = b.rows.empty() ? text(lib, kNoChange) : "";
    for (size_t r = 0; r < b.rows.size(); ++r) {
      scene_.part(balance + "/balance_item_" + std::to_string(r)).text = b.rows[r].name;
      scene_.part(balance + "/balance_value_" + std::to_string(r)).text = b.rows[r].amount;
    }
  }
}

}  // namespace pes::screens
