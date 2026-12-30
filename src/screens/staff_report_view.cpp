#include "screens/staff_report_view.h"

#include "screens/emblems.h"
#include "ui/text.h"

namespace pes::screens {
namespace {

constexpr size_t kLines = 5;
constexpr float kEmblem = 75;
const std::string kPage = "main/window/pageGroup_1";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/staffReport.bin");
  return lib;
}

}  // namespace

StaffReportView::StaffReportView(ui::Library& lib, const StaffReport& content) : scene_(opened(lib), "staffReport") {
  scene_.part("main/window").label = "switch_budget";
  scene_.part("main/window/banner").label = "banner_text";
  scene_.part("main/window/banner/title").text = content.title;
  scene_.part("main/window/emblem").file = team_emblem(lib, content.team, kEmblem, Ground::light);
  const std::string lines = kPage + "/p_scrollTextBudget";
  const ui::Box room = scene_.boxes(0).at(lines + "/c_scrollText_0/text_contents");
  ui::TextStyle style;
  style.wrap = true;
  const auto text = ui::wrapped_lines(content.text, room.x1 - room.x0, style, [&](int n) { return lib.font(n); });
  for (size_t i = 0; i < kLines; ++i) {
    const std::string line = lines + "/c_scrollText_" + std::to_string(i);
    scene_.part(line).label = i < text.size() ? "textType_contents" : "textType_blank";
    scene_.part(line + "/text_contents").text = i < text.size() ? text[i] : "";
  }
  scene_.part(lines + "/scroll").visible = false;
  for (const auto& [name, budget] : {std::pair{"/d_buget_transfer", &content.transfer}, {"/d_buget_salary", &content.salary}}) {
    scene_.part(kPage + name + "/text_headline").text = budget->title;
    scene_.part(kPage + name + "/buget_value").text = budget->value;
    scene_.part(kPage + name + "/buget_difference").text = budget->change;
  }
}

}  // namespace pes::screens
