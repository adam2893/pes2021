#include "formats/afp/afp.h"

#include <zlib.h>

#include <cstring>
#include <utility>

#include "formats/afp/byte_order.h"

namespace pes::afp {
namespace {

uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
uint32_t be32(const uint8_t* p) { return p[3] | p[2] << 8 | p[1] << 16 | uint32_t(p[0]) << 24; }
uint16_t be16(const uint8_t* p) { return uint16_t(p[1] | p[0] << 8); }

[[noreturn]] void fail(const std::string& m) { throw Error("afp: " + m); }

void need(size_t have, size_t off, size_t n, const char* what) {
  if (off > have || n > have - off) fail(std::string(what) + " out of range");
}

std::string cstr(const std::vector<uint8_t>& b, size_t off) {
  if (off >= b.size()) fail("string offset out of range");
  size_t e = off;
  while (e < b.size() && b[e]) ++e;
  if (e == b.size()) fail("unterminated string");
  return std::string(b.begin() + off, b.begin() + e);
}

// One NAMP table: header 0x1c bytes; count at +0x10, entry array pointer at +0x18; entry {hash,index,name_ptr}.
// Returns names by record index (hash is not recovered, so lookup is by scan).
std::vector<std::string> read_namp(const std::vector<uint8_t>& b, size_t o, uint32_t expect_count) {
  need(b.size(), o, 0x1c, "NAMP header");
  if (std::memcmp(&b[o], "NAMP", 4) != 0) fail("NAMP magic missing");
  const uint32_t cnt = be32(&b[o + 0x10]);
  const size_t ep = be32(&b[o + 0x18]);
  if (cnt != expect_count) fail("NAMP count differs from descriptor");
  need(b.size(), ep, size_t(cnt) * 12, "NAMP entries");
  std::vector<std::string> names(cnt);
  for (uint32_t i = 0; i < cnt; ++i) {
    const uint32_t idx = be32(&b[ep + 12 * i + 4]);
    if (idx >= cnt) fail("NAMP index out of range");
    names[idx] = cstr(b, be32(&b[ep + 12 * i + 8]));
  }
  return names;
}

struct Rgb { int r, g, b; };
// Everything rounds to the nearest: cutting off made nearly every pixel 1 darker than a graphics card shows it, some 2.
int nearest(int of, int by) { return (of + by / 2) / by; }
Rgb between(const Rgb& a, const Rgb& b, int part, int parts) {   // `part` of `parts` on the way from a to b
  const auto mix = [&](int x, int y) { return nearest((parts - part) * x + part * y, parts); };
  return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}
Rgb c565(unsigned c) { return {nearest(int(c >> 11 & 31) * 255, 31), nearest(int(c >> 5 & 63) * 255, 63), nearest(int(c & 31) * 255, 31)}; }

// Colour block of the usual order: two little-endian 565 endpoints, then the index word.
void bc1_block(const uint8_t* b, bool four_colour, Rgb out[16]) {
  const unsigned c0 = b[0] | b[1] << 8, c1 = b[2] | b[3] << 8;
  const uint32_t bits = le32(b + 4);
  const Rgb a = c565(c0), d = c565(c1);
  Rgb p[4] = {a, d, {}, {}};
  if (c0 > c1 || four_colour) {
    p[2] = between(a, d, 1, 3);
    p[3] = between(a, d, 2, 3);
  } else {
    p[2] = {(a.r + d.r) / 2, (a.g + d.g) / 2, (a.b + d.b) / 2};   // cut off as before: no picture of the menus has this form
    p[3] = {0, 0, 0};
  }
  for (int i = 0; i < 16; ++i) out[i] = p[bits >> (2 * i) & 3];
}

void bc4_block(const uint8_t* b, uint8_t out[16]) {
  const int a0 = b[0], a1 = b[1];
  int pal[8] = {a0, a1};
  if (a0 > a1) for (int i = 1; i < 7; ++i) pal[1 + i] = nearest((7 - i) * a0 + i * a1, 7);
  else { for (int i = 1; i < 5; ++i) pal[1 + i] = nearest((5 - i) * a0 + i * a1, 5); pal[6] = 0; pal[7] = 255; }
  uint64_t bits = 0;
  for (int i = 5; i >= 0; --i) bits = bits << 8 | b[2 + i];
  for (int i = 0; i < 16; ++i) out[i] = uint8_t(pal[bits >> (3 * i) & 7]);
}

std::vector<uint8_t> bc_to_rgba(const uint8_t* data, size_t size, uint32_t w, uint32_t h, bool bc3) {
  const size_t bw = (w + 3) / 4, bh = (h + 3) / 4, bs = bc3 ? 16 : 8;
  if (size < bw * bh * bs) fail("block data short");
  std::vector<uint8_t> out(size_t(w) * h * 4);
  for (size_t by = 0; by < bh; ++by)
    for (size_t bx = 0; bx < bw; ++bx) {
      uint8_t blk[16];   // stored with the bytes of every 16-bit word exchanged
      for (size_t i = 0; i < bs; ++i) blk[i] = data[((by * bw + bx) * bs + i) ^ 1];
      Rgb c[16];
      uint8_t al[16];
      if (bc3) { bc4_block(blk, al); bc1_block(blk + 8, true, c); }
      else { bc1_block(blk, false, c); for (auto& a : al) a = 255; }
      for (int i = 0; i < 16; ++i) {
        const size_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
        if (x >= w || y >= h) continue;
        uint8_t* d = &out[(y * w + x) * 4];
        d[0] = uint8_t(c[i].r); d[1] = uint8_t(c[i].g); d[2] = uint8_t(c[i].b); d[3] = al[i];
      }
    }
  return out;
}

}  // namespace

std::vector<uint8_t> unwrap(const uint8_t* d, size_t n) {
  if (n < 16 || std::memcmp(d + 3, "WESYS", 5) != 0) fail("not a WESYS wrapper");
  const uint32_t cs = le32(d + 8), us = le32(d + 12);
  if (cs > n - 16) fail("wrapper compressed length exceeds file");  // equals n-16 except font/edit_fnt (10 spare bytes)
  std::vector<uint8_t> out(us);
  uLongf got = us;
  if (uncompress(out.data(), &got, d + 16, cs) != Z_OK || got != us) fail("zlib stream bad");
  return out;
}

std::vector<ContainerEntry> parse_container(const std::vector<uint8_t>& b) {
  need(b.size(), 0, 8, "container header");
  const uint32_t n = le32(&b[0]), to = le32(&b[4]);
  need(b.size(), to, size_t(n) * 12, "container table");
  std::vector<ContainerEntry> r;
  for (uint32_t i = 0; i < n; ++i) {
    const uint8_t* e = &b[to + 12 * i];
    ContainerEntry c;
    c.offset = le32(e); c.size = le32(e + 4);
    need(b.size(), c.offset, c.size, "container payload");
    c.name = cstr(b, le32(e + 8));
    r.push_back(std::move(c));
  }
  return r;
}

std::vector<uint8_t> lzss_decode(const uint8_t* src, size_t n) {
  uint8_t ring[4096] = {};
  unsigned wp = 4078;
  std::vector<uint8_t> out;
  size_t i = 0;
  while (i < n) {
    const unsigned fl = src[i++];
    for (int bit = 0; bit < 8; ++bit) {
      if (i >= n) break;
      if (fl >> bit & 1) {
        const uint8_t c = src[i++];
        out.push_back(c); ring[wp] = c; wp = (wp + 1) & 4095;
      } else {
        if (i + 1 >= n) break;
        const unsigned b0 = src[i], b1 = src[i + 1];
        i += 2;
        const unsigned pos = b0 | (b1 & 0xf0) << 4, len = (b1 & 15) + 3;
        for (unsigned k = 0; k < len; ++k) {
          const uint8_t c = ring[(pos + k) & 4095];
          out.push_back(c); ring[wp] = c; wp = (wp + 1) & 4095;
        }
      }
    }
  }
  return out;
}

std::vector<uint8_t> bc1_to_rgba(const uint8_t* d, size_t n, uint32_t w, uint32_t h) { return bc_to_rgba(d, n, w, h, false); }
std::vector<uint8_t> bc3_to_rgba(const uint8_t* d, size_t n, uint32_t w, uint32_t h) { return bc_to_rgba(d, n, w, h, true); }

void exchange_bytes(std::vector<uint8_t>& words) {
  for (size_t i = 0; i + 1 < words.size(); i += 2) std::swap(words[i], words[i + 1]);
}

bool is_string_start(const std::vector<uint8_t>& p, size_t off) {
  return off < p.size() && (off == 0 || p[off - 1] == 0) && p[off] != 0 && p[off] < 127;
}

std::span<const uint8_t> Package::span(size_t off, size_t n) const {
  need(bytes_.size(), off, n, "span");
  return {bytes_.data() + off, n};
}

Package::Package(std::vector<uint8_t> t) : bytes_(std::move(t)) {
  need(bytes_.size(), 0, 0x6c, "TXP2 header");
  if (std::memcmp(bytes_.data(), "TXP2", 4) != 0) fail("TXP2 magic missing");
  // Descriptors {count, data_offset, namp_offset}: s0 0x18, s1 0x24, s2 0x30, s3 0x3c, s4 0x4c, s5 0x58.
  static const size_t at[6] = {0x18, 0x24, 0x30, 0x3c, 0x4c, 0x58};
  uint32_t cnt[6], data[6], namp[6];
  std::vector<std::string> names[6];
  for (int s = 0; s < 6; ++s) {
    cnt[s] = be32(&bytes_[at[s]]); data[s] = be32(&bytes_[at[s] + 4]); namp[s] = be32(&bytes_[at[s] + 8]);
    section_count[s] = cnt[s];
    names[s] = read_namp(bytes_, namp[s], cnt[s]);
  }
  // Records {name_ptr, size, ptr} for sections 0, 4, 5.
  auto rec = [&](int s, uint32_t i, std::string& name, size_t& size, size_t& ptr) {
    need(bytes_.size(), size_t(data[s]) + 12 * size_t(i), 12, "record");
    const uint8_t* r = &bytes_[data[s] + 12 * size_t(i)];
    name = cstr(bytes_, be32(r)); size = be32(r + 4); ptr = be32(r + 8);
    need(bytes_.size(), ptr, size, "record payload");
  };
  for (uint32_t i = 0; i < cnt[0]; ++i) {
    TextureRecord r; rec(0, i, r.name, r.record_size, r.blob_offset); texture_records.push_back(std::move(r));
  }
  for (uint32_t i = 0; i < cnt[1]; ++i) {  // 10-byte records, five u16
    need(bytes_.size(), size_t(data[1]) + 10 * size_t(i), 10, "plate");
    Plate p; p.name = names[1][i];
    for (int k = 0; k < 5; ++k) p.f[k] = be16(&bytes_[data[1] + 10 * size_t(i) + 2 * k]);
    plates.push_back(std::move(p));
  }
  for (uint32_t i = 0; i < cnt[5]; ++i) {
    Shape s; rec(5, i, s.name, s.size, s.offset); shapes.push_back(std::move(s));
  }
  for (uint32_t i = 0; i < cnt[4]; ++i) {
    Movie m; rec(4, i, m.name, m.size, m.offset);
    if (m.size < 0x40) fail("movie header short");
    if (be32(&bytes_[m.offset]) == kSmallFirst) {
      exchange_movie({bytes_.data() + m.offset, m.size});
      m.scripts_small_first = true;
    }
    const uint8_t* h = &bytes_[m.offset];
    m.magic = be32(h); m.width = be32(h + 0x10); m.height = be32(h + 0x14);
    m.tag_begin = be32(h + 0x24); m.tag_end = be32(h + 0x30); m.blob_size = be32(h + 0x34);
    need(m.size, m.tag_begin, 0x18, "tag preamble");
    const size_t first = size_t(m.tag_begin) + be32(h + m.tag_begin + 0x14);
    if (first > m.tag_end || m.tag_end > m.size) fail("tag range bad");
    size_t p = first;
    while (p < m.tag_end) {
      need(m.tag_end, p, 4, "tag word");
      const uint32_t w = be32(h + p);
      Tag tg; tg.id = w >> 22; tg.size = w & 0x3fffff; tg.offset = m.offset + p + 4;
      if (size_t(tg.size) + 4 > m.tag_end - p) fail("tag overruns stream");
      m.tags.push_back(tg);
      p += (size_t(tg.size) + 4 + 3) & ~size_t(3);
    }
    if (p != m.tag_end) fail("tag stream does not end at B");
    movies.push_back(std::move(m));
  }
}

std::vector<uint8_t> Package::name_blob(const Movie& m) const {
  const size_t b = m.offset + m.tag_end;
  need(bytes_.size(), b, m.blob_size, "name blob");
  std::vector<uint8_t> o(m.blob_size);
  for (size_t i = 0; i < o.size(); ++i) o[i] = uint8_t(bytes_[b + i] - i - 0x80);
  return o;
}

Texture Package::decode_texture(size_t idx, bool keep_bc3) const {
  const TextureRecord& r = texture_records.at(idx);
  need(r.record_size, 0, 8, "texture blob header");
  const uint8_t* p = &bytes_[r.blob_offset];
  const uint32_t us = be32(p), cs = be32(p + 4);
  if (size_t(cs) + 8 > r.record_size) fail("texture compressed size too big");
  const std::vector<uint8_t> t = lzss_decode(p + 8, cs);
  if (t.size() != us) fail("texture decoded length mismatch");
  if (t.size() < 0x40 || std::memcmp(t.data(), "TXDT", 4) != 0) fail("TXDT magic missing");
  if (be32(&t[0xc]) != t.size()) fail("TXDT size field mismatch");
  Texture o;
  o.name = r.name; o.width = be16(&t[0x10]); o.height = be16(&t[0x12]);
  o.format_word = be32(&t[0x14]); o.format = o.format_word & 0xff;
  const uint8_t* px = t.data() + 0x40;
  const size_t n = t.size() - 0x40, npix = size_t(o.width) * o.height;
  switch (o.format) {
    case 0x15:
      if (n != npix * 4) fail("0x15 size mismatch");
      o.rgba.resize(n);
      for (size_t i = 0; i < npix; ++i) {  // stored A,R,G,B
        o.rgba[4 * i] = px[4 * i + 1]; o.rgba[4 * i + 1] = px[4 * i + 2];
        o.rgba[4 * i + 2] = px[4 * i + 3]; o.rgba[4 * i + 3] = px[4 * i];
      }
      break;
    case 0x16: o.rgba = bc1_to_rgba(px, n, o.width, o.height); break;
    case 0x18:
    case 0x1a:
      if (!keep_bc3) { o.rgba = bc3_to_rgba(px, n, o.width, o.height); break; }
      if (const size_t blocks = (npix + 15) / 16; o.width % 4 || o.height % 4 || n < blocks * 16) fail("block data short");
      else o.bc3.assign(px, px + blocks * 16);
      exchange_bytes(o.bc3);
      break;
    default: fail("unknown texture format");
  }
  return o;
}

}  // namespace pes::afp
