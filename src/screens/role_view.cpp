#include "screens/role_view.h"

#include <iterator>
#include <utility>

#include "ui/shared_parts.h"
#include "ui/text.h"

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 9;
const std::string kPage = "main/window/page";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/teamRoleDialog.bin");
  return lib;
}

std::string place(size_t i) { return kPage + "/choice_" + std::to_string(i); }

}  // namespace

RoleView::RoleView(ui::Library& lib, const RoleEffects& content) : scene_(opened(lib), "teamRoleInfo") {
  scene_.part("main/window/roleName").text = content.role;
  const ui::Box room = scene_.boxes(0).at(place(0) + "/text_contents");
  ui::TextStyle style;
  style.wrap = true;
  for (const auto& group : content.groups) {   // an empty line stands between two of them
    if (!lines_.empty()) lines_.push_back({});
    lines_.push_back({group.title, true});
    for (const std::string& effect : group.effects)
      for (std::string& line : ui::wrapped_lines(effect, room.x1 - room.x0, style, [&](int n) { return lib.font(n); })) lines_.push_back({std::move(line)});
  }
  show();
}

void RoleView::show() {
  for (size_t i = 0; i < kPlaces; ++i) {
    const Line line = first_ + i < lines_.size() ? lines_[first_ + i] : Line{};
    scene_.part(place(i)).label = line.text.empty() ? "textType_blank" : line.heading ? "textType_headline" : "textType_contents";
    scene_.part(place(i) + (line.heading ? "/text_headline" : "/text_contents")).text = line.text;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", lines_.size(), kPlaces, first_);
}

bool RoleView::move(ui::Step step) {
  if (step.direction == ui::Direction::down && first_ + kPlaces < lines_.size()) ++first_;
  else if (step.direction == ui::Direction::up && first_ > 0) --first_;
  else return false;
  show();
  return true;
}

ui::DrawList RoleView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out{ui::veil()}, own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
