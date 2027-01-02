// What a picture of the match consists of, as plain data: models, where they stand and how they are bent, a camera and a light. Whoever draws it
// (platform/sdl/scene_renderer.h) knows the graphics card; nothing here does. Metres, y up, right-handed; x is the direction of attack on a pitch.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "formats/anim/rotation.h"
#include "formats/fmdl/fmdl.h"
#include "formats/ftex/ftex.h"
#include "formats/shaders/shaders.h"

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
  std::vector<std::pair<const char*, fmdl::Float4>> places;  // the numbers of the material that say where it lies
};

// How a part is laid into the picture. The original draws what is solid and what sticks to it with its properties into five pictures, lights them together, and lays
// what one can look through over the result.
enum class Layer { solid, sticker, clear };
// The original's own shader for a material, and what the material hands to it (formats/shaders/shaders.h).
struct Shading {
  std::shared_ptr<const shaders::Program> program;  // null: there is none, as with made-up models; the renderer has a plain one of its own
  Layer layer = Layer::solid;
  std::vector<float> numbers;
  std::vector<std::string> roles;                   // of the pictures, in the order of its slots
};
struct Surface {
  fmdl::Material material;                 // the technique and its numbers, as the file says or as they were changed
  std::map<std::string, Picture, std::less<>> pictures;  // by role; what is missing counts as empty
  std::shared_ptr<const Marking> marking;  // takes the role Marking_Tex_LIN or Number_Tex_LIN; null: nothing printed
  Shading shading;
  bool two_sided = false, cut_out = false;
  bool faint = false;                      // laid over what is there: whatever has some opacity counts
  bool seen = true, casts = true;          // whether it is drawn, and whether it throws a shadow

  Picture picture(std::string_view role) const {
    const auto at = pictures.find(role);
    return at == pictures.end() ? nullptr : at->second;
  }
  Picture base() const;                    // what shows its colours
  void set(std::string_view name, const fmdl::Float4& value);
};
inline constexpr size_t kPartBones = 32;  // as many as the original's shaders take
struct Part {
  Surface surface;
  uint32_t first = 0, count = 0;    // indices of the model
  std::vector<uint16_t> bones;      // of the model: what the numbers in the corners stand for. Empty: it does not bend and goes with the first bone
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
  bool still = false;               // part of the stadium: its shadow is counted once
};

// What a part fills before it is bent or placed: one box for each of its bones, or a single one if it does not bend.
struct Box { Point middle, half; };
std::vector<Box> boxes_of(const Model& model, const Part& part);
// Whether a part may lie between `sides`: planes on the pitch, with the inside where x, y, z times the first three numbers plus the last is not below 0.
// It never says no to what is partly inside.
bool may_be_seen(std::span<const Box> boxes, const Part& part, const std::vector<Affine>& bones, std::span<const std::array<float, 4>> sides);

struct Camera {
  Point eye{0, 2, 6}, target{0, 1, 0};
  float angle = 30;                 // from the lower to the upper edge, degrees
  float nearest = 0.3f, farthest = 500;
};
// How light becomes a picture on a screen, by the original's own programs and tables (docs/formats/light.md).
struct Finish {
  using Program = std::shared_ptr<const shaders::Program>;
  Program smaller, bright, blur, sum, curve;  // a quarter of the size each way; what is bright; eight blurs, each wider, and their sum; the table of colours
  Picture colours;                            // that table, 33 x 33 x 33, for light from dark to 10,000 candela a square metre
  float glow_from = 0.4f, glow = 0.3f;
};
// A lamp that shines in a cone.
struct Lamp {
  Point at, towards;                          // `towards` has length 1
  std::array<float, 3> colour{};              // its strength along that line, candela
  float reach = 1, inner = 0;                 // metres: where it ends, and up to where it does not grow stronger towards the lamp
  float edge = 0, sharp = 1, fall = 1;        // the cosine at the edge of the cone; 1 / (cosine where it has its full strength - edge); how it falls between them
  float size = 0;
  bool mirrors = true;                        // surfaces show its gloss
};
// How the original lights the five pictures, by its own programs and tables (docs/formats/light.md). Brightness is in thousands of candela a square metre.
struct Lighting {
  using Program = std::shared_ptr<const shaders::Program>;
  // By night four lamps throw a shadow on the pitch of whatever moves, whichever lamps burn. Each has one channel of a picture.
  struct OnPitch {
    Program bends, stiff, blur, join;         // with and without bones; the blur; what they leave of the light
    Picture share;                            // of the light each lamp gives, over the pitch
    std::array<Point, 4> lamps;
  };
  std::optional<OnPitch> on_pitch;
  Program around, direct, join;               // light from all sides; the sun with its shadows; both on the colours, with the haze of the air
  Program lamp, plain_lamp;                   // one lamp, with and without gloss
  Program six_lamps, six_plain_lamps;         // up to six of them at once, for those that reach far
  std::array<Program, 3> soft;                // make the soft shadow of the stadium: depths to numbers, blur across, blur down
  Picture matters, flat;                      // what the kinds of cloth, skin and grass do with light; how surfaces mirror at flat angles
  Picture where, there;                       // the index of the volumes of the light from all sides, and where they hold something
  std::array<Picture, 3> indirect;            // that light, one volume for a colour
  Picture haze;                               // by distance; the last is the sky
  std::vector<Lamp> lamps;
  Point to_sun;
  std::array<float, 3> sun{}, sky{};          // no sun: it is down
  float exposure = 0.00584266f;
};
struct Light {                      // one sun and a plain sky (placeholder PH-G2)
  Point to_sun{0.45f, 0.8f, 0.4f};
  std::array<float, 3> sun{3.1f, 2.95f, 2.7f}, sky{0.75f, 0.9f, 1.15f}, ground{0.28f, 0.32f, 0.2f};
  std::shared_ptr<const Finish> finish;  // null, as with made-up scenes: a plain curve of our own
  std::shared_ptr<const Lighting> lighting;  // null: the sun and sky above, by a plain rule of our own
  float unit = 0.0001f;             // what one unit of the brightness in the original's files counts here; by day
};
struct Scene {
  Camera camera;
  Light light;
  Point shadow_middle;              // around what shadows are drawn, and how far
  float shadow_reach = 8;
  std::vector<Instance> instances;
};

}  // namespace pes::scene
