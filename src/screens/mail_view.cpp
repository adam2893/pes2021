#include "screens/mail_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 5, kDays = 14;                       // of the layout; the original leaves out what goes beyond them, too
constexpr float kListWidth = 846, kBodyWidth = 846;
constexpr uint32_t kMessages = 3342472, kSubject = 3342547, kSender = 3342486, kReceived = 3342546;   // texts of the game
const std::string kLeft = "main/window/windowLeft", kPage = kLeft + "/page", kRight = "main/window/windowRight", kInfo = kRight + "/p_info";

ui::Library& with(ui::Library& lib) {
  for (const char* p : {"general/mail", "parts/cmnIconNew"}) lib.open("common/menu/" + std::string(p) + ".bin");
  return lib;
}

std::string place(size_t i) { return kPage + "/choice_" + std::to_string(i); }

}  // namespace

MailView::MailView(ui::Library& lib, std::vector<MailRow> rows, uint32_t now) : rows_(std::move(rows)), scene_(with(lib), "mail") {
  const auto text = [&](uint32_t n) { return std::string(lib.text(n).value_or("")); };
  ui::headline(scene_, kLeft + "/headline_left", text(kMessages), kListWidth);
  scene_.part(kLeft + "/subject_item").text = text(kSubject) + "/" + text(kSender);
  scene_.part(kLeft + "/date_item").text = text(kReceived);
  ui::choice_plates(scene_, kPage, int(kPlaces), 1);
  body({});
  show(now);
}

void MailView::show(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = place(i);
    const bool there = at_.first + i < rows_.size(), here = there && at_.first + i == at_.focus;
    scene_.part(c).visible = there;
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (auto& plate = scene_.part(c + "/plate"); plate.label != label) plate.label = label, plate.since = now;
    if (!there) continue;
    const MailRow& r = rows_[at_.first + i];
    scene_.part(c).label = r.unread ? "newIcon_on" : "newIcon_off";
    for (const auto& [part, words] : {std::pair{"/subject_value", &r.subject}, {"/from_value", &r.sender}, {"/date_value", &r.date}}) {
      scene_.part(c + part).text = *words;
      scene_.part(c + part).text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
    }
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kPlaces, at_.first);
}

bool MailView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kPlaces)) return false;
  show(now);
  return true;
}

void MailView::body(const MailBody& b) {
  ui::headline(scene_, kRight + "/headline_right", rows_.empty() ? "" : rows_[at_.focus].subject, kBodyWidth);
  const bool month = !b.month.empty();
  scene_.part(kInfo).label = month ? "info_schedule" : "info_text";
  scene_.part(kInfo + "/text").text = b.text;
  scene_.part(kInfo + "/info_schedule/schedule_help").text = b.month;
  std::string shown;
  for (size_t i = 0; i < kDays; ++i) {
    const std::string d = kInfo + "/info_schedule/d_schedule_" + std::to_string(i);
    scene_.part(d).visible = i < b.days.size();
    if (i >= b.days.size()) continue;
    const auto& [day, what] = b.days[i];
    scene_.part(d + "/schedule_item").text = day == shown ? "" : day;   // a day is written once
    scene_.part(d + "/schedule_value").text = what;
    shown = day;
  }
}

}  // namespace pes::screens
