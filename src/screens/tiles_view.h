// A page of large tiles, each with a picture, a title and an explanation: the career's "Negotiations" (layout negotiationMenu) and "Management Career"
// (managerHistory). Which tiles there are and what they say comes from outside. Evidence: FINDINGS 2026-12-30 (negotiations), 2026-12-31 (Management Career).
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
  struct Layout {
    const char* package;
    size_t places;               // two in a row; more tiles than that are an error
    const char *title, *mark, *words;   // how it calls a tile's title, the mark of what is new and the explanation
  };
  static const Layout negotiations, management;
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  TilesView(ui::Library& lib, const Layout& layout, const std::vector<Tile>& tiles, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);                       // whether another tile has the focus
  void mark(size_t tile, bool fresh) { scene_.part(mark_of(tile)).visible = fresh; }
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(size_t tile, bool focused, uint32_t now);
  std::string mark_of(size_t tile) const;

  const Layout& layout_;
  size_t count_, focus_;
  ui::Scene scene_;
};

}  // namespace pes::screens
