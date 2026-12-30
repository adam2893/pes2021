#include "formats/wfnt/wfnt.h"

#include <algorithm>
#include <cstring>

#include "formats/afp/afp.h"

namespace pes::wfnt {
namespace {
uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
[[noreturn]] void fail(const char* m) { throw Error(std::string("wfnt: ") + m); }
}  // namespace

uint32_t pack_utf8(char32_t c) {
  if (c < 0x80) return c;
  if (c < 0x800) return (0xC0 | c >> 6) << 8 | (0x80 | (c & 63));
  if (c < 0x10000) return (0xE0 | c >> 12) << 16 | (0x80 | (c >> 6 & 63)) << 8 | (0x80 | (c & 63));
  if (c < 0x110000) return (0xF0u | c >> 18) << 24 | (0x80 | (c >> 12 & 63)) << 16 | (0x80 | (c >> 6 & 63)) << 8 | (0x80 | (c & 63));
  return 0;
}

Font::Font(std::vector<uint8_t> blob) : blob_(std::move(blob)) {
  const size_t n = blob_.size();
  if (n < 0x18 || std::memcmp(blob_.data(), "WFNT", 4) != 0) fail("magic missing");
  bpp_ = blob_[8];
  if (bpp_ != 4 && bpp_ != 32) fail("unknown bits per pixel");
  const size_t count = le32(&blob_[0xc]), table = le32(&blob_[0x14]);
  if (table > n || count > (n - table) / 16) fail("glyph table out of range");
  glyphs_.resize(count);
  for (size_t i = 0; i < count; ++i) {
    const uint8_t* p = &blob_[table + 16 * i];
    Glyph& g = glyphs_[i];
    g = {le32(p), p[4], p[5], p[6], p[7], int8_t(p[8]), int8_t(p[9]), p[10], le32(p + 12)};
    const size_t bytes = bpp_ == 4 ? size_t((g.w + 1) / 2) * g.h : size_t(g.w) * g.h * 4;
    if (g.data_offset > n || bytes > n - g.data_offset) fail("glyph data out of range");
    if (i && glyphs_[i - 1].code >= g.code) fail("glyph table not strictly ascending");
  }
}

const Glyph* Font::find(char32_t cp) const {
  const uint32_t key = pack_utf8(cp);
  if (!key && cp) return nullptr;
  auto it = std::lower_bound(glyphs_.begin(), glyphs_.end(), key, [](const Glyph& g, uint32_t k) { return g.code < k; });
  return it != glyphs_.end() && it->code == key ? &*it : nullptr;
}

std::vector<uint8_t> Font::alpha(const Glyph& g) const {
  if (bpp_ != 4) fail("only 4-bit glyphs are decoded");
  const size_t stride = (g.w + 1) / 2;
  if (g.data_offset > blob_.size() || stride * g.h > blob_.size() - g.data_offset) fail("glyph data out of range");
  std::vector<uint8_t> out(size_t(g.w) * g.h);
  for (size_t y = 0; y < g.h; ++y)
    for (size_t x = 0; x < g.w; ++x) {
      const uint8_t b = blob_[g.data_offset + y * stride + x / 2];
      out[y * g.w + x] = uint8_t((x & 1 ? b & 15 : b >> 4) * 17);
    }
  return out;
}

std::vector<uint8_t> Font::rgba(const Glyph& g) const {
  const size_t n = size_t(g.w) * g.h;
  std::vector<uint8_t> out(n * 4, 255);
  if (bpp_ == 4) {
    const auto a = alpha(g);
    for (size_t i = 0; i < n; ++i) out[i * 4 + 3] = a[i];
    return out;
  }
  std::memcpy(out.data(), &blob_[g.data_offset], n * 4);   // red, green, blue, alpha; in range: checked by the constructor
  return out;
}

std::vector<Font> parse_file(const uint8_t* data, size_t size) {
  std::vector<Font> fonts;
  if (size >= 4 && std::memcmp(data, "WFNT", 4) == 0) { fonts.emplace_back(std::vector<uint8_t>(data, data + size)); return fonts; }
  std::vector<uint8_t> un;
  try {
    un = afp::unwrap(data, size);
    for (const auto& e : afp::parse_container(un))
      if (e.size >= 4 && std::memcmp(&un[e.offset], "WFNT", 4) == 0)
        fonts.emplace_back(std::vector<uint8_t>(un.begin() + e.offset, un.begin() + e.offset + e.size));
  } catch (const afp::Error& ex) { fail(ex.what()); }
  return fonts;
}

}  // namespace pes::wfnt
