#include "scene/head_shape.h"

#include <algorithm>
#include <cmath>

namespace pes::scene {
namespace {

constexpr std::array<std::string_view, kHeadBones> kNames{
    "bone_00", "bone_01", "bone_02", "bone_03", "bone_04", "bone_05", "bone_06", "bone_07", "bone_08", "bone_09", "bone_10", "bone_11", "bone_12", "bone_13", "bone_14",
    "bone_15", "bone_16", "bone_17", "bone_18", "bone_19", "bone_20", "bone_21", "bone_22", "bone_23", "bone_24", "bone_25", "bone_26", "bone_27", "bone_28",
    "dsk_ear_b_l", "dsk_ear_b_r", "dsk_ear_t_l", "dsk_ear_t_r", "dsk_earlobe_l", "dsk_earlobe_r", "eyeball_l", "eyeball_r", "skf_eyelid_b_l", "skf_eyelid_b_r",
    "skf_eyelid_t_l", "skf_eyelid_t_r", "group_oral", "nose_l", "nose_r"};
constexpr std::array<int, kHeadBones> kValues{-1, 0,  -1, 1,  16, 26, 25, 17, 18, 19, 20, 21, 22, 23, 24, -1, 2,  4,  14, 13, 5, 6,
                                              7,  8,  9,  10, 11, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 3, 15};

constexpr float kMouthHeight = 1.5875593f, kMouthToBrow = 0.12552276f;  // of the head that all others are brought to
constexpr float kCheeks = 0.1375f;                                       // usual width between the cheekbones

const montage::Stand* find(std::span<const montage::Stand> stands, std::string_view name) {
  const auto at = std::find_if(stands.begin(), stands.end(), [&](const montage::Stand& s) { return s.name == name; });
  return at == stands.end() ? nullptr : &*at;
}

float held(float v) { return std::clamp(v, 0.8f, 1.2f); }

}  // namespace

std::string_view name_of(HeadBone bone) { return kNames[bone]; }
std::span<const int, kHeadBones> value_of_bones() { return kValues; }

HeadShape head_shape(const HeadValues& values, std::span<const montage::Stand> stands, std::span<const montage::Stand> deep, bool middle) {
  HeadShape out;
  auto& b = out.bones;
  for (size_t i = 0; i < kHeadBones; ++i) {
    if (const auto* s = find(stands, kNames[i])) {
      b[i] = {s->place, s->size};
      if (const auto* z = find(deep, kNames[i])) b[i].place[2] = z->place[2];
    }
    if (const int v = kValues[i]; v >= 0) b[i].place[0] = values.places[size_t(v)][0], b[i].place[1] = values.places[size_t(v)][1];
  }
  const auto x = [&](HeadBone i) -> float& { return b[i].place[0]; };
  const auto y = [&](HeadBone i) -> float& { return b[i].place[1]; };
  const auto z = [&](HeadBone i) -> float& { return b[i].place[2]; };
  const auto rest = [&](HeadBone i) { return find(stands, kNames[i]); };

  // Every head to the same height between the corners of the jaw and the brows.
  const float jaw = (y(kJawL) + y(kJawR)) * 0.5f, tall = values.longer * 0.0105f + kMouthToBrow, longer = tall / kMouthToBrow;
  const float grow = tall / (y(kBrowMiddle) - jaw), aside = x(kJawL) - x(kJawR) > 0 ? std::abs(grow) : -std::abs(grow), from = x(kBrowMiddle);
  for (size_t i = 0; i < kHeadBones; ++i) {
    if (i >= kEarBottomL && i < kNoseL) continue;
    if (kValues[i] >= 0) b[i].place[0] = aside * (b[i].place[0] - from), b[i].place[1] = grow * (b[i].place[1] - jaw) + kMouthHeight;
    else b[i].place[1] = longer * (b[i].place[1] - kMouthHeight) + kMouthHeight;
  }

  // The width between the cheekbones, within a tenth of the usual one.
  const float cheeks = std::abs(x(kCheekboneR) - x(kCheekboneL)), share = cheeks / kCheeks, kept = share > 1.1f ? 1.1f : share < 0.9f ? 0.9f : share;
  out.wide = kept * values.size, out.against = (kept == share ? 1.0f : kept / share) * values.size;

  if (!stands.empty()) {
    const auto *r = rest(kCheekboneR), *l = rest(kCheekboneL);
    const float usual = r && l ? std::abs(l->place[0] - r->place[0]) : cheeks, height = std::min(1.62f, (y(kCheekL) + y(kCheekR)) * 0.5f);
    const float half = usual * 0.5f * std::max(0.8f, std::abs(x(kCheekR) - x(kCheekL)) / cheeks);
    y(kCheekR) = y(kCheekL) = height, x(kCheekL) = half, x(kCheekR) = -half;
  }
  for (const auto& [right, left] : {std::pair{kBrowOutR, kBrowOutL}, {kBrowInR, kBrowInL}}) {
    const float off = (x(right) + x(left)) * 0.5f, height = (y(right) + y(left)) * 0.5f;
    x(left) -= off, x(right) -= off, y(left) = y(right) = height;
  }
  constexpr float kOut = 0.31554788f, kIn = 0.6844521f;  // the corner of the eye between lid and cheekbone
  for (const auto& [corner, lid, cheekbone] : {std::array{kEyeOutL, kLowerLidOutL, kCheekboneL}, {kEyeOutR, kLowerLidOutR, kCheekboneR}})
    y(corner) = y(lid) - 0.00186f, x(corner) = kOut * x(lid) + x(cheekbone) * kIn, z(corner) = z(lid) - 0.00658333f;
  x(kNoseMiddle) = (x(kBrowMiddle) + x(kNose)) * 0.5f, y(kNoseMiddle) = (y(kBrowMiddle) + y(kNose)) * 0.5f - 0.003f;
  b[kNose].size[0] = held(std::abs(x(kNoseL) - x(kNoseR)) / 0.033255f);

  // The eyeballs between the four points of the lids, then the lids on them.
  x(kEyeballL) = (x(kLowerLidOutL) + x(kLowerLidInL)) * 0.5f - 0.001f, x(kEyeballR) = (x(kLowerLidOutR) + x(kLowerLidInR)) * 0.5f + 0.001f;
  y(kEyeballL) = 0.25f * y(kUpperLidInL) + 0.25f * y(kUpperLidOutL) + 0.5f * y(kLowerLidMiddleL) + 0.002f;
  y(kEyeballR) = 0.25f * y(kUpperLidInR) + 0.25f * y(kUpperLidOutR) + 0.5f * y(kLowerLidMiddleR) + 0.002f;
  y(kJawR) = y(kJawL) = (y(kJawL) + y(kJawR)) * 0.5f;
  y(kLipR) = y(kLipL) = y(kLipL) + y(kLipR) - y(kLip);
  b[kLip].size[0] = b[kLip].size[1] = held(std::abs(x(kLipL) - x(kLipR)) / 0.042642f);

  // A lid lies on a ball of 14 mm around the eye; `more` is how far in front of it.
  const float bigger = (values.eyeball - 1) * 1.2f * 0.01f;
  const auto on_ball = [&](HeadBone lid, HeadBone eye, float right, float up, float more) {
    const float dx = x(lid) + right - x(eye), dy = y(lid) + up - y(eye), away = float(double(dx) * dx + double(dy) * dy);
    constexpr double kBall = 0.00019600001209974308;  // 14 mm squared, as the program has it
    z(lid) = z(eye) + (float(std::sqrt(std::abs(double(away) - kBall))) + more);
  };
  on_ball(kLowerLidInL, kEyeballL, 0.005f, 0, -0.002f);
  on_ball(kLowerLidOutL, kEyeballL, -0.0028f, 0.00192f, bigger - 0.003f);
  on_ball(kLowerLidMiddleL, kEyeballL, 0, 0.002f, 0);
  on_ball(kUpperLidInL, kEyeballL, 0, 0, 0.0005f);
  on_ball(kUpperLidOutL, kEyeballL, -0.0005f, 0, 0);
  on_ball(kLowerLidInR, kEyeballR, -0.005f, 0, -0.002f);
  on_ball(kLowerLidOutR, kEyeballR, 0.0028f, 0.00192f, bigger - 0.003f);
  on_ball(kLowerLidMiddleR, kEyeballR, 0, 0.002f, 0);
  on_ball(kUpperLidInR, kEyeballR, 0, 0, 0.0005f);
  on_ball(kUpperLidOutR, kEyeballR, 0.0005f, 0, 0);

  if (middle) {
    x(kNoseMiddle) = x(kNose) = x(kLip) = 0;
    const float off = (x(kLowerLidInL) + x(kLowerLidInR)) * 0.5f;
    for (const HeadBone i : {kEyeballL, kEyeballR, kLowerLidOutL, kLowerLidOutR, kLowerLidInL, kLowerLidInR, kLowerLidMiddleL, kLowerLidMiddleR, kUpperLidInL, kUpperLidInR,
                             kUpperLidOutL, kUpperLidOutR})
      x(i) -= off;
    x(kEyeOutL) = x(kLowerLidOutL) * kOut + kIn * x(kCheekboneL), x(kEyeOutR) = x(kLowerLidOutR) * kOut + kIn * x(kCheekboneR);
    if (const auto* lip = rest(kLip)) for (size_t k = 0; k < 3; ++k) b[kMouthInside].place[k] += b[kLip].place[k] - lip->place[k];
  }

  // Cheekbones stand where they do in the file, and the two sizes of the setting.
  if (const auto* l = rest(kCheekboneL)) x(kCheekboneL) = l->place[0] + values.eyes_apart, y(kCheekboneL) = l->place[1] + values.eyes_up;
  if (const auto* r = rest(kCheekboneR)) x(kCheekboneR) = r->place[0] - values.eyes_apart, y(kCheekboneR) = r->place[1] + values.eyes_up;
  if (const auto* l = rest(kLipL)) x(kLipL) = l->place[0];
  if (const auto* r = rest(kLipR)) x(kLipR) = r->place[0];
  b[kEyeballL].size = b[kEyeballR].size = {values.eyeball, values.eyeball, values.eyeball};
  if (!middle) {
    b[kNoseMiddle].size[0] = values.nose_bridge;
    if (values.lips != 0) b[kLip].size[1] = values.lips;
  }
  return out;
}

}  // namespace pes::scene
