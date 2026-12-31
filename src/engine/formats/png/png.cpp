#include "formats/png/png.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

namespace pes::png {
namespace {

constexpr uint32_t kLargest = 8192;   // pixels to a side; far above every menu picture

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

uint8_t paeth(int a, int b, int c) {
  const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
  return uint8_t(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}

// Undoes the row filters in place; `step` = bytes to the pixel on the left.
void unfilter(std::vector<uint8_t>& raw, size_t row, size_t rows, size_t step) {
  const std::vector<uint8_t> nothing(row, 0);
  const uint8_t* above = nothing.data();
  for (size_t y = 0; y < rows; ++y) {
    uint8_t* const line = &raw[y * (row + 1) + 1];
    const uint8_t filter = line[-1];
    if (filter > 4) throw Error("png: unknown row filter");
    for (size_t x = 0; x < row; ++x) {
      const int left = x >= step ? line[x - step] : 0, up = above[x], corner = x >= step ? above[x - step] : 0;
      const int by[] = {0, left, up, (left + up) / 2, paeth(left, up, corner)};
      line[x] = uint8_t(line[x] + by[filter]);
    }
    above = line;
  }
}

}  // namespace

Picture parse(std::span<const uint8_t> f) {
  static constexpr uint8_t kStart[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
  if (f.size() < 8 || std::memcmp(f.data(), kStart, 8) != 0) throw Error("png: not a PNG file");
  Picture out;
  int depth = 0, type = 0;
  std::array<std::array<uint8_t, 4>, 256> palette;
  palette.fill({0, 0, 0, 255});
  std::vector<uint8_t> packed;
  for (size_t at = 8;;) {
    if (f.size() - at < 12) throw Error("png: cut off");
    const size_t n = be32(&f[at]);
    if (n > f.size() - at - 12) throw Error("png: cut off");
    const uint8_t* const name = &f[at + 4];
    const auto body = f.subspan(at + 8, n);
    const auto is = [&](const char* s) { return std::memcmp(name, s, 4) == 0; };
    at += n + 12;
    if (is("IHDR")) {
      if (n != 13) throw Error("png: bad header");
      if (be32(&body[0]) - 1 >= kLargest || be32(&body[4]) - 1 >= kLargest) throw Error("png: size out of range");
      out.width = int(be32(&body[0]));
      out.height = int(be32(&body[4]));
      depth = body[8];
      type = body[9];
      if (body[12] != 0) throw Error("png: interlaced files are not supported");
    } else if (is("PLTE")) {
      for (size_t i = 0; i < std::min<size_t>(n / 3, 256); ++i) std::copy_n(&body[3 * i], 3, palette[i].begin());
    } else if (is("tRNS") && type == 3) {
      for (size_t i = 0; i < std::min<size_t>(n, 256); ++i) palette[i][3] = body[i];
    } else if (is("IDAT")) {
      packed.insert(packed.end(), body.begin(), body.end());
    } else if (is("IEND")) {
      break;
    }
  }
  const size_t channels = type == 0 || type == 3 ? 1 : type == 4 ? 2 : type == 2 ? 3 : type == 6 ? 4 : 0;
  const bool small = depth == 1 || depth == 2 || depth == 4;
  if (!out.width || !channels || !(depth == 8 || (small && channels == 1))) throw Error("png: this kind of picture is not supported");

  const size_t w = size_t(out.width), h = size_t(out.height), row = (w * channels * size_t(depth) + 7) / 8;
  std::vector<uint8_t> raw((row + 1) * h);
  uLongf size = uLongf(raw.size());
  if (uncompress(raw.data(), &size, packed.data(), uLong(packed.size())) != Z_OK || size != raw.size()) throw Error("png: bad picture data");
  unfilter(raw, row, h, channels);

  out.rgba.resize(w * h * 4);
  const int top = (1 << depth) - 1;
  for (size_t y = 0; y < h; ++y) {
    const uint8_t* const line = &raw[y * (row + 1) + 1];
    for (size_t x = 0; x < w; ++x) {
      const uint8_t* const p = line + x * channels;   // of 8 bits
      const uint8_t one = depth == 8 ? *p : uint8_t(line[x * size_t(depth) / 8] >> (8 - depth - int(x * size_t(depth) % 8)) & top);
      const uint8_t grey = uint8_t(one * 255 / top);
      const std::array<uint8_t, 4> c = type == 3 ? palette[one] : type == 0 ? std::array<uint8_t, 4>{grey, grey, grey, 255}
          : type == 4 ? std::array<uint8_t, 4>{p[0], p[0], p[0], p[1]} : std::array<uint8_t, 4>{p[0], p[1], p[2], type == 6 ? p[3] : uint8_t(255)};
      std::copy(c.begin(), c.end(), &out.rgba[(y * w + x) * 4]);
    }
  }
  return out;
}

}  // namespace pes::png
