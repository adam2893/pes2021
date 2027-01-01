#include "screens/staff_report_view.h"

#include <algorithm>
#include <cstdio>

#include "screens/emblems.h"
#include "ui/shared_parts.h"
#include "ui/text.h"

namespace pes::screens {
namespace {

constexpr float kEmblem = 75;
constexpr uint32_t kInformation = 3342558;
constexpr size_t kLetterPlaces = 6;
const std::string kPage = "main/window/pageGroup_1", kText = "main/window/pageGroup_0/p_scrollText", kLetter = "main/window/pageGroup/p_scrollText";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/staffReport.bin");
  return lib;
}

void write(ui::Scene& scene, ui::Library& lib, const std::string& lines, size_t places, const std::string& content) {
  const ui::Box room = scene.boxes(0).at(lines + "/c_scrollText_0/text_contents");
  ui::TextStyle style;
  style.wrap = true;
  const auto text = ui::wrapped_lines(content, room.x1 - room.x0, style, [&](int n) { return lib.font(n); });
  for (size_t i = 0; i < places; ++i) {
    const std::string line = lines + "/c_scrollText_" + std::to_string(i);
    scene.part(line).label = i < text.size() ? "textType_contents" : "textType_blank";
    scene.part(line + "/text_contents").text = i < text.size() ? text[i] : "";
  }
  scene.part(lines + "/scroll").visible = false;
}

}  // namespace

StaffReportView::StaffReportView(ui::Library& lib, const StaffReport& content) : scene_(opened(lib), "staffReport") {
  scene_.part("main/window").label = "switch_budget";
  scene_.part("main/window/banner").label = "banner_text";
  scene_.part("main/window/banner/title").text = content.title;
  scene_.part("main/window/emblem").file = team_emblem(lib, content.team, kEmblem, Ground::light);
  write(scene_, lib, kPage + "/p_scrollTextBudget", 5, content.text);
  for (const auto& [name, budget] : {std::pair{"/d_buget_transfer", &content.transfer}, {"/d_buget_salary", &content.salary}}) {
    scene_.part(kPage + name + "/text_headline").text = budget->title;
    scene_.part(kPage + name + "/buget_value").text = budget->value;
    scene_.part(kPage + name + "/buget_difference").text = budget->change;
  }
}

StaffLetterView::StaffLetterView(ui::Library& lib, const std::string& text, uint32_t team)
    : scene_((lib.open("common/menu/general/staffReportDialog.bin"), lib), "staffReportDialog") {
  scene_.part("main/window/title").text = std::string(lib.text(kInformation).value_or(""));
  scene_.part("main/window/emblem").file = team_emblem(lib, team, kEmblem, Ground::light);
  const ui::Box room = scene_.boxes(0).at(kLetter + "/c_scrollText_0/text_contents");
  ui::TextStyle style;
  style.wrap = true;
  lines_ = ui::wrapped_lines(text, room.x1 - room.x0, style, [&](int n) { return lib.font(n); });
  std::erase(lines_, "");   // an empty line of the text takes no place (0x140EA04E0, one capture)
  show();
}

void StaffLetterView::show() {
  for (size_t i = 0; i < kLetterPlaces; ++i) {
    const std::string line = kLetter + "/c_scrollText_" + std::to_string(i);
    const bool used = first_ + i < lines_.size();
    scene_.part(line).label = used ? "textType_contents" : "textType_blank";
    scene_.part(line + "/text_contents").text = used ? lines_[first_ + i] : "";
  }
  ui::scroll_bar(scene_, kLetter + "/scroll", lines_.size(), kLetterPlaces, first_);
}

bool StaffLetterView::move(ui::Step step) {
  if (step.direction == ui::Direction::down && first_ + kLetterPlaces < lines_.size()) ++first_;
  else if (step.direction == ui::Direction::up && first_ > 0) --first_;
  else return false;
  show();
  return true;
}

ui::DrawList StaffLetterView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out = scene_.draw(now, report);
  out.insert(out.begin(), ui::veil());
  return out;
}

DeadlineLetterView::DeadlineLetterView(ui::Library& lib, const std::string& text, uint32_t team) : scene_(opened(lib), "staffReport") {
  scene_.part("main/window").label = "switch_text";
  scene_.part("main/window/banner").label = "banner_lastDay";
  scene_.part("main/window/banner/title").text = std::string(lib.text(kInformation).value_or(""));   // "Information", under the banner's picture
  scene_.part("main/window/banner/lastDay/lastDay_timeLeft").font = 20;
  scene_.part("main/window/emblem").file = team_emblem(lib, team, kEmblem, Ground::light);
  write(scene_, lib, kText, 8, text);
}

std::string DeadlineLetterView::time(uint32_t hours, uint32_t seconds) {
  const bool past = seconds > 5 && hours;
  char out[16];
  std::snprintf(out, sizeof out, "%u:%02u:%02u", past ? hours - 1 : hours, past ? 59u : 0u, past ? 65 - std::min(seconds, 65u) : 5 - std::min(seconds, 5u));
  return out;
}

}  // namespace pes::screens
