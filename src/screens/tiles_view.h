// A page of large tiles, each with a picture, a title and a line of explanation (layout negotiationMenu): the career's "Negotiations". Which tiles there are and
// what they say comes from outside. Evidence: FINDINGS 2026-12-30 (negotiations).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

struct Tile {
  uint32_t title, words;     // texts of the game
  std::string picture;       // the layout's name for it
};

class TilesView {
 public:
  static constexpr size_t kPlaces = 6;                          // two in a row; more tiles than that are an error
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  TilesView(ui::Library& lib, const std::vector<Tile>& tiles, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);                       // whether another tile has the focus
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(size_t tile, bool focused, uint32_t now);

  size_t count_, focus_;
  ui::Scene scene_;
};

}  // namespace pes::screens
