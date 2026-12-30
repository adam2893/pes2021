#include "screens/tiles_view.h"

#include <optional>
#include <stdexcept>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kTile = "main/window/page/choice_";

ui::Library& with(ui::Library& lib) {
  lib.open("common/menu/general/negotiationMenu.bin");
  return lib;
}

std::string place(size_t i) { return kTile + std::to_string(i); }

}  // namespace

TilesView::TilesView(ui::Library& lib, const std::vector<Tile>& tiles, size_t focus, uint32_t now) : count_(tiles.size()), focus_(focus), scene_(with(lib), "negotiationMenu") {
  if (count_ == 0 || count_ > kPlaces || focus_ >= count_) throw std::invalid_argument("tiles: 1 to 6");
  for (size_t i = 0; i < kPlaces; ++i) {
    scene_.part(place(i)).visible = i < count_;
    if (i >= count_) continue;
    scene_.part(place(i) + "/menu_item").text = std::string(lib.text(tiles[i].title).value_or(""));
    scene_.part(place(i) + "/menu_valueText/menu_description").text = std::string(lib.text(tiles[i].words).value_or(""));
    scene_.part(place(i) + "/icon").label = tiles[i].picture;
    scene_.part(place(i) + "/cmnIconNewLarge").visible = false;   // the marks of what is new: UI-P11
    show(i, i == focus_, now);
  }
}

void TilesView::show(size_t tile, bool focused, uint32_t now) {
  scene_.part(place(tile)).label = focused ? "cursorOver" : "cursorOut";
  scene_.part(place(tile)).since = now;
  for (const char* words : {"/menu_item", "/menu_valueText/menu_description"}) scene_.part(place(tile) + words).text_colour = focused ? std::optional(ui::kFocusedText) : std::nullopt;
}

bool TilesView::move(ui::Step step, uint32_t now) {
  const auto boxes = scene_.boxes(0);
  std::vector<ui::Box> tiles;
  for (size_t i = 0; i < count_; ++i) tiles.push_back(boxes.at(place(i) + "/rect"));
  const auto to = ui::next_choice(tiles, focus_, step, true);
  if (!to || *to == focus_) return false;
  show(focus_, false, now);
  focus_ = *to;
  show(focus_, true, now);
  return true;
}

}  // namespace pes::screens
