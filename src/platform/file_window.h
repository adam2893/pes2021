// The original's window that names a file while it is written or read. Nobody answers it; it closes itself.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "menu_pages.h"
#include "screens/dialog_view.h"

namespace pes::platform {

// Pictures. The original names each file for a second, with the folder a little longer; ours takes no time. As filmed on 1 January 2027 (FINDINGS "a career
// is saved").
constexpr uint32_t kFileNamed = 61, kFolderStays = 68;

class FileWindow : public Page {
 public:
  FileWindow(Pages& pages, const std::string& text, uint32_t until, std::function<void(uint32_t)> then, uint32_t now)
      : pages_(pages), view_(pages.lib(), {"", text, {}}, now), until_(until), then_(std::move(then)) {}
  void act(const MenuInput&, uint32_t now) override {
    if (now < until_) return;
    const auto then = then_;   // closing ends this page
    pages_.close(now);
    then(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  screens::DialogView view_;
  uint32_t until_;
  std::function<void(uint32_t)> then_;
};

}  // namespace pes::platform
