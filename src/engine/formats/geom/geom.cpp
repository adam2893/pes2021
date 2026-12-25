#include "formats/geom/geom.h"

#include <bit>
#include <string>

namespace pes::geom {
namespace {
constexpr uint32_t kMagic = 0x0BF9AC94, kBox = 0x01020004;
constexpr size_t kFirstNode = 0xF0, kBoxSize = 0x50, kFaces = 0x30, kFaceSize = 12, kVertexSize = 16;

[[noreturn]] void fail(const char* m) { throw Error(std::string("geom: ") + m); }

struct Reader {
  std::span<const uint8_t> file;
  const uint8_t* at(size_t offset, size_t bytes) const {
    if (offset > file.size() || bytes > file.size() - offset) fail("data out of range");
    return &file[offset];
  }
  uint32_t u16(size_t o) const { const uint8_t* p = at(o, 2); return p[0] | p[1] << 8; }
  uint32_t u32(size_t o) const { return u16(o) | u16(o + 2) << 16; }
  float f32(size_t o) const { return std::bit_cast<float>(u32(o)); }
};
}  // namespace

std::vector<Mesh> parse(std::span<const uint8_t> file) {
  const Reader read{file};
  if (read.u32(0) != kMagic) fail("magic missing");
  if (read.u32(8) != file.size()) fail("size does not match");
  if (read.u32(kFirstNode) != kBox) fail("unknown node");
  std::vector<Mesh> meshes;
  for (size_t node = kFirstNode + kBoxSize;;) {
    const size_t next = read.u32(node + 4) * size_t{16}, mesh = node + kBoxSize;
    if (read.u32(node) != kBox || read.u16(mesh) != 2) fail("unknown node");
    Mesh& out = meshes.emplace_back();
    out.groups = read.u32(mesh + 0x1C);
    out.faces.resize(read.u32(mesh) >> 24);
    const size_t table = mesh + read.u32(mesh + 0x20) * size_t{16}, data = table + read.u32(table + 0x10);
    const size_t vertices = data + read.u32(table + 4) * kVertexSize, base = data + read.u32(table + 12) * kVertexSize;
    for (size_t f = 0; f < out.faces.size(); ++f)
      for (size_t c = 0; c < 4; ++c) {
        const size_t vertex = vertices + read.u16(mesh + kFaces + f * kFaceSize + c * 2) * kVertexSize;
        for (size_t k = 0; k < 3; ++k) out.faces[f][c][k] = read.f32(vertex + 4 * k) + read.f32(base + 4 * k);
      }
    if (next == 0) return meshes;
    node += next;
  }
}

}  // namespace pes::geom
