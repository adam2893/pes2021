#include "formats/fmdl/fmdl.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace pes::fmdl {
namespace {

enum Table { kBones, kGroups, kGroupMeshes, kMeshes, kMaterials, kBoneGroups, kTextures, kParameters, kShaders, kLayouts, kStreams, kElements, kStrings, kBoxes, kFileBuffers,
             kLevels = 16, kSlices = 17, kTables = 32 };
constexpr std::array<uint8_t, 18> kRowSize{0x30, 8, 0x20, 0x30, 0x10, 0x44, 4, 4, 4, 8, 8, 4, 8, 0x20, 0x10, 0, 0x10, 8};
enum Buffer { kVectors = 0, kData = 2, kText = 3, kBuffers = 4 };
enum Usage { kPosition = 0, kWeights = 1, kNormal = 2, kColour = 3, kColour1 = 4, kColour2 = 5, kBoneIndices = 7, kUv0 = 8, kUv3 = 11, kUv5 = 13, kTangent = 14, kBinormal = 15 };
enum Format { kFloat4 = 0, kFloat3 = 1, kFloat2 = 2, kHalf4 = 6, kHalf2 = 7, kShare4 = 8, kByte4 = 9 };

float half(uint16_t h) {
  const uint32_t sign = uint32_t(h & 0x8000) << 16, exponent = h >> 10 & 31, part = h & 0x3ff;
  if (exponent == 0) return std::copysign(std::ldexp(float(part), -24), sign ? -1.0f : 1.0f);
  return std::bit_cast<float>(sign | (exponent == 31 ? 255 : exponent + 112) << 23 | part << 13);
}

using Bytes = std::span<const uint8_t>;
Bytes part(Bytes b, uint64_t at, uint64_t size) {
  if (at > b.size() || size > b.size() - at) throw Error("fmdl: range behind the end");
  return b.subspan(size_t(at), size_t(size));
}
template <typename T>
T get(Bytes b, size_t at) {
  T v;
  std::memcpy(&v, part(b, at, sizeof v).data(), sizeof v);
  return v;
}
uint16_t u16(Bytes b, size_t at) { return get<uint16_t>(b, at); }
uint32_t u32(Bytes b, size_t at) { return get<uint32_t>(b, at); }

struct File {
  std::array<Bytes, kTables> tables;
  std::array<uint32_t, kTables> rows{};
  std::array<Bytes, kBuffers> buffers;

  explicit File(Bytes b) {
    if (b.size() < 0x40 || std::memcmp(b.data(), "FMDL", 4) != 0) throw Error("fmdl: no model");
    if (u32(b, 4) != 0x4001EB85) throw Error("fmdl: not version 2.03");
    const auto head = part(b, 0x40, b.size() - 0x40);
    const uint32_t tables_count = u32(b, 0x20), buffers_count = u32(b, 0x24);
    for (size_t i = 0; i < tables_count; ++i) {
      const size_t row = i * 8;
      const uint8_t type = get<uint8_t>(head, row);
      if (type >= kTables) throw Error("fmdl: unknown table");
      rows[type] = get<uint8_t>(head, row + 1) * 65536u + u16(head, row + 2);
      const uint64_t size = type < kRowSize.size() ? uint64_t(rows[type]) * kRowSize[type] : 0;
      tables[type] = part(b, uint64_t(u32(b, 0x28)) + u32(head, row + 4), size);
    }
    for (size_t i = 0; i < buffers_count; ++i) {
      const size_t row = tables_count * size_t(8) + i * 12;
      const uint32_t type = u32(head, row);
      if (type >= kBuffers) throw Error("fmdl: unknown buffer");
      buffers[type] = part(b, uint64_t(u32(b, 0x30)) + u32(head, row + 4), u32(head, row + 8));
    }
  }

  Bytes row(Table table, size_t i) const {
    if (i >= rows[table]) throw Error("fmdl: row " + std::to_string(i) + " behind the end of table " + std::to_string(int(table)));
    return tables[table].subspan(i * kRowSize[table], kRowSize[table]);
  }
  std::string text(size_t i) const {
    const Bytes r = row(kStrings, i);
    const Bytes t = part(buffers[kText], u32(r, 4), u16(r, 2));
    return {reinterpret_cast<const char*>(t.data()), t.size()};
  }
  Box box(size_t i) const {
    const Bytes r = row(kBoxes, i);
    Box b;
    for (size_t k = 0; k < 3; ++k) b.high[k] = get<float>(r, 4 * k), b.low[k] = get<float>(r, 16 + 4 * k);
    return b;
  }
  Bytes file_buffer(size_t i) const {
    const Bytes r = row(kFileBuffers, i);
    return part(buffers[kData], u32(r, 8), u32(r, 4));
  }
};

Material material(const File& f, size_t i) {
  const Bytes r = f.row(kMaterials, i), shader = f.row(kShaders, u16(r, 4));
  Material m{f.text(u16(r, 0)), f.text(u16(shader, 0)), f.text(u16(shader, 2)), {}, {}};
  for (size_t k = 0; k < r[6]; ++k) {
    const Bytes p = f.row(kParameters, u16(r, 8) + k);
    Texture t{f.text(u16(p, 0)), {}, {}};
    if (u16(p, 2) != 0xffff) {
      const Bytes file = f.row(kTextures, u16(p, 2));
      t.file = f.text(u16(file, 0)), t.directory = f.text(u16(file, 2));
    }
    m.textures.push_back(std::move(t));
  }
  for (size_t k = 0; k < r[7]; ++k) {
    const Bytes p = f.row(kParameters, u16(r, 10) + k);
    m.parameters.push_back({f.text(u16(p, 0)), get<Float4>(f.buffers[kVectors], size_t(u16(p, 2)) * 16)});
  }
  return m;
}

void read_element(Vertex& v, uint8_t usage, uint8_t format, const uint8_t* p) {
  std::array<float, 4> f{};
  std::array<uint8_t, 4> b{};
  if (format == kFloat4) std::memcpy(f.data(), p, 16);
  if (format == kFloat3) std::memcpy(f.data(), p, 12);
  if (format == kFloat2) std::memcpy(f.data(), p, 8);
  if (format == kHalf4 || format == kHalf2) for (size_t k = 0; k < (format == kHalf4 ? 4u : 2u); ++k) f[k] = half(uint16_t(p[2 * k] | p[2 * k + 1] << 8));
  if (format == kShare4 || format == kByte4) std::memcpy(b.data(), p, 4);
  if (usage == kColour && format == kHalf4) for (size_t k = 0; k < 4; ++k) b[k] = uint8_t(std::lround(std::clamp(f[k], 0.0f, 1.0f) * 255));
  const Float3 three{f[0], f[1], f[2]};
  switch (usage) {
    case kColour1: case kColour2: case kBinormal: case kUv3 + 1: case kUv5: break;  // of the goal nets alone, see read_triangle
    case kPosition: v.at = three; break;
    case kNormal: v.normal = three; break;
    case kTangent: v.tangent = f; break;
    case kColour: v.colour = b; break;
    case kWeights: v.weights = b; break;
    case kBoneIndices: v.bones = {b[0], b[1], b[2], b[3]}; break;
    default: v.uv[usage - kUv0] = {f[0], f[1]};
  }
}
// A goal net has a whole triangle in each row: the texture origins are its three corners and their normals, the three colours its places in the texture, and each
// corner has a tangent.
void read_triangle(Vertex* corners, uint8_t usage, uint8_t format, const uint8_t* p) {
  if (usage == kPosition) return;  // the first corner again
  Vertex v;
  read_element(v, kTangent, format, p);
  const Float4& f = v.tangent;
  if (usage >= kUv3 && usage <= kUv5) corners[usage - kUv3].normal = {f[0], f[1], f[2]};
  else if (usage >= kUv0 && usage < kUv3) corners[usage - kUv0].at = {f[0], f[1], f[2]};
  else if (usage >= kColour && usage <= kColour2) corners[usage - kColour].uv[0] = {f[0], f[1]};
  else if (usage == kNormal || usage == kTangent || usage == kBinormal) corners[usage == kNormal ? 0 : usage - kTangent + 1].tangent = f;
}
size_t size_of(uint8_t usage, uint8_t format) {  // 0 when a usage does not come in that format
  const bool bytes = usage == kColour || usage == kWeights, place = usage == kPosition, direction = usage == kNormal || usage == kTangent, uv = usage >= kUv0 && usage <= kUv5;
  if (format == kFloat4 && (direction || uv || usage == kBinormal)) return 16;
  if (format == kHalf4 && usage >= kColour && usage <= kColour2) return 8;
  if (format == kFloat3 && place) return 12;
  if (format == kFloat2 && uv) return 8;
  if (format == kHalf4 && direction) return 8;
  if (format == kHalf2 && uv) return 4;
  if (format == kShare4 && bytes) return 4;
  if (format == kByte4 && usage == kBoneIndices) return 4;
  return 0;
}

Mesh mesh(const File& f, size_t i, size_t level_count) {
  const Bytes r = f.row(kMeshes, i), layout = f.row(kLayouts, u16(r, 8));
  Mesh m;
  m.flags = u32(r, 0);
  m.material = u16(r, 4);
  m.uv_sets = layout[3];
  if (m.material >= f.rows[kMaterials]) throw Error("fmdl: no such material");
  m.vertices.resize(u16(r, 10));
  size_t element = u16(layout, 6), elements = 0;
  for (size_t s = 0; s < layout[0]; ++s) elements += f.row(kStreams, u16(layout, 4) + s)[1];
  for (size_t e = 0; e < elements; ++e) m.net |= f.row(kElements, element + e)[0] == kBinormal;
  std::vector<Vertex> corners(m.net ? 3 * m.vertices.size() : 0);
  for (size_t s = 0; s < layout[0]; ++s) {
    const Bytes stream = f.row(kStreams, u16(layout, 4) + s);
    const size_t stride = stream[2];
    const Bytes data = part(f.file_buffer(stream[0]), u32(stream, 4) + uint64_t(u16(r, 12)) * stride, m.vertices.size() * stride);
    for (size_t e = 0; e < stream[1]; ++e, ++element) {
      const Bytes what = f.row(kElements, element);
      const uint8_t usage = what[0], format = what[1];
      const size_t size = size_of(usage, format), at = u16(what, 2);
      if (!size) throw Error("fmdl: unknown vertex element " + std::to_string(usage) + "/" + std::to_string(format));
      if (at + size > stride) throw Error("fmdl: vertex element behind the end of its vertex");
      m.skinned |= usage == kBoneIndices;
      m.coloured |= usage == kColour;
      for (size_t v = 0; v < m.vertices.size(); ++v)
        if (m.net) read_triangle(&corners[3 * v], usage, format, &data[v * stride + at]);
        else read_element(m.vertices[v], usage, format, &data[v * stride + at]);
    }
  }
  if (m.net) m.vertices = std::move(corners);
  m.skinned = m.skinned && f.rows[kBoneGroups];  // a flag without bones is moved by its shader, which has its own use for the same bytes
  if (m.skinned) {
    const Bytes bones = f.row(kBoneGroups, u16(r, 6));
    const size_t count = u16(bones, 2);
    if (count > 32) throw Error("fmdl: bone group too large");
    for (Vertex& v : m.vertices)
      for (size_t k = 0; k < 4; ++k) {
        if (v.weights[k] && v.bones[k] >= count) throw Error("fmdl: vertex on a bone that its mesh does not have");
        v.bones[k] = v.weights[k] ? u16(bones, 4 + size_t(2) * v.bones[k]) : 0;
        if (v.bones[k] >= std::max(f.rows[kBones], 1u)) throw Error("fmdl: no such bone");
      }
  }
  for (size_t k = 0; k < level_count; ++k) {
    const Bytes slice = f.row(kSlices, u32(r, 24) + k);
    m.levels.push_back({u32(slice, 0), u32(slice, 4)});
  }
  uint64_t indices = u32(r, 20);
  for (const Slice& s : m.levels) indices = std::max(indices, uint64_t(s.first) + s.count);
  for (size_t b = 0; b < f.rows[kFileBuffers]; ++b) {
    if (u16(f.row(kFileBuffers, b), 0) != 1) continue;
    const Bytes data = part(f.file_buffer(b), uint64_t(u32(r, 16)) * 2, indices * 2);
    m.indices.resize(size_t(indices));
    if (!data.empty()) std::memcpy(m.indices.data(), data.data(), data.size());
  }
  if (m.indices.size() != indices) throw Error("fmdl: no indices");
  if (!std::all_of(m.indices.begin(), m.indices.end(), [&](uint16_t v) { return v < m.vertices.size(); })) throw Error("fmdl: triangle with a vertex that is not there");
  return m;
}

}  // namespace

const Texture* Material::texture(std::string_view role) const {
  const auto it = std::find_if(textures.begin(), textures.end(), [&](const Texture& t) { return t.role == role; });
  return it == textures.end() ? nullptr : &*it;
}
const Float4* Material::parameter(std::string_view name) const {
  const auto it = std::find_if(parameters.begin(), parameters.end(), [&](const Parameter& p) { return p.name == name; });
  return it == parameters.end() ? nullptr : &it->value;
}
int Model::bone(std::string_view name) const {
  const auto it = std::find_if(bones.begin(), bones.end(), [&](const Bone& b) { return b.name == name; });
  return it == bones.end() ? -1 : int(it - bones.begin());
}

Model parse(std::span<const uint8_t> bytes) {
  const File f(bytes);
  Model m;
  if (f.rows[kBoxes]) m.box = f.box(0);
  for (size_t i = 0; i < f.rows[kBones]; ++i) {
    const Bytes r = f.row(kBones, i);
    m.bones.push_back({f.text(u16(r, 0)), get<int16_t>(r, 2), get<Float3>(r, 0x20)});
    if (m.bones.back().parent >= int(f.rows[kBones])) throw Error("fmdl: bone on one that is not there");
  }
  for (size_t i = 0; i < f.rows[kGroups]; ++i) {
    const Bytes r = f.row(kGroups, i);
    m.groups.push_back({f.text(u16(r, 0)), get<int16_t>(r, 4), (u16(r, 2) & 1) != 0});
  }
  for (size_t i = 0; i < f.rows[kMaterials]; ++i) m.materials.push_back(material(f, i));
  const size_t levels = f.rows[kLevels] ? u16(f.row(kLevels, 0), 0) : 1;
  for (size_t i = 0; i < f.rows[kMeshes]; ++i) m.meshes.push_back(mesh(f, i, levels));
  for (size_t i = 0; i < f.rows[kGroupMeshes]; ++i) {
    const Bytes r = f.row(kGroupMeshes, i);
    for (size_t k = 0; k < u16(r, 6); ++k) {
      const size_t which = size_t(u16(r, 8)) + k;
      if (which >= m.meshes.size() || u16(r, 4) >= m.groups.size()) throw Error("fmdl: group with a mesh that is not there");
      m.meshes[which].group = u16(r, 4);
    }
  }
  return m;
}

}  // namespace pes::fmdl
