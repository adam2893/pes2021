#include "formats/fox2/fox2.h"

#include <algorithm>
#include <cstring>
#include <map>

namespace pes::fox2 {
namespace {

constexpr uint32_t kMagic = 0x786f62f2, kVersion = 53;
enum Type : uint8_t { u8 = 1, i32 = 4, u32 = 5, real = 8, yes_no = 10, text = 11, path = 12, pointer = 13, point = 14, four = 15, turn = 16, colour = 19, file = 20, handle = 21, link = 22 };
enum Container : uint8_t { fixed, row, map, list };

class Reader {
 public:
  explicit Reader(std::span<const uint8_t> b) : b_(b) {}
  template <class T> T at(size_t p) const {
    if (p > b_.size() || b_.size() - p < sizeof(T)) throw Error("a scene file ends too early");
    T v;
    std::memcpy(&v, &b_[p], sizeof v);
    return v;
  }
  std::string text(size_t p, size_t size) const {
    if (p > b_.size() || b_.size() - p < size) throw Error("a scene file ends too early");
    return {reinterpret_cast<const char*>(&b_[p]), size};
  }

 private:
  std::span<const uint8_t> b_;
};

size_t size_of(uint8_t type) {
  switch (type) {
    case u8: case yes_no: return 1;
    case i32: case u32: case real: return 4;
    case text: case path: case pointer: case file: case handle: return 8;
    case point: case four: case turn: case colour: return 16;
    case link: return 32;
    default: throw Error("a scene file has a property of an unknown type: " + std::to_string(type));
  }
}

}  // namespace

const Property* Entity::find(std::string_view name) const {
  const auto p = std::ranges::find(properties, name, &Property::name);
  return p == properties.end() ? nullptr : &*p;
}
const Value& Entity::operator[](std::string_view name) const {
  static const Value none;
  const Property* p = find(name);
  return p && !p->values.empty() ? p->values[0] : none;
}
const Entity* File::at(uint64_t address) const {
  const auto e = std::ranges::find(entities, address, &Entity::address);
  return !address || e == entities.end() ? nullptr : &*e;
}

File parse(std::span<const uint8_t> bytes) {
  const Reader r(bytes);
  if (r.at<uint32_t>(0) != kMagic || r.at<uint32_t>(4) != kVersion) throw Error("not a scene file of format 53");
  std::map<uint64_t, std::string> texts;
  for (size_t p = r.at<uint32_t>(12);;) {
    const auto code = r.at<uint64_t>(p);
    if (!code) break;
    const auto size = r.at<uint32_t>(p + 8);
    texts.emplace(code, r.text(p + 12, size));
    p += 12 + size_t(size);
  }
  const auto named = [&](uint64_t code) {  // the table leaves out the empty text (code 0xb8a0bf169f98); files of mods leave out others too
    const auto t = texts.find(code);
    return t == texts.end() ? std::string() : t->second;
  };
  const auto read = [&](uint8_t type, size_t p) {
    Value v;
    switch (type) {
      case u8: case yes_no: v.number = r.at<uint8_t>(p); break;
      case i32: v.number = r.at<int32_t>(p); break;
      case u32: v.number = r.at<uint32_t>(p); break;
      case real: v.number = r.at<float>(p); break;
      case text: case path: case file: v.text = named(r.at<uint64_t>(p)); break;
      case pointer: case handle: v.entity = r.at<uint64_t>(p); break;
      case link: v.text = named(r.at<uint64_t>(p + 8)), v.entity = r.at<uint64_t>(p + 24); break;
      default: v.four = r.at<std::array<float, 4>>(p);
    }
    return v;
  };

  File out;
  size_t p = r.at<uint32_t>(16);
  for (uint32_t left = r.at<uint32_t>(8); left; --left) {
    Entity e;
    e.address = r.at<uint64_t>(p + 14) ? throw Error("an entity of a scene file has an unknown head") : r.at<uint32_t>(p + 10);
    e.type = named(r.at<uint64_t>(p + 28));
    size_t q = p + r.at<uint32_t>(p + 40);
    for (int count = r.at<uint16_t>(p + 36) + r.at<uint16_t>(p + 38); count; --count) {
      const auto type = r.at<uint8_t>(q + 8), container = r.at<uint8_t>(q + 9);
      const size_t size = size_of(type);
      Property one{named(r.at<uint64_t>(q)), {}};
      size_t v = q + r.at<uint16_t>(q + 12);
      for (int n = r.at<uint16_t>(q + 10); n; --n) {
        if (container == map) {  // a code of 8 bytes before each value, and room up to the next multiple of 16
          const std::string key = named(r.at<uint64_t>(v));
          one.values.push_back(read(type, v + 8));
          one.values.back().key = key;
          v = q + ((v - q + 8 + size + 15) & ~size_t(15));
        } else if (container <= list) {
          one.values.push_back(read(type, v));
          v += size;
        } else throw Error("a scene file has a container of an unknown kind");
      }
      e.properties.push_back(std::move(one));
      const auto step = r.at<uint16_t>(q + 14);
      if (!step) throw Error("a property of a scene file has no size");
      q += step;
    }
    out.entities.push_back(std::move(e));
    const auto next = r.at<uint32_t>(p + 48);
    if (!next) throw Error("an entity of a scene file has no size");
    p += next;
  }
  return out;
}

}  // namespace pes::fox2
