#include "screens/player_panel_view.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

#include "screens/player_list_view.h"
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

struct Point { float x, y; };

// Where a part of the layout begins, in the units of the part it stands in (which is not scaled).
Point corner_of(const std::map<std::string, ui::Box>& boxes, const std::string& parent, const std::string& part) {
  const ui::Box &outer = boxes.at(parent), &inner = boxes.at(parent + "/" + part);
  return {inner.x0 - outer.x0, inner.y0 - outer.y0};
}

// The graph as its script draws it (GraphPentagon): six circles from the middle towards the corners, a line from each to the next, and the area between them.
void graph(ui::Scene& s, const std::string& main, const std::string& which, const PlayerFacts::Graph& values, ui::Colour colour, bool filled) {
  if (std::all_of(values.begin(), values.end(), [](double v) { return v <= 0; })) { s.part(main + "/" + which).visible = false; return; }
  const auto boxes = s.boxes(0);
  const Point middle = corner_of(boxes, main, "xywh_0");
  const std::string at = main + "/" + which;
  ui::Part& whole = s.part(at);
  whole.spot = {middle.x, middle.y, {}, 0};
  std::array<Point, 6> corners;
  for (size_t i = 0; i < 6; ++i) {
    const Point most = corner_of(boxes, main, "xywh_" + std::to_string(i + 1));
    corners[i] = {(most.x - middle.x) * float(values[i]), (most.y - middle.y) * float(values[i])};
  }
  for (size_t i = 0; i < 6; ++i) {
    const Point a = corners[i], b = corners[(i + 1) % 6];
    ui::Part& circle = s.part(at + "/circle_" + std::to_string(i));
    circle.spot = {a.x, a.y, {}, 0};
    ui::Part& line = s.part(at + "/line_" + std::to_string(i));
    line.spot = {a.x, a.y, std::hypot(b.x - a.x, b.y - a.y), std::atan2(b.y - a.y, b.x - a.x)};
    circle.dye = line.dye = colour;
  }
  if (!filled) return;
  for (const Point& c : corners) whole.outline.emplace_back(c.x, c.y);
  whole.area = {colour.r, colour.g, colour.b, 74};
}

ui::Scene page(ui::Library& lib, const PlayerFacts& f) {
  ui::Scene s = layout(lib, "playerListInfoBasicB", {"playerGraph", "playerPositionArea", "playerFavorFoot", "playerStrength"});
  s.part("main").label = "playerInfo_basic";
  s.part("main/listHeader_playerName/playerName").text = f.name;
  for (const auto& [part, value] : {std::pair{"nationality", &f.nationality}, {"league", &f.league}, {"team", &f.team}, {"playStyle", &f.playing_style}, {"age", &f.age}})
    s.part("main/info_" + std::string(part) + "/" + part + "_value").text = *value;
  const std::string who = "main/info_player";
  s.part(who).label = "level_off";
  s.part(who + "/myClubObj").visible = false;
  position_icon(s, who + "/iconPosition", f.position);
  s.part(who + "/overall_wrap/ovarall_value").text = f.rating;
  s.part(who + "/loaderSwf_favoriteFoot/main").label = f.foot == PlayerFacts::Foot::both ? "favorFoot_both" : f.foot == PlayerFacts::Foot::left ? "favorFoot_left" : "favorFoot_right";
  const std::string pitch = who + "/loaderSwf_playArea/main";
  s.part(pitch).label = f.pitch[0] ? "GK_on" : "GK_off";
  static constexpr std::array<const char*, 13> kPanels{"GK", "CB", "LSB", "RSB", "DMF", "CMF", "LMF", "RMF", "OMF", "LWF", "RWF", "ST", "CF"};
  for (size_t i = 0; i < kPanels.size(); ++i) s.part(pitch + "/panel_" + kPanels[i] + "/plate").label = "playLevel_" + std::to_string(f.pitch[i]);
  const std::string drawn = who + "/loaderSwf_graph/main";
  if (f.other) graph(s, drawn, "pentagon_1", *f.other, {253, 66, 114, 255}, false);
  else s.part(drawn + "/pentagon_1").visible = false;
  graph(s, drawn, "pentagon_0", f.graph, {0, 189, 201, 255}, true);
  for (size_t i = 0; i < f.inspires.size(); ++i) {
    const std::string at = "main/info_playerStrength/d_playerStrength_" + std::to_string(i);
    s.part(at + "/playerStrength_item").text = f.inspires[i].what;
    s.part(at + "/playerStrength/main").label = "numStars_" + std::to_string(f.inspires[i].stars);
  }
  return s;
}

void number(ui::Scene& s, const std::string& part, const std::string& value, int good) {
  s.part(part).label = "abilityNumberBg_" + std::to_string(good);
  s.part(part + "/abilityNumber").text = value;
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
      number(s, c + "/abilityCompare/abilityNumberCompare_mine", r.value, r.good);
      number(s, c + "/abilityCompare/abilityNumberCompare_other", r.other->value, r.other->good);
      s.part(c + "/abilityCompare/abilityNumberCompare_paramArrow/iconStatus").label = arrow(r.other->more);
    } else if (r.kind == Row::Kind::ability) {
      s.part(c).label = "switch_ability";
      number(s, c + "/abilityNumber", r.value, r.good);
    } else {
      s.part(c).label = "switch_abilityGauge";
      number(s, c + "/abilityGauge/valueAbility", r.value, r.good);
      ui::Part& gauge = s.part(c + "/abilityGauge/valueAbilityExp");
      gauge.visible = r.progress.has_value();
      if (r.progress) gauge.bar = ui::Part::Bar{*r.progress, 1};
    }
  }
  return s;
}

// A scale between two words as its script sets it (ConceptGauge.setValue): the pointer stands at the value, the nearer word is lit, the further out the
// stronger; both glow by turns.
void scale(ui::Scene& s, const std::string& at, const PlayerRole::Scale& p) {
  const auto boxes = s.boxes(0);
  const ui::Box& way = boxes.at(at + "/xywh");
  const float from = way.x0 - boxes.at(at).x0, x = from + (way.x1 - way.x0) * float(p.at);
  s.part(at).label = p.at < 0.5 ? "_concept_left" : p.at > 0.5 ? "_concept_right" : "_concept_center";
  s.part(at + "/concept_0").text = p.left;
  s.part(at + "/concept_1").text = p.right;
  const float strength = float(std::abs(p.at - 0.5) * 2);
  for (const char* pointer : {"/pinch", "/pinch_add"}) s.part(at + pointer).spot = {x, {}, {}, 0};
  for (const char* glow : {"/conceptPlate_add_0", "/conceptPlate_add_1", "/pinch_add"}) s.part(at + glow).alpha = strength;
  s.part(at + "/conceptPlate_add_0").visible = p.at < 0.5;
  s.part(at + "/conceptPlate_add_1").visible = p.at > 0.5;
}

// InfluenceSlider.setGauge: an end, a middle as long as the value, and an end.
void gauge(ui::Scene& s, const std::string& at, double value) {
  const auto boxes = s.boxes(0);
  const float left = corner_of(boxes, at, "block_0").x, right = corner_of(boxes, at, "block_2").x, along = float(std::min(value, 1.0)) * (right - left);
  s.part(at).visible = value > 0;
  s.part(at + "/block_1").spot = {{}, {}, along, 0};
  s.part(at + "/block_2").spot = {left + along, {}, {}, 0};
}

ui::Scene page(ui::Library& lib, const PlayerRole& p) {
  ui::Scene s = layout(lib, "playerListInfoRole");
  s.part(kPage).label = "afterJoining_on";
  for (const auto& [part, words] : {std::pair{"teamRole_item", kRoleText}, {"personality_item", kPersonality}, {"influence_item", kImpact}, {"caption/influence_caption", kGrowth}})
    s.part(kPage + "/" + part).text = text(lib, words);
  s.part(kPage + "/teamRole_value").text = p.role;
  for (size_t i = 0; i < p.personality.size(); ++i) scale(s, kPage + "/d_personality_" + std::to_string(i), p.personality[i]);
  gauge(s, kPage + "/influence_slider/slider_0", p.impact);
  gauge(s, kPage + "/influence_slider/slider_1", std::min(p.impact, p.impact_joined));
  return s;
}

ui::Scene page(ui::Library& lib, const PlayerPositions& p) {
  ui::Scene s = layout(lib, "playerListInfoAptitude");
  s.part(kPage + "/pageHeader_concept").text = text(lib, kMastery);
  for (size_t i = 0; i < p.positions.size(); ++i) {
    const std::string c = kPage + "/Aptitude_" + std::to_string(i);
    const auto& m = p.positions[i];
    s.part(c + "/positionAptitudeRank").text = m.rank;
    position_icon(s, c + "/position", int(i));
    s.part(c + "/positionAptitude_value").bar = ui::Part::Bar{m.part, 1, m.colour};
  }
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
