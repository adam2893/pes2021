// Renders AFP menu movies from the user's install to a PNG (offline research tool; output stays in private-reference).
// usage: afp_render <out.png> [--frame N] [--scale S] [--clamp] [--label-stops] [--play LABEL ...] [--size WxH] [--bg RRGGBBAA (default opaque black)]
//          --layer <pkg path>:<movie>[:<ext pkg path>,...][@x,y] ...   (composited in order, top-left at x,y stage px)
//          --text <font pkg path>:<x>:<baseline>:<RRGGBBAA>:<utf-8 string> ...
//          --slot <instance name>=<pkg path>:<movie>[:<ext pkg path>,...] ...   (movie drawn in place of the named instance)
//        afp_render --labels <pkg path>:<movie>   (lists every clip: id, frames, labels with frame and the 0x83 name of the clip)
// Files are read from dt11_x64.cpk, else dt00_x64.cpk, under $PES_DATA.
#include <zlib.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <string>
#include <vector>

#include "formats/afp/afp.h"
#include "formats/cpk/cpk.h"
#include "formats/wfnt/wfnt.h"
#include "ui/compositor.h"
#include "ui/text.h"

namespace afp = pes::afp;

static std::vector<pes::cpk::Archive> g_cpk;

static std::vector<uint8_t> read_file(const std::string& path) {
  for (const auto& a : g_cpk)
    for (const auto& e : a.entries())
      if (e.path() == path) return a.extract(e);
  throw std::runtime_error("not found: " + path);
}

static afp::Package load_package(const std::string& path) {
  const auto raw = read_file(path);
  const auto un = afp::unwrap(raw.data(), raw.size());
  for (const auto& ce : afp::parse_container(un))
    if (ce.size >= 4 && std::memcmp(&un[ce.offset], "TXP2", 4) == 0)
      return afp::Package(std::vector<uint8_t>(un.begin() + ce.offset, un.begin() + ce.offset + ce.size));
  throw std::runtime_error("no TXP2 in " + path);
}

static void write_png(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
  std::vector<uint8_t> raw;
  raw.reserve(size_t(h) * (w * 4 + 1));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    raw.insert(raw.end(), rgba.begin() + size_t(y) * w * 4, rgba.begin() + size_t(y + 1) * w * 4);
  }
  uLongf zn = compressBound(uLong(raw.size()));
  std::vector<uint8_t> z(zn);
  if (compress2(z.data(), &zn, raw.data(), uLong(raw.size()), 6) != Z_OK) throw std::runtime_error("zlib");
  z.resize(zn);
  std::ofstream o(path, std::ios::binary);
  auto be = [&](uint32_t v) { const uint8_t b[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; o.write((const char*)b, 4); };
  auto chunk = [&](const char* type, const std::vector<uint8_t>& d) {
    be(uint32_t(d.size()));
    std::vector<uint8_t> td(type, type + 4);
    td.insert(td.end(), d.begin(), d.end());
    o.write((const char*)td.data(), std::streamsize(td.size()));
    be(uint32_t(crc32(0, td.data(), uInt(td.size()))));
  };
  o.write("\x89PNG\r\n\x1a\n", 8);
  std::vector<uint8_t> ih(13);
  for (int i = 0; i < 4; ++i) { ih[i] = uint8_t(w >> (24 - 8 * i)); ih[4 + i] = uint8_t(h >> (24 - 8 * i)); }
  ih[8] = 8; ih[9] = 6;
  chunk("IHDR", ih); chunk("IDAT", z); chunk("IEND", {});
}

static std::vector<std::string> split(const std::string& s, char c, size_t max_parts) {
  std::vector<std::string> r;
  size_t p = 0;
  while (r.size() + 1 < max_parts) {
    const size_t q = s.find(c, p);
    if (q == std::string::npos) break;
    r.push_back(s.substr(p, q - p));
    p = q + 1;
  }
  r.push_back(s.substr(p));
  return r;
}

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (argc < 2 || !data) { std::fprintf(stderr, "usage: see source header; needs PES_DATA\n"); return 2; }
  try {
    for (const char* cn : {"dt11_x64", "dt00_x64"}) g_cpk.push_back(pes::cpk::Archive::open(std::string(data) + "/" + cn + ".cpk"));
    if (std::string(argv[1]) == "--labels" && argc == 3) {
      const auto parts = split(argv[2], ':', 2);
      const afp::Package pk = load_package(parts.at(0));
      for (const auto& m : pk.movies) {
        if (m.name != parts.at(1)) continue;
        const auto tl = afp::load_timeline(pk, m);
        auto dump = [&](const char* who, const afp::Clip& c) {
          std::printf("%s frames %zu", who, c.frames.size());
          for (const auto& l : c.labels) std::printf(" %u:%s", l.frame, l.name.c_str());
          std::printf("\n");
        };
        dump("root", tl.root_clip);
        for (const auto& [id, c] : tl.clips) {
          const auto nm = tl.char_names.find(id);
          const std::string who = "clip " + std::to_string(id) + " " + (nm == tl.char_names.end() ? std::string("-") : nm->second);
          dump(who.c_str(), c);
        }
        return 0;
      }
      throw std::runtime_error("movie not found: " + parts.at(1));
    }
    pes::ui::RenderOptions opt;
    int W = 1920, H = 1080;
    uint32_t bg = 0x000000FF;
    std::vector<std::string> layers, texts, slots;
    for (int i = 2; i < argc; ++i) {
      const std::string a = argv[i];
      auto next = [&]() -> std::string { if (i + 1 >= argc) throw std::runtime_error("missing value for " + a); return argv[++i]; };
      if (a == "--frame") opt.frame = uint32_t(std::stoul(next()));
      else if (a == "--scale") opt.scale = std::stod(next());
      else if (a == "--clamp") opt.loop = false;
      else if (a == "--label-stops") opt.label_stops = true;
      else if (a == "--play") { opt.label_stops = true; opt.play.push_back(next()); }
      else if (a == "--bg") bg = uint32_t(std::stoul(next(), nullptr, 16));
      else if (a == "--size") { auto v = split(next(), 'x', 2); W = std::stoi(v[0]); H = std::stoi(v[1]); }
      else if (a == "--layer") layers.push_back(next());
      else if (a == "--text") texts.push_back(next());
      else if (a == "--slot") slots.push_back(next());
      else throw std::runtime_error("unknown option " + a);
    }
    const int CW = int(W * opt.scale), CH = int(H * opt.scale);
    std::vector<uint8_t> out(size_t(CW) * CH * 4);
    for (size_t i = 0; i < out.size(); ++i) out[i] = uint8_t(bg >> (24 - 8 * (i % 4)));
    std::deque<afp::Package> keep;
    for (const auto& S : slots) {
      const auto eq = S.find('=');
      if (eq == std::string::npos) throw std::runtime_error("bad slot " + S);
      auto parts = split(S.substr(eq + 1), ':', 3);
      if (parts.size() < 2) throw std::runtime_error("bad slot " + S);
      pes::ui::Slot sl;
      sl.pkg = &keep.emplace_back(load_package(parts[0]));
      sl.movie = parts[1];
      if (parts.size() == 3)
        for (const auto& e : split(parts[2], ',', 64)) sl.external.push_back(&keep.emplace_back(load_package(e)));
      opt.slots[S.substr(0, eq)] = sl;
    }
    for (const auto& L : layers) {
      std::string spec = L;
      int ox = 0, oy = 0;
      if (auto at = spec.rfind('@'); at != std::string::npos) {
        auto xy = split(spec.substr(at + 1), ',', 2); ox = std::stoi(xy[0]); oy = std::stoi(xy[1]); spec = spec.substr(0, at);
      }
      auto parts = split(spec, ':', 3);
      if (parts.size() < 2) throw std::runtime_error("bad layer " + L);
      const afp::Package& pk = keep.emplace_back(load_package(parts[0]));
      pes::ui::RenderOptions o = opt;
      if (parts.size() == 3)
        for (const auto& e : split(parts[2], ',', 64)) o.external.push_back(&keep.emplace_back(load_package(e)));
      const afp::Movie* mv = nullptr;
      for (const auto& m : pk.movies) if (m.name == parts[1]) mv = &m;
      if (!mv) throw std::runtime_error("movie not found: " + parts[1]);
      pes::ui::RenderStats st;
      const auto cv = pes::ui::render_movie(pk, *mv, o, &st);
      const auto px = cv.rgba8();
      std::printf("%s %ux%u: plates %d shapes %d clips %d hidden %d slots %d unresolved %d\n", parts[1].c_str(), mv->width, mv->height,
                  st.plates, st.shapes, st.clips, st.hidden_shapes, st.slots, st.unresolved);
      const int X0 = int(ox * opt.scale), Y0 = int(oy * opt.scale);
      for (int y = 0; y < cv.h; ++y)
        for (int x = 0; x < cv.w; ++x) {
          const int X = X0 + x, Y = Y0 + y;
          if (X < 0 || Y < 0 || X >= CW || Y >= CH) continue;
          const uint8_t* s = &px[(size_t(y) * cv.w + x) * 4];
          uint8_t* d = &out[(size_t(Y) * CW + X) * 4];
          const unsigned sa = s[3], da = d[3], oa = sa + da * (255 - sa) / 255;
          if (!oa) continue;
          for (int k = 0; k < 3; ++k) d[k] = uint8_t((s[k] * sa + d[k] * da * (255 - sa) / 255) / oa);
          d[3] = uint8_t(oa);
        }
    }
    for (const auto& T : texts) {
      auto p = split(T, ':', 5);
      if (p.size() != 5) throw std::runtime_error("bad text " + T);
      const auto raw = read_file(p[0]);
      auto fonts = pes::wfnt::parse_file(raw.data(), raw.size());
      if (fonts.empty()) throw std::runtime_error("no font in " + p[0]);
      const auto r = pes::ui::draw_text(fonts[0], p[4], int(std::stoi(p[1]) * opt.scale), int(std::stoi(p[2]) * opt.scale),
                                        uint32_t(std::stoul(p[3], nullptr, 16)), out.data(), CW, CH);
      std::printf("text '%s': width %d missing %d\n", p[4].c_str(), r.width, r.missing);
    }
    write_png(argv[1], CW, CH, out);
    std::printf("wrote %s %dx%d\n", argv[1], CW, CH);
  } catch (const std::exception& e) { std::fprintf(stderr, "afp_render: %s\n", e.what()); return 1; }
  return 0;
}
