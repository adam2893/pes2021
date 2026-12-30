#include "screens/search_dialogs.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace pes::screens {
namespace {

constexpr uint32_t kLeast = 7078071, kMost = 7078070;

ui::Library& opened(ui::Library& lib, const char* layout, const char* group = "general") {
  lib.open(std::string("common/menu/") + group + "/" + layout + ".bin");
  return lib;
}

ui::DrawList under_veil(const ui::Scene& scene, uint32_t now, ui::SceneReport* report) {
  ui::DrawList out{ui::veil()};
  const ui::DrawList own = scene.draw(now, report);
  out.insert(out.end(), own.begin(), own.end());
  return out;
}

struct RangeLayout { const char *name, *row, *value; };
RangeLayout layout_of(RangeDialogView::Kind kind) {
  static constexpr RangeLayout kAll[] = {{"rangeSetDialogSlider", "textSliderSet_", "/slider_0"}, {"rangeSetDialogSelector", "textSelectorSet_", "/selector_0"},
                                         {"rangeSetDialogMoney", "textTextSet_", "/selectorJump"}};
  return kAll[size_t(kind)];
}
std::string row_of(RangeDialogView::Kind kind, size_t i) { return std::string("main/windowPopup_0/info_0/") + layout_of(kind).row + std::to_string(i); }

const std::string kAmount = "main/window/page/choiceGroup";
// The layout counts its digits from the right.
std::string digit_part(size_t i) { return kAmount + "/choice_" + std::to_string(AmountDialogView::kDigits - 1 - i); }

const std::string kInput = "main/window/popupMain/input";

// The letters of a text, each with its bytes.
std::vector<std::string> letters(std::string_view text) {
  std::vector<std::string> out;
  for (const char c : text)
    if ((uint8_t(c) & 0xC0) != 0x80 || out.empty()) out.emplace_back(1, c);
    else out.back() += c;
  return out;
}

}  // namespace

RangeDialogView::RangeDialogView(ui::Library& lib, Kind kind, std::string title, Ends ends, uint32_t now)
    : kind_(kind), scene_(opened(lib, layout_of(kind).name), layout_of(kind).name) {
  scene_.part("fullHDChecker").visible = false;
  scene_.part("main/windowPopup_0/headline/text_2").text = std::move(title);
  scene_.part("main/windowPopup_0/headline/text_2").text_colour = ui::kDialogTitle;
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < ends.size(); ++i) {
    const std::string c = row_of(kind, i), value = c + layout_of(kind).value;
    scene_.part(c + "/text_0").text = std::string(lib.text(i ? kMost : kLeast).value_or(""));
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
    const float width = boxes.at(value).x1 - boxes.at(value).x0;
    if (kind == Kind::bars) ui::slider_room(scene_, value, width, true);
    else if (kind == Kind::words) ui::selector_room(scene_, value, width);
    else ui::jump_room(scene_, value, width);
  }
  this->ends(std::move(ends), now);
}

void RangeDialogView::ends(Ends ends, uint32_t now) {
  ends_ = std::move(ends);
  show(now);
}

bool RangeDialogView::move(ui::Step step, uint32_t now) {
  ui::ListFocus at{.focus = focus_};
  if (!at.move(step, ends_.size(), ends_.size())) return false;
  focus_ = at.focus;
  show(now);
  return true;
}

void RangeDialogView::show(uint32_t now) {
  for (size_t i = 0; i < ends_.size(); ++i) {
    const std::string c = row_of(kind_, i), value = c + layout_of(kind_).value;
    const bool here = i == focus_;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(value + "/main/text").text = ends_[i].value;
    scene_.part(value + "/main/text").text_colour = scene_.part(c + "/text_0").text_colour = ui::look_colour(here);
    if (kind_ == Kind::bars) scene_.part(value).bar = ui::Part::Bar{.value = ends_[i].at, .most = ends_[i].last, .grip = here, .beside = ui::kSliderNumber};
    if (kind_ == Kind::amounts) ui::look_jump(scene_, value, here, now);
    else ui::look_arrows(scene_, value, here, now);
  }
}

ui::DrawList RangeDialogView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  return covered ? ui::draw_covered(scene_, now, report) : under_veil(scene_, now, report);
}

AmountDialogView::AmountDialogView(ui::Library& lib, std::string title, std::string sign, int64_t amount, uint32_t now) : scene_(opened(lib, "inputPrice"), "inputPrice") {
  scene_.part("fullHDChecker").visible = false;
  scene_.part("main/window/headline/text_2").text = std::move(title);
  scene_.part("main/window/headline/text_2").text_colour = ui::kDialogTitle;
  scene_.part("main/window/page").label = scene_.part(kAmount).label = "disit_" + std::to_string(kDigits);
  scene_.part(kAmount + "/numberTexMoney/money_mark").text = std::move(sign);
  for (size_t i = 0; i < kDigits; ++i) {
    scene_.part(digit_part(i) + "/arrow_up/flip").label = "flip_up";
    scene_.part(digit_part(i) + "/arrow_down/flip").label = "flip_down";
  }
  for (size_t i = 0; i < kDigits / 3; ++i) scene_.part(kAmount + "/separator_" + std::to_string(i) + "/money_separator").text = ",";
  for (size_t i = kDigits; i-- > 0; amount /= 10) digits_[i] = int(amount % 10);
  show(now);
}

int64_t AmountDialogView::amount() const {
  int64_t sum = 0;
  for (const int d : digits_) sum = sum * 10 + d;
  return sum;
}

bool AmountDialogView::move(ui::Step step, uint32_t now) {
  using ui::Direction;
  constexpr size_t kOpen = kDigits - kFixed;
  if (step.direction == Direction::left || step.direction == Direction::right) {
    const bool right = step.direction == Direction::right;
    if (!step.fresh && focus_ == (right ? kOpen - 1 : 0)) return false;
    focus_ = (focus_ + (right ? 1 : kOpen - 1)) % kOpen;
  } else {
    digits_[focus_] = (digits_[focus_] + (step.direction == Direction::up ? 1 : 9)) % 10;
  }
  show(now);
  return true;
}

void AmountDialogView::show(uint32_t now) {
  for (size_t i = 0; i < kDigits; ++i) {
    const std::string c = digit_part(i);
    const bool here = i == focus_;
    ui::look(scene_, c, here, now);
    ui::look(scene_, c + "/plate", here, now);
    for (const std::string arrow : {"/arrow_up", "/arrow_down"}) {
      scene_.part(c + arrow).visible = here;
      ui::look(scene_, c + arrow + "/flip/state/arrow", here, now);
    }
    scene_.part(c + "/money_number").text = std::to_string(digits_[i]);
    scene_.part(c + "/money_number").text_colour = ui::look_colour(here);
    scene_.part(c).alpha = i < kDigits - kFixed ? std::nullopt : std::optional(ui::kUnavailable);
  }
}

ui::DrawList AmountDialogView::draw(uint32_t now, ui::SceneReport* report) const { return under_veil(scene_, now, report); }

TextDialogView::TextDialogView(ui::Library& lib, std::string title, std::string text, uint32_t now) : text_(std::move(text)), scene_(opened(lib, "cmnTextInputDialog", "system"), "cmnTextInputDialog") {
  scene_.part("fullHDChecker").visible = false;
  scene_.part("main/window").label = scene_.part("main/window/popupMain").label = "textLine_off";
  scene_.part("main/window/popupMain/headline/caption").text = std::move(title);
  scene_.part("main/window/popupMain/headline/caption").text_colour = ui::kDialogTitle;
  show(now);
}

void TextDialogView::add(std::string_view text, uint32_t now) {
  for (const std::string& l : letters(text))
    if (letters(text_).size() < kLetters) text_ += l;
  show(now);
}

void TextDialogView::back(uint32_t now) {
  if (text_.empty()) return;
  text_.resize(text_.size() - letters(text_).back().size());
  show(now);
}

void TextDialogView::show(uint32_t now) {
  const std::vector<std::string> all = letters(text_);
  for (size_t i = 0; i < kLetters; ++i) {
    ui::Part& letter = scene_.part(kInput + "/text_" + std::to_string(i));
    letter.text = i < all.size() ? all[i] : "";
    letter.text_colour = ui::kDialogTitle;
  }
  const auto boxes = scene_.boxes(0);
  const auto place = [&](size_t i) { return boxes.at(kInput + "/text_" + std::to_string(i)).x0; };
  scene_.part(kInput + "/caret").move.first = place(std::min(all.size(), kLetters - 1)) - place(0);
  ui::look(scene_, kInput + "/caret/plate", true, now);
}

ui::DrawList TextDialogView::draw(uint32_t now, ui::SceneReport* report) const { return under_veil(scene_, now, report); }

}  // namespace pes::screens
