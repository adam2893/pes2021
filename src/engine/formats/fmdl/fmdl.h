// FMDL models of the Fox Engine, version 2.03: players, kits, boots, balls, stadiums. Format note: docs/formats/fmdl.md.
// Metres, y up, right-handed, front faces clockwise, the texture's origin at its top left corner.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::fmdl {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

using Float3 = std::array<float, 3>;
using Float4 = std::array<float, 4>;

struct Box {
  Float3 low{}, high{};
};
struct Bone {
  std::string name;
  int parent = -1;  // an index into the bones, -1 for none
  Float3 at{};      // in the space of the model, at the pose the model was built in; bones have no rotation of their own there
};
struct Group {      // a part that the program can show or hide by its name
  std::string name;
  int parent = -1;
  bool hidden = false;  // as the file says it begins
};
struct Texture {
  std::string role;       // the shader's name for it, e.g. Base_Tex_SRGB
  std::string file;       // as written, e.g. line_alp.dds; empty when the program binds it
  std::string directory;  // e.g. /Assets/pes16/model/bg/common/pitch/sourceimages/
};
struct Parameter {
  std::string name;
  Float4 value{};
};
struct Material {
  std::string name, shader, technique;
  std::vector<Texture> textures;
  std::vector<Parameter> parameters;
  const Texture* texture(std::string_view role) const;
  const Float4* parameter(std::string_view name) const;
};

// What a vertex can have; what a mesh leaves out is as it stands here.
struct Vertex {
  Float3 at{};
  Float3 normal{};
  Float4 tangent{};                                  // w is the sign of the third axis
  std::array<std::array<float, 2>, 4> uv{};
  std::array<uint8_t, 4> colour{255, 255, 255, 255};
  std::array<uint8_t, 4> weights{};                  // of 255
  std::array<uint16_t, 4> bones{};                   // indices into the bones of the model; as in the file for a mesh that is not skinned
};
struct Slice {  // one level of detail, finest first
  uint32_t first = 0, count = 0;  // into the indices of the mesh
};
struct Mesh {
  uint32_t flags = 0;       // as in the file; see two_sided and cut_out
  int group = -1;           // the group that shows it
  uint32_t material = 0;
  uint8_t uv_sets = 0;
  bool skinned = false, coloured = false;
  bool net = false;         // of a goal, as it hangs at rest; in the game its cloth simulation moves it
  std::vector<Vertex> vertices;
  std::vector<uint16_t> indices;  // triangles of all levels
  std::vector<Slice> levels;
  bool laid_over() const { return flags & 0x10; }  // of stickers, glass and lamps
  bool two_sided() const { return flags & 0x20; }
  bool cut_out() const { return flags & 0x80; }  // drawn where the alpha of the texture passes a test
};
struct Model {
  Box box;
  std::vector<Bone> bones;
  std::vector<Group> groups;
  std::vector<Material> materials;
  std::vector<Mesh> meshes;
  int bone(std::string_view name) const;  // -1 when there is none
};

// Throws Error on anything out of range or unknown.
Model parse(std::span<const uint8_t> file);

}  // namespace pes::fmdl
