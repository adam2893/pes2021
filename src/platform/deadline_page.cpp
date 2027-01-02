#include "deadline_page.h"

#include <memory>
#include <string>
#include <utility>

#include "ml/career_view.h"
#include "screens/staff_report_view.h"

namespace pes::platform {
namespace {

constexpr uint32_t kManyHours = 17039420, kFewHours = 17039421, kLastHour = 17039422, kClosed = 17039423;
constexpr uint32_t kSecond = 60, kStays = 36;   // frames; seconds

class DeadlinePage : public Page {
 public:
  DeadlinePage(Pages& pages, const std::string& text, uint32_t team, uint32_t hours, std::function<void(uint32_t)> read, uint32_t now)
      : pages_(pages), hours_(hours), opened_(now), read_(std::move(read)), view_(pages.lib(), text, team) { view_.clock(hours_, 0); }

  void act(const MenuInput& in, uint32_t now) override {
    const uint32_t seconds = (now - opened_) / kSecond;
    view_.clock(hours_, seconds);
    if (!in.confirm && (!hours_ || seconds < kStays)) return;
    const auto read = read_;   // closing ends this page
    pages_.close(now);
    read(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {ui::dialog_hints(pages_.lib()).front()}; }
  Behind behind() const override { return Behind::moving; }
  std::optional<int> comes_with() const override { return kLastDayComes; }   // 0x1421822B0

 private:
  Pages& pages_;
  uint32_t hours_, opened_;
  std::function<void(uint32_t)> read_;
  screens::DeadlineLetterView view_;
};

}  // namespace

void open_hours_left(Pages& pages, const CareerSession& s, uint32_t hours, std::function<void(uint32_t)> read, uint32_t now) {
  const uint32_t text = hours == 0 ? kClosed : hours < 2 ? kLastHour : hours < 6 ? kFewHours : kManyHours;   // 0x142182690
  pages.open(std::make_shared<DeadlinePage>(pages, s.names.text(text, {std::to_string(hours)}), ml::view::team_id(s.career.world.manager_club), hours, std::move(read), now));
}

}  // namespace pes::platform
