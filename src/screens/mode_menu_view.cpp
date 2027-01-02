#include "screens/mode_menu_view.h"

#include <iterator>

#include "screens/emblems.h"

namespace pes::screens {
namespace {

constexpr size_t kTabs = 10, kEntries = 18;
const std::string kTab = "window/p_main/c_main_", kEntry = "window/p_sub/c_sub_", kTitle = "window/p_sub/headline_sub", kNext = "main/window/";

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"modeMainMenu", "modeMainMenuCompeLicence"}) lib.open("common/menu/general/" + std::string(p) + ".bin");
  return lib;
}

}  // namespace

ModeMenuView::ModeMenuView(ui::Library& lib, menu::CareerMenu& menu, const ModeMenuContent& c, uint32_t now)
    : lib_(opened(lib)), menu_(menu), scene_(lib, "modeMainMenu"), next_(lib, "modeMainMenuCompeLicence") {
  const auto boxes = scene_.boxes(0), next = next_.boxes(0);
  const auto width = [](const auto& all, const std::string& p) { const ui::Box& b = all.at(p); return b.x1 - b.x0; };
  scene_.part("window/logo").label = c.competition ? "logo_compeEmblem" : "logo_none";
  scene_.part("window/logo/emblemCompe").file = competition_emblem(lib, c.competition, width(boxes, "window/logo/emblemCompe"));
  scene_.part("window/date").text = c.date;
  constexpr uint32_t kAsianChampions = 8;
  const char* skin = c.competition == kAsianChampions ? "skin_acl" : "skin_common";
  if (c.competition == kAsianChampions) backdrop_ = std::make_shared<const ui::Scene>(ui::picture_background(lib, "systemBgAclMainMenu"));
  next_.part("main").label = "frameInProceed";
  next_.part("main").since = now;
  next_.part("main/window").label = skin;
  for (const char* p : {"compeSchedule", "teamName"}) {
    const std::string usual = kNext + p + "/" + p, other = usual + "_lang";   // the second is the text of some competitions' own designs
    const bool own = c.competition == kAsianChampions;
    next_.part(kNext + p).label = skin;
    next_.part(own ? usual : other).visible = false;
    next_.part(own ? other + "/" + p + "_copy_0" : usual).text = p == std::string("teamName") ? c.name : c.title;
  }
  next_.part(kNext + "emblems").label = c.match ? "info_match" : "info_noMatch";
  for (const char* side : {"emblem_home", "emblem_away"}) {
    const std::string p = kNext + "emblems/" + side;
    const uint32_t team = c.teams[side == std::string("emblem_away")];
    next_.part(p).visible = team != 0;
    if (const auto b = next.find(p); team && b != next.end()) next_.part(p).file = team_emblem(lib, team, b->second.x1 - b->second.x0);
  }
  if (c.teams[0] && !c.teams[1])   // one team alone stands in the middle
    next_.part(kNext + "emblems/emblem_home").move = {(next.at(kNext + "emblems/emblem_away").x0 - next.at(kNext + "emblems/emblem_home").x0) / 2, 0};
  for (size_t i = 0; i < kTabs; ++i) scene_.part(kTab + std::to_string(i) + "/newIcon").visible = false;
  for (size_t i = 0; i < kEntries; ++i) scene_.part(kEntry + std::to_string(i) + "/newIcon").visible = false;
  scene_.part(kTitle + "/newIcon").visible = false;
  ui::choice_plates(scene_, "window/p_main", int(kTabs), 1, "c_main_");
  ui::choice_plates(scene_, "window/p_sub", int(kEntries), 1, "c_sub_");
  show(now);
}

void ModeMenuView::show(uint32_t now) {
  const bool open = menu_.entry().has_value();
  scene_.part("window").label = open ? "setPage_sub" : "setPage_main";
  const auto row = [&](const std::string& c, const char* text, bool there, const menu::CareerEntry* e, bool available, bool here) {
    scene_.part(c).visible = there;
    if (!there) return;
    scene_.part(c).alpha = available ? std::nullopt : std::optional(ui::kUnavailable);
    ui::look(scene_, c + "/plate", here, now);
    ui::look(scene_, c + "/plateChoiceMainCsr", here, now);
    scene_.part(c + text).text = std::string(lib_.text(e->text).value_or(""));
    scene_.part(c + text).text_colour = ui::look_colour(here);
  };
  const auto& tabs = menu_.tabs();
  for (size_t i = 0; i < kTabs; ++i) {
    const bool there = i < tabs.size();
    row(kTab + std::to_string(i), "/textColor_main/text", there, there ? &tabs[i].title : nullptr, there && menu_.available(tabs[i]), menu_.tab() == i);
  }
  const auto& tab = tabs[menu_.tab()];
  scene_.part(kTitle + "/textColor_main/text").text = std::string(lib_.text(tab.title.text).value_or(""));
  for (size_t i = 0; i < kEntries; ++i) {
    const bool there = i < tab.entries.size();
    row(kEntry + std::to_string(i), "/textColor_sub/text", there, there ? &tab.entries[i] : nullptr, there && menu_.available(tab.entries[i]), menu_.entry() == i);
  }
}

bool ModeMenuView::move(ui::Step step, uint32_t now) {
  const auto parts = scene_.boxes(now);
  std::vector<ui::Box> boxes;
  std::vector<size_t> which;
  size_t from = 0;
  const auto& tabs = menu_.tabs();
  const bool open = menu_.entry().has_value();
  const size_t n = open ? tabs[menu_.tab()].entries.size() : tabs.size();
  for (size_t i = 0; i < n; ++i) {
    if (open ? !menu_.available(tabs[menu_.tab()].entries[i]) : !menu_.available(tabs[i])) continue;
    if (i == (open ? *menu_.entry() : menu_.tab())) from = boxes.size();
    boxes.push_back(parts.at((open ? kEntry : kTab) + std::to_string(i)));
    which.push_back(i);
  }
  const auto to = ui::next_choice(boxes, from, step, true);
  if (!to) return false;
  if (open) menu_.focus_entry(which[*to]); else menu_.focus_tab(which[*to]);
  show(now);
  return true;
}

std::optional<menu::CareerMenu::Taken> ModeMenuView::confirm(uint32_t now) {
  const auto taken = menu_.confirm();
  show(now);
  return taken;
}

bool ModeMenuView::back(uint32_t now) {
  if (!menu_.back()) return false;
  show(now);
  return true;
}

ui::DrawList ModeMenuView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out = next_.draw(now, report);
  const ui::Box at = next_.boxes(now).at("main/modeMainMenu/modeMainMenu");   // the left half goes with the place the right one's layout keeps for it
  ui::Scene menu = scene_;
  menu.part("window").move = {at.x0, at.y0};
  ui::DrawList left = menu.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(left.begin()), std::make_move_iterator(left.end()));
  return out;
}

}  // namespace pes::screens
