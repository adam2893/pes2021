#include "list_page.h"

#include <memory>
#include <utility>

namespace pes::platform {
namespace {

constexpr uint32_t kReturn = 0x6C0029;   // a text of the game

class ListPage : public HeadedPage {
 public:
  ListPage(Pages& pages, ShownList list, std::optional<ui::PageHead> head) : HeadedPage(std::move(head)), pages_(pages), shown_(std::in_place, std::move(list)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) shown_->list.move(*in.step);
    else if (in.back) pages_.close(now);
    else if (in.x && shown_->on_x) {
      ShownList next = shown_->on_x();
      shown_.emplace(std::move(next));
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return under_head(shown_->list.draw(now), now); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (shown_->on_x) out.push_back({ui::kXButton, pages_.text(shown_->x_text)});
    return out;
  }

 private:
  Pages& pages_;
  std::optional<ShownList> shown_;   // always there: a list can only be put in the place of another one anew
};

}  // namespace

void open_list(Pages& pages, ShownList list, std::optional<ui::PageHead> head) { pages.open(std::make_shared<ListPage>(pages, std::move(list), std::move(head))); }

}  // namespace pes::platform
