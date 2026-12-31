#include "screens/player_parts.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace pes::screens {
namespace {

struct Point { float x, y; };

// Where a part of the layout begins, in the units of the part it stands in (which is not scaled).
Point corner_of(const std::map<std::string, ui::Box>& boxes, const std::string& parent, const std::string& part) {
  const ui::Box &outer = boxes.at(parent), &inner = boxes.at(parent + "/" + part);
  return {inner.x0 - outer.x0, inner.y0 - outer.y0};
}

// The graph as its script draws it (GraphPentagon): six circles from the middle towards the corners, a line from each to the next, and the area between them.
void graph(ui::Scene& s, const std::string& main, const std::string& which, const PlayerPictures::Graph& values, ui::Colour colour, bool filled) {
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

}  // namespace

void position_icon(ui::Scene& s, const std::string& part, std::optional<int> position) {
  static constexpr std::array<const char*, 13> kLabels{"GK", "CB", "LSB", "RSB", "DMF", "CMF", "LMF", "RMF", "OMF", "LWG", "RWG", "ST", "CF"};
  s.part(part).label = "position_" + std::string(position && size_t(*position) < kLabels.size() ? kLabels[size_t(*position)] : "none");
}

void player_foot(ui::Scene& s, const std::string& main, PlayerPictures::Foot foot) {
  s.part(main).label = foot == PlayerPictures::Foot::both ? "favorFoot_both" : foot == PlayerPictures::Foot::left ? "favorFoot_left" : "favorFoot_right";
}

void player_pitch(ui::Scene& s, const std::string& main, const std::array<int, 13>& positions) {
  s.part(main).label = positions[0] ? "GK_on" : "GK_off";
  static constexpr std::array<const char*, 13> kPanels{"GK", "CB", "LSB", "RSB", "DMF", "CMF", "LMF", "RMF", "OMF", "LWF", "RWF", "ST", "CF"};
  for (size_t i = 0; i < kPanels.size(); ++i) s.part(main + "/panel_" + kPanels[i] + "/plate").label = "playLevel_" + std::to_string(positions[i]);
}

void player_pictures(ui::Scene& s, const std::string& at, const PlayerPictures& f) {
  position_icon(s, at + "/iconPosition", f.position);
  player_foot(s, at + "/loaderSwf_favoriteFoot/main", f.foot);
  player_pitch(s, at + "/loaderSwf_playArea/main", f.pitch);
  player_graph(s, at + "/loaderSwf_graph/main", f.graph, f.other);
}

void player_graph(ui::Scene& s, const std::string& main, const PlayerPictures::Graph& values, const std::optional<PlayerPictures::Graph>& other) {
  s.part(main + "/pentagon_0").visible = s.part(main + "/pentagon_1").visible = true;
  if (other) graph(s, main, "pentagon_1", *other, {253, 66, 114, 255}, false);
  else s.part(main + "/pentagon_1").visible = false;
  graph(s, main, "pentagon_0", values, {0, 189, 201, 255}, true);
}

void inspire(ui::Scene& s, const std::string& words, const std::string& stars, const Inspire& i) {
  s.part(words).text = i.what;
  s.part(stars + "/main").label = "numStars_" + std::to_string(i.stars);
}

void ability_number(ui::Scene& s, const std::string& part, const std::string& value, int good) {
  s.part(part).label = "abilityNumberBg_" + std::to_string(good);
  s.part(part + "/abilityNumber").text = value;
}

// A scale between two words as its script sets it (ConceptGauge.setValue): the pointer stands at the value, the nearer word is lit, the further out the
// stronger; both glow by turns.
void personality(ui::Scene& s, const std::string& at, const Scale& p) {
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
void impact(ui::Scene& s, const std::string& at, double value) {
  const auto boxes = s.boxes(0);
  const float left = corner_of(boxes, at, "block_0").x, right = corner_of(boxes, at, "block_2").x, along = float(std::min(value, 1.0)) * (right - left);
  s.part(at).visible = value > 0;
  s.part(at + "/block_1").spot = {{}, {}, along, 0};
  s.part(at + "/block_2").spot = {left + along, {}, {}, 0};
}

void mastery(ui::Scene& s, const std::string& at, int position, const Mastery& m) {
  s.part(at + "/positionAptitudeRank").text = m.rank;
  position_icon(s, at + "/position", position);
  s.part(at + "/positionAptitude_value").bar = ui::Part::Bar{m.part, 1, m.colour};
}

}  // namespace pes::screens
