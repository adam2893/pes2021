#include "formats/ftex/ftex.h"

#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <string>

namespace pes::ftex {
namespace {

constexpr uint64_t kMaxFrame = 256ull << 20;   // per mip level
constexpr uint64_t kMaxTotal = 512ull << 20;   // whole texture

struct Rd {
  const uint8_t* p;
  size_t n;
  uint16_t u16(size_t o) const { return uint16_t(p[o] | p[o + 1] << 8); }
  uint32_t u32(size_t o) const { return uint32_t(p[o]) | uint32_t(p[o + 1]) << 8 | uint32_t(p[o + 2]) << 16 | uint32_t(p[o + 3]) << 24; }
};

struct FmtInfo { PixelFormat f; uint32_t block_px, block_bytes; };
bool lookup(uint32_t id, FmtInfo& out) {
  switch (id) {
    case 0: out = {PixelFormat::BGRA8, 1, 4}; return true;
    case 1: out = {PixelFormat::R8, 1, 1}; return true;
    case 2: out = {PixelFormat::BC1, 4, 8}; return true;
    case 3: out = {PixelFormat::BC2, 4, 16}; return true;
    case 4: out = {PixelFormat::BC3, 4, 16}; return true;
    case 8: out = {PixelFormat::BC4, 4, 8}; return true;
    case 9: out = {PixelFormat::BC5, 4, 16}; return true;
    case 10: out = {PixelFormat::BC6H, 4, 16}; return true;
    case 11: out = {PixelFormat::BC7, 4, 16}; return true;
    case 12: out = {PixelFormat::RGBA16F, 1, 8}; return true;
    case 13: out = {PixelFormat::RGBA32F, 1, 16}; return true;
    case 14: out = {PixelFormat::RGB10A2, 1, 4}; return true;
    case 15: out = {PixelFormat::RG11B10F, 1, 4}; return true;
    default: return false;
  }
}
FmtInfo info(PixelFormat f) {
  FmtInfo i{};
  for (uint32_t id = 0; id < 16; ++id) if (lookup(id, i) && i.f == f) return i;
  return i;
}

// Inflate src into dst (capacity cap). Output beyond cap is dropped. Returns bytes written.
size_t inflate_capped(const uint8_t* src, size_t n, uint8_t* dst, size_t cap) {
  z_stream s{};
  if (inflateInit(&s) != Z_OK) throw Error("ftex: zlib init failed");
  s.next_in = const_cast<uint8_t*>(src);
  s.avail_in = uInt(n);
  s.next_out = dst;
  s.avail_out = uInt(cap);
  int r = inflate(&s, Z_FINISH);
  size_t out = cap - s.avail_out;
  inflateEnd(&s);
  if (r == Z_STREAM_END || (r == Z_BUF_ERROR && s.avail_out == 0)) return out;
  throw Error("ftex: zlib decompression failed");
}

std::vector<uint8_t> read_frame(const Rd& in, uint64_t off, uint32_t chunks, uint32_t usize, uint32_t csize, size_t expect) {
  std::vector<uint8_t> out(expect, 0);  // zero padded; truncated to expect
  if (off > in.n) throw Error("ftex: image offset past end");
  if (chunks == 0) {
    if (csize == 0) {
      if (usize > in.n - off) throw Error("ftex: image data past end");
      std::memcpy(out.data(), in.p + off, std::min<size_t>(usize, expect));
    } else {
      if (csize > in.n - off) throw Error("ftex: image data past end");
      inflate_capped(in.p + off, csize, out.data(), expect);
    }
    return out;
  }
  if (uint64_t(chunks) * 8 > in.n - off) throw Error("ftex: chunk table past end");
  size_t pos = 0;
  for (uint32_t i = 0; i < chunks && pos < expect; ++i) {
    const size_t h = size_t(off) + i * 8;
    const uint32_t cs = in.u16(h), us = in.u16(h + 2), at = in.u32(h + 4), co = at & 0x7fffffffu;
    if (uint64_t(co) + cs > in.n - off) throw Error("ftex: chunk past end");
    const uint8_t* src = in.p + off + co;
    if (const bool stored = at >> 31 && cs == us; !stored) {   // a packed chunk can be as long as a stored one
      // The last chunk may overshoot the level size (output is clamped to `expect`); others must match `us`.
      const size_t got = inflate_capped(src, cs, out.data() + pos, expect - pos);
      // us is a u16: a 64 KiB chunk is stored as 0 (seen in the real kit textures)
      if (got != std::min<size_t>(us ? us : 65536u, expect - pos)) throw Error("ftex: chunk inflated size differs from declared size");
      pos += got;
    } else {
      const size_t k = std::min<size_t>(cs, expect - pos);
      std::memcpy(out.data() + pos, src, k);
      pos += k;
    }
  }
  return out;
}

}  // namespace

uint64_t mip_size(PixelFormat f, uint32_t w, uint32_t h, uint32_t d, uint32_t level) {
  const FmtInfo i = info(f);
  auto sh = [&](uint32_t v) { return level >= 32 ? 1u : std::max(v >> level, 1u); };
  const uint64_t wb = (sh(w) + i.block_px - 1) / i.block_px, hb = (sh(h) + i.block_px - 1) / i.block_px;
  return wb * hb * sh(d) * i.block_bytes;
}

Texture parse(const uint8_t* data, size_t size) {
  if (size < 64) throw Error("ftex: incomplete header");
  const Rd in{data, size};
  if (std::memcmp(data, "FTEX", 4) != 0) throw Error("ftex: bad signature");
  Texture t;
  uint32_t vbits = in.u32(4);
  std::memcpy(&t.version, &vbits, 4);
  if (!(t.version >= 2.025f && t.version <= 2.045f)) throw Error("ftex: unsupported version");
  t.raw_format = in.u16(8);
  FmtInfo fi;
  if (!lookup(t.raw_format, fi)) throw Error("ftex: unsupported pixel format " + std::to_string(t.raw_format));
  t.format = fi.f;
  t.width = in.u16(10);
  t.height = in.u16(12);
  t.depth = in.u16(14);
  t.mip_count = data[16];
  t.texture_type = in.u32(28);
  if (data[32] != 0) throw Error("ftex: .ftexs side files not supported");
  if (t.mip_count == 0) throw Error("ftex: zero mip count");
  t.cube = (t.texture_type & 4) != 0;
  if (t.cube && t.depth > 1) throw Error("ftex: cube map with depth");
  if (t.texture_type & 0x10) t.layers = std::max<uint32_t>(1, in.u16(34));
  if (t.layers > 1 && (t.cube || t.depth > 1)) throw Error("ftex: layers of cubes or of depth");
  const uint32_t faces = t.cube ? 6 : t.layers;
  const uint32_t depth = t.cube || t.depth < 1 ? 1 : t.depth;
  if (t.depth == 0) t.depth = 1;

  const uint64_t frames = uint64_t(faces) * t.mip_count;
  if (64 + frames * 16 > size) throw Error("ftex: mip table past end");
  uint64_t total = 0;
  t.mips.reserve(frames);
  for (uint32_t k = 0; k < frames; ++k) {
    const size_t h = 64 + size_t(k) * 16;
    const uint32_t level = k % t.mip_count;
    if (data[h + 13] != 0) throw Error("ftex: .ftexs side files not supported");
    if (data[h + 12] != level) throw Error("ftex: unexpected mip index");
    const uint64_t expect = mip_size(t.format, t.width, t.height, depth, level);
    total += expect;
    if (expect > kMaxFrame || total > kMaxTotal) throw Error("ftex: texture too large");
    t.mips.push_back(read_frame(in, in.u32(h), in.u16(h + 14), in.u32(h + 4), in.u32(h + 8), size_t(expect)));
  }
  return t;
}

std::vector<uint8_t> to_dds(const Texture& t) {
  std::vector<uint8_t> o;
  auto w32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(uint8_t(v >> (8 * i))); };
  auto pad = [&](size_t n) { o.insert(o.end(), n, 0); };
  const bool cube = t.cube, vol = !cube && t.depth > 1;
  const uint32_t ddsDepth = vol ? t.depth : 1;
  if (t.mips.empty()) throw Error("ftex: no mips");
  uint32_t flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000;
  uint32_t caps1 = 0x1000 | 0x8 | 0x400000, caps2 = 0;
  if (cube) { caps2 |= 0xfe00; }
  if (vol) { flags |= 0x800000; caps2 |= 0x200000; }
  uint32_t pitch, pfFlags = 0x4, fourcc = 0, bits = 0, masks[4] = {0, 0, 0, 0}, dxgi = 0;
  const uint32_t dim = vol ? 4 : 3;
  auto cc = [](const char* s) { return uint32_t(s[0]) | uint32_t(s[1]) << 8 | uint32_t(s[2]) << 16 | uint32_t(s[3]) << 24; };
  switch (t.format) {
    case PixelFormat::BGRA8:
      pitch = 4 * t.width; flags |= 0x8; pfFlags = 0x41; bits = 32;
      masks[0] = 0x00ff0000; masks[1] = 0x0000ff00; masks[2] = 0x000000ff; masks[3] = 0xff000000;
      break;
    case PixelFormat::BC1: fourcc = cc("DXT1"); break;
    case PixelFormat::BC2: fourcc = cc("DXT3"); break;
    case PixelFormat::BC3: fourcc = cc("DXT5"); break;
    case PixelFormat::R8: dxgi = 61; break;
    case PixelFormat::BC4: dxgi = 80; break;
    case PixelFormat::BC5: dxgi = 83; break;
    case PixelFormat::BC6H: dxgi = 95; break;
    case PixelFormat::BC7: dxgi = 98; break;
    case PixelFormat::RGBA16F: dxgi = 10; break;
    case PixelFormat::RGBA32F: dxgi = 2; break;
    case PixelFormat::RGB10A2: dxgi = 24; break;
    case PixelFormat::RG11B10F: dxgi = 26; break;
  }
  if (dxgi) fourcc = cc("DX10");
  if (t.format != PixelFormat::BGRA8) { pitch = uint32_t(t.mips[0].size()); flags |= 0x80000; }

  size_t total = 128 + (dxgi ? 20 : 0);
  for (const auto& m : t.mips) total += m.size();
  o.reserve(total);
  w32(cc("DDS ")); w32(124); w32(flags); w32(t.height); w32(t.width); w32(pitch); w32(ddsDepth); w32(t.mip_count);
  pad(44);
  w32(32); w32(pfFlags); w32(fourcc); w32(bits); for (uint32_t m : masks) w32(m);
  w32(caps1); w32(caps2); pad(12);
  if (dxgi) { w32(dxgi); w32(dim); w32(cube ? 4 : 0); w32(t.layers); w32(0); }
  for (const auto& m : t.mips) o.insert(o.end(), m.begin(), m.end());
  return o;
}

}  // namespace pes::ftex
