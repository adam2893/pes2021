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
  bool sheet_goes_first() const override { return stays_; }

 private:
  Pages& pages_;
  View view_;
  std::function<void(size_t, uint32_t)> taken_;
  std::optional<size_t> on_back_;
  bool stays_;
};

}  // namespace

void Pages::close(uint32_t now) {
  close_to(stack_.size() - 1, now);
}

void Pages::close_to(size_t depth, uint32_t now) {
  if (stack_.size() <= depth) return;
  stack_.resize(depth);
  if (stack_.empty()) return;
  music_ = stack_.back()->music.value_or(music_);
  stack_.back()->again(now);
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

// How the original goes from page to page (31 December 2026 and 1 January 2027; FINDINGS "how one page follows another"), at 60 a second: when the page has
// gone, footer, name and moving shapes begin to go, by the movements of their layouts; when the shapes have gone too, the next page, its shapes and the name
// come in, and the footer after them. Its waits for files are left out; the name comes a little earlier or later there, as the files allow.
// Windows over a page close one after the other, the topmost first; the page leaves when the dark sheet has gone too.
namespace {
constexpr uint32_t kShapesFade = 31, kHeaderFade = 10;   // bg_fadeIn and bg_fadeOut of systemBgAnime; the movements of cmnHeader
constexpr uint32_t kPageWaits = 1;                       // the next page begins so long after its shapes (six captures of 1 January 2027, forwards and back)
constexpr uint32_t kFooterLeft = 2;                      // the footer is taken away with its page, so soon after it has begun to fade
constexpr uint32_t kWindowWaits = 2;                     // where the dark sheet goes first, the window follows after so many
constexpr uint32_t kOwnFade = 15;                        // a picture of the page's own behind it
constexpr const char* kOwnPicture = "main/base/bg_";
constexpr uint32_t kAtRest = 120;                        // so long after a button the page's own movements are over, and what it changed is seen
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
  lib_.european_flags = s[first]->european() || european_;
  out.behind = s[first]->behind();
  out.backdrop = s[first]->backdrop();
  if (picture_ && out.behind != Page::Behind::own) {
    out.behind = Page::Behind::moving;
    if (!out.backdrop) out.backdrop = picture_;   // a page's own goes before that of all pages
  }
  if (!out.backdrop) out.backdrop = background_;
  out.header = out.behind == Page::Behind::named ? header_.draw(now + 1000) : s[first]->head(now);   // the game's name is at rest from the start
  const auto footer = [&](const Page& page) {
    auto [hints, strength] = page.footer(now);
    if (page.explains()) hints.insert(hints.begin(), help_hint(*this));
    if (hints.empty() || s[first]->bare() || strength <= 0) return ui::DrawList{};
    return strength < 1 ? ui::put(ui::footer(lib_, hints), {0, 0, strength}) : ui::footer(lib_, hints);
  };
  out.page = s[first]->draw(now, first < top);
  out.footer = footer(*s[first]);
  for (size_t i = first + 1; i <= top; ++i) {
    Window w{s[i]->draw(now, i < top), footer(*s[i]), false, s[i]->sheet_goes_first()};
    if (!w.draws.empty() && w.draws.front().node == "veil") {
      w.sheet = true;
      w.draws.erase(w.draws.begin());
    }
    out.windows.push_back(std::move(w));
  }
  return out;
}

void Pages::act(const MenuInput& in, uint32_t now) {
  if (stack_.empty() || (change_ && now < change_->taken_from)) return;
  if (in.step || in.confirm || in.back || in.help) notice_.clear();
  const Stack before = stack_;
  // Pressing something can change what the pages of before show, so their picture is taken first; a page that goes on by itself is looked at afterwards.
  const bool pressed = in.confirm || in.back || in.x || in.y || in.stick_pressed || in.help || in.menu;
  const bool audible = pressed || in.step || in.turn || in.trigger;
  Layers from = pressed ? layers(before, now) : Layers{};
  const Layers rests = audible ? layers(before, now + kAtRest) : Layers{};
  const auto named = audible ? before.back()->hints() : std::vector<ui::ButtonHint>{};
  own_.reset();
  if (in.help && before.back()->explains()) before.back()->explain(*this, now);
  else before.back()->act(in, now);   // it may close itself
  if (audible)
    if (const auto s = button_sound(in, named, stack_ != before || !same(rests, layers(stack_, now + kAtRest)))) sound(*s);
  if (stack_ == before || stack_.empty()) return;
  change(pressed ? std::move(from) : layers(before, now), before, in.confirm, now);
}

std::vector<int> Pages::take_sounds(uint32_t now) {
  std::vector<int> due;
  for (const Asked& s : sounds_) if (now >= s.at) due.push_back(s.number);
  std::erase_if(sounds_, [now](const Asked& s) { return now >= s.at; });
  return due;
}

bool Pages::same(const Layers& a, const Layers& b) {
  const auto equal = [](const ui::DrawList& x, const ui::DrawList& y) {
    return std::equal(x.begin(), x.end(), y.begin(), y.end(), [](const ui::Draw& p, const ui::Draw& q) {
      return p.image == q.image && std::equal(p.mul, p.mul + 4, q.mul) && std::equal(p.add, p.add + 4, q.add) && p.vertices.size() == q.vertices.size() &&
             std::equal(p.vertices.begin(), p.vertices.end(), q.vertices.begin(), [](const ui::Vertex& v, const ui::Vertex& w) {
               return v.x == w.x && v.y == w.y && v.u == w.u && v.v == w.v && std::equal(v.colour, v.colour + 4, w.colour);
             });
    });
  };
  return equal(a.page, b.page) && equal(a.header, b.header) && std::equal(a.windows.begin(), a.windows.end(), b.windows.begin(), b.windows.end(), [&](const Window& v, const Window& w) { return equal(v.draws, w.draws); });
}

// The original asks its buttons in this order and the first that does something is heard. One that does nothing is silent, but the one for "confirm" on something
// that cannot be taken. Whether something was done is seen from the picture here: no page has to say so.
std::optional<int> Pages::button_sound(const MenuInput& in, const std::vector<ui::ButtonHint>& named, bool effect) const {
  const bool confirms = std::any_of(named.begin(), named.end(), [](const ui::ButtonHint& h) { return h.button_text == ui::kConfirmButton; });
  if (!effect) return in.confirm && confirms ? std::optional<int>(kRefused) : std::nullopt;
  if (own_) return own_;
  if (in.confirm) return kConfirmed;
  if (in.back) return kCancelled;
  if (in.x) return kXButton;
  if (in.y) return kPopUp;
  if (in.turn) return kPageTurned;
  if (in.trigger) return kTriggered;
  if (in.stick_pressed) return kStickPressed;
  if (in.step) return kMoved;
  return std::nullopt;
}

void Pages::change(Layers from, const Stack& before, bool confirmed, uint32_t now) {
  const auto was_open = [&](const std::shared_ptr<Page>& p) { return std::find(before.begin(), before.end(), p) != before.end(); };
  const auto stays = [&](const std::shared_ptr<Page>& p) { return std::find(stack_.begin(), stack_.end(), p) != stack_.end(); };
  const size_t old_page = lowest(before), new_page = lowest(stack_);
  Change c;
  c.from = std::move(from);
  c.pages = before[old_page] != stack_[new_page];
  c.back = was_open(stack_.back());
  c.sheet_stays = c.pages && old_page + 1 < before.size() && stays(before.back());
  c.opens = new_page + 1 < stack_.size() && before.back() != stack_.back() && (c.pages || !c.back);
  c.own_way = stack_[new_page]->moves_itself();
  while (!c.pages && old_page + 1 + c.stays < before.size() && stays(before[old_page + 1 + c.stays])) ++c.stays;
  const auto length = [&](ui::Movement m, bool window) { return ui::movement_length(lib_, m, window); };
  const uint32_t window_in = length(c.back ? ui::Movement::back_in : ui::Movement::in, true), page_in = length(c.back ? ui::Movement::back_in : ui::Movement::in, false);
  uint32_t page_out = length(c.back ? ui::Movement::back_out : ui::Movement::out, false);
  c.confirmed = confirmed;
  c.window_out = length(ui::Movement::back_out, true);   // as long as the other
  const auto& windows = c.from.windows;
  c.page_goes = now;
  c.closes.resize(windows.size() - c.stays);
  for (size_t i = windows.size(); i > c.stays; --i) {
    c.closes[i - 1 - c.stays] = c.page_goes + (windows[i - 1].sheet_goes_first ? kWindowWaits : 0);
    c.page_goes = c.closes[i - 1 - c.stays] + c.window_out;
  }
  if (!c.closes.empty()) {
    c.sheet = windows.back().sheet;
    c.sheet_goes = windows.back().sheet_goes_first ? now : now + c.window_out - 1;
    if (c.pages && !c.sheet_stays) c.page_goes = std::max(c.page_goes, c.sheet_goes + ui::kVeilFade);
  }
  if (before[old_page]->moves_itself()) c.page_goes -= std::min(c.page_goes, page_out);   // it has gone already
  if (const uint32_t ends = c.pages && c.closes.empty() ? before[old_page]->ends_itself(now) : 0) {
    c.ends = before[old_page];
    c.from = layers({c.ends}, now + ends);
    c.from.page.clear();
    c.sheet = true;
    c.sheet_goes = now + ends - 1;
    c.page_goes = now + ends;
    page_out = 0;
  }
  c.page_comes = !c.pages ? c.page_goes : c.page_goes + (c.from.behind == Page::Behind::own ? kOwnFade : page_out + kShapesFade);
  c.window_at = c.pages ? c.page_comes + kPageWaits + page_in : c.page_goes;
  c.taken_from = c.opens ? c.window_at + window_in : c.window_at;
  c.page_gone = c.page_goes + page_out;
  c.footer_at = c.opens ? c.taken_from + 1 : c.taken_from;
  c.end = std::max({c.taken_from + ui::kVeilFade, c.footer_at + ui::kFooterFade, c.sheet_goes + ui::kVeilFade});
  if (c.pages) c.end = std::max(c.end, c.page_comes + kShapesFade);
  if (c.pages) stack_[new_page]->arrives(c.page_comes);
  if (const auto s = stack_.back()->comes_with(); s && !c.back) sound(*s, c.opens ? c.window_at : c.page_comes);
  change_ = std::move(c);
}

std::vector<std::pair<const Pages::Window*, ui::Place>> Pages::closing(const Change& c, uint32_t now) const {
  std::vector<std::pair<const Window*, ui::Place>> out;
  for (size_t i = 0; i < c.closes.size(); ++i) {
    const Window& w = c.from.windows[c.stays + i];
    const ui::Movement way = c.confirmed && !w.sheet_goes_first ? ui::Movement::out : ui::Movement::back_out;
    if (now < c.closes[i] + c.window_out) out.emplace_back(&w, now < c.closes[i] ? ui::Place{} : ui::movement_place(lib_, way, now - c.closes[i], true));
  }
  return out;
}

ui::DrawList Pages::background(const ui::Scene& backdrop, uint32_t now) const {
  ui::Scene s = backdrop;
  if (change_ && change_->pages && now < change_->end) {
    if (now >= change_->page_comes) s.play("bg_wait", "bg_fadeIn", change_->page_comes);
    else if (now >= change_->page_gone) s.play("bg_wait", "bg_fadeOut", change_->page_gone);
  }
  return s.draw(now);
}

void Pages::writes(uint32_t from, uint32_t until) {
  lib_.open("common/menu/system/cmnPartsHud.bin");
  folder_.emplace(lib_, "cmnBgAutoSave");
  folder_->part("main").label = "bgAutoSave_show";
  writes_from_ = from;
  writes_until_ = until;
}

// 0x140E7E660, 0x140E7E960: it comes in, stands for 2,417 thousandths of a second and goes, whatever the page.
void Pages::name_song(const std::string& title, const std::string& artist, uint32_t now) {
  lib_.open("common/menu/system/cmnPartsHud.bin");
  song_.emplace(lib_, "cmnBgmBar");
  song_->part("main").label = "bgmBar_frameIn";
  song_->part("main/title/title").text = title;
  song_->part("main/artist/artist").text = artist;
  song_from_ = now;
}

ui::DrawList Pages::draw(uint32_t now) const {
  constexpr uint32_t kStays = 8, kGoes = 6;              // 0x140E84390, and the length of "bgAutoSave_hide"
  constexpr uint32_t kSongMoves = 31, kSongStays = 146;  // the lengths of "bgmBar_frameIn" and "_frameOut", and name_song
  ui::DrawList out = draw_pages(now);
  const auto add = [&out](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
  if (song_ && now >= song_from_ && now < song_from_ + 2 * kSongMoves + kSongStays) {
    ui::Scene strip = *song_;
    const uint32_t age = now - song_from_;
    if (age >= kSongMoves + kSongStays) strip.play("bgmBar_frameIn", "bgmBar_frameOut", kSongMoves + kSongStays);
    add(strip.draw(std::min(age, age < kSongMoves + kSongStays ? kSongMoves - 1 : age)));
  }
  if (!folder_ || now < writes_from_ || now >= writes_until_ + kStays + kGoes) return out;
  ui::Scene folder = *folder_;
  if (now >= writes_until_ + kStays) folder.play("bgAutoSave_show", "bgAutoSave_hide", writes_until_ + kStays - writes_from_);
  add(folder.draw(now - writes_from_));
  return out;
}

ui::DrawList Pages::draw_pages(uint32_t now) const {
  ui::DrawList out;
  if (stack_.empty()) return out;
  const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
  const auto fade = [](uint32_t age, uint32_t length) { return ui::Place{0, 0, std::min(1.0f, float(age) / float(length))}; };
  const auto gone = [&](uint32_t age, uint32_t length) { return ui::Place{0, 0, 1 - fade(age, length).strength}; };
  const Change* c = change_ && now < change_->end ? &*change_ : nullptr;
  const auto closes = c ? closing(*c, now) : std::vector<std::pair<const Window*, ui::Place>>{};
  const bool top_closes = c && !c->closes.empty() && now < c->closes.back() + c->window_out;
  const auto sheet_left = [&] {   // of the windows that close
    if (!c || !c->sheet) return ui::Place{0, 0, 0};
    return now < c->sheet_goes ? ui::Place{} : ui::veil_place(lib_, false, now - c->sheet_goes);
  };
  if (c && c->pages && now < c->page_comes) {   // the page before
    const Layers& f = c->from;
    const uint32_t age = now - std::min(now, c->page_goes), after = now - std::min(now, c->page_gone);
    const ui::Place page = now < c->page_goes ? ui::Place{} : ui::movement_place(lib_, c->back ? ui::Movement::back_out : ui::Movement::out, age);
    if (f.behind != Page::Behind::own) add(background(*f.backdrop, now));
    if (c->ends && now < c->page_goes) {
      Layers live = layers({c->ends}, now);
      add(std::move(live.page));
      add(std::move(live.footer));
      return out;
    }
    for (const ui::Draw& d : f.page) add(ui::put({d}, f.behind == Page::Behind::own && d.node.starts_with(kOwnPicture) ? gone(age, kOwnFade) : page));
    for (size_t i = 0; i + top_closes < closes.size(); ++i) add(ui::put(closes[i].first->draws, closes[i].second));
    if (const ui::Place left = c->sheet_stays ? ui::Place{0, 0, f.windows.back().sheet ? page.strength : 0} : sheet_left(); left.strength > 0) add(ui::put({ui::veil()}, left));
    if (top_closes) add(ui::put(closes.back().first->draws, closes.back().second));
    const bool stays = f.behind == Page::Behind::named && stack_[lowest(stack_)]->behind() == Page::Behind::named;
    add(ui::put(f.header, stays ? ui::Place{} : gone(after, kHeaderFade)));
    if (!closes.empty()) add(closes.back().first->footer);
    else if (after < kFooterLeft) add(ui::put(f.footer, gone(after, ui::kFooterFade)));
    return out;
  }
  Layers l = layers(stack_, now);
  if (l.behind != Page::Behind::own) add(background(*l.backdrop, now));
  const ui::Movement way = c && c->back ? ui::Movement::back_in : ui::Movement::in;
  ui::Place page;
  if (c && c->pages) {
    const uint32_t age = now - c->page_comes;
    if (!c->own_way) page = ui::movement_place(lib_, way, age - std::min(age, kPageWaits));
    for (ui::Draw& d : l.page) {
      const bool picture = l.behind == Page::Behind::own && d.node.starts_with(kOwnPicture);
      add(ui::put({std::move(d)}, picture ? fade(age, kOwnFade) : page));
    }
  } else {
    add(std::move(l.page));
  }
  // The windows from back to front: those at rest, those that close, the one that opens; and the dark sheet among them.
  const bool opens = c && c->opens, here = opens && now >= c->window_at;
  std::vector<ui::DrawList> windows;
  for (size_t i = 0; i + opens < l.windows.size(); ++i) windows.push_back(ui::put(std::move(l.windows[i].draws), page));
  const size_t rest = windows.size();
  if (c && !c->pages) for (const auto& [w, at] : closes) windows.push_back(ui::put(w->draws, at));
  size_t below = windows.size();   // the sheet lies below this one
  ui::Place dark{0, 0, 0};
  if (here) {
    if (l.windows.back().sheet) dark = c->stays ? ui::Place{} : ui::Place{0, 0, std::max(sheet_left().strength, ui::veil_place(lib_, true, now - c->window_at).strength)};
    windows.push_back(ui::put(std::move(l.windows.back().draws), ui::movement_place(lib_, way, now - c->window_at, true)));
  } else if (c && !c->pages && !c->closes.empty()) {
    if (top_closes) --below;
    dark = rest ? ui::Place{} : sheet_left();
    if (rest && (!top_closes || c->from.windows.back().sheet_goes_first)) below = rest - 1;
  } else if (rest && !opens) {
    if (l.windows[rest - 1].sheet) dark = {};
    --below;
  }
  for (size_t i = 0; i <= windows.size(); ++i) {
    if (i == below && dark.strength > 0) add(ui::put({ui::veil()}, dark));
    if (i < windows.size()) add(std::move(windows[i]));
  }
  // The name lies above the veil and the window (42 of 42 captures), below the buttons only.
  const bool stayed = !c || !c->pages || (c->from.behind == Page::Behind::named && l.behind == Page::Behind::named);
  add(stayed ? std::move(l.header) : ui::put(std::move(l.header), fade(now - c->page_comes, kHeaderFade)));
  ui::DrawList& footer = l.windows.empty() ? l.footer : l.windows.back().footer;
  if (c && !c->pages && !closes.empty()) add(closes.back().first->footer);   // a window keeps its own until it has gone; then the next one is there at once
  else add(opens || (c && c->pages) ? ui::put(std::move(footer), fade(now - std::min(now, c->footer_at), ui::kFooterFade)) : std::move(footer));
  return out;
}

}  // namespace pes::platform
