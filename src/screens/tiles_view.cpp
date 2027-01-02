#include "screens/tiles_view.h"

#include <stdexcept>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kTile = "main/window/page/choice_";

ui::Library& with(ui::Library& lib, const char* package) {
  for (const std::string& p : {"general/" + std::string(package), std::string("parts/cmnIconNewLarge")}) lib.open("common/menu/" + p + ".bin");
  return lib;
}

std::string place(size_t i) { return kTile + std::to_string(i); }

}  // namespace

const TilesView::Layout TilesView::negotiations{"negotiationMenu", 6, "/menu_item", "/cmnIconNewLarge", "/menu_valueText/menu_description"};
const TilesView::Layout TilesView::management{"managerHistory", 4, "/item", "/newIcon", "/menu_description/description_0"};

TilesView::TilesView(ui::Library& lib, const Layout& layout, const std::vector<Tile>& tiles, size_t focus, uint32_t now)
    : layout_(layout), count_(tiles.size()), focus_(focus), scene_(with(lib, layout.package), layout.package) {
  if (count_ == 0 || count_ > layout.places || focus_ >= count_) throw std::invalid_argument("tiles: none, or more than the layout has");
  for (size_t i = 0; i < layout.places; ++i) {
    scene_.part(place(i)).visible = i < count_;
    if (i >= count_) continue;
    scene_.part(place(i) + layout.title).text = std::string(lib.text(tiles[i].title).value_or(""));
    scene_.part(place(i) + layout.words).text = std::string(lib.text(tiles[i].words).value_or(""));
    scene_.part(place(i) + "/icon").label = tiles[i].picture;
    mark(i, false);
    show(i, i == focus_, now);
  }
}

std::string TilesView::mark_of(size_t tile) const { return place(tile) + layout_.mark; }

void TilesView::show(size_t tile, bool focused, uint32_t now) {
  ui::look(scene_, place(tile), focused, now);
  for (const char* words : {layout_.title, layout_.words}) scene_.part(place(tile) + words).text_colour = ui::look_colour(focused);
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
