// A page of the original that only shows something and is left with the button for "return".
#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "menu_pages.h"

namespace pes::platform {

template <class View>
class ShownPage : public HeadedPage {
 public:
  ShownPage(Pages& pages, View view, std::optional<ui::PageHead> head) : HeadedPage(std::move(head)), pages_(pages), view_(std::move(view)) {}

  void act(const MenuInput& in, uint32_t now) override { if (in.back) pages_.close(now); }
  ui::DrawList draw(uint32_t now, bool) const override { return under_head(view_.draw(now), now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(0x6C0029)}}; }

 private:
  Pages& pages_;
  View view_;
};

// head: of the page, instead of the game's own.
template <class View>
void open_shown(Pages& pages, View view, std::optional<ui::PageHead> head = {}) {
  pages.open(std::make_shared<ShownPage<View>>(pages, std::move(view), std::move(head)));
}

}  // namespace pes::platform
