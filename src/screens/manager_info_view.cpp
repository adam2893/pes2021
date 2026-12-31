#include "screens/manager_info_view.h"

#include <utility>

#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kLeft = "main/window/windowLeft", kRight = "main/window/windowRight", kFacts = kLeft + "/p_managerInfo", kPlan = kRight + "/p_tacticalPlan";
const std::string kFormation = kPlan + "/tacticalPlan_formation", kPitch = kFormation + "/pitch", kMen = kPitch + "/pitchPositions";
constexpr float kLeftWidth = 558, kRightWidth = 1134;
constexpr uint32_t kManager = 1704384;                       // text of the game

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/managerInfo.bin");
  for (const char* p : {"/menu/system/cmnIcon.bin", "/menu/parts/cmnIconPositionGmPlan.bin"}) lib.open(lib.language() + p);
  return lib;
}

}  // namespace

ManagerInfoView::ManagerInfoView(ui::Library& lib, const Manager& m, std::array<Tactic, 2> tactics) : tactics_(std::move(tactics)), scene_(opened(lib), "managerInfo") {
  ui::headline(scene_, kLeft + "/headline_left", std::string(lib.text(kManager).value_or("")), kLeftWidth);
  scene_.part(kFacts).label = "mode_offline";
  scene_.part(kFacts + "/basiInfo_name/managerName").text = m.name;
  manager_portrait(scene_, kFacts + "/basiInfo_name", m);
  const std::string country = kFacts + "/basicInfo_nationality";
  scene_.part(country).label = m.country ? "nationality_on" : "nationality_off";
  scene_.part(country + "/nationality_value").text = m.country_name;
  const auto boxes = scene_.boxes(20);
  if (m.country) {
    const ui::Box flag = boxes.at(country + "/nationality_emblem");
    scene_.part(country + "/nationality_emblem").file = flag_picture(uint32_t(m.country), flag.x1 - flag.x0);
  }
  const ui::Box in = boxes.at(kMen + "/xywh"), men = boxes.at(kMen);
  pitch_ = {in.x0 - men.x0, in.y0 - men.y0, in.x1 - men.x0, in.y1 - men.y0};
  show();
}

void ManagerInfoView::turn() { page_ = 1 - page_, formation_ = 0; show(); }

void ManagerInfoView::turn_formation(int by, uint32_t now) {
  if (!fluid()) return;
  formation_ = (formation_ + size_t(by + 3)) % 3;
  scene_.part(kPitch).label = by > 0 ? "multiFormationMove_next" : "multiFormationMove_previous";
  scene_.part(kPitch).since = now;
  show_formation();
}

void ManagerInfoView::show() {
  const Tactic& t = tactics_[page_];
  ui::headline(scene_, kRight + "/headline_right", t.title, kRightWidth);
  ui::page_switch(scene_, kRight + "/headline_right", kRightWidth, page_ + 1, tactics_.size());
  scene_.part(kFormation + "/formation_name").text = t.fluid_words;
  scene_.part(kPitch).label = t.fluid ? "multiFormation_on" : "multiFormation_off";
  static constexpr std::array kWords{"tacticalPlan_typeAttack/attackingType", "tacticalPlan_typeAttack/buildUp", "tacticalPlan_typeAttack/attackingArea", "tacticalPlan_typeAttack/positioning",
                                     "tacticalPlan_typeDefence/defensiveType", "tacticalPlan_typeDefence/containmentArea", "tacticalPlan_typeDefence/pressuring"};
  for (size_t i = 0; i < kWords.size(); ++i) scene_.part(kPlan + "/" + kWords[i] + "_value").text = t.words[i];
  for (const auto& [bar, value] : {std::pair{"tacticalPlan_typeAttack/supportRange", t.support_range}, {"tacticalPlan_typeDefence/defensiveLine", t.defensive_line}, {"tacticalPlan_typeDefence/compactness", t.compactness}})
    scene_.part(kPlan + "/" + bar + "_slider").bar = ui::Part::Bar{.value = double(value), .most = 10};
  show_formation();
}

void ManagerInfoView::show_formation() {
  const Formation& f = tactics_[page_].formations[formation_];
  scene_.part(kFormation + "/formation_system").text = f.name;
  scene_.part(kPitch + "/indicator").label = "multiFormationSelect_" + std::to_string(formation_);
  for (size_t i = 0; i < f.men.size(); ++i) {
    const std::string man = kMen + "/c_playerStartingStarting_" + std::to_string(i), icon = man + "/loaderSwf_cmnIconPositionGmPlan";
    const float x = f.men[i].place[1] / 105, y = 1 - f.men[i].place[0] / 48;   // 0x140B132A0
    scene_.part(man).spot = {pitch_.x0 + x * (pitch_.x1 - pitch_.x0), pitch_.y0 + y * (pitch_.y1 - pitch_.y0), {}, 0};
    scene_.part(icon).movie = "cmnIconPositionGmPlan";
    position_icon(scene_, icon, f.men[i].position);
  }
}

}  // namespace pes::screens
