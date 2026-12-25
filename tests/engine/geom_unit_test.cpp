// Synthetic collision mesh (no game data): node chain, shared vertices, errors.
#include <bit>
#include <cstdio>
#include <cstring>
#include <vector>

#include "formats/geom/geom.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
static void put(Buf& b, size_t at, uint32_t v) { std::memcpy(&b[at], &v, 4); }

// Two meshes with one and two faces; the vertex table is at 0x280.
static Buf make() {
  Buf b(0x2C0 + 6 * 16);
  put(b, 0x284, 2); put(b, 0x290, 0x20);
  put(b, 0x2A4, std::bit_cast<uint32_t>(10.0f));  // base vector: 10 up
  put(b, 0, 0x0BF9AC94); put(b, 8, uint32_t(b.size()));
  put(b, 0xF0, 0x01020004);
  const auto mesh = [&](size_t at, uint32_t next, uint32_t groups, std::vector<std::array<uint16_t, 4>> faces) {
    put(b, at, 0x01020004); put(b, at + 4, next / 16);
    put(b, at + 0x50, uint32_t(faces.size()) << 24 | 2); put(b, at + 0x6C, groups); put(b, at + 0x70, uint32_t(0x280 - at - 0x50) / 16);
    for (size_t f = 0; f < faces.size(); ++f) std::memcpy(&b[at + 0x80 + 12 * f], faces[f].data(), 8);
  };
  mesh(0x140, 0x90, 4, {{0, 1, 2, 3}});
  mesh(0x1D0, 0, 8, {{2, 3, 4, 5}, {5, 4, 0, 0}});
  for (uint32_t v = 0; v < 6; ++v)
    for (uint32_t k = 0; k < 3; ++k) put(b, 0x2C0 + v * 16 + k * 4, std::bit_cast<uint32_t>(float(v) + 0.25f * float(k)));
  return b;
}

int main() {
  namespace g = pes::geom;
  const auto meshes = g::parse(make());
  CHECK(meshes.size() == 2 && meshes[0].groups == 4 && meshes[1].groups == 8);
  CHECK(meshes[0].faces.size() == 1 && meshes[1].faces.size() == 2);
  CHECK((meshes[0].faces[0][1] == g::Point{1, 11.25f, 1.5f}));
  CHECK((meshes[1].faces[1][0] == g::Point{5, 15.25f, 5.5f} && meshes[1].faces[1][3] == g::Point{0, 10.25f, 0.5f}));
  const auto refused = [](size_t at, uint32_t value) {
    Buf b = make();
    put(b, at, value);
    try { g::parse(b); } catch (const g::Error&) { return true; }
    return false;
  };
  CHECK(refused(0, 1));                     // magic
  CHECK(refused(8, 0x10));                  // size
  CHECK(refused(0x144, 0x1000));            // next node behind the end
  CHECK(refused(0x1D0 + 0x50, 0x02000003)); // not a mesh
  CHECK(refused(0x1D0 + 0x80, 200));        // vertex behind the end
  if (!failures) std::printf("geom_unit_test: ok\n");
  return failures != 0;
}
