#include "screens/strip_view.h"

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr float kPageWidth = 1422;
const std::string kWindow = "main/window", kPage = kWindow + "/page/choice_";
constexpr const char* kSides[] = {"home", "away"};

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/matchMenuUniform.bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

StripView::StripView(ui::Library& lib, const std::string& title, const std::array<std::string, 2>& names, const Sides& sides, uint32_t now) : scene_(opened(lib), "matchMenuUniform") {
  ui::headline(scene_, kWindow + "/headline", title, kPageWidth, true);
  for (size_t k = 0; k < names.size(); ++k) {
    scene_.part(kWindow + "/listHeader/text_" + kSides[k]).text = names[k];
    scene_.part(kPage + std::to_string(k) + "/text").text = names[k];
    scene_.part(kPage + std::to_string(k) + "/icon").label = std::string("icon_") + kSides[k];
    scene_.part(kWindow + "/preview/d_count_" + kSides[k] + "/slash").text = "/";
  }
  this->sides(sides, now);
}

void StripView::sides(const Sides& sides, uint32_t now) {
  sides_ = sides;
  for (size_t k = 0; k < sides_.size(); ++k) {
    const std::string c = kPage + std::to_string(k), count = kWindow + "/preview/d_count_" + kSides[k];
    const bool here = k == focus_;
    ui::look(scene_, c, here, now);
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/text").text_colour = ui::look_colour(here);
    scene_.part(c + "/colorPlate").tint = ui::Colour{sides_[k].colour[0], sides_[k].colour[1], sides_[k].colour[2], 255};
    for (const std::string arrow : {"/arrow_0", "/arrow_1"}) {
      scene_.part(c + arrow).visible = here && sides_[k].of > 1;
      scene_.part(c + arrow + "/flip").label = arrow == "/arrow_0" ? "flip_left" : "flip_right";
      ui::look(scene_, c + arrow + "/flip/state/arrow", here, now);
    }
    scene_.part(count + "/number_current").text = std::to_string(sides_[k].number);
    scene_.part(count + "/number_all").text = std::to_string(sides_[k].of);
  }
}

bool StripView::move(ui::Step step, uint32_t now) {
  ui::ListFocus at{.focus = focus_};
  if (!at.move(step, sides_.size(), sides_.size())) return false;
  focus_ = at.focus;
  sides(sides_, now);
  return true;
}

}  // namespace pes::screens
