// A menu's drawing list as a file, so that each renderer trial of stage UI-2 (and a machine without the game) draws the same thing. Holds pictures of the
// game: stays in private-reference. Little endian: "PUL1", pictures (width, height, RGBA), draws (picture or -1, mask, mul, add, vertices of 20 bytes).
#pragma once
#include <cstdint>
#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>

#include "ui/draw_list.h"

namespace pes::ui::trial {

static_assert(sizeof(Vertex) == 20);

struct File {
  std::FILE* f;
  File(const std::string& path, const char* mode) : f(std::fopen(path.c_str(), mode)) { if (!f) throw std::runtime_error("cannot open " + path); }
  ~File() { std::fclose(f); }
  File(const File&) = delete;
  template <class T> void put(const T* p, size_t n = 1) { if (std::fwrite(p, sizeof(T), n, f) != n) throw std::runtime_error("write failed"); }
  template <class T> void get(T* p, size_t n = 1) { if (std::fread(p, sizeof(T), n, f) != n) throw std::runtime_error("list file ends early"); }
  void put_u32(uint32_t v) { put(&v); }
  uint32_t u32(uint32_t limit) { uint32_t v; get(&v); if (v > limit) throw std::runtime_error("list file is damaged"); return v; }
};

inline void write_list(const std::string& path, const DrawList& list) {
  std::map<const Image*, uint32_t> at;
  std::vector<const Image*> images;
  for (const Draw& d : list) if (d.image && at.emplace(d.image.get(), uint32_t(images.size())).second) images.push_back(d.image.get());
  File o(path, "wb");
  o.put("PUL1", 4);
  o.put_u32(uint32_t(images.size()));
  for (const Image* i : images) { o.put_u32(uint32_t(i->width)); o.put_u32(uint32_t(i->height)); const auto rgba = pixels(*i); o.put(rgba.data(), rgba.size()); }
  o.put_u32(uint32_t(list.size()));
  for (const Draw& d : list) {
    o.put_u32(d.image ? at.at(d.image.get()) + 1 : 0);
    o.put_u32(uint32_t(d.mask));
    o.put(d.mul, 4); o.put(d.add, 4);
    o.put_u32(uint32_t(d.vertices.size()));
    o.put(d.vertices.data(), d.vertices.size());
  }
}

inline DrawList read_list(const std::string& path) {
  File i(path, "rb");
  char magic[4];
  i.get(magic, 4);
  if (std::string(magic, 4) != "PUL1") throw std::runtime_error("not a list file");
  std::vector<std::shared_ptr<const Image>> images(i.u32(100000));
  for (auto& p : images) {
    auto m = std::make_shared<Image>();
    m->width = int(i.u32(16384)); m->height = int(i.u32(16384));
    m->bytes.resize(size_t(m->width) * size_t(m->height) * 4);
    i.get(m->bytes.data(), m->bytes.size());
    p = m;
  }
  DrawList list(i.u32(1000000));
  for (Draw& d : list) {
    if (const uint32_t k = i.u32(uint32_t(images.size()))) d.image = images[k - 1];
    d.mask = Mask(i.u32(3));
    i.get(d.mul, 4); i.get(d.add, 4);
    d.vertices.resize(i.u32(10000000));
    i.get(d.vertices.data(), d.vertices.size());
  }
  return list;
}

}  // namespace pes::ui::trial
