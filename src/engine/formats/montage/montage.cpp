#include "formats/montage/montage.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace pes::montage {
namespace {

using Bytes = std::span<const uint8_t>;

uint32_t u32(Bytes b, size_t at) {
  uint32_t v;
  if (at > b.size() || b.size() - at < sizeof v) throw Error("montage: behind the end");
  std::memcpy(&v, &b[at], sizeof v);
  return v;
}

template <typename T>
std::vector<T> many(Bytes b, size_t at, size_t count) {
  if (at > b.size() || count > (b.size() - at) / sizeof(T)) throw Error("montage: behind the end");
  std::vector<T> out(count);
  if (count) std::memcpy(out.data(), &b[at], count * sizeof(T));
  return out;
}

std::string text(Bytes b, size_t at) {
  if (at >= b.size()) throw Error("montage: name behind the end");
  const auto from = b.begin() + std::ptrdiff_t(at), end = std::find(from, b.end(), uint8_t(0));
  if (end == b.end()) throw Error("montage: name behind the end");
  return {from, end};
}

}  // namespace

Surface read_surface(Bytes b) {
  const size_t head = u32(b, 0), streams = u32(b, 4), stride = u32(b, 8), count = u32(b, 12);
  if (head != 16 || streams > 16 || stride != sizeof(Vec3)) throw Error("montage: unknown surface");
  Surface out;
  for (size_t i = 0; i < streams; ++i) {
    const size_t row = head + 12 * i;
    if (u32(b, row + 8) != 5) throw Error("montage: unknown kind of numbers");
    auto values = many<Vec3>(b, u32(b, row), count);
    switch (u32(b, row + 4)) {
      case 2: out.places = std::move(values); break;
      case 3: out.normals = std::move(values); break;
      case 16: out.along = std::move(values); break;
      case 15: out.across = std::move(values); break;
      default: throw Error("montage: unknown stream");
    }
  }
  if (out.places.size() != count) throw Error("montage: a surface without places");
  return out;
}

std::vector<PartList> read_part_lists(Bytes b) {
  constexpr size_t kRow = 28;
  const size_t head = u32(b, 0), lists = u32(b, 4);
  if (u32(b, 8) != kRow) throw Error("montage: unknown size of a list");
  if (head > b.size() || lists > (b.size() - head) / kRow) throw Error("montage: lists behind the end");
  std::vector<PartList> out(lists);
  for (size_t i = 0; i < lists; ++i) {
    const size_t at = head + kRow * i, count = u32(b, at);
    out[i].name = text(b, u32(b, at + 4));
    const auto points = many<uint32_t>(b, u32(b, at + 8), count), corners = many<uint32_t>(b, u32(b, at + 20), count), from = many<uint32_t>(b, u32(b, at + 24), count);
    const auto shares = many<float>(b, u32(b, at + 12), count);
    for (size_t k = 0; k < count; ++k) {
      if (!std::isfinite(shares[k])) throw Error("montage: a share that is no number");
      out[i].rows.push_back({points[k], shares[k], corners[k], from[k]});
    }
  }
  return out;
}

const PartList* find(std::span<const PartList> lists, std::string_view name) {
  const auto it = std::ranges::find(lists, name, &PartList::name);
  return it == lists.end() ? nullptr : &*it;
}

Skull read_skull(Bytes b) {
  // Ways to three sections; every way in a section counts from its own beginning.
  const auto section = [&](size_t i) {
    const size_t at = u32(b, 4 * i);
    if (at > b.size()) throw Error("montage: a section behind the end");
    return b.subspan(at);
  };
  const Bytes bones = section(0), points = section(1), sides = section(2);
  const size_t rows = u32(bones, 0), count = u32(bones, 4);
  if (u32(bones, 8) != 8 || rows > bones.size() || count > (bones.size() - rows) / 8) throw Error("montage: unknown bones of a skull");
  Skull out;
  for (size_t at = rows; at < rows + 8 * count; at += 8) out.bones.push_back({text(bones, u32(bones, at)), many<Matrix>(bones, u32(bones, at + 4), 1)[0]});
  const size_t held = u32(points, 0);
  const auto shares = many<std::array<float, 4>>(points, u32(points, 4), held);
  const auto on = many<std::array<uint32_t, 4>>(points, u32(points, 8), held);
  const auto kinds = many<uint32_t>(points, u32(points, 12), held), same = many<uint32_t>(points, u32(points, 16), held);
  for (size_t i = 0; i < held; ++i) {
    if (std::ranges::any_of(on[i], [&](uint32_t bone) { return bone >= count; })) throw Error("montage: a point on a bone that is not there");
    if (same[i] >= held) throw Error("montage: a point that is not there");
    out.points.push_back({shares[i], on[i], kinds[i], same[i]});
  }
  out.triangles = many<std::array<uint32_t, 3>>(sides, u32(sides, 4), u32(sides, 0));
  for (const auto& t : out.triangles) if (std::ranges::any_of(t, [&](uint32_t p) { return p >= held; })) throw Error("montage: a triangle on a point that is not there");
  return out;
}

std::vector<Stand> read_stands(Bytes b) {
  const size_t count = u32(b, 4);
  if (u32(b, 0) != 12 || u32(b, 8) != 8) throw Error("montage: unknown places of bones");
  if (count > b.size() / 8) throw Error("montage: bones behind the end");
  std::vector<Stand> out;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = u32(b, 16 + 8 * i);
    out.push_back({text(b, u32(b, 12 + 8 * i)), many<Matrix>(b, at, 1)[0], many<Vec3>(b, at + 48, 1)[0], many<Vec3>(b, at + 64, 1)[0]});
  }
  return out;
}

}  // namespace pes::montage
