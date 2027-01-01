// Unit tests of the DDS reader: 512 blocks of random bits for every mode of BC7, and broken files.
// The expected sums (FNV-1a over the RGBA rows) come from another decoder, Pillow's.
#include <cstdio>
#include <cstring>
#include <stdexcept>

#include "formats/dds/dds.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static uint64_t seed = 0;
static uint64_t next() {   // splitmix64
  uint64_t z = seed += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

static std::vector<uint8_t> file(uint32_t w, uint32_t h, uint32_t format) {
  const uint32_t head[37] = {0x20534444, 124, 0xA1007, h, w, w * h, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 4, 0x30315844, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, format, 3, 0, 1, 0};
  std::vector<uint8_t> f(sizeof head);
  std::memcpy(f.data(), head, sizeof head);
  return f;
}
static bool refused(const std::vector<uint8_t>& f) {
  try { pes::dds::parse(f); } catch (const std::runtime_error&) { return true; }
  return false;
}

int main() {
  const uint64_t expected[8] = {0x61c62bb9c66cc37cull, 0x9f61701dcb5aa133ull, 0x10d7d08dad636918ull, 0x581a90947954b642ull,
                                0x8e791e72c88a2ff9ull, 0xb33cc5c753f16d5bull, 0xcf03b4779d1e7f82ull, 0x368aa6e3ffa54aull};
  std::vector<uint8_t> f;
  for (int mode = 0; mode < 8; ++mode) {
    f = file(128, 64, 98);
    for (int i = 0; i < 512; ++i) {
      const uint64_t low = next(), block[2] = {(low >> (mode + 1) << (mode + 1)) | (1ull << mode), next()};
      const auto* bytes = reinterpret_cast<const uint8_t*>(block);
      f.insert(f.end(), bytes, bytes + 16);
    }
    const pes::dds::Picture p = pes::dds::parse(f);
    uint64_t sum = 0xcbf29ce484222325ull;
    for (const uint8_t b : p.rgba) sum = (sum ^ b) * 0x100000001b3ull;
    CHECK(p.width == 128 && p.height == 64 && p.rgba.size() == 128 * 64 * 4);
    if (sum != expected[mode]) std::printf("FAIL mode %d\n", mode), ++failures;
  }
  const uint8_t reserved[16] = {};
  uint8_t out[64];
  std::memset(out, 1, sizeof out);
  pes::dds::decode_bc7(reserved, out);
  for (const uint8_t b : out) CHECK(b == 0);

  f.pop_back();
  CHECK(refused(f));                    // cut off
  CHECK(refused({}));
  CHECK(refused(file(4, 4, 98)));       // no block
  f = file(4, 4, 80);                   // another compression
  f.resize(f.size() + 16);
  CHECK(refused(f));

  // The forms of mods. Blocks with known colours: red to blue; alpha 255 and 0.
  const auto of_code = [](uint32_t w, uint32_t h, uint32_t flags, uint32_t code, std::vector<uint8_t> body) {
    std::vector<uint8_t> g = file(w, h, 0);
    g.resize(128);
    const uint32_t form[7] = {flags, code, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000};
    std::memcpy(&g[80], form, sizeof form);
    g.insert(g.end(), body.begin(), body.end());
    return g;
  };
  const auto pixel = [](const pes::dds::Picture& p, int x, int y) { const uint8_t* c = &p.rgba[size_t(4 * (y * p.width + x))]; return uint32_t(c[0]) << 24 | uint32_t(c[1]) << 16 | uint32_t(c[2]) << 8 | c[3]; };
  // BC1, 5 x 4: a block with four colours (pixels 0 to 3: red, blue, and the two between), one with three (pixel 0: the transparent one)
  const auto bc1 = pes::dds::parse(of_code(5, 4, 4, 0x31545844, {0x00, 0xF8, 0x1F, 0x00, 0xE4, 0, 0, 0, 0x1F, 0x00, 0x00, 0xF8, 0x03, 0, 0, 0}));
  CHECK(pixel(bc1, 0, 0) == 0xFF0000FF && pixel(bc1, 1, 0) == 0x0000FFFF && pixel(bc1, 2, 0) == 0xAA0055FF && pixel(bc1, 3, 0) == 0x5500AAFF);
  CHECK(pixel(bc1, 4, 0) == 0 && pixel(bc1, 4, 1) == 0x0000FFFF);
  // BC3: alpha 255 and 0 by the first two indices, red
  const auto bc3 = pes::dds::parse(of_code(4, 4, 4, 0x35545844, {255, 0, 0x08, 0, 0, 0, 0, 0, 0x00, 0xF8, 0x00, 0x00, 0, 0, 0, 0}));
  CHECK(pixel(bc3, 0, 0) == 0xFF0000FF && pixel(bc3, 1, 0) == 0xFF000000);
  const auto plain = pes::dds::parse(of_code(1, 2, 0x41, 0, {3, 2, 1, 4, 7, 6, 5, 8}));
  CHECK(pixel(plain, 0, 0) == 0x01020304 && pixel(plain, 0, 1) == 0x05060708);
  CHECK(pixel(pes::dds::parse(of_code(1, 1, 0x40, 0, {3, 2, 1, 4})), 0, 0) == 0x010203FF);
  CHECK(refused(of_code(4, 4, 4, 0x35545844, {1, 2, 3})) && refused(of_code(4, 4, 4, 0x33545844, std::vector<uint8_t>(16))) && refused(of_code(2, 1, 0x41, 0, {1, 2, 3, 4})));
  if (!failures) std::printf("dds unit tests pass\n");
  return failures != 0;
}
