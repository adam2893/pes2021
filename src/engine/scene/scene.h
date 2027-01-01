// What a picture of the match consists of, as plain data: models, where they stand and how they are bent, a camera and a light. Whoever draws it
// (platform/sdl/scene_renderer.h) knows the graphics card; nothing here does. Metres, y up, right-handed; x is the direction of attack on a pitch.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "formats/anim/rotation.h"
#include "formats/fmdl/fmdl.h"
#include "formats/ftex/ftex.h"

namespace pes::scene {

using anim::Point;
using Affine = std::array<std::array<float, 4>, 3>;  // three rows: a turn and, in the last column, a place
inline constexpr Affine kStill{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};

Affine affine(const anim::Rotation& turn, const Point& at);
Affine after(const Affine& a, const Affine& b);  // first b, then a
Affine inverse(const Affine& a);                 // of a turn with a place, without scale
Point moved(const Affine& a, const Point& p);
anim::Rotation rotation_of(const Affine& a);
anim::Rotation between(const anim::Rotation& a, const anim::Rotation& b, float share);  // on the shorter arc

using Picture = std::shared_ptr<const ftex::Texture>;

// What is printed on clothes: a picture that the renderer first puts together from pieces of others, and where it lies. A part's own place in a picture times the
// first two numbers, plus the last two, is the place in the piece meant for it.
struct Stamp {
  struct Corner { float x, y, u, v; };  // in the picture that is made, and in `picture`
  Picture picture;
  std::array<Corner, 4> corners;        // two triangles: 0 1 2 and 1 2 3
};
struct Marking {
  uint32_t width = 0, height = 0;
  std::vector<Stamp> stamps;
  bool shirt = false;                   // with the four pieces of a shirt (marking.h), else one number
  std::array<float, 4> back{}, name{}, chest{};
};

// How a part is shaded. The renderer has one shader of its own for all of them until the original's are read (placeholder PH-G1).
enum class Kind { plain, skin, cloth, hair, turf, glow };  // glow: shines by itself, as lit boards and screens
struct Surface {
  std::string technique;            // the original's shader
  Kind kind = Kind::plain;
  Picture base, normal, gloss;      // null: white, flat, dull
  Picture grain;                    // of the turf: which way the grass lies
  std::shared_ptr<const Marking> marking;  // null: nothing printed
  std::array<float, 2> repeat{1, 1};
  std::array<float, 3> tint{1, 1, 1};
  bool two_sided = false, cut_out = false, blended = false;
  bool seen = true, casts = true;   // whether it is drawn, and whether it throws a shadow
};
struct Part {
  Surface surface;
  uint32_t first = 0, count = 0;    // indices of the model
};
struct Model {
  std::vector<fmdl::Vertex> vertices;
  std::vector<uint32_t> indices;
  std::vector<Part> parts;
  size_t bones = 1;                 // how many matrices it needs; 1 for what does not bend
};
struct Instance {
  std::shared_ptr<const Model> model;
  std::vector<Affine> bones;        // from the space of the model to the pitch, one for each bone
};

struct Camera {
  Point eye{0, 2, 6}, target{0, 1, 0};
  float angle = 30;                 // from the lower to the upper edge, degrees
  float nearest = 0.3f, farthest = 500;
};
struct Light {                      // one sun and a plain sky (placeholder PH-G2)
  Point to_sun{0.45f, 0.8f, 0.4f};
  std::array<float, 3> sun{3.1f, 2.95f, 2.7f}, sky{0.75f, 0.9f, 1.15f}, ground{0.28f, 0.32f, 0.2f};
};
struct Scene {
  Camera camera;
  Light light;
  Point shadow_middle;              // around what shadows are drawn, and how far
  float shadow_reach = 8;
  std::vector<Instance> instances;
};

}  // namespace pes::scene
