#include "calendar_page.h"

#include <memory>
#include <optional>
#include <utility>

namespace pes::platform {
namespace {

class CalendarPage : public Page {
 public:
  CalendarPage(Pages& pages, screens::CalendarContent content, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), content_(std::move(content)), view_(std::in_place, pages.lib(), content_, now), done_(std::move(done)) {}

  void act(const MenuInput&, uint32_t now) override {
    view_->go(now);
    if (view_->days() != days_) {
      days_ = view_->days();
      pages_.sound(kDayPasses);   // 0x140B00ED0
    }
    if (!view_->over()) return;
    const auto done = done_;   // closing ends this page
    pages_.close(now);
    done(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  Behind behind() const override { return Behind::moving; }
  void arrives(uint32_t at) override { view_.emplace(pages_.lib(), content_, at); }   // its days pass from then on
  std::optional<int> comes_with() const override { return kCalendarComes; }   // 0x140B00A60
  bool moves_itself() const override { return true; }

 private:
  Pages& pages_;
  screens::CalendarContent content_;
  std::optional<screens::CalendarView> view_;
  std::function<void(uint32_t)> done_;
  size_t days_ = 0;
};

}  // namespace

void open_calendar(Pages& pages, screens::CalendarContent content, std::function<void(uint32_t)> done, uint32_t now) {
  pages.open(std::make_shared<CalendarPage>(pages, std::move(content), std::move(done), now));
  pages.play(kSilence);   // 0x140AFFF60
}

}  // namespace pes::platform
