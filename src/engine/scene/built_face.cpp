#include "scene/built_face.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

namespace pes::scene {
namespace {

using montage::Vec3;

// One of the 76 values: the bone and axis it moves, where the player's choice of 0 to 14 stands in the table of appearances, and what the choices 0, 7 and
// 14 mean (centimetres; a size as it is). `side` is -1 where the other half of the face gives the value. Word 0: no choice gives it.
struct Value {
  const char* bone;
  int axis;
  bool size;
  int word, shift, side;
  float low, middle, high;
};
constexpr Value kValues[kFaceValues] = {
    {"bone_01", 1, false, 0, 0, 1, 170.822998f, 171.457001f, 172.253006f}, {"bone_01", 2, false, 0, 0, 1, 16.5830002f, 17.1070004f, 17.6860008f},
    {"bone_19", 0, false, 3, 20, 1, 1.69000006f, 2.21099997f, 2.5999999f}, {"bone_19", 1, false, 3, 24, 1, 170.863998f, 171.498001f, 172.294006f},
    {"bone_19", 2, false, 3, 28, 1, 16.5979996f, 16.7670002f, 17.3129997f}, {"bone_18", 0, false, 4, 0, 1, 3.67700005f, 4.12900019f, 4.53399992f},
    {"bone_18", 1, false, 4, 4, 1, 170.860992f, 171.490997f, 172.296997f}, {"bone_18", 2, false, 3, 28, 1, 15.9090004f, 15.9090004f, 16.368f},
    {"bone_06", 0, false, 3, 20, -1, 1.69000006f, 2.21099997f, 2.5999999f}, {"bone_06", 1, false, 3, 24, 1, 170.863998f, 171.498001f, 172.294006f},
    {"bone_06", 2, false, 3, 28, 1, 16.5979996f, 16.7670002f, 17.3129997f}, {"bone_05", 0, false, 4, 0, -1, 3.67700005f, 4.12900019f, 4.53399992f},
    {"bone_05", 1, false, 4, 4, 1, 170.860992f, 171.490997f, 172.296997f}, {"bone_05", 2, false, 3, 28, 1, 15.9090004f, 15.9090004f, 16.368f},
    {"eyeball_l", 0, false, 5, 28, 1, 2.54500008f, 2.79999995f, 3.08500004f}, {"eyeball_l", 1, false, 6, 0, 1, 169.378006f, 169.679001f, 169.800003f},
    {"eyeball_l", 2, false, 4, 16, 1, 13.9689999f, 14.1280003f, 14.2869997f}, {"eyeball_r", 0, false, 5, 28, -1, 2.54500008f, 2.79999995f, 3.08500004f},
    {"eyeball_r", 1, false, 6, 0, 1, 169.378006f, 169.679001f, 169.800003f}, {"eyeball_r", 2, false, 4, 16, 1, 13.9689999f, 14.1280003f, 14.2869997f},
    {"eyeball_l", 0, true, 4, 12, 1, 0.850000024f, 1, 1.14999998f}, {"bone_27", 0, false, 4, 20, 1, 1.44500005f, 1.60300004f, 1.85000002f},
    {"bone_27", 1, false, 4, 24, 1, 169.082993f, 169.358002f, 169.563004f}, {"bone_26", 0, false, 4, 28, 1, 3.98099995f, 4.23500013f, 4.45800018f},
    {"bone_26", 1, false, 5, 0, 1, 169.070007f, 169.488007f, 169.666f}, {"bone_23", 0, false, 5, 4, 1, 2.24000001f, 2.44400001f, 2.64100003f},
    {"bone_23", 1, false, 5, 8, 1, 169.699997f, 169.938995f, 170.070007f}, {"bone_25", 0, false, 5, 12, 1, 3.52200007f, 3.74000001f, 3.94799995f},
    {"bone_25", 1, false, 5, 16, 1, 169.550003f, 169.925003f, 170.070007f}, {"bone_24", 0, false, 0, 0, 1, 0, 0, 0},
    {"bone_24", 1, false, 5, 24, 1, 169, 169.095001f, 169.279007f}, {"bone_14", 0, false, 4, 20, -1, 1.44500005f, 1.60300004f, 1.85000002f},
    {"bone_14", 1, false, 4, 24, 1, 169.082993f, 169.358002f, 169.563004f}, {"bone_13", 0, false, 4, 28, -1, 3.98099995f, 4.23500013f, 4.45800018f},
    {"bone_13", 1, false, 5, 0, 1, 169.070007f, 169.488007f, 169.666f}, {"bone_10", 0, false, 5, 4, -1, 2.24000001f, 2.44400001f, 2.64100003f},
    {"bone_10", 1, false, 5, 8, 1, 169.699997f, 169.938995f, 170.070007f}, {"bone_12", 0, false, 5, 12, -1, 3.52200007f, 3.74000001f, 3.94799995f},
    {"bone_12", 1, false, 5, 16, 1, 169.550003f, 169.925003f, 170.070007f}, {"bone_11", 0, false, 0, 0, 1, 0, 0, 0},
    {"bone_11", 1, false, 5, 24, 1, 169, 169.095001f, 169.279007f}, {"bone_16", 1, false, 7, 0, 1, 162.281998f, 162.972f, 163.328003f},
    {"bone_16", 2, false, 7, 4, 1, 16.3279991f, 17.1849995f, 18.0550003f}, {"bone_16", 0, true, 7, 20, 1, 0.939999998f, 1, 1.08500004f},
    {"bone_16", 1, true, 7, 8, 1, 0.600000024f, 1, 1.39999998f}, {"bone_17", 0, false, 0, 0, 1, 0, 0, 0},
    {"bone_17", 1, false, 7, 16, 1, 161.938004f, 162.934006f, 163.623993f}, {"bone_17", 2, false, 7, 4, 1, 14.6969995f, 15.6709995f, 16.1149998f},
    {"bone_04", 0, false, 0, 0, 1, 0, 0, 0}, {"bone_04", 1, false, 7, 16, 1, 161.938004f, 162.934006f, 163.623993f},
    {"bone_04", 2, false, 7, 4, 1, 14.6969995f, 15.6709995f, 16.1149998f}, {"bone_03", 1, false, 6, 4, 1, 166.108994f, 166.578003f, 167.270996f},
    {"bone_03", 2, false, 6, 8, 1, 18.4090004f, 18.9680004f, 19.6669998f}, {"bone_03", 0, true, 6, 12, 1, 0.800000012f, 1, 1.39999998f},
    {"bone_00", 1, false, 0, 0, 1, 0, 0, 0}, {"bone_00", 2, false, 6, 20, 1, 17.0160007f, 17.6350002f, 18.3780003f},
    {"bone_00", 0, true, 6, 24, 1, 0.800000012f, 1, 1.39999998f}, {"bone_22", 0, false, 7, 28, 1, 1.47399998f, 1.91100001f, 2.37599993f},
    {"bone_22", 1, false, 8, 0, 1, 157.270996f, 158.755997f, 159.998993f}, {"bone_22", 2, false, 8, 4, 1, 14.9289999f, 15.4020004f, 16.6000004f},
    {"bone_09", 0, false, 7, 28, -1, 1.47399998f, 1.91100001f, 2.37599993f}, {"bone_09", 1, false, 8, 0, 1, 157.270996f, 158.755997f, 159.998993f},
    {"bone_09", 2, false, 8, 4, 1, 14.9289999f, 15.4020004f, 16.6000004f}, {"bone_20", 0, false, 3, 0, 1, 5.66499996f, 5.94500017f, 6.58500004f},
    {"bone_20", 1, false, 3, 4, 1, 166.011993f, 166.873001f, 167.246002f}, {"bone_20", 2, false, 3, 0, 1, 12.5530005f, 12.934f, 13.4130001f},
    {"bone_07", 0, false, 3, 0, -1, 5.66499996f, 5.94500017f, 6.58500004f}, {"bone_07", 1, false, 3, 4, 1, 166.011993f, 166.873001f, 167.246002f},
    {"bone_07", 2, false, 3, 0, 1, 12.5530005f, 12.934f, 13.4130001f}, {"bone_21", 0, false, 2, 20, 1, 4.50199986f, 5.10200024f, 6.2329998f},
    {"bone_21", 1, false, 2, 24, 1, 159.960007f, 161.298996f, 164.5f}, {"bone_21", 2, false, 2, 20, 1, 9.86900043f, 10.6300001f, 11.1479998f},
    {"bone_08", 0, false, 2, 20, -1, 4.50199986f, 5.10200024f, 6.2329998f}, {"bone_08", 1, false, 2, 24, 1, 159.960007f, 161.298996f, 164.5f},
    {"bone_08", 2, false, 2, 20, 1, 9.86900043f, 10.6300001f, 11.1479998f}, {"bone_01", 2, true, 0, 0, 1, 0, 0, 0}};
constexpr Vec3 kEye{2.8f, 169.679f, 13.969f};  // the left eye of the common face, in centimetres

constexpr float kMiddleHeight = 1.5875593f;  // around which the face grows, in metres

constexpr Vec3 kMouth{0, 1.64006f, 0.05433f}, kMouthOverLips{0, 1.033349f * 0.01f, -12.5f * 0.01f};
// The bones of the lips in the order of kBuiltLips: on which part of the skull, its height among the values (its depth comes next), from there, where the bone is on the common face.
struct Lip {
  const char* on;
  int height;
  Vec3 from, usual;
};
constexpr std::array<Lip, kBuiltLips.size()> kLips{{
    {"bone_16", 41, {0, 0.00567f, 0.00533f}, {0, 1.63539f, 0.17718f}},
    {"bone_16", 41, {0, -0.00769f, 0.00096f}, {0, 1.62203f, 0.17281f}},
    {"bone_16", 41, {0, 0.00489f, 0.00533f}, {0, 1.63461f, 0.17718f}},
    {"bone_17", 46, {-0.01795f, 0.00488f, 0.01527f}, {0.01555f, 1.63422f, 0.17198f}},
    {"bone_17", 46, {-0.01505f, -0.00495f, 0.00743f}, {0.01845f, 1.62439f, 0.16414f}},
    {"bone_17", 46, {-0.00991f, 0.00035f, 0.00476f}, {0.02359f, 1.62969f, 0.16147f}},
    {"bone_04", 49, {0.01795f, 0.00488f, 0.01527f}, {-0.01555f, 1.63422f, 0.17198f}},
    {"bone_04", 49, {0.01505f, -0.00495f, 0.00743f}, {-0.01845f, 1.62439f, 0.16414f}},
    {"bone_04", 49, {0.00991f, 0.00035f, 0.00476f}, {-0.02359f, 1.62969f, 0.16147f}},
}};
constexpr int kLeftEye = 14, kRightEye = 17, kRightLids = 31, kEyeSize = 20, kLipHeight = 41, kMouthCorner = 46, kLipWidth = 43;
bool of_eyelid(int value) { return value >= 21 && value <= 40; }

float between(float low, float high, int step) { return low < high ? (high - low) * float(step) / 7.0f + low : 0.0f; }
// A choice of 15 gives nothing in the original, which is zero, not the middle.
float chosen(float low, float middle, float high, int choice) {
  return choice < 7 ? between(low, middle, choice) : choice <= 14 ? between(middle, high, choice - 7) : 0.0f;
}

// No place lies outside what the choices 0 and 14 mean (0x1419DA920). It matters: the outer brows have no depth below the middle, so a choice below 7 comes
// out as zero above and becomes the middle here.
void keep_within_limits(FaceValues& f) {
  for (int i = 0; i < int(kFaceValues); ++i) {
    const Value& v = kValues[i];
    if (v.size || !f.set[size_t(i)]) continue;
    float low = v.side > 0 ? v.low : -v.high, high = v.side > 0 ? v.high : -v.low;
    const auto goes_with = [&](float from, int other) {
      const float to = f.value[size_t(other)] * 100.0f;
      low = low - from + to, high = high - from + to;
    };
    if (of_eyelid(i)) {
      const bool right = i >= kRightLids;
      goes_with(right && v.axis == 0 ? -kEye[0] : kEye[size_t(v.axis)], (right ? kRightEye : kLeftEye) + v.axis);
    } else if (i == kMouthCorner || i == kMouthCorner + 3) {
      goes_with(kValues[kLipHeight].middle, kLipHeight);
    }
    float& x = f.value[size_t(i)];
    x = std::min(std::max(x, low * 0.01f), high * 0.01f);
  }
}

// Rows are the bone's axes and its place, as the original multiplies them.
using Row = std::array<float, 4>;
using Frame = std::array<Row, 4>;
constexpr Frame kUnit{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
Frame frame_of(const montage::Matrix& m) {
  Frame out{};
  for (size_t r = 0; r < 4; ++r) out[r] = {m[0][r], m[1][r], m[2][r], r == 3 ? 1.0f : 0.0f};
  return out;
}
Row times(const Row& v, const Frame& m) {
  Row out;
  for (size_t k = 0; k < 4; ++k) out[k] = (v[3] * m[3][k] + v[2] * m[2][k]) + (v[1] * m[1][k] + v[0] * m[0][k]);
  return out;
}

Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 unit(const Vec3& v) {
  const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  return l > 0 ? Vec3{v[0] / l, v[1] / l, v[2] / l} : Vec3{};
}

// The bones of the skull in the order of its file.
class Bones {
 public:
  explicit Bones(const FaceKit& kit) : skull_(kit.skull), now_(kit.skull.bones.size()) {
    for (size_t i = 0; i < now_.size(); ++i) {
      const auto at = std::ranges::find(kit.stands, skull_.bones[i].name, &montage::Stand::name);
      if (at != kit.stands.end()) now_[i] = frame_of(at->to_model);
    }
  }
  Frame* find(std::string_view name) {  // null for a bone that the skull does not have or that stands nowhere
    for (size_t i = 0; i < now_.size(); ++i) if (skull_.bones[i].name == name) return now_[i] ? &*now_[i] : nullptr;
    return nullptr;
  }
  Frame get(std::string_view name) {
    const Frame* f = find(name);
    return f ? *f : kUnit;
  }
  const std::optional<Frame>& operator[](size_t i) const { return now_[i]; }
  size_t size() const { return now_.size(); }
  std::string_view name(size_t i) const { return skull_.bones[i].name; }
  Frame& at(size_t i) { return *now_[i]; }

 private:
  const montage::Skull& skull_;
  std::vector<std::optional<Frame>> now_;
};

// The lids lie on the eyeball, and the outer corner of the eye follows the lower lid.
void seat_lids(Bones& bones, const Vec3& left, const Vec3& right, float eye_size) {
  struct Lid {
    const char* bone;
    float right, up, back;
  };
  struct Eye {
    std::array<Lid, 5> lids;  // the second is the outer part of the lower lid
    const char *corner, *temple;
  };
  static constexpr Eye kEyes[2] = {
      {{{{"bone_27", 0.005f, 0, 0.002f}, {"bone_26", -0.0028f, 0.00192f, 0.003f}, {"bone_24", 0, 0.002f, 0}, {"bone_23", 0, 0, -0.0005f}, {"bone_25", -0.0005f, 0, 0}}}, "bone_28", "bone_20"},
      {{{{"bone_14", -0.005f, 0, 0.002f}, {"bone_13", 0.0028f, 0.00192f, 0.003f}, {"bone_11", 0, 0.002f, 0}, {"bone_10", 0, 0, -0.0005f}, {"bone_12", 0.0005f, 0, 0}}}, "bone_15", "bone_07"}};
  constexpr float kBall = 0.014f * 0.014f;  // the eyeball's radius squared
  const float bigger = (eye_size - 1.0f) * 1.2f * 0.01f;
  for (size_t e = 0; e < 2; ++e) {
    const Vec3& eye = e ? right : left;
    for (size_t i = 0; i < 5; ++i) {
      const Lid& lid = kEyes[e].lids[i];
      Frame* f = bones.find(lid.bone);
      if (!f) continue;
      const float dx = lid.right + (*f)[3][0] - eye[0], dy = lid.up + (*f)[3][1] - eye[1];
      float out = std::sqrt(std::abs(dy * dy + dx * dx - kBall)) - lid.back;
      if (i == 1) out += bigger;
      const float forward = eye[2] + out - (*f)[3][2];
      for (size_t k = 0; k < 3; ++k) (*f)[3][k] += forward * (*f)[2][k];
    }
    const Row lid = bones.get(kEyes[e].lids[1].bone)[3];
    if (Frame* corner = bones.find(kEyes[e].corner)) {
      *corner = kUnit;
      (*corner)[3] = {lid[0] * 0.31554788f + bones.get(kEyes[e].temple)[3][0] * 0.6844521f, lid[1] - 0.00186f, lid[2] - 0.00658333f, 1};
    }
  }
}

// Lays the chosen surfaces over the points: first the shape of the skin, then the seven parts together. A list may name a point twice, where the pictures
// have a seam; the first counts.
void mix(std::vector<FacePoint>& points, const FaceKit& kit, std::span<const montage::Surface* const, 8> surfaces) {
  static constexpr const char* kLists[8] = {"_ALL_", "bone_eyes_u", "bone_eyes_b", "bone_nose", "bone_cheek", "bone_mouth_u", "bone_mouth_b", "bone_underchin"};
  struct Sum {
    float share = 0;
    std::array<Vec3, 3> of{};  // place, normal, tangent
  };
  std::array<std::vector<Sum>, 2> sums{std::vector<Sum>(points.size()), std::vector<Sum>(points.size())};
  for (size_t l = 0; l < 8; ++l) {
    const auto* list = montage::find(kit.lists, kLists[l]);
    if (!list || !surfaces[l]) continue;
    const montage::Surface& s = *surfaces[l];
    std::vector<bool> seen(points.size());
    for (const auto& row : list->rows) {
      if (row.point >= points.size() || row.from >= s.places.size() || seen[row.point]) continue;
      seen[row.point] = true;
      Sum& sum = sums[l != 0][row.point];
      sum.share += row.share;
      const std::array<const std::vector<Vec3>*, 3> from{&s.places, &s.normals, &s.along};
      for (size_t f = 0; f < 3; ++f) if (row.from < from[f]->size()) for (size_t k = 0; k < 3; ++k) sum.of[f][k] += row.share * (*from[f])[row.from][k];
    }
  }
  for (size_t i = 0; i < points.size(); ++i) {
    FacePoint& p = points[i];
    for (const auto& layer : sums) {
      const Sum& sum = layer[i];
      if (sum.share == 0) continue;
      for (size_t k = 0; k < 3; ++k) {
        p.at[k] = (1.0f - sum.share) * p.at[k] + sum.of[0][k];
        p.normal[k] = (1.0f - sum.share) * p.normal[k] + sum.of[1][k];
        p.tangent[k] = (1.0f - sum.share) * p.tangent[k] + sum.of[2][k];
      }
      if (&layer == &sums[1]) {
        p.normal = unit(p.normal);
        const Vec3 t = unit({p.tangent[0], p.tangent[1], p.tangent[2]});
        p.tangent = {t[0], t[1], t[2], 1};
      }
    }
  }
}

void move(std::vector<FacePoint>& points, const montage::Skull& skull, const Bones& bones) {
  // Bone 29 is the lips' middle without its size; a bone that stands nowhere leaves its points where they are.
  const auto upper_lip = std::ranges::find(skull.bones, "bone_16", &montage::Skull::Bone::name) - skull.bones.begin();
  std::vector<Frame> all;
  for (size_t b = 0; b < skull.bones.size(); ++b) {
    const bool lip = b == 29 && size_t(upper_lip) < bones.size();
    const auto& now = bones[lip ? size_t(upper_lip) : b];
    if (!now) { all.push_back(kUnit); continue; }
    Frame f = *now;
    if (lip) for (size_t r = 0; r < 3; ++r) f[r] = {kUnit[r][0], kUnit[r][1], kUnit[r][2], f[r][3]};
    const Frame rest = frame_of(skull.bones[b].to_bone);
    Frame whole;
    for (size_t r = 0; r < 4; ++r) whole[r] = times(rest[r], f);
    all.push_back(whole);
  }
  for (size_t i = 0; i < points.size(); ++i) {
    const auto& hold = skull.points[i];
    if (hold.shares[0] == 0) continue;
    const Row at{points[i].at[0], points[i].at[1], points[i].at[2], 1};
    Vec3 to{};
    for (size_t k = 0; k < 4; ++k) {
      if (hold.shares[k] <= 0) continue;
      const Row by = times(at, all[hold.bones[k]]);
      for (size_t a = 0; a < 3; ++a) to[a] += by[a] * hold.shares[k];
    }
    points[i].at = to;
  }
}

// The direction of the picture is the common model's again, laid flat against the new normal: what the parts gave stays only where the normal stays too.
void new_normals(std::vector<FacePoint>& points, std::span<const FacePoint> common, const montage::Skull& skull, const Vec3& left, const Vec3& right) {
  std::vector<Vec3> sums(points.size());
  std::vector<bool> touched(points.size());
  for (const auto& t : skull.triangles) {
    const Vec3 a = points[t[0]].at, n = unit(cross(minus(points[t[2]].at, a), minus(points[t[1]].at, a)));
    for (const uint32_t corner : t) {
      uint32_t p = corner;
      for (size_t turns = 0; turns < points.size(); ++turns) {  // and every point at the same place
        for (size_t k = 0; k < 3; ++k) sums[p][k] += n[k];
        touched[p] = true;
        p = skull.points[p].same;
        if (p == corner) break;
      }
    }
  }
  for (size_t i = 0; i < points.size(); ++i) {
    FacePoint& p = points[i];
    if (skull.points[i].kind & 4) {
      p.normal = unit(minus(p.at, p.at[0] > 0 ? left : right));
    } else if (!(skull.points[i].kind & 2) && touched[i]) {
      p.normal = unit(sums[i]);
      const auto& was = common[i].tangent;
      const Vec3 flat = unit(cross(cross(p.normal, {was[0], was[1], was[2]}), p.normal));
      p.tangent = {flat[0], flat[1], flat[2], was[3]};
    }
  }
}

// Puts every bone where the values want it. Returns where the face's middle lies, right-left.
float set_bones(Bones& bones, const FaceValues& values, const Vec3& left, const Vec3& right) {
  for (size_t i = 0; i < kFaceValues; ++i) {
    if (!values.set[i] || i == kEyeSize) continue;
    Frame* bone = bones.find(kValues[i].bone);
    if (!bone) continue;
    const auto axis = size_t(kValues[i].axis);
    (*bone)[kValues[i].size ? axis : 3][axis] = values.value[i];
    if (i == kLipWidth) (*bone)[2][2] = values.value[i];  // the lips get as deep as they get wide
  }
  seat_lids(bones, left, right, values.value[kEyeSize]);
  // The whole face larger or smaller around the middle between two bones of the jaw, and higher or lower.
  const float middle = (bones.get("bone_22")[3][0] + bones.get("bone_09")[3][0]) * 0.5f;
  for (size_t i = 0; i < bones.size(); ++i) {
    const std::string_view name = bones.name(i);
    if (!bones[i] || name == "bone_02" || name == "bone_29") continue;
    Row& at = bones.at(i)[3];
    if (name != "bone_09" && name != "bone_22") at[0] = (at[0] - middle) * values.scale, at[1] = (at[1] - kMiddleHeight) * values.scale + kMiddleHeight;
    at[1] += values.lift;
  }
  return middle;
}

}  // namespace

std::array<std::string, 8> face_files(AppearanceRow row) {
  const auto bits = [&](size_t word, int shift, uint32_t mask) { return row[word] >> shift & mask; };
  // A part's number, or XX for the one that changes nothing. Numbers that no file has give nothing at all in the original, which is the same.
  const auto part = [](const char* name, uint32_t number, uint32_t first, uint32_t files) {
    char out[40];
    if (number < first || number >= first + files) std::snprintf(out, sizeof out, "parts/FaceParts%sXX.bin", name);
    else std::snprintf(out, sizeof out, "parts/FaceParts%s%02u.bin", name, number);
    return std::string(out);
  };
  const uint32_t colour = bits(8, 8, 7), shape = bits(8, 11, 31), cheek = bits(8, 24, 7);
  char skin[40];
  std::snprintf(skin, sizeof skin, "skin/Skin_%u_%02u.bin", colour == 0 || colour > 6 ? 1 : colour, shape > 5 ? 0 : shape);
  return {skin,
          part("EyelidU", bits(8, 27, 31) + 1, 1, 8),
          part("EyelidL", bits(9, 0, 15) + 1, 1, 7),
          part("Nose", bits(10, 0, 63), 1, 7),
          cheek == 0 || cheek > 4 ? "parts/FacePartsCheekXX.bin" : cheek < 4 ? "parts/FacePartsCheek00.bin" : "parts/FacePartsCheek01.bin",
          part("MouthU", bits(10, 8, 7) - 1, 0, 4),
          part("MouthB", bits(10, 11, 7) - 1, 0, 4),
          part("UnderChin", bits(9, 21, 7) - 1, 0, 3)};
}

FaceValues face_values(AppearanceRow row) {
  FaceValues out;
  const auto choice = [&](int word, int shift) { return int(row[size_t(word)] >> shift & 15); };
  const auto eye = [&](int axis) {
    const Value& v = kValues[kLeftEye + axis];
    return chosen(v.low, v.middle, v.high, choice(v.word, v.shift));
  };
  for (int i = 0; i < int(kFaceValues); ++i) {
    const Value& v = kValues[i];
    if (!v.word) continue;
    const int c = choice(v.word, v.shift);
    float x;
    if (v.size) {
      x = chosen(v.low, v.middle, v.high, c);
    } else if (of_eyelid(i) || i == kMouthCorner || i == kMouthCorner + 3) {  // goes with the eye, or with the upper lip
      const Value& lip = kValues[kLipHeight];
      const float from = of_eyelid(i) ? kEye[size_t(v.axis)] : lip.middle;
      const float with = of_eyelid(i) ? eye(v.axis) : chosen(lip.low, lip.middle, lip.high, choice(lip.word, lip.shift));
      x = (chosen(v.low - from, v.middle - from, v.high - from, c) + with) * 0.01f;
    } else {
      x = chosen(v.low, v.middle, v.high, c) * 0.01f;
    }
    out.value[size_t(i)] = float(v.side) * x, out.set[size_t(i)] = true;
  }
  out.value[0] = (out.value[9] + out.value[3]) * 0.5f - 0.00041738f, out.value[1] = (out.value[10] + out.value[4]) * 0.5f + 0.00339704f;
  out.set[0] = out.set[1] = true;
  keep_within_limits(out);
  out.scale = chosen(0.986f, 1.036f, 1.05f, choice(9, 24));
  out.lift = chosen(-0.6f * 0.01f, -0.086f * 0.01f, 0.3f * 0.01f, choice(9, 28));
  return out;
}

BuiltFace build_face(std::span<const FacePoint> points, const FaceKit& kit, std::span<const montage::Surface* const, 8> surfaces, const FaceValues& values) {
  if (points.size() != kit.skull.points.size()) throw montage::Error("built face: the skull belongs to another model");
  Bones bones(kit);
  const auto eye = [&](int first) { return Vec3{values.value[size_t(first)], values.value[size_t(first) + 1], values.value[size_t(first) + 2]}; };
  const Vec3 left = eye(kLeftEye), right = eye(kRightEye);
  BuiltFace out;
  out.eye_size = values.value[kEyeSize];
  const float middle = set_bones(bones, values, left, right);
  const float deeper = (out.eye_size - 1.0f) * -0.00207f / (kValues[kEyeSize].high - kValues[kEyeSize].middle);
  const auto moved = [&](const Vec3& at, float side) {
    const float line = values.lift + kMiddleHeight;
    return Vec3{(at[0] - middle) * values.scale - side * (kEye[0] * 0.01f), (at[1] + values.lift - line) * values.scale + line - kEye[1] * 0.01f, at[2] + deeper - kEye[2] * 0.01f};
  };
  out.left_eye = moved(left, 1), out.right_eye = moved(right, -1);

  out.points.assign(points.begin(), points.end());
  mix(out.points, kit, surfaces);
  move(out.points, kit.skull, bones);
  new_normals(out.points, points, kit.skull, left, right);

  const float line = values.lift + kMiddleHeight;
  const auto grown = [&](float x, float y, float z) { return Vec3{(x - middle) * values.scale, (y - line) * values.scale + line, z}; };
  // The lips go with the part of the skull that carries them, except that they never follow it to the side.
  for (size_t i = 0; i < kLips.size(); ++i) {
    const Lip& lip = kLips[i];
    const auto stand = std::ranges::find(kit.stands, lip.on, &montage::Stand::name);
    const float x = stand == kit.stands.end() ? 0 : stand->to_model[0][3];
    Vec3 at = grown(x + lip.from[0], values.value[size_t(lip.height)] + lip.from[1], values.value[size_t(lip.height) + 1] + lip.from[2]);
    at[1] += values.lift;
    out.lips[i] = minus(at, lip.usual);
  }
  out.mouth = minus(grown(0, (values.value[kLipHeight] + kMouthOverLips[1]) + values.lift, values.value[kLipHeight + 1] + kMouthOverLips[2]), kMouth);
  // How steep the edge of each lid stands over the middle of the eye.
  const auto edge = [&](std::string_view name) {
    const auto list = std::ranges::find(kit.places, name, &montage::PartList::name);
    if (list == kit.places.end() || list->rows.empty()) throw montage::Error("built face: no point for " + std::string(name));
    return out.points.at(list->rows[0].point).at;
  };
  const auto lid = [&](std::string_view name, const Vec3& eye, bool lower) {
    const Vec3 at = edge(name), ball = grown(eye[0], eye[1] + values.lift, eye[2]);
    const float up = lower ? (at[1] - 0.00075f) - (ball[1] - 0.001f) : at[1] - ball[1];
    return (std::asin(unit({0, up, at[2] - ball[2]})[1]) + 0.2617994f) * 57.295776f;
  };
  out.lids = {lid("skf_eyelid_t_l2", left, false), lid("skf_eyelid_t_r2", right, false), lid("skf_eyelid_b_l2", left, true), lid("skf_eyelid_b_r2", right, true)};
  return out;
}

}  // namespace pes::scene
