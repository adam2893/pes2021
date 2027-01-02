// Synthetic package and model (no game data): one skinned triangle in two levels of detail, its material, errors.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "formats/fmdl/fmdl.h"
#include "formats/fpk/fpk.h"
#include "formats/skl/skl.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
template <typename T>
static void add(Buf& b, T v) { const size_t at = b.size(); b.resize(at + sizeof v); std::memcpy(&b[at], &v, sizeof v); }
template <typename... T>
static void u16s(Buf& b, T... v) { (add(b, uint16_t(v)), ...); }
template <typename... T>
static void u32s(Buf& b, T... v) { (add(b, uint32_t(v)), ...); }
template <typename... T>
static void floats(Buf& b, T... v) { (add(b, float(v)), ...); }
template <typename T>
static void put(Buf& b, size_t at, T v) { std::memcpy(&b[at], &v, sizeof v); }

static size_t row_of(const Buf& b, uint8_t table) {  // where a table begins
  uint32_t data, way;
  std::memcpy(&data, &b[0x28], 4);
  for (size_t at = 0x40;; at += 8)
    if (b[at] == table) { std::memcpy(&way, &b[at + 4], 4); return data + way; }
}

static Buf make_model() {
  const std::vector<std::string> words{"", "sk_belly", "sk_chest", "MESH_shirt", "cloth", "pes_3ddf_shirt", "pes3DDF_Shirt", "Base_Tex_SRGB", "kit.tga", "/Assets/pes16/kit/", "URepeat_UV"};
  Buf text, strings;
  for (const auto& w : words) { u16s(strings, 3, w.size()); u32s(strings, text.size()); text.insert(text.end(), w.begin(), w.end()); text.push_back(0); }
  Buf vectors; floats(vectors, 2, 0, 0, 0);
  Buf places, more, indices;
  floats(places, 0, 0, 0, 1, 0, 0, 0, 1, 0);
  for (int v = 0; v < 3; ++v) {
    u16s(more, 0, 0x3C00, 0, 0x3C00, 0x3C00, 0, 0, 0xBC00);  // normal up, tangent to the side with the sign -1
    more.insert(more.end(), {255, 0, 0, 0, uint8_t(v == 2), 9, 9, 9});
    u16s(more, 0x3800, 0xC000);                              // 0.5 and -2
  }
  u16s(indices, 0, 1, 2, 2, 1, 0);
  Buf data = places; data.insert(data.end(), more.begin(), more.end()); data.insert(data.end(), indices.begin(), indices.end());

  std::vector<std::pair<uint8_t, Buf>> tables;
  std::vector<uint32_t> rows;
  const auto table = [&](uint8_t type, uint32_t count) -> Buf& { rows.push_back(count); return tables.emplace_back(type, Buf{}).second; };
  tables.reserve(20);
  Buf& bones = table(0, 2);
  u16s(bones, 1, -1, 0, 1); u32s(bones, 0, 0); floats(bones, 0, 1, 0, 1, 0, 1, 0, 1);
  u16s(bones, 2, 0, 0, 1); u32s(bones, 0, 0); floats(bones, 0, 0.5, 0, 1, 0, 1.5, 0, 1);
  u16s(table(1, 1), 3, 1, -1, -1);
  Buf& group = table(2, 1); u32s(group, 0); u16s(group, 0, 1, 0, 0); u32s(group, 0); u16s(group, 0, 0, 0, 0, 0, 0, 0, 0);
  Buf& mesh = table(3, 1); u32s(mesh, 0xA0); u16s(mesh, 0, 0, 0, 3, 0, 0); u32s(mesh, 0, 3, 0, 0, 0, 0, 0, 0);
  Buf& material = table(4, 1); u16s(material, 4, 0, 0); material.insert(material.end(), {1, 1}); u16s(material, 0, 1); u32s(material, 0);
  Buf& held = table(5, 1); u16s(held, 1, 2, 1, 0); held.resize(0x44);
  u16s(table(6, 1), 8, 9);
  u16s(table(7, 2), 7, 0, 10, 0);
  u16s(table(8, 1), 5, 6);
  Buf& layout = table(9, 1); layout = {2, 6, 0, 1}; u16s(layout, 0, 0);
  Buf& streams = table(10, 2); streams = {0, 1, 12, 0}; u32s(streams, 0); streams.insert(streams.end(), {1, 5, 28, 1}); u32s(streams, 0);
  Buf& elements = table(11, 6);
  const uint8_t kinds[6][3] = {{0, 1, 0}, {2, 6, 0}, {14, 6, 8}, {1, 8, 16}, {7, 9, 20}, {8, 7, 24}};
  for (const auto& k : kinds) { elements.insert(elements.end(), {k[0], k[1]}); u16s(elements, k[2]); }
  table(12, uint32_t(words.size())) = strings;
  floats(table(13, 1), 1, 1, 0, 1, 0, 0, 0, 1);
  Buf& buffers = table(14, 3);
  u16s(buffers, 0, 0); u32s(buffers, places.size(), 0, 0);
  u16s(buffers, 0, 0); u32s(buffers, more.size(), places.size(), 0);
  u16s(buffers, 1, 0); u32s(buffers, indices.size(), places.size() + more.size(), 0);
  Buf& levels = table(16, 1); u16s(levels, 2, 0); floats(levels, 1, 1, 1);
  u32s(table(17, 2), 0, 3, 3, 3);

  const Buf* parts[3] = {&vectors, &data, &text};
  const uint32_t kinds_of[3] = {0, 2, 3};
  Buf head, body, held_data, b;
  for (size_t i = 0; i < tables.size(); ++i) { head.insert(head.end(), {tables[i].first, 0}); u16s(head, rows[i]); u32s(head, body.size()); body.insert(body.end(), tables[i].second.begin(), tables[i].second.end()); }
  for (size_t i = 0; i < 3; ++i) { u32s(head, kinds_of[i], held_data.size(), parts[i]->size()); held_data.insert(held_data.end(), parts[i]->begin(), parts[i]->end()); }
  b = {'F', 'M', 'D', 'L'}; u32s(b, 0x4001EB85, 0x40, 0, 0, 0, 0, 0, tables.size(), 3, 0x40 + head.size(), body.size(), 0x40 + head.size() + body.size(), held_data.size()); b.resize(0x40);
  for (const Buf* p : {&head, &body, &held_data}) b.insert(b.end(), p->begin(), p->end());
  return b;
}

static Buf make_package(const Buf& file) {
  const std::string name = "/Assets/a/kit.fmdl", other = "/Assets/b.fmdl";
  Buf b(48);
  std::memcpy(b.data(), "foxfpk", 6);
  put(b, 36, uint32_t(1)); put(b, 40, uint32_t(1));
  for (const uint64_t v : {uint64_t(112 + name.size() + other.size()), uint64_t(file.size()), uint64_t(112), uint64_t(name.size()), uint64_t(0), uint64_t(0), uint64_t(112 + name.size()), uint64_t(other.size())}) add(b, v);
  b.insert(b.end(), name.begin(), name.end()); b.insert(b.end(), other.begin(), other.end()); b.insert(b.end(), file.begin(), file.end());
  return b;
}

int main() {
  namespace f = pes::fmdl;
  const Buf file = make_model();
  const pes::fpk::Package package(make_package(file));
  CHECK(package.files().size() == 1 && package.references() == std::vector<std::string>{"/Assets/b.fmdl"});
  const auto* entry = package.find("kit.fmdl");
  CHECK(entry && entry->path == "/Assets/a/kit.fmdl" && !package.find("it.fmdl"));
  const f::Model m = f::parse(package.bytes(*entry));
  CHECK(m.bones.size() == 2 && m.bones[1].name == "sk_chest" && m.bones[1].parent == 0 && m.bones[1].at == (f::Float3{0, 1.5f, 0}) && m.bone("sk_belly") == 0 && m.bone("x") == -1);
  CHECK(m.groups.size() == 1 && m.groups[0].name == "MESH_shirt" && m.groups[0].hidden && m.groups[0].parent == -1);
  CHECK(m.box.low == (f::Float3{0, 0, 0}) && m.box.high == (f::Float3{1, 1, 0}));
  const auto& cloth = m.materials.at(0);
  CHECK(cloth.name == "cloth" && cloth.shader == "pes_3ddf_shirt" && cloth.technique == "pes3DDF_Shirt");
  CHECK(cloth.texture("Base_Tex_SRGB") && cloth.texture("Base_Tex_SRGB")->file == "kit.tga" && cloth.texture("Base_Tex_SRGB")->directory == "/Assets/pes16/kit/" && !cloth.texture("y"));
  CHECK(cloth.parameter("URepeat_UV") && (*cloth.parameter("URepeat_UV"))[0] == 2 && !cloth.parameter("y"));
  const auto& mesh = m.meshes.at(0);
  CHECK(mesh.group == 0 && mesh.two_sided() && mesh.cut_out() && mesh.skinned && !mesh.coloured && mesh.uv_sets == 1);
  CHECK(mesh.indices == (std::vector<uint16_t>{0, 1, 2, 2, 1, 0}) && mesh.levels.size() == 2 && mesh.levels[1].first == 3 && mesh.levels[1].count == 3);
  const auto& v = mesh.vertices.at(2);
  CHECK(v.at == (f::Float3{0, 1, 0}) && v.normal == (f::Float3{0, 1, 0}) && v.tangent == (f::Float4{1, 0, 0, -1}) && v.uv[0][0] == 0.5f && v.uv[0][1] == -2);
  CHECK(v.bones[0] == 0 && mesh.vertices[0].bones[0] == 1 && v.bones[1] == 0 && v.weights[0] == 255);  // through the mesh's own list of bones

  const auto refused = [&](size_t at, auto value) {
    Buf b = file;
    put(b, at, value);
    try { f::parse(b); } catch (const f::Error&) { return true; }
    return false;
  };
  CHECK(refused(0, uint32_t(1)) && refused(4, 1.0f));            // magic, version
  CHECK(refused(0x40, uint8_t(40)));                             // table that no model has
  CHECK(refused(row_of(file, 3) + 4, uint16_t(1)));              // material
  CHECK(refused(row_of(file, 3) + 10, uint16_t(4)));             // more vertices than the data has
  CHECK(refused(row_of(file, 3) + 16, uint32_t(1)));             // indices behind the end
  CHECK(refused(row_of(file, 5) + 2, uint16_t(1)));              // vertex on a bone outside the list
  CHECK(refused(row_of(file, 5) + 4, uint16_t(2)));              // list with a bone that is not there
  CHECK(refused(row_of(file, 11), uint8_t(5)));                  // vertex element
  for (size_t n = 0; n < file.size(); n += 3) {
    try { f::parse(std::span(file).first(n)); CHECK(!"cut file was read"); } catch (const f::Error&) {}
  }
  Buf bad = make_package(file);
  put(bad, 48, uint64_t(1) << 40);
  try { pes::fpk::Package{bad}; CHECK(!"bad package was read"); } catch (const pes::fpk::Error&) {}
  {  // a skeleton of two bones
    Buf s;
    u32s(s, 12, 2, 56);
    u32s(s, 124, -1); floats(s, 1, 0, 0, 5, 0, 1, 0, 6, 0, 0, 1, 7);
    u32s(s, 126, 0); floats(s, 0, -1, 0, 1, 1, 0, 0, 2, 0, 0, 1, 3);
    s.insert(s.end(), {'a', 0, 'b', 'c', 0});
    const auto two = pes::skl::parse(s);
    CHECK(two.bones.size() == 2 && two.find("bc") == 1 && two.find("b") == -1 && two.bones[1].parent == 0 && two.bones[1].rest[0][1] == -1 && two.bones[0].rest[2][3] == 7);
    CHECK(pes::skl::parse(std::vector<uint8_t>{12, 0, 0, 0, 0, 0, 0, 0, 56, 0, 0, 0}).bones.empty());
    for (const auto& [at, value] : {std::pair<size_t, uint32_t>{4, 3}, {8, 40}, {12, 129}, {16, 2}}) {
      Buf wrong = s;
      put(wrong, at, value);
      try { pes::skl::parse(wrong); CHECK(!"bad skeleton was read"); } catch (const pes::skl::Error&) {}
    }
  }
  if (!failures) std::printf("model_unit_test: ok\n");
  return failures != 0;
}
