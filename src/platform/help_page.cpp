#include "help_page.h"

#include <memory>
#include <utility>

#include "screens/help_view.h"

namespace pes::platform {
namespace {

constexpr uint32_t kHelp = 0x6C0030;

class HelpPage : public Page {
 public:
  template <class What>
  HelpPage(Pages& pages, const What& what, uint32_t now) : pages_(pages), view_(pages.lib(), what, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step || in.confirm || in.back) pages_.own_sound(in.step ? kHelpMoved : in.confirm ? kHelpConfirmed : kHelpCancelled);
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) {
      if (!view_.back(now)) pages_.close(now);
    } else if (in.confirm) {
      view_.take(now);
    } else if (in.turn) {
      view_.turn(in.turn, now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return view_.hints(); }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  screens::HelpView view_;
};

}  // namespace

void open_help(Pages& pages, const menu::HelpChapter& chapter, uint32_t now) { pages.open(std::make_shared<HelpPage>(pages, chapter, now)); }
void open_help(Pages& pages, const menu::HelpTopic& topic, uint32_t now) { pages.open(std::make_shared<HelpPage>(pages, topic, now)); }
ui::ButtonHint help_hint(const Pages& pages) { return {ui::kHelpButton, pages.text(kHelp)}; }

}  // namespace pes::platform
