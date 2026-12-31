#include "menu_pages.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <utility>

#include "help_page.h"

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

// How the original goes from page to page (31 December 2026; FINDINGS "The movements of the pages"), at 60 a second: when the page has gone, footer, name and
// moving shapes begin to go, by the movements of their layouts; when the shapes have gone too, the next page, its shapes and the name come in, and the footer
// after them. Its waits for files are left out; the name comes a little earlier or later there, as the files allow.
namespace {
constexpr uint32_t kShapesFade = 31, kHeaderFade = 10;   // bg_fadeIn and bg_fadeOut of systemBgAnime; the movements of cmnHeader
constexpr uint32_t kVeilFade = 10;                       // the veil below a dialog, whatever the dialog itself does
constexpr uint32_t kFooterLeft = 2;                      // the footer is taken away with its page, so soon after it has begun to fade
constexpr uint32_t kOwnFade = 15;                        // a picture of the page's own behind it
constexpr const char* kOwnPicture = "main/base/bg_";
}  // namespace

size_t Pages::lowest(const Stack& s) {
  size_t i = s.size() - 1;
  while (i > 0 && s[i]->behind() == Page::Behind::page) --i;
  return i;
}

bool Pages::seen(const Page& page) const { return !stack_.empty() && stack_[lowest(stack_)].get() == &page; }

void Page::explain(Pages& pages, uint32_t now) { if (const menu::HelpTopic* topic = help()) open_help(pages, *topic, now); }

Pages::Layers Pages::layers(const Stack& s, uint32_t now) const {
  Layers out;
  if (s.empty()) return out;
  const size_t first = lowest(s), top = s.size() - 1;
  out.behind = s[first]->behind();
  out.backdrop = s[first]->backdrop();
  if (!out.backdrop) out.backdrop = background_;
  out.header = out.behind == Page::Behind::named ? header_.draw(now + 1000) : s[first]->head(now);   // the game's name is at rest from the start
  for (size_t i = first; i <= top; ++i) {
    ui::DrawList d = s[i]->draw(now, i < top);
    ui::DrawList& to = i > first && i == top ? out.dialog : out.page;
    to.insert(to.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end()));
  }
  if (!out.dialog.empty() && out.dialog.front().node == "veil") {
    out.veil.push_back(std::move(out.dialog.front()));
    out.dialog.erase(out.dialog.begin());
  }
  auto hints = s.back()->hints();
  if (s.back()->explains()) hints.insert(hints.begin(), help_hint(*this));
  if (!hints.empty() && !s[first]->bare()) out.footer = ui::footer(lib_, hints);
  return out;
}

void Pages::act(const MenuInput& in, uint32_t now) {
  if (stack_.empty() || (change_ && now < change_->taken_from)) return;
  if (in.step || in.confirm || in.back || in.help) notice_.clear();
  const Stack before = stack_;
  // Pressing something can change what the pages of before show, so their picture is taken first; a page that goes on by itself is looked at afterwards.
  const bool pressed = in.confirm || in.back || in.x || in.y || in.stick_pressed || in.help;
  Layers from = pressed ? layers(before, now) : Layers{};
  if (in.help && before.back()->explains()) before.back()->explain(*this, now);
  else before.back()->act(in, now);   // it may close itself
  if (stack_ == before || stack_.empty()) return;
  change(pressed ? std::move(from) : layers(before, now), before, now);
}

void Pages::change(Layers from, const Stack& before, uint32_t now) {
  const auto was_open = [&](const std::shared_ptr<Page>& p) { return std::find(before.begin(), before.end(), p) != before.end(); };
  const auto stays = [&](const std::shared_ptr<Page>& p) { return std::find(stack_.begin(), stack_.end(), p) != stack_.end(); };
  const size_t old_page = lowest(before), new_page = lowest(stack_);
  Change c;
  c.from = std::move(from);
  c.pages = before[old_page] != stack_[new_page];
  c.back = was_open(stack_.back());
  c.dialog_goes = old_page + 1 < before.size() && before.back() != stack_.back() && (c.pages || !stays(before.back()));
  c.veil_stays = c.pages && stays(before.back());
  c.dialog_comes = new_page + 1 < stack_.size() && before.back() != stack_.back();
  c.own_way = stack_[new_page]->moves_itself();
  const auto length = [&](ui::Movement m, bool dialog) { return ui::movement_length(lib_, m, dialog); };
  const uint32_t dialog_in = length(c.back ? ui::Movement::back_in : ui::Movement::in, true), page_in = length(c.back ? ui::Movement::back_in : ui::Movement::in, false);
  const uint32_t page_out = length(c.back ? ui::Movement::back_out : ui::Movement::out, false);
  c.begin = now;
  c.page_goes = now + (!c.dialog_goes ? 0 : c.pages && !c.veil_stays ? kVeilFade : length(c.back ? ui::Movement::back_out : ui::Movement::out, true));
  if (before[old_page]->moves_itself()) c.page_goes -= std::min(c.page_goes, page_out);   // it has gone already
  c.page_comes = !c.pages ? c.page_goes : c.page_goes + (c.from.behind == Page::Behind::own ? kOwnFade : page_out + kShapesFade);
  c.dialog_at = c.pages ? c.page_comes + page_in : c.page_goes;
  c.taken_from = c.dialog_comes ? c.dialog_at + dialog_in : c.dialog_at;
  c.page_gone = c.page_goes + page_out;
  c.footer_at = c.pages || c.dialog_comes ? c.taken_from + 1 : now;
  c.end = std::max(c.taken_from + kVeilFade, c.footer_at + ui::kFooterFade);
  if (c.pages) c.end = std::max(c.end, c.page_comes + kShapesFade);
  if (c.pages) stack_[new_page]->arrives(c.page_comes);
  change_ = std::move(c);
}

ui::DrawList Pages::background(const ui::Scene& backdrop, uint32_t now) const {
  ui::Scene s = backdrop;
  if (change_ && change_->pages && now < change_->end) {
    if (now >= change_->page_comes) s.play("bg_wait", "bg_fadeIn", change_->page_comes);
    else if (now >= change_->page_gone) s.play("bg_wait", "bg_fadeOut", change_->page_gone);
  }
  return s.draw(now);
}

ui::DrawList Pages::draw(uint32_t now) const {
  ui::DrawList out;
  if (stack_.empty()) return out;
  const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
  const auto fade = [](uint32_t age, uint32_t length) { return ui::Place{0, 0, std::min(1.0f, float(age) / float(length))}; };
  const auto gone = [&](uint32_t age, uint32_t length) { return ui::Place{0, 0, 1 - fade(age, length).strength}; };
  const Change* c = change_ && now < change_->end ? &*change_ : nullptr;
  if (c && c->pages && now < c->page_comes) {   // the page before
    const Layers& f = c->from;
    const uint32_t age = now - std::min(now, c->page_goes), after = now - std::min(now, c->page_gone);
    const ui::Movement way = c->back ? ui::Movement::back_out : ui::Movement::out;
    const ui::Place page = now < c->page_goes ? ui::Place{} : ui::movement_place(lib_, way, age);
    const ui::Place dialog = c->dialog_goes ? ui::movement_place(lib_, way, now - c->begin, true) : ui::Place{};
    if (f.behind != Page::Behind::own) add(background(*f.backdrop, now));
    for (const ui::Draw& d : f.page) add(ui::put({d}, f.behind == Page::Behind::own && d.node.starts_with(kOwnPicture) ? gone(age, kOwnFade) : page));
    add(ui::put(f.veil, c->veil_stays ? ui::Place{0, 0, page.strength} : gone(now - c->begin, kVeilFade)));
    add(ui::put(f.dialog, dialog));
    const bool stays = f.behind == Page::Behind::named && stack_[lowest(stack_)]->behind() == Page::Behind::named;
    add(ui::put(f.header, stays ? ui::Place{} : gone(after, kHeaderFade)));
    if (after < kFooterLeft) add(ui::put(f.footer, gone(after, ui::kFooterFade)));
    return out;
  }
  Layers l = layers(stack_, now);
  if (l.behind != Page::Behind::own) add(background(*l.backdrop, now));
  const ui::Movement way = c && c->back ? ui::Movement::back_in : ui::Movement::in;
  if (c && c->pages) {
    const uint32_t age = now - c->page_comes;
    const ui::Place page = c->own_way ? ui::Place{} : ui::movement_place(lib_, way, age);
    for (ui::Draw& d : l.page) {
      const bool picture = l.behind == Page::Behind::own && d.node.starts_with(kOwnPicture);
      add(ui::put({std::move(d)}, picture ? fade(age, kOwnFade) : page));
    }
  } else {
    add(std::move(l.page));
    if (c && c->dialog_goes) {
      const ui::Place dialog = ui::movement_place(lib_, c->back ? ui::Movement::back_out : ui::Movement::out, now - c->begin, true);
      add(ui::put(c->from.veil, gone(now - c->begin, kVeilFade)));
      add(ui::put(c->from.dialog, dialog));
    }
  }
  const ui::Place dialog = !c || !c->dialog_comes ? ui::Place{} : now < c->dialog_at ? ui::Place{0, 0, 0} : ui::movement_place(lib_, way, now - c->dialog_at, true);
  add(ui::put(std::move(l.veil), !c || !c->dialog_comes ? ui::Place{} : fade(now - std::min(now, c->dialog_at), kVeilFade)));
  add(ui::put(std::move(l.dialog), dialog));
  // The name lies above the veil and the window (42 of 42 captures), below the buttons only.
  const bool stayed = !c || !c->pages || (c->from.behind == Page::Behind::named && l.behind == Page::Behind::named);
  add(stayed ? std::move(l.header) : ui::put(std::move(l.header), fade(now - c->page_comes, kHeaderFade)));
  add(c ? ui::put(std::move(l.footer), fade(now - std::min(now, c->footer_at), ui::kFooterFade)) : std::move(l.footer));
  return out;
}

}  // namespace pes::platform
