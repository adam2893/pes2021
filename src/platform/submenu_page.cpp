#include "submenu_page.h"

#include <memory>
#include <utility>

#include "screens/submenu_view.h"

namespace pes::platform {
namespace {

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;   // texts of the game

class SubmenuPage : public Page {
 public:
  SubmenuPage(Pages& pages, uint32_t title, std::vector<std::string> rows, size_t focus, std::function<void(size_t, uint32_t)> taken, SubmenuLook look, uint32_t now)
      : pages_(pages), title_(title), rows_(std::move(rows)), taken_(std::move(taken)), look_(std::move(look)) { show(focus, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back && look_.returns) pages_.close(now);
    else if (in.confirm) taken_(view_->focus(), now);
  }
  void again(uint32_t now) override { if (look_.marked) show(view_->focus(), now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> all{{ui::kConfirmButton, pages_.text(kConfirm)}};
    if (look_.returns) all.push_back({ui::kReturnButton, pages_.text(kReturn)});
    return all;
  }

 private:
  void show(size_t focus, uint32_t now) {
    view_.emplace(pages_.lib(), pages_.text(title_), rows_, look_.ticked, focus, now, look_.marked ? look_.marked() : std::nullopt, look_.closed, look_.mark);
  }

  Pages& pages_;
  uint32_t title_;
  std::vector<std::string> rows_;
  std::function<void(size_t, uint32_t)> taken_;
  SubmenuLook look_;
  std::optional<screens::SubmenuView> view_;
};

}  // namespace

void open_submenu(Pages& pages, uint32_t title, std::vector<std::string> rows, size_t focus, std::function<void(size_t, uint32_t)> taken, SubmenuLook look, uint32_t now) {
  pages.open(std::make_shared<SubmenuPage>(pages, title, std::move(rows), focus, std::move(taken), std::move(look), now));
}

}  // namespace pes::platform
