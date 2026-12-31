// The dialogs of "Advanced Search": from which to which value (layouts rangeSetDialogSlider, ...Selector, ...Money), an amount digit by digit (inputPrice),
// and a text to type (cmnTextInputDialog).
// Evidence: FINDINGS 2026-12-30 (advanced search).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class RangeDialogView {
 public:
  enum class Kind : uint8_t { bars, words, amounts };   // a bar with its number, a word between two arrows, an amount that opens a dialog of its own
  struct End { std::string value; double at = 0, last = 1; };   // at, last: bars only
  using Ends = std::array<End, 2>;                              // the least and the most
  RangeDialogView(ui::Library& lib, Kind kind, std::string title, Ends ends, uint32_t now);

  void ends(Ends ends, uint32_t now);
  bool move(ui::Step step, uint32_t now);               // up and down
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;   // covered: the veil is another's, over this one

 private:
  void show(uint32_t now);

  Kind kind_;
  Ends ends_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

// Eleven digits; the last five cannot be chosen.
class AmountDialogView {
 public:
  static constexpr size_t kDigits = 11, kFixed = 5;
  AmountDialogView(ui::Library& lib, std::string title, std::string sign, int64_t amount, uint32_t now);

  bool move(ui::Step step, uint32_t now);               // left and right to another digit, up and down changes it
  int64_t amount() const;
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  void show(uint32_t now);

  std::array<int, kDigits> digits_{};                   // from the left
  size_t focus_ = kDigits - kFixed - 1;
  ui::Scene scene_;
};

// One place for each letter, at most 28.
class TextDialogView {
 public:
  static constexpr size_t kLetters = 28;
  TextDialogView(ui::Library& lib, std::string title, std::string text, uint32_t now);

  void add(std::string_view text, uint32_t now);        // UTF-8; what has no room is left out
  void back(uint32_t now);
  const std::string& text() const { return text_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  void show(uint32_t now);

  std::string text_;
  ui::Scene scene_;
};

}  // namespace pes::screens
