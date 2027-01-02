// The turns and places of a scene, and where a model's textures lie. Made-up data only.
#include <cmath>
#include <cstdio>

#include "scene/assets.h"
#include "scene/body_build.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes::scene;
using pes::anim::Rotation;

static bool near(const Point& a, const Point& b) { return std::abs(a.x - b.x) < 1e-5f && std::abs(a.y - b.y) < 1e-5f && std::abs(a.z - b.z) < 1e-5f; }
static Rotation about(float x, float y, float z, float degrees) {
  const float half = degrees * 0.00872664626f, s = std::sin(half);
  return {x * s, y * s, z * s, std::cos(half)};
}

int main() {
  const Affine quarter = affine(about(0, 1, 0, 90), {1, 2, 3});
  CHECK(near(moved(quarter, {0, 0, 1}), {2, 2, 3}));  // from z towards x
  CHECK(near(moved(after(inverse(quarter), quarter), {4, 5, 6}), {4, 5, 6}));
  CHECK(near(moved(after(quarter, affine({0, 0, 0, 1}, {0, 0, 1})), {0, 0, 0}), {2, 2, 3}));

  // Back from rows to a rotation, also where each of the four parts is the largest.
  for (const Rotation& r : {about(1, 0, 0, 30), about(1, 0, 0, 180), about(0, 1, 0, 179), about(0, 0, 1, 181), about(0.6f, 0, 0.8f, 120)}) {
    const Affine a = affine(r, {}), b = affine(rotation_of(a), {});
    CHECK(near(moved(a, {1, 2, 3}), moved(b, {1, 2, 3})));
  }
  // In between on the shorter arc, also when the signs of the two differ.
  const Rotation to = about(0, 1, 0, 90), negative{-to.x, -to.y, -to.z, -to.w};
  for (const Rotation& r : {to, negative}) CHECK(near(moved(affine(between({0, 0, 0, 1}, r, 0.5f), {}), {0, 0, 1}), moved(affine(about(0, 1, 0, 45), {}), {0, 0, 1})));
  CHECK(near(moved(affine(between(to, to, 0.3f), {}), {0, 0, 1}), {1, 0, 0}));

  CHECK(texture_path("/Assets/pes16/model/x/sourceimages/", "a_bsm.tga") == "Asset/model/x/sourceimages/#windx11/a_bsm.ftex");
  CHECK(texture_path("/Assets/pes16/demo/y/", "b.dds") == "common/demo/y/#windx11/b.ftex");
  // Build: the usual weight of a man of 180 cm is 71 kg, between 48 and 100; half-way between two rows of the list; never outside -1 to 1.
  const auto is = [](float a, float b) { return std::abs(a - b) < 1e-5f; };
  CHECK(is(weight_for(180, 71), 0) && is(weight_for(180, 48), -1) && is(weight_for(180, 100), 1) && is(weight_for(180, 85.5f), 0.5f) && is(weight_for(184, 74), 0));
  CHECK(is(weight_for(180, 20), -1) && is(weight_for(180, 300), 1) && is(weight_for(100, 38), 0) && is(weight_for(250, 150), 1));
  const std::array<uint8_t, 8> plain{0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0}, own{0xe0, 0x7f, 0x77, 0x89, 0x77, 0x77, 0x07, 0};
  for (const float v : sliders_of(plain)) CHECK(v == 0);
  const auto sliders = sliders_of(own);
  CHECK(is(sliders[neck_length], -1) && is(sliders[neck_thickness], 1) && sliders[shoulder] == 0 && is(sliders[arm_length], 1 / 7.0f) && is(sliders[arm_thickness], 2 / 7.0f) && is(sliders[head_depth], -1));

  // Who leaves out what is beside the picture keeps what is partly in it, and follows each bone.
  const auto corner = [](float x, uint16_t bone) { pes::fmdl::Vertex v; v.at = {x, 0, 0}; v.weights = {255, 0, 0, 0}, v.bones = {bone, 0, 0, 0}; return v; };
  Model model{{corner(0, 0), corner(1, 0), corner(2, 1)}, {0, 1, 2}, {}, 3};
  const Part stiff{{}, 0, 3, {}}, bent{{}, 0, 3, {2, 1}};  // the second bone of the part is the second of the model, the first one the third
  const auto whole = boxes_of(model, stiff), each = boxes_of(model, bent);
  CHECK(whole.size() == 1 && is(whole[0].middle.x, 1) && whole[0].half.x >= 1 && whole[0].half.x < 1.1f);
  CHECK(each.size() == 2 && is(each[0].middle.x, 0.5f) && is(each[1].middle.x, 2));
  const std::array<std::array<float, 4>, 1> right_of_ten{{{1, 0, 0, -10}}};
  const auto at = [](float x) { return affine({0, 0, 0, 1}, {x, 0, 0}); };
  CHECK(may_be_seen(whole, stiff, {at(8.5f)}, right_of_ten) && !may_be_seen(whole, stiff, {at(7.5f)}, right_of_ten));
  CHECK(may_be_seen(each, bent, {at(0), at(8.5f), at(0)}, right_of_ten) && !may_be_seen(each, bent, {at(50), at(7.5f), at(8.5f)}, right_of_ten) && may_be_seen(each, bent, {at(0), at(0), at(9.5f)}, right_of_ten));
  const std::array<std::array<float, 4>, 2> nowhere{{{1, 0, 0, -10}, {-1, 0, 0, 5}}};
  CHECK(!may_be_seen(whole, stiff, {at(8.5f)}, nowhere));

  std::printf("%s\n", failures ? "scene_unit: failed" : "scene_unit: ok");
  return failures != 0;
}
