#include "letter_page.h"

#include <memory>
#include <utility>

#include "ml/career_view.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

constexpr uint32_t kInformation = 3342558;

class LetterPage : public Page {
 public:
  LetterPage(Pages& pages, const screens::StaffReport& content, std::function<void(uint32_t)> read) : pages_(pages), view_(pages.lib(), content), read_(std::move(read)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (!in.confirm) return;
    const auto read = read_;   // the page is gone when it closes
    pages_.close(now);
    read(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {ui::dialog_hints(pages_.lib()).front()}; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  screens::StaffReportView view_;
  std::function<void(uint32_t)> read_;
};

}  // namespace

void open_letter(Pages& pages, const screens::StaffReport& content, std::function<void(uint32_t)> read) {
  pages.open(std::make_shared<LetterPage>(pages, content, std::move(read)));
}

void explain_once(Pages& pages, CareerSession& s, ml::Explained what, uint32_t now, std::function<void(uint32_t)> read) {
  if (ml::was_explained(s.career.world, what)) { read(now); return; }
  ml::set_explained(s.career.world, what);
  s.unsaved = true;
  screens::StaffReport letter;
  letter.title = pages.text(kInformation);
  letter.text = ui::pad_text(pages.text(ml::explanation_text(what)));
  letter.team = ml::view::team_id(s.career.world.manager_club);
  open_letter(pages, letter, std::move(read));
}

}  // namespace pes::platform
