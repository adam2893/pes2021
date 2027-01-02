#include "loading_page.h"

#include <random>
#include <utility>

#include "pc/exe_tables.h"
#include "screens/tips_view.h"

namespace pes::platform {
namespace {

constexpr uint32_t kStays = 180;   // pictures. Shorter than a tip of the original stands (12 seconds), so there is never a second one.

class LoadingPage : public Page {
 public:
  LoadingPage(Pages& pages, std::pair<uint32_t, uint32_t> tip, bool dark, std::function<void(uint32_t)> then, uint32_t now)
      : view_(pages.lib(), pages.text(tip.first), pages.text(tip.second), now), then_(std::move(then)), dark_(dark), comes_(now) {}

  void act(const MenuInput&, uint32_t now) override {
    if (now < comes_ + kStays || !then_) return;
    const auto then = std::exchange(then_, nullptr);   // it ends this page
    then(now);
  }
  void arrives(uint32_t at) override { comes_ = at; }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return dark_ ? Behind::own : Behind::moving; }

 private:
  screens::TipsView view_;
  std::function<void(uint32_t)> then_;
  bool dark_;
  uint32_t comes_;
};

}  // namespace

// 0x140E4A910: one of them all, each as likely; the same as the last time gives the one before it in the list.
void open_loading(Pages& pages, CareerSession& session, bool dark, std::function<void(uint32_t now)> then, uint32_t now) {
  std::vector<std::pair<uint32_t, uint32_t>> tips = read_game_tips(session.exe);
  std::erase_if(tips, [&](const auto& t) { return pages.text(t.second).empty(); });
  if (tips.empty()) { then(now); return; }
  size_t at = std::uniform_int_distribution<size_t>(0, tips.size() - 1)(session.lots);
  if (session.last_tip == at) at = at ? at - 1 : tips.size() - 1;
  session.last_tip = at;
  pages.open(std::make_shared<LoadingPage>(pages, tips[at], dark, std::move(then), now));
}

}  // namespace pes::platform
