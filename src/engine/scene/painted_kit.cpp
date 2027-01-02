#include "scene/painted_kit.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

#include "formats/dds/dds.h"

namespace pes::scene {
namespace {

constexpr uint32_t kSide = 1024;

// How opaque every point of a picture is. The patterns are BC3, the letters BC7.
std::vector<uint8_t> opacity(const ftex::Texture& t) {
  const uint32_t across = (t.width + 3) / 4, down = (t.height + 3) / 4;
  const std::vector<uint8_t>& blocks = t.mips.at(0);
  const bool bc3 = t.format == ftex::PixelFormat::BC3;
  if ((!bc3 && t.format != ftex::PixelFormat::BC7) || t.width % 4 || t.height % 4 || blocks.size() < size_t(across) * down * 16)
    throw std::runtime_error("a pattern for kits in a format that is not read: " + std::to_string(t.raw_format));
  std::vector<uint8_t> out(size_t(t.width) * t.height);
  for (uint32_t y = 0; y < down; ++y)
    for (uint32_t x = 0; x < across; ++x) {
      const uint8_t* b = &blocks[16 * (size_t(y) * across + x)];
      uint8_t points[16];
      if (bc3) {   // two ends, then three bits for each point
        int steps[8] = {b[0], b[1]};
        for (int i = 2; i < 8; ++i) steps[i] = b[0] > b[1] ? ((8 - i) * b[0] + (i - 1) * b[1]) / 7 : i == 6 ? 0 : i == 7 ? 255 : ((6 - i) * b[0] + (i - 1) * b[1]) / 5;
        uint64_t which = 0;
        std::memcpy(&which, b + 2, 6);
        for (uint8_t& p : points) p = uint8_t(steps[which & 7]), which >>= 3;
      } else {
        uint8_t rgba[64];
        dds::decode_bc7(b, rgba);
        for (size_t i = 0; i < 16; ++i) points[i] = rgba[4 * i + 3];
      }
      for (uint32_t row = 0; row < 4; ++row) std::memcpy(&out[size_t(4 * y + row) * t.width + 4 * x], points + 4 * row, 4);
    }
  return out;
}

// With every smaller size down to one point, each the middle of four.
Picture finished(uint32_t width, uint32_t height, std::vector<uint8_t> bgra) {
  auto t = std::make_shared<ftex::Texture>();
  t->format = ftex::PixelFormat::BGRA8;
  t->width = width, t->height = height;
  t->mips.push_back(std::move(bgra));
  while (width > 1 || height > 1) {
    const std::vector<uint8_t>& from = t->mips.back();
    const uint32_t w = std::max(1u, width / 2), h = std::max(1u, height / 2), right = width > 1 ? 4 : 0;
    const size_t below = height > 1 ? size_t(width) * 4 : 0;
    std::vector<uint8_t> to(size_t(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y)
      for (uint32_t x = 0; x < w; ++x)
        for (uint32_t c = 0; c < 4; ++c) {
          const uint8_t* p = &from[(size_t(y) * (height > 1 ? 2 : 1) * width + x * (width > 1 ? 2 : 1)) * 4 + c];
          to[(size_t(y) * w + x) * 4 + c] = uint8_t((p[0] + p[right] + p[below] + p[below + right] + 2) / 4);
        }
    t->mips.push_back(std::move(to));
    width = w, height = h;
  }
  t->mip_count = uint32_t(t->mips.size());
  return t;
}

}  // namespace

Picture painted(std::span<const kit::Layer> layers, const PatternFile& file) {
  std::vector<uint8_t> out(size_t(kSide) * kSide * 4, 255);
  for (const kit::Layer& layer : layers) {
    const Picture pattern = file(layer.picture);
    if (!pattern) continue;
    if (pattern->width != kSide || pattern->height != kSide) throw std::runtime_error("a pattern for kits of another size than 1024 x 1024: " + layer.picture);
    const std::vector<uint8_t> covers = opacity(*pattern);
    const int colour[3] = {layer.colour.blue, layer.colour.green, layer.colour.red};
    for (size_t i = 0; i < covers.size(); ++i)
      if (const int a = covers[i])
        for (size_t c = 0; c < 3; ++c) out[4 * i + c] = uint8_t((colour[c] * a + out[4 * i + c] * (255 - a) + 127) / 255);
  }
  return finished(kSide, kSide, std::move(out));
}

Picture coloured(const kit::Layer& letters, const PatternFile& file) {
  const Picture white = file(letters.picture);
  if (!white) return nullptr;
  const std::vector<uint8_t> covers = opacity(*white);
  std::vector<uint8_t> out;
  out.reserve(covers.size() * 4);
  for (const uint8_t a : covers) out.insert(out.end(), {letters.colour.blue, letters.colour.green, letters.colour.red, a});
  return finished(white->width, white->height, std::move(out));
}

}  // namespace pes::scene
