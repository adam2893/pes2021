// "Advanced Search" of a career: the page with the fifteen conditions (layout settingList), the lists behind some of them where entries are ticked or carry a
// range (layout skillSelect), the positions with their pitch (layout positionSelect), and the wheel on which a club or a nationality is found
// (layout teamSelectSingle).
// Evidence: FINDINGS 2026-12-30 (advanced search).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class SearchView {
 public:
  static constexpr size_t kRows = 15;
  struct Row {
    enum class Kind : uint8_t { typed, page, choice };   // a text to type, a page or dialog of its own, a word to change with left and right
    std::string name, value;
    Kind kind = Kind::page;
  };
  SearchView(ui::Library& lib, std::vector<Row> rows, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);
  bool move(ui::Step step, uint32_t now);           // up and down; left and right are the caller's
  size_t focus() const { return focus_; }           // kRows: the button "Search"
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<Row> rows_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

// The lists behind a condition: each entry with a box to tick or a value, and a text about the one with the focus; the positions have a pitch instead.
// Over some of them stands "Search method", and or or. With it the focus goes round over it, from one end of what is seen to the other; without it the
// list stops at its ends.
class ConditionListView {
 public:
  enum class Kind : uint8_t { values, ticks, ticks_with_method, positions };
  struct Row {
    std::string name;
    std::string value;                              // values only
    bool ticked = false, open = true;               // open: whether it can be ticked
    bool choice = false;                            // values only: a word to change with left and right
    std::string help;
    int position = 0;                               // positions only, see position_icon
  };
  // `method`: the word of "Search method", for the kinds that have it.
  ConditionListView(ui::Library& lib, Kind kind, std::string title, std::vector<Row> rows, std::string method, std::optional<size_t> focus, uint32_t now);

  void rows(std::vector<Row> rows, std::string method, uint32_t now);
  bool move(ui::Step step, uint32_t now);           // up and down; left and right are the caller's
  std::optional<size_t> focus() const { return on_method_ ? std::nullopt : std::optional(at_.focus); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  bool has_method() const { return kind_ == Kind::ticks_with_method || kind_ == Kind::positions; }

  Kind kind_;
  std::vector<Row> rows_;
  std::string method_;
  bool on_method_ = false;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
