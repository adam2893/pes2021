#include "text_page.h"

#include <memory>
#include <utility>

#include "screens/search_dialogs.h"

namespace pes::platform {
namespace {

class TextPage : public Page {
 public:
  TextPage(Pages& pages, std::string title, std::string text, std::function<void(std::string, uint32_t)> taken, uint32_t now)
      : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), std::move(title), std::move(text), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (!in.typed.empty()) view_.add(in.typed, now);
    if (in.erase) view_.back(now);
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const auto taken = std::move(taken_);   // closing ends this page
    const std::string text = view_.text();
    pages_.close(now);
    taken(text, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  bool types() const override { return true; }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  std::function<void(std::string, uint32_t)> taken_;
  screens::TextDialogView view_;
};

}  // namespace

void open_text(Pages& pages, std::string title, std::string text, std::function<void(std::string, uint32_t)> taken, uint32_t now) {
  pages.open(std::make_shared<TextPage>(pages, std::move(title), std::move(text), std::move(taken), now));
}

}  // namespace pes::platform
