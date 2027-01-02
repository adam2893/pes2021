#include "scene/body_build.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace pes::scene {
namespace {

using anim::Point;

enum Measure : size_t { height = kSliders, weight, hem, kMeasures };
enum Kind { carries, drawn, grow };  // what carries also counts for what is drawn
struct Row {
  const char* bone;  // *: l and r
  size_t measure;
  Kind kind;
  Point least, most;  // size at -1 and at 1; 1 at 0, straight lines between
};
constexpr Row kRows[] = {
    {"sk_head", height, carries, {1.191f, 1.191f, 1.191f}, {0.99f, 0.99f, 0.99f}}, {"sk_neck", height, carries, {1.191f, 1.05f, 1.05f}, {0.99f, 0.99f, 0.99f}},
    {"sk_chest", height, carries, {1, 1.02f, 1.03f}, {1, 1, 1}}, {"sk_belly", height, carries, {1, 1.01f, 1.01f}, {1, 0.98f, 0.98f}},
    {"dsk_hip", height, carries, {1, 1.01f, 1.01f}, {1, 0.98f, 0.98f}}, {"sk_thigh_*", height, carries, {1, 1.01f, 1.01f}, {1, 0.98f, 0.98f}},
    {"sk_leg_*", height, carries, {1, 1.02f, 1.02f}, {1, 0.98f, 0.98f}}, {"sk_foot_*", height, carries, {1, 1.02f, 1.02f}, {1, 0.95f, 0.95f}},
    {"sk_shoulder_*", height, carries, {1, 1.01f, 1.01f}, {1, 0.98f, 0.98f}}, {"sk_upperarm_*", height, carries, {1, 1.03f, 1.03f}, {1, 0.98f, 0.98f}},
    {"sk_forearm_*", height, carries, {1, 1, 1}, {1, 0.98f, 0.98f}}, {"sk_hand_*", height, carries, {1, 1, 1}, {1, 0.98f, 0.98f}},
    {"sk_belly", weight, carries, {1, 0.9f, 0.9f}, {1, 1.1f, 1.1f}}, {"dsk_hip", weight, carries, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}},
    {"sk_thigh_*", weight, carries, {1, 0.85f, 0.85f}, {1, 1.05f, 1.05f}}, {"sk_leg_*", weight, carries, {1, 0.85f, 0.85f}, {1, 1.05f, 1.05f}},
    {"sk_foot_*", weight, carries, {1, 1, 1}, {1, 1.05f, 1.05f}}, {"sk_shoulder_*", weight, carries, {1, 0.9f, 0.9f}, {1, 1.1f, 1.1f}},
    {"sk_upperarm_*", weight, carries, {1, 0.9f, 0.9f}, {1, 1.1f, 1.1f}}, {"sk_forearm_*", weight, carries, {1, 0.9f, 0.9f}, {1, 1.1f, 1.1f}},
    {"sk_hand_*", weight, carries, {1, 1, 1}, {1, 1.1f, 1.1f}}, {"sk_neck", neck_length, carries, {0.8f, 1, 1}, {1.1f, 1, 1}},
    {"sk_neck", neck_thickness, carries, {1, 0.9f, 0.9f}, {1, 1.025f, 1.1f}}, {"dsk_collar_*", neck_thickness, carries, {1, 1, 1}, {1, 1.02f, 1}},
    {"sk_shoulder_*", shoulder, carries, {1, 1, 0.8f}, {1, 1, 1.55f}}, {"sk_shoulder_*", shoulder_width, carries, {0.9f, 1, 1}, {1.2f, 1, 1}},
    {"sk_neck", chest_size, carries, {1, 1, 1}, {1, 1.1f, 1}}, {"sk_chest", chest_size, carries, {1, 0.92f, 1}, {1, 1.1f, 1}},
    {"dsk_collar_*", chest_size, carries, {1, 1, 1}, {1, 1.15f, 1}}, {"sk_thigh_*", waist, carries, {1, 1, 1}, {1, 1, 1}},
    {"sk_upperarm_*", arm_length, carries, {0.95f, 1, 1}, {1.05f, 1, 1}}, {"sk_forearm_*", arm_length, carries, {0.95f, 1, 1}, {1.05f, 1, 1}},
    {"dsk_sleeve_*", arm_length, carries, {1, 1.05f, 1.05f}, {1, 1, 1}}, {"sk_upperarm_*", arm_thickness, carries, {1, 0.92f, 0.92f}, {1, 1.08f, 1.08f}},
    {"sk_forearm_*", arm_thickness, carries, {1, 0.92f, 0.92f}, {1, 1.08f, 1.08f}},
    {"dsk_sleeve_*", arm_thickness, carries, {1, 0.95f, 0.95f}, {1, 1.1f, 1.1f}}, {"dsk_hip", thigh_thickness, carries, {1, 1, 1}, {1, 1.1f, 1.095f}},
    {"sk_thigh_*", thigh_thickness, carries, {1, 0.9f, 0.95f}, {1, 1.1f, 1.075f}},
    {"dsk_hem_*", thigh_thickness, carries, {1, 0.94f, 0.97f}, {1, 1.1f, 1.075f}},
    {"dsk_pants_*", thigh_thickness, carries, {1, 0.94f, 0.97f}, {1, 1.1f, 1.075f}}, {"sk_leg_*", calf, carries, {1, 0.9f, 0.9f}, {1, 1.2f, 1.2f}},
    {"dsk_leg_*", calf, carries, {1, 0.9f, 0.9f}, {1, 1.2f, 1.2f}}, {"dsk_knee_*", calf, carries, {1, 1.1f, 1.1f}, {1, 0.8f, 0.8f}},
    {"sk_head", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_neck", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_chest", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_belly", leg_length, carries, {1.1465f, 1.01937f, 1.01937f}, {0.8665f, 0.982318f, 0.982318f}},
    {"dsk_hip", leg_length, carries, {0.9978f, 1.01937f, 1.01937f}, {1.0019f, 0.982318f, 0.982318f}},
    {"sk_thigh_*", leg_length, carries, {0.9978f, 1.01937f, 1.01937f}, {1.0019f, 0.982318f, 0.982318f}},
    {"sk_leg_*", leg_length, carries, {0.9978f, 1.01937f, 1.01937f}, {1.0019f, 0.982318f, 0.982318f}},
    {"sk_foot_*", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_shoulder_*", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_upperarm_*", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_forearm_*", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_hand_*", leg_length, carries, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"sk_head", head_length, carries, {0.9f, 1, 1}, {1.1f, 1, 1}}, {"sk_head", head_width, carries, {1, 1, 0.9f}, {1, 1, 1.1f}},
    {"sk_head", head_depth, carries, {1, 0.9f, 1}, {1, 1.1f, 1}}, {"dsk_pos_belly_*", height, drawn, {1.05f, 0.976f, 0.976f}, {0.95f, 1.048f, 1.048f}},
    {"dsk_sleeve_*", height, drawn, {1, 1.05f, 1.05f}, {1, 1.1f, 1.1f}}, {"dsk_trapezius_*", height, drawn, {1, 1.02f, 1.03f}, {1, 1, 1}},
    {"dsk_clavicle_*", height, drawn, {1, 1.02f, 1.03f}, {1, 1, 1}}, {"dsk_pectoralis_*", height, drawn, {1, 1.02f, 1.03f}, {1, 1, 1}},
    {"dsk_scapula_*", height, drawn, {1, 1.02f, 1.03f}, {1, 1, 1}}, {"dsk_collar_*", height, drawn, {1, 1.02f, 1.03f}, {1, 1, 1}},
    {"sk_neck", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.025f, 1.05f}}, {"sk_chest", weight, drawn, {1, 0.9f, 1}, {1, 1.05f, 1.05f}},
    {"dsk_clavicle_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}}, {"dsk_trapezius_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}},
    {"dsk_pectoralis_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}}, {"dsk_scapula_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}},
    {"dsk_collar_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.1f, 1.05f}}, {"dsk_sleeve_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.1f, 1.1f}},
    {"dsk_hem_*", weight, drawn, {1, 0.9f, 0.875f}, {1, 1.05f, 1.05f}}, {"dsk_thigh_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}},
    {"dsk_leg_*", weight, drawn, {1, 0.9f, 0.9f}, {1, 1.05f, 1.05f}}, {"dsk_pos_belly_*", weight, drawn, {1, 1.1f, 1.05f}, {1, 1.05f, 1.1f}},
    {"dsk_hip", waist, drawn, {1, 0.96f, 0.96f}, {1, 1.03f, 1.05f}}, {"sk_belly", waist, drawn, {1, 0.9f, 0.87f}, {1, 1.07f, 1.11f}},
    {"sk_thigh_*", waist, drawn, {1, 0.93f, 0.9f}, {1, 1, 1}}, {"dsk_hem_*", waist, drawn, {1, 0.93f, 0.9f}, {1, 1, 1}},
    {"dsk_pants_*", waist, drawn, {1, 0.93f, 0.9f}, {1, 1.05f, 1.07f}}, {"dsk_clavicle_*", shoulder, drawn, {1, 1, 0.8f}, {1, 1, 1.2f}},
    {"dsk_trapezius_*", shoulder, drawn, {1, 1, 1.2f}, {1, 1, 0.9f}}, {"dsk_deltoid_*", shoulder, drawn, {1, 1, 0.4f}, {1, 1, 1.2f}},
    {"sk_chest", shoulder_width, drawn, {1, 1, 0.975f}, {1, 1, 1.025f}}, {"dsk_clavicle_*", shoulder_width, drawn, {1, 1, 0.95f}, {1, 1, 1.1f}},
    {"dsk_hem_*", hem, grow, {1.05f, 1, 1}, {0.95f, 0.98f, 0.98f}},
    {"sk_chest", leg_length, grow, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
    {"dsk_sleeve_*", leg_length, grow, {1.01937f, 1.01937f, 1.01937f}, {0.982318f, 0.982318f, 0.982318f}},
};

// For every 8 cm from 132 cm: the lightest, the usual and the heaviest weight.
constexpr float kShortest = 132, kTallest = 219.999f, kStep = 8;
constexpr float kWeights[][3] = {{26, 38, 54}, {29, 43, 60}, {32, 48, 67}, {36, 53, 75}, {40, 59, 83}, {44, 65, 91}, {48, 71, 100}, {53, 77, 109}, {57, 84, 119}, {62, 91, 129}, {67, 98, 139}, {72, 106, 150}};

// Size of the whole man at the ends of the two measures it goes by.
constexpr float kSmallest = 0.723f, kLargest = 1.223f, kShortLegs = 0.981f, kLongLegs = 1.018f;

float size_at(float value, float least, float most) { return value >= 0 ? 1 + (most - 1) * value : 1 + (1 - least) * value; }

}  // namespace

float weight_for(float height, float kilograms) {
  const float h = (std::clamp(height, kShortest, kTallest) - kShortest) / kStep;
  const auto row = static_cast<size_t>(h);
  const auto at = [&](size_t k) { return kWeights[row][k] + (kWeights[row + 1][k] - kWeights[row][k]) * (h - float(row)); };
  const float least = at(0), usual = at(1), most = at(2), w = std::clamp(kilograms, least, most);
  return std::clamp(kilograms < usual ? (w - least) / (usual - least) - 1 : (w - usual) / (most - usual), -1.0f, 1.0f);
}

std::array<float, kSliders> sliders_of(std::span<const uint8_t, 8> row) {
  // Four bits each, 7 in the middle, 15 for "as usual". The seventh and the eighth have changed places.
  std::array<float, kSliders> out;
  for (size_t i = 0; i < kSliders; ++i) {
    const size_t at = i == arm_length ? 7 : i == arm_thickness ? 6 : i;
    const int v = row[at / 2] >> (at % 2 * 4) & 15;
    out[i] = v == 15 ? 0 : float(v - 7) / 7;
  }
  return out;
}

Figure figure_of(const Build& build, const skl::Skeleton& body) {
  const float h = build.height;
  std::array<float, kMeasures> value{};
  std::copy(build.sliders.begin(), build.sliders.end(), value.begin());
  value[height] = h >= 180 ? (h - 180) / 40 : (h - 180) / 48;
  value[weight] = build.weight;
  value[hem] = h >= 180 ? (std::min(h, 210.0f) - 180) / 30 : (std::max(h, 155.0f) - 180) / 25;

  Figure out;
  out.size = size_at(value[height], kSmallest, kLargest) * size_at(value[leg_length], kShortLegs, kLongLegs);
  for (auto* list : {&out.carries, &out.drawn, &out.grow}) list->assign(body.bones.size(), {1, 1, 1});
  for (const Row& row : kRows) for (const char side : {'l', 'r'}) {
    std::string name = row.bone;
    if (name.back() != '*' && side == 'r') continue;
    if (name.back() == '*') name.back() = side;
    const int bone = body.find(name);
    if (bone < 0) throw std::runtime_error("the players' skeleton has no " + name);
    const float v = value[row.measure];
    const auto take = [&](std::vector<Point>& list, float least, float most) {
      Point& p = list[size_t(bone)];
      const float whole = size_at(v, least, most);
      p = {p.x * size_at(v, least * row.least.x, most * row.most.x) / whole, p.y * size_at(v, least * row.least.y, most * row.most.y) / whole, p.z * size_at(v, least * row.least.z, most * row.most.z) / whole};
    };
    if (row.kind == grow) take(out.grow, 1, 1);
    else take(out.drawn, 1, 1);
    // For the places the original has the size of the whole man within its lists; Figure::size is taken out of them again.
    if (row.kind == carries && row.measure == height) take(out.carries, kSmallest, kLargest);
    else if (row.kind == carries && row.measure == leg_length) take(out.carries, kShortLegs, kLongLegs);
    else if (row.kind == carries) take(out.carries, 1, 1);
  }
  return out;
}

}  // namespace pes::scene
