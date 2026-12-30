#include "screens/player_panel_view.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr float kWidth = 666;
constexpr uint32_t kRoleText = 1835188, kPersonality = 1835236, kImpact = 1835250, kGrowth = 1835237, kMastery = 3342470;   // texts of the game
const std::string kPage = "main/window/page";

ui::Scene layout(ui::Library& lib, const std::string& name, std::initializer_list<const char*> parts = {}) {
  lib.open("common/menu/general/" + name + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  for (const char* p : parts) lib.open("common/menu/parts/" + std::string(p) + ".bin");
  return ui::Scene(lib, name);
}

std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

ui::Scene page(ui::Library& lib, const PlayerFacts& f) {
  ui::Scene s = layout(lib, "playerListInfoBasicB", {"playerGraph", "playerPositionArea", "playerFavorFoot", "playerStrength"});
  s.part("main").label = "playerInfo_basic";
  s.part("main/listHeader_playerName/playerName").text = f.name;
  for (const auto& [part, value] : {std::pair{"nationality", &f.nationality}, {"league", &f.league}, {"team", &f.team}, {"playStyle", &f.playing_style}, {"age", &f.age}})
    s.part("main/info_" + std::string(part) + "/" + part + "_value").text = *value;
  const std::string who = "main/info_player";
  s.part(who).label = "level_off";
  s.part(who + "/myClubObj").visible = false;
  player_pictures(s, who, f);
  s.part(who + "/overall_wrap/ovarall_value").text = f.rating;
  for (size_t i = 0; i < f.inspires.size(); ++i) {
    const std::string at = "main/info_playerStrength/d_playerStrength_" + std::to_string(i);
    inspire(s, at + "/playerStrength_item", at + "/playerStrength", f.inspires[i]);
  }
  return s;
}

const char* arrow(int more) { return more > 0 ? "paramArrow_up" : more < 0 ? "paramArrow_down" : "paramArrow_keep"; }

ui::Scene page(ui::Library& lib, const PlayerRows& p) {
  using Row = PlayerRows::Row;
  ui::Scene s = layout(lib, "playerListInfoAbility", {"cmnParamArrow"});
  const size_t n = std::min(p.rows.size(), PlayerRows::kMost);
  for (size_t i = 0; i < PlayerRows::kMost; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    s.part(c).visible = i < n;
    if (i >= n) continue;
    const Row& r = p.rows[i];
    // The rows between two headers lie on one plate, which the first of them draws; the others draw the line above them.
    size_t end = i;
    if (i == 0 || p.rows[i - 1].kind == Row::Kind::header) while (end < n && p.rows[end].kind != Row::Kind::header) ++end;
    const std::string plate = c + "/plate";
    s.part(plate).frame = uint32_t(1 + end - i);   // stands on "_setHeight_<rows>"
    s.part(plate).visible = r.kind != Row::Kind::header;
    if (r.kind == Row::Kind::header) {
      s.part(c).label = "switch_listHeader";
      s.part(c + "/listHeader/listHeader").text = r.name;
      continue;
    }
    s.part(c + "/itemName").text = r.name;
    if (r.kind == Row::Kind::item) {
      s.part(c).label = "switch_item";
    } else if (r.kind == Row::Kind::value) {
      s.part(c).label = r.other ? "switch_valueCompare" : "switch_value";
      s.part(c + "/value").text = r.value;
      if (r.other) {
        s.part(c + "/valueCompare/valueCompare_mine").text = r.value;
        s.part(c + "/valueCompare/valueCompare_other").text = r.other->value;
        s.part(c + "/valueCompare/valueCompare_paramArrow/iconStatus").label = arrow(r.other->more);
      }
    } else if (r.other) {
      s.part(c).label = "switch_abilityCompare";
      ability_number(s, c + "/abilityCompare/abilityNumberCompare_mine", r.value, r.good);
      ability_number(s, c + "/abilityCompare/abilityNumberCompare_other", r.other->value, r.other->good);
      s.part(c + "/abilityCompare/abilityNumberCompare_paramArrow/iconStatus").label = arrow(r.other->more);
    } else if (r.kind == Row::Kind::ability) {
      s.part(c).label = "switch_ability";
      ability_number(s, c + "/abilityNumber", r.value, r.good);
    } else {
      s.part(c).label = "switch_abilityGauge";
      ability_number(s, c + "/abilityGauge/valueAbility", r.value, r.good);
      ui::Part& gauge = s.part(c + "/abilityGauge/valueAbilityExp");
      gauge.visible = r.progress.has_value();
      if (r.progress) gauge.bar = ui::Part::Bar{*r.progress, 1};
    }
  }
  return s;
}

ui::Scene page(ui::Library& lib, const PlayerRole& p) {
  ui::Scene s = layout(lib, "playerListInfoRole");
  s.part(kPage).label = "afterJoining_on";
  for (const auto& [part, words] : {std::pair{"teamRole_item", kRoleText}, {"personality_item", kPersonality}, {"influence_item", kImpact}, {"caption/influence_caption", kGrowth}})
    s.part(kPage + "/" + part).text = text(lib, words);
  s.part(kPage + "/teamRole_value").text = p.role;
  for (size_t i = 0; i < p.personality.size(); ++i) personality(s, kPage + "/d_personality_" + std::to_string(i), p.personality[i]);
  impact(s, kPage + "/influence_slider/slider_0", p.impact);
  impact(s, kPage + "/influence_slider/slider_1", std::min(p.impact, p.impact_joined));
  return s;
}

ui::Scene page(ui::Library& lib, const PlayerPositions& p) {
  ui::Scene s = layout(lib, "playerListInfoAptitude");
  s.part(kPage + "/pageHeader_concept").text = text(lib, kMastery);
  for (size_t i = 0; i < p.positions.size(); ++i) mastery(s, kPage + "/Aptitude_" + std::to_string(i), int(i), p.positions[i]);
  return s;
}

ui::Scene page(ui::Library& lib, const PlayerPageMissing& p) {
  ui::Scene s = layout(lib, p.sheet ? "playerListInfoGraph" : "playerListInfoAbility");
  if (p.sheet) for (const char* unknown : {"/description_0", "/description_1", "/description_2", "/graph"}) s.part("main/window" + std::string(unknown)).visible = false;
  else s.part(kPage).visible = false;
  return s;
}

}  // namespace

ui::Scene player_panel(ui::Library& lib, const PlayerPage& content, std::string title, size_t number, size_t pages, const ui::Box& corner) {
  ui::Scene s = std::visit([&](const auto& c) { return page(lib, c); }, content);
  const std::string head = std::holds_alternative<PlayerFacts>(content) ? "main/headline_right" : "main/window/headline_right";
  ui::headline(s, head, std::move(title), kWidth);
  ui::page_switch(s, head, kWidth, number, pages);
  s.part("main").move = {corner.x0, corner.y0};
  return s;
}

}  // namespace pes::screens
