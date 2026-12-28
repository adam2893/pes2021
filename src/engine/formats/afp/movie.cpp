#include "formats/afp/movie.h"

#include <cstring>

namespace pes::afp {
namespace {

uint32_t be32(const uint8_t* p) { return p[3] | p[2] << 8 | p[1] << 16 | uint32_t(p[0]) << 24; }
uint16_t be16(const uint8_t* p) { return uint16_t(p[1] | p[0] << 8); }
int32_t bes32(const uint8_t* p) { return int32_t(be32(p)); }
int16_t bes16(const uint8_t* p) { return int16_t(be16(p)); }
float bef(const uint8_t* p) { const uint32_t u = be32(p); float f; std::memcpy(&f, &u, 4); return f; }

[[noreturn]] void fail(const std::string& m) { throw Error("afp movie: " + m); }
void need(size_t have, size_t off, size_t n, const char* what) {
  if (off > have || n > have - off) fail(std::string(what) + " out of range");
}

// Walks tags [b, e) of buf: {u32 id<<22 | size, payload, pad to 4}. Throws unless it ends exactly at e.
template <class F> void walk(std::span<const uint8_t> buf, size_t b, size_t e, F&& f) {
  size_t p = b;
  while (p < e) {
    need(e, p, 4, "tag word");
    const uint32_t w = be32(&buf[p]), sz = w & 0x3fffff;
    if (size_t(sz) + 4 > e - p) fail("tag overruns");
    f(w >> 22, buf.subspan(p + 4, sz));
    p += (size_t(sz) + 4 + 3) & ~size_t(3);
  }
  if (p != e) fail("tag walk does not end at the range end");
}

constexpr double kQ10 = 1024.0, kQ15 = 32768.0;

}  // namespace

Command parse_command(std::span<const uint8_t> pl) {
  need(pl.size(), 0, 8, "command header");
  Command c;
  c.flags = be32(&pl[0]); c.depth = be16(&pl[4]); c.end = be16(&pl[6]);
  size_t o = 8;
  auto take = [&](size_t n) { need(pl.size(), o, n, "command field"); const uint8_t* p = &pl[o]; o += n; return p; };
  if (c.has(1)) { auto p = take(4); c.char_id = be16(p); c.name_off = be16(p + 2); }
  // One shared word for bits 4, 6 and 17, present only with bit 5 (267,868 of 267,868 dt11 commands size-exact).
  if (c.has(5) && (c.has(4) || c.has(6) || c.has(17))) c.raw_word = be32(take(4));
  if (c.has(8)) { auto p = take(8); c.sx = bes32(p) / kQ10; c.sy = bes32(p + 4) / kQ10; }
  if (c.has(9)) { auto p = take(8); c.rb = bes32(p) / kQ10; c.rc = bes32(p + 4) / kQ10; }
  if (c.has(10)) { auto p = take(8); c.x = bes32(p) / 20.0; c.y = bes32(p + 4) / 20.0; }
  if (c.has(12)) { auto p = take(8); c.raw12[0] = be32(p); c.raw12[1] = be32(p + 4); }
  if (c.has(13)) std::memcpy(c.mul, take(4), 4);
  if (c.has(14)) std::memcpy(c.add, take(4), 4);
  if (c.has(18)) { auto p = take(4); c.sx = bes16(p) / kQ15; c.sy = bes16(p + 2) / kQ15; }
  if (c.has(19)) { auto p = take(4); c.rb = bes16(p) / kQ15; c.rc = bes16(p + 2) / kQ15; }
  c.trailing = pl.size() - o;
  return c;
}

void merge_modify(Command& s, const Command& m) {
  // bit 2: transform present, absent terms go back to neutral: the last step of a movement to 0 or of a scaling to 1
  // has the bit and no number (..., 1.15, 0.30, none).
  if (m.has(2) || m.has(8) || m.has(18)) { s.sx = m.sx; s.sy = m.sy; }
  if (m.has(2) || m.has(9) || m.has(19)) { s.rb = m.rb; s.rc = m.rc; }
  if (m.has(2) || m.has(10)) { s.x = m.x; s.y = m.y; }
  // bit 3: colour transform present, absent terms reset to identity (probable). Without bit 3 keep the terms.
  if (m.has(3) || m.has(13)) std::memcpy(s.mul, m.mul, 4);
  if (m.has(3) || m.has(14)) std::memcpy(s.add, m.add, 4);
  s.end = m.end;  // modify commands repeat B (233,717 of 233,717)
}

std::string Timeline::name_at(uint16_t off) const {
  if (!is_string_start(names, off)) return "";
  size_t e = off;
  while (e < names.size() && names[e]) ++e;
  return std::string(names.begin() + off, names.begin() + e);
}

Timeline load_timeline(const Package& pkg, const Movie& m) {
  Timeline t;
  const auto mv = pkg.span(m.offset, m.size);
  need(mv.size(), m.tag_begin, 0x18, "pre-A words");
  t.root_frames = be32(&mv[m.tag_begin + 4]);
  t.names = pkg.name_blob(m);
  const size_t ft = m.tag_begin + size_t(be32(&mv[m.tag_begin + 0x10]));
  need(mv.size(), ft, size_t(t.root_frames) * 4, "root frame table");
  if (ft + size_t(t.root_frames) * 4 > m.tag_begin + size_t(be32(&mv[m.tag_begin + 0x14]))) fail("root frame table overlaps the tags");
  t.root_clip.frame_count = t.root_frames;
  // Root label table: offset at pre-A +0x0c, running up to the frame table (count not stored; every entry's frame <
  // root_frames and its name a string start on the dt11 corpus).
  const size_t at = m.tag_begin + size_t(be32(&mv[m.tag_begin + 0xc]));
  if (at > ft) fail("root label table after the frame table");
  for (size_t o = at; o + 4 <= ft; o += 4) t.root_clip.labels.push_back({be16(&mv[o]), be16(&mv[o + 2]), t.name_at(be16(&mv[o + 2]))});
  for (uint32_t i = 0; i < t.root_frames; ++i) {
    const Clip::Frame f{be16(&mv[ft + 4 * i]), be16(&mv[ft + 4 * i + 2])};
    if (f.first_child > m.tags.size() || (i && f.first_child < t.root_clip.frames.back().first_child)) fail("root frame table index");
    t.root_clip.frames.push_back(f);
  }
  for (const auto& tg : m.tags) {
    const auto pl = pkg.span(tg.offset, tg.size);
    t.root_clip.children.push_back({tg.id, pl});
    if (tg.id == 0x7f) {
      t.root.push_back(parse_command(pl));
    } else if (tg.id == 0x83) {
      if (pl.size() != 8) fail("0x83 size");
      t.char_names[be16(&pl[4])] = t.name_at(be16(&pl[6]));
    } else if (tg.id == 0x79) {
      need(pl.size(), 0, 0x20, "clip header");
      Clip c;
      c.id = be16(&pl[2]);
      const uint32_t n1 = be32(&pl[8]);
      c.frame_count = be32(&pl[0xc]);
      const size_t o1 = 8 + size_t(be32(&pl[0x14])), o2 = 8 + size_t(be32(&pl[0x18])), o3 = 8 + size_t(be32(&pl[0x1c]));
      need(pl.size(), o1, size_t(n1) * 4, "clip table 1");
      need(pl.size(), o2, size_t(c.frame_count) * 4, "clip frame table");
      for (uint32_t i = 0; i < n1; ++i) c.labels.push_back({be16(&pl[o1 + 4 * i]), be16(&pl[o1 + 4 * i + 2]), t.name_at(be16(&pl[o1 + 4 * i + 2]))});
      for (uint32_t i = 0; i < c.frame_count; ++i) c.frames.push_back({be16(&pl[o2 + 4 * i]), be16(&pl[o2 + 4 * i + 2])});
      walk(pl, o3, pl.size(), [&](uint32_t id, std::span<const uint8_t> p) { c.children.push_back({id, p}); });
      for (const auto& f : c.frames)
        if (f.first_child > c.children.size()) fail("frame child index");
      t.clips[c.id] = std::move(c);
    }
  }
  return t;
}

std::map<uint16_t, Placed> display_list(const Clip& c, uint32_t f) {
  std::map<uint16_t, Placed> dl;
  const uint32_t nf = uint32_t(c.frames.size());
  if (!nf) return dl;
  if (f >= nf) f = nf - 1;
  for (uint32_t g = 0; g <= f; ++g) {
    const size_t lo = c.frames[g].first_child, hi = g + 1 < nf ? c.frames[g + 1].first_child : c.children.size();
    for (size_t i = lo; i < hi && i < c.children.size(); ++i) {
      if (c.children[i].tag != 0x7f) continue;
      const Command cmd = parse_command(c.children[i].payload);
      if (cmd.place()) {
        dl[cmd.depth] = {cmd, uint16_t(g)};
      } else if (auto it = dl.find(cmd.depth); it != dl.end()) {
        merge_modify(it->second.state, cmd);
      }
    }
  }
  for (auto it = dl.begin(); it != dl.end();) it = f >= it->second.state.end ? dl.erase(it) : std::next(it);
  return dl;
}

std::map<uint32_t, ShapeGeom> decode_shapes(const Package& pkg, const std::string& movie) {
  std::map<uint32_t, ShapeGeom> out;
  const std::string prefix = movie + "_shape";
  for (const auto& s : pkg.shapes) {
    if (s.name.rfind(prefix, 0) != 0) continue;
    const uint32_t n = uint32_t(std::stoul(s.name.substr(prefix.size())));
    const auto b = pkg.span(s.offset, s.size);
    need(b.size(), 0, 0x34, "shape header");
    ShapeGeom g;
    const uint32_t nv = be32(&b[0x14]) >> 16, vo = be32(&b[0x20]);
    need(b.size(), vo, size_t(nv) * 8, "shape vertices");
    for (uint32_t i = 0; i < 2 * nv; ++i) g.xy.push_back(bef(&b[vo + 4 * i]));
    if (const uint32_t co = be32(&b[0x28])) {
      const uint32_t nc = be32(&b[0x18]) >> 16;
      need(b.size(), co, size_t(nc) * 4, "shape vertex colours");
      for (uint32_t i = 0; i < nc; ++i) g.vertex_colour.push_back(be32(&b[co + 4 * i]));
    }
    const size_t bo = be32(&b[0x30]);
    need(b.size(), bo, 0x10, "shape block");
    const uint32_t ni = be32(&b[bo + 4]) >> 16, io = be32(&b[bo + 0xc]);
    g.colour = be32(&b[bo + 8]);
    need(b.size(), io, size_t(ni) * 2, "shape indices");
    for (uint32_t i = 0; i < ni; ++i) {
      const uint16_t v = be16(&b[io + 2 * i]);
      if (v >= nv) fail("shape index out of range");
      g.index.push_back(v);
    }
    out[n] = std::move(g);
  }
  return out;
}

std::map<std::string, size_t> plate_index(const Package& pkg) {
  std::map<std::string, size_t> r;
  for (size_t i = 0; i < pkg.plates.size(); ++i) {
    std::string n = pkg.plates[i].name;
    for (char& ch : n) if (ch == '-') ch = '_';
    r.emplace(n, i);
  }
  return r;
}

}  // namespace pes::afp
