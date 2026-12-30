#include "menu_pages.h"

#include <cstdio>
#include <iterator>
#include <utility>

namespace pes::platform {
namespace {

// A dialog over the page below: one answer closes it, unless it stays. `View` is what it looks like.
template <class View, class Content>
class DialogPage : public Page {
 public:
  DialogPage(Pages& pages, Content q, std::function<void(size_t, uint32_t)> taken, std::optional<size_t> on_back, uint32_t now, bool stays = false)
      : pages_(pages), view_(pages.lib(), std::move(q), now), taken_(std::move(taken)), on_back_(on_back), stays_(stays) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (stays_ && in.back) { pages_.close(now); return; }
    if (!in.confirm && !(in.back && on_back_)) return;
    const size_t answer = in.confirm ? view_.focus() : *on_back_;
    if (!stays_) pages_.close(now);
    taken_(answer, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return view_.hints(); }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  View view_;
  std::function<void(size_t, uint32_t)> taken_;
  std::optional<size_t> on_back_;
  bool stays_;
};

}  // namespace

void Pages::close(uint32_t now) {
  stack_.pop_back();
  if (!stack_.empty()) stack_.back()->again(now);
}

void Pages::close_to(size_t depth, uint32_t now) {
  if (stack_.size() <= depth) return;
  stack_.resize(depth);
  if (!stack_.empty()) stack_.back()->again(now);
}

void Pages::ask(screens::Question q, std::function<void(size_t, uint32_t)> taken, std::optional<size_t> on_back, uint32_t now) {
  open(std::make_shared<DialogPage<screens::DialogView, screens::Question>>(*this, std::move(q), std::move(taken), on_back, now));
}

void Pages::choose(screens::ListDialog d, std::function<void(size_t, uint32_t)> taken, uint32_t now) {
  open(std::make_shared<DialogPage<screens::ListDialogView, screens::ListDialog>>(*this, std::move(d), std::move(taken), std::nullopt, now, true));
}

void Pages::notice(std::string text) {
  notice_ = std::move(text);
  std::printf("%s\n", notice_.c_str());
}

void Pages::act(const MenuInput& in, uint32_t now) {
  if (stack_.empty()) return;
  if (in.step || in.confirm || in.back) notice_.clear();
  const std::shared_ptr<Page> top = stack_.back();   // it may close itself
  top->act(in, now);
}

ui::DrawList Pages::draw(uint32_t now) const {
  ui::DrawList out;
  if (stack_.empty()) return out;
  const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
  size_t first = stack_.size() - 1;
  while (first > 0 && stack_[first]->behind() == Page::Behind::page) --first;
  const Page::Behind behind = stack_[first]->behind();
  if (behind != Page::Behind::own) add(background_.draw(now));
  if (behind == Page::Behind::named) add(header_.draw(now + 1000));   // at rest from the start
  for (size_t i = first; i < stack_.size(); ++i) add(stack_[i]->draw(now, i + 1 < stack_.size()));
  if (const auto hints = stack_.back()->hints(); !hints.empty()) add(ui::footer(lib_, hints));
  return out;
}

}  // namespace pes::platform
