#include "screens/player_parts.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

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

// The script class Graph: setGraph with smoothPoints. Three curves lie over each other, each of twelve lines and a dot at its end. A point is a half year
// further and its rating high; a curve that has a point on both sides is drawn nearer to their middle by three tenths. The curve so far ends within the
// present half year, with one line from the beginning of the one before; the others begin there, their next point moved to the middle of its neighbours.
void development(ui::Scene& s, const std::string& graph, const std::string& words, const Development& d) {
  static constexpr std::array<uint32_t, 3> kWords{1901234, 1901233, 0};
  static constexpr std::array<int, 6> kRatings{95, 90, 80, 75, 70, 60};
  constexpr size_t kLines = 12;
  constexpr float kNone = -1, kLeast = 0.5f, kSmooth = 0.3f;
  const auto boxes = s.boxes(0);
  for (size_t i = 0; i < kRatings.size(); ++i) s.part(graph + "/graphBase/numOvarall_" + std::to_string(i)).text = std::to_string(kRatings[i]);
  for (size_t i = 0; i < d.ages.size(); ++i) s.part(graph + "/graphBase/numYear_" + std::to_string(i)).text = std::to_string(d.ages[i]);
  const std::array<const std::vector<float>*, 3> curves{&d.actual, &d.expected, &d.training};
  static constexpr std::array<const char*, 3> kLabels{nullptr, "expectedGraph_", "trainingGraph_"};
  for (size_t k = 0; k < curves.size(); ++k) {
    const std::string caption = words + std::to_string(k), at = graph + "/graph_" + std::to_string(k);
    s.part(caption + "/caption_" + std::to_string(k)).text = kWords[k] ? std::string(s.library().text(kWords[k]).value_or("")) : d.training_words;
    if (kLabels[k]) s.part(caption).label = kLabels[k] + std::string(curves[k]->empty() ? "off" : "on");
    for (size_t i = 0; i < kLines; ++i) s.part(at + "/graphLine_" + std::to_string(i)).visible = s.part(at + "/graphPoint_" + std::to_string(i)).visible = false;
    ui::Part& end = s.part(at + "/graphPoint_current");
    end.visible = !curves[k]->empty();
    if (!end.visible) continue;

    std::array<float, kLines + 4> given, v;   // some room for looking ahead
    given.fill(kNone);
    std::copy_n(curves[k]->begin(), std::min(curves[k]->size(), kLines + 1), given.begin());
    v = given;
    for (size_t i = 1; i < kLines && given[i] != kNone && given[i + 1] != kNone; ++i)
      if (given[i - 1] > 0 && given[i + 1] > 0) v[i] = (given[i - 1] + given[i + 1]) / 2 * kSmooth + given[i] * (1 - kSmooth);
    const ui::Box& unit = boxes.at(at + "/xywh");
    std::array<Point, kLines + 4> p{};
    size_t n = 0;
    for (; n <= kLines && v[n] != kNone; ++n) {
      if (v[n] > 0) v[n] = std::clamp(v[n], kLeast, 1.0f);
      p[n] = {(unit.x1 - unit.x0) * float(n), (unit.y1 - unit.y0) * (1 - v[n])};
    }
    const bool so_far = k == 0;
    if (so_far && n > 1) p[n - 1].x = p[n - 1].x * d.within + p[n - 2].x * (1 - d.within);
    bool first = true;
    size_t i = 0;
    for (; i < kLines && v[i + 1] != kNone; ++i) {
      if (v[i] == 0) continue;
      if (so_far && i > 1 && v[i + 2] == kNone) continue;
      if (!so_far && std::exchange(first, false) && i > 0) {
        p[i].x = p[i].x * (1 - d.within) + p[i + 1].x * d.within;
        p[i + 1] = {(p[i].x + p[i + 2].x) / 2, (p[i].y + p[i + 2].y) / 2};
      }
      const Point a = p[i], b = p[i + (so_far && i > 1 && v[i + 3] == kNone ? 2 : 1)];
      if (b.x == a.x) continue;
      ui::Part& line = s.part(at + "/graphLine_" + std::to_string(i));
      line.visible = true;
      line.spot = {a.x, a.y, std::hypot(b.x - a.x, b.y - a.y), std::atan2(b.y - a.y, b.x - a.x)};
    }
    end.spot = {p[i].x, p[i].y, {}, 0};
    end.label = p[i].y < corner_of(boxes, at, "graphPoint_current").y ? "_textPosition_down" : "_textPosition_up";
  }
  s.part(graph + "/graph_0/graphPoint_current/currentAllOver").text = std::to_string(d.now);
}

void mastery(ui::Scene& s, const std::string& at, int position, const Mastery& m) {
  s.part(at + "/positionAptitudeRank").text = m.rank;
  position_icon(s, at + "/position", position);
  s.part(at + "/positionAptitude_value").bar = ui::Part::Bar{m.part, 1, m.colour};
}

}  // namespace pes::screens
