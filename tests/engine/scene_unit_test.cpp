// The turns and places of a scene, and where a model's textures lie. Made-up data only.
#include <cmath>
#include <cstdio>

#include "scene/assets.h"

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
  std::printf("%s\n", failures ? "scene_unit: failed" : "scene_unit: ok");
  return failures != 0;
}
