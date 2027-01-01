// Messages and questions of "Game Plan": a window of its own kind over the page that stays open (0x1408F37F0).
#include <utility>

#include "game_plan_desk.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

using Taken = std::function<void(size_t, uint32_t)>;

class PlanMessagePage : public Page {
 public:
  PlanMessagePage(Pages& pages, const std::string& text, std::vector<std::string> answers, screens::Board board, Taken taken, uint32_t now)
      : pages_(pages), view_(pages.lib(), text, std::move(answers), now, board), taken_(std::move(taken)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (!in.confirm && (!in.back || view_.answers() == 1)) return;
    const size_t answer = in.confirm ? view_.focus() : 0;
    const Taken taken = taken_;   // this page is gone when it closes
    pages_.close(now);
    if (taken) taken(answer, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return Behind::page; }
  std::vector<ui::ButtonHint> hints() const override {
    auto hints = ui::dialog_hints(pages_.lib());
    if (view_.answers() == 1) hints.resize(1);
    return hints;
  }

 private:
  Pages& pages_;
  screens::PlanMessageView view_;
  Taken taken_;
};

}  // namespace

void open_plan_message(const std::shared_ptr<PlanDesk>& desk, const std::string& text, std::vector<std::string> answers, Taken taken, uint32_t now) {
  desk->pages.open(std::make_shared<PlanMessagePage>(desk->pages, text, std::move(answers), desk->board(), std::move(taken), now));
}

}  // namespace pes::platform
