#include "letter_page.h"

#include <memory>
#include <utility>

#include "ml/career_view.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

using Read = std::function<void(uint32_t)>;

class LetterPage : public Page {
 public:
  LetterPage(Pages& pages, Read read) : pages_(pages), read_(std::move(read)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (!in.confirm) return;
    const auto read = read_;   // the page is gone when it closes
    pages_.close(now);
    read(now);
  }
  std::vector<ui::ButtonHint> hints() const override { return {ui::dialog_hints(pages_.lib()).front()}; }
  std::optional<int> comes_with() const override { return kLetterComes; }   // 0x140CD9780, 0x140CB7330

 private:
  Pages& pages_;
  Read read_;
};

class DealLetter : public LetterPage {
 public:
  DealLetter(Pages& pages, const screens::StaffReport& content, Read read) : LetterPage(pages, std::move(read)), view_(pages.lib(), content) {}
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return Behind::moving; }

 private:
  screens::StaffReportView view_;
};

class Explanation : public LetterPage {
 public:
  Explanation(Pages& pages, const std::string& text, uint32_t team, Read read) : LetterPage(pages, std::move(read)), view_(pages.lib(), text, team) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (!in.step || !view_.move(*in.step)) LetterPage::act(in, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return Behind::page; }

 private:
  screens::StaffLetterView view_;
};

}  // namespace

void open_letter(Pages& pages, const screens::StaffReport& content, Read read) {
  pages.open(std::make_shared<DealLetter>(pages, content, std::move(read)));
}

void open_staff_note(Pages& pages, const CareerSession& s, const std::string& text, Read read) {
  pages.open(std::make_shared<Explanation>(pages, ui::pad_text(text), ml::view::team_id(s.career.world.manager_club), std::move(read)));
}

void explain_once(Pages& pages, CareerSession& s, ml::Explained what, uint32_t now, Read read) {
  if (ml::was_explained(s.career.world, what)) { read(now); return; }
  ml::set_explained(s.career.world, what);
  s.unsaved = true;
  open_staff_note(pages, s, pages.text(ml::explanation_text(what)), std::move(read));
}

}  // namespace pes::platform
