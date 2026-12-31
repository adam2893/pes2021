#include "calendar_page.h"

#include <memory>
#include <utility>

namespace pes::platform {
namespace {

class CalendarPage : public Page {
 public:
  CalendarPage(Pages& pages, screens::CalendarContent content, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), view_(pages.lib(), std::move(content), now), done_(std::move(done)) {}

  void act(const MenuInput&, uint32_t now) override {
    view_.go(now);
    if (!view_.over()) return;
    const auto done = done_;   // closing ends this page
    pages_.close(now);
    done(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  screens::CalendarView view_;
  std::function<void(uint32_t)> done_;
};

}  // namespace

void open_calendar(Pages& pages, screens::CalendarContent content, std::function<void(uint32_t)> done, uint32_t now) {
  pages.open(std::make_shared<CalendarPage>(pages, std::move(content), std::move(done), now));
}

}  // namespace pes::platform
