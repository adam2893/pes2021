// Lists of "Options" and "System Settings" that have a layout of their own: the personal presets, the soundtrack, the record against the computer and the
// themes of the main menu. Evidence: FINDINGS 2027-01-01 (system settings).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/library.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

// Two columns of sixteen names with a box each; one is ticked. Where the people of a game choose theirs: without boxes, and those taken are weaker.
class PresetListView {
 public:
  static constexpr size_t kPlaces = 32;
  PresetListView(ui::Library& lib, std::vector<std::string> names, size_t ticked, uint32_t now);   // thirty-two names

  void names(std::vector<std::string> names, size_t ticked, uint32_t now);
  void taken(std::vector<bool> taken, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<std::string> names_;
  size_t ticked_ = 0, focus_ = 0;
  std::vector<bool> taken_;
  ui::Scene scene_;
};

// One of the two lists of songs, each song with a box.
class TrackListView {
 public:
  struct Row { std::string title, artist; bool ticked = true; };
  TrackListView(ui::Library& lib, std::string title, size_t page, size_t pages, std::vector<Row> rows, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  void to_first(uint32_t now);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<Row> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

// Names with values, no focus: up and down move the page by a row.
class RecordView {
 public:
  struct Row { std::string name, value; };
  RecordView(ui::Library& lib, std::string title, std::vector<Row> rows);

  bool move(ui::Step step);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show();

  std::vector<Row> rows_;
  size_t first_ = 0;
  ui::Scene scene_;
};

class ThemeView {
 public:
  struct Row { std::string name; std::optional<uint32_t> team; };   // team: whose emblem stands before it; none: the picture for "no picture"
  ThemeView(ui::Library& lib, std::vector<Row> rows, size_t ticked, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  void tick(size_t row, uint32_t now);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  std::vector<Row> rows_;
  size_t ticked_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
