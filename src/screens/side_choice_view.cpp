#include "screens/side_choice_view.h"

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

using Place = menu::SideChoice::Place;

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"general/sideSelect", "parts/cmnArrowLarge"}) lib.open(std::string("common/menu/") + p + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

SideChoiceView::SideChoiceView(ui::Library& lib, const menu::SideChoice& sides, const Names& names, uint32_t now) : scene_(opened(lib), "sideSelect") { show(sides, names, now); }

void SideChoiceView::show(const menu::SideChoice& sides, const Names& names, uint32_t now) {
  for (size_t i = 0; i < menu::SideChoice::kPads; ++i) {
    const menu::SideChoice::Pad& pad = sides.pad(i);
    const std::string row = "main/main/sideSelectWindow_" + std::to_string(i), group = row + "/window/p_pad/group";
    scene_.part(row).movie = "sideSelectWindow";
    scene_.part(row + "/window").label = pad.connected ? "pad_connected" : "pad_unconnectedSub";
    scene_.part(row + "/window/text").visible = false;   // it asks for the main controller, which is the one that opened the page
    for (size_t k = 0; k < 3; ++k) {
      const bool here = pad.connected && pad.place == Place(k);
      const std::string c = group + "/c_pad_" + std::to_string(k);
      scene_.part(row + "/window/p_silhouette/d_padShape_" + std::to_string(k)).label = here || (i == 0 && Place(k) == Place::middle) ? "padShape_off" : "padShape_on";
      scene_.part(c).visible = here;
      if (!here) continue;
      ui::look(scene_, c, true, now);
      scene_.part(c + "/padColor").label = "padColor_" + std::to_string(i);
      scene_.part(c + "/personalDataName").text = names[i];
      for (int by : {-1, 1}) {
        ui::Part& arrow = scene_.part(c + "/arrows/arrow_" + (by < 0 ? "0" : "1"));
        arrow.movie = by < 0 ? "cmnArrowLargeLeft" : "cmnArrowLargeRight";
        ui::look(scene_, c + "/arrows/arrow_" + (by < 0 ? "0" : "1") + "/state/arrow", true, now);
        arrow.visible = sides.beside(i, by) != pad.place;
      }
    }
    scene_.part(group + "/managers").visible = pad.coach;
    scene_.part(group + "/managers").label = pad.place == Place::away ? "manager_away" : "manager_home";
    scene_.part(group + "/managers/manager").label = "manager_on";
  }
}

ui::DrawList SideChoiceView::draw(uint32_t now, ui::SceneReport* report, bool covered) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

}  // namespace pes::screens
