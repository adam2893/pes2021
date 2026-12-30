#include "screens/training_view.h"

#include <algorithm>
#include <utility>

#include "screens/player_parts.h"

namespace pes::screens {
namespace {

// Texts of the game.
constexpr uint32_t kTraining = 1441811, kSkillTraining = 1704263, kDetails = 32964795, kEligible = 3342458, kNobody = 17694879;

ui::Library& opened(ui::Library& lib, const char* layout) {
  lib.open(std::string("common/menu/general/") + layout + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }
std::string numbered(const std::string& part, size_t i) { return part + (i < 10 ? "0" : "") + std::to_string(i); }

const std::string kLeft = "main/window/windowLeft", kKinds = kLeft + "/pageGroup_training/p_player", kAreaList = kLeft + "/pageGroup_priority/p_param",
                  kOkButton = kLeft + "/pageGroup_priority/p_ok/c_ok", kAbilities = "main/window/windowRight/pageGroup_ability/p_ability";
constexpr size_t kPlaces = 19, kAbilityPlaces = 34;

const std::string kSkills = kLeft + "/p_left", kInfo = "main/window/windowRight/p_info";
constexpr size_t kSkillPlaces = 17, kConditions = 3, kPlayers = 4;
constexpr float kSkillWidth = 558, kDetailWidth = 1134;

}  // namespace

TrainingView::TrainingView(ui::Library& lib, std::string player, std::vector<Kind> kinds, size_t focus, uint32_t now)
    : title_(text(lib, kTraining)), kinds_(std::move(kinds)), scene_(opened(lib, "trainingSelect"), "trainingSelect") {
  scene_.part("main/window/windowRight/headline_right/headline_right").text = std::move(player);
  scene_.part(kLeft).label = "priority_select";   // the sliders have their places only there
  const auto slider = [](size_t i) { return kAreaList + "/c_param_" + std::to_string(i) + "/slider"; };
  for (size_t i = 0; i < kAreas; ++i) scene_.part(slider(i)).bar = ui::Part::Bar{.stepped = true};
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < kAreas; ++i) ui::slider_room(scene_, slider(i), boxes.at(slider(i)).x1 - boxes.at(slider(i)).x0, true);
  this->kinds(focus, now);
}

void TrainingView::abilities(const std::vector<Ability>& list) {
  for (size_t i = 0; i < kAbilityPlaces; ++i) {
    const std::string row = numbered(kAbilities + "/d_ability_", i), c = row + "/abilityGaugeTraining";
    scene_.part(row).visible = i < list.size();
    if (i >= list.size()) continue;
    const Ability& a = list[i];
    scene_.part(c).label = a.arrows ? "trainingIncrease_" + std::to_string(*a.arrows) : "trainingIncrease_none";
    scene_.part(c + "/itemName").text = a.name;
    ability_number(scene_, c + "/valueAbilityTraining", a.value, a.good);
    ui::Part& bar = scene_.part(c + "/valueAbilityExpTraining");
    bar.visible = a.progress.has_value();
    if (a.progress) bar.bar = ui::Part::Bar{*a.progress, 1};
  }
}

void TrainingView::kinds(size_t focus, uint32_t now) {
  on_areas_ = false;
  at_ = {.focus = focus};
  scene_.part(kLeft).label = "training_select";
  scene_.part(kLeft + "/headline_left/headline_left").text = title_;
  show(now);
}

void TrainingView::areas(std::string title, const std::array<std::string, kAreas>& names, const Points& points, int most, uint32_t now) {
  on_areas_ = true;
  most_ = most;
  at_ = {};
  scene_.part(kLeft).label = "priority_select";
  scene_.part(kLeft + "/headline_left/headline_left").text = std::move(title);
  for (size_t i = 0; i < kAreas; ++i) scene_.part(kAreaList + "/c_param_" + std::to_string(i) + "/prioritylName").text = names[i];
  this->points(points, now);
}

void TrainingView::points(const Points& points, uint32_t now) {
  points_ = points;
  show(now);
}

bool TrainingView::move(ui::Step step, uint32_t now) {
  const size_t rows = on_areas_ ? kAreas + 1 : kinds_.size();
  if (!at_.move(step, rows, on_areas_ ? rows : kPlaces)) return false;
  show(now);
  return true;
}

void TrainingView::show(uint32_t now) {
  if (on_areas_) {
    for (size_t i = 0; i < kAreas; ++i) {
      const std::string c = kAreaList + "/c_param_" + std::to_string(i);
      const bool here = i == at_.focus;
      ui::look(scene_, c + "/plate", here, now);
      scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
      scene_.part(c + "/slider").bar = ui::Part::Bar{.value = double(points_[i]), .most = double(most_), .beside = ui::kSliderNumber, .stepped = true};
      scene_.part(c + "/slider/main/text").text = std::to_string(points_[i]);
      scene_.part(c + "/slider/main/text").text_colour = scene_.part(c + "/prioritylName").text_colour = ui::look_colour(here);
      ui::look_arrows(scene_, c + "/slider", here, now);
    }
    ui::look(scene_, kOkButton + "/plate", at_.focus == kOk, now);
    scene_.part(kOkButton + "/text").text_colour = ui::look_colour(at_.focus == kOk);
    return;
  }
  at_.show(kPlaces);
  ui::scroll_bar(scene_, kKinds + "/scroll", kinds_.size(), kPlaces, at_.first);
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kKinds + "/c_player_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < kinds_.size();
    if (row >= kinds_.size()) continue;
    const bool here = row == at_.focus;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = row % 2 ? "color_1" : "color_0";
    scene_.part(c + "/traininglName").text = kinds_[row].name;
    scene_.part(c + "/traininglName").text_colour = ui::look_colour(here);
    scene_.part(c).alpha = kinds_[row].open ? std::nullopt : std::optional(ui::kUnavailable);
  }
}

SkillTrainingView::SkillTrainingView(ui::Library& lib, std::vector<Row> rows, size_t focus, uint32_t now)
    : scene_(opened(lib, "trainingSkillSettingsTeam"), "trainingSkillSettingsTeam") {
  ui::headline(scene_, kLeft + "/headline_left", text(lib, kSkillTraining), kSkillWidth);
  ui::headline(scene_, "main/window/windowRight/headline_right", text(lib, kDetails), kDetailWidth);
  scene_.part(kInfo + "/learningCondition_item").text = text(lib, 3342457);
  scene_.part(kInfo + "/player_item").text = text(lib, kEligible);
  scene_.part(kInfo + "/player_value").text = text(lib, kNobody);
  at_.focus = focus;
  this->rows(std::move(rows), now);
}

void SkillTrainingView::rows(std::vector<Row> rows, uint32_t now) {
  rows_ = std::move(rows);
  show(now);
}

void SkillTrainingView::details(const Details& d) {
  scene_.part(kInfo).label = d.players.empty() ? "player_none" : "player_exists";
  for (const auto& [part, words] : {std::pair{"description_item", &d.name}, {"description_value", &d.help}, {"command_value", &d.command}, {"trainingPeriod_value", &d.period}})
    scene_.part(kInfo + "/" + part).text = *words;
  for (size_t i = 0; i < kConditions; ++i) scene_.part(kInfo + "/learningCondition_value_" + std::to_string(i)).text = i < d.conditions.size() ? d.conditions[i] : "";
  for (size_t i = 0; i < kPlayers; ++i) {
    const std::string p = kInfo + "/players/d_player_" + std::to_string(i);
    scene_.part(p).visible = i < d.players.size();
    if (i >= d.players.size()) continue;
    position_icon(scene_, p + "/iconPosition", d.players[i].position);
    scene_.part(p + "/playerName").text = d.players[i].name;
  }
  scene_.part(kInfo + "/player_value").visible = d.players.empty();
  scene_.part(kInfo + "/players/numElse").text = d.others;
  scene_.part(kInfo + "/players/numElse").visible = !d.others.empty();
}

bool SkillTrainingView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kSkillPlaces)) return false;
  show(now);
  return true;
}

void SkillTrainingView::show(uint32_t now) {
  at_.show(kSkillPlaces);
  ui::scroll_bar(scene_, kSkills + "/scroll", rows_.size(), kSkillPlaces, at_.first);
  for (size_t i = 0; i < kSkillPlaces; ++i) {
    const std::string c = kSkills + "/c_left_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const bool here = row == at_.focus;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = row % 2 ? "color_1" : "color_0";
    scene_.part(c + "/skillNameText").text = rows_[row].name;
    scene_.part(c + "/skillNameText").text_colour = ui::look_colour(here);
    scene_.part(c + "/checkbox").picture = rows_[row].ticked ? "cmnCheckbox-1" : "cmnCheckbox-0";
  }
}

}  // namespace pes::screens
