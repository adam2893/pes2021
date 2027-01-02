// The parts of built faces: made-up files, whole and broken; with PES_DATA and the argument "files" all files of the game.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "formats/fpk/fpk.h"
#include "formats/montage/montage.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

struct Maker {
  std::vector<uint8_t> bytes;
  template <typename... T>
  Maker& put(T... values) {
    ([&] { bytes.resize(bytes.size() + sizeof values), std::memcpy(&bytes[bytes.size() - sizeof values], &values, sizeof values); }(), ...);
    return *this;
  }
  Maker& matrix(float x) { return put(1.f, 0.f, 0.f, x, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f); }
  Maker& name() { return put('a', 'b', char(0), char(0)); }
};

// Every shorter file has to be refused, not read past its end.
template <typename Read>
void short_ones(const std::vector<uint8_t>& whole, Read read) {
  for (size_t n = 0; n < whole.size(); ++n) {
    const std::vector<uint8_t> part(whole.begin(), whole.begin() + std::ptrdiff_t(n));
    try {
      (void)read(part);
      std::printf("FAIL: %zu of %zu bytes were taken\n", n, whole.size()), ++fails;
      return;
    } catch (const montage::Error&) {
    }
  }
}

int files() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return std::puts("skipped: PES_DATA is not set"), 77;
  vfs::Vfs vfs;
  vfs.mount_game(data);
  const std::string folder = "Asset/model/character/face/montage/";
  size_t surfaces = 0, lists = 0, skulls = 0, stands = 0;
  std::vector<montage::PartList> parts;
  size_t skin = 0;
  for (const std::string& path : vfs.paths(folder)) {
    if (!path.ends_with(".bin")) continue;
    const std::string name = path.substr(path.rfind('/') + 1);
    const auto file = fpk::plain(vfs.read(path));
    if (name.starts_with("Skin_") || name.starts_with("FaceParts")) {
      const auto s = montage::read_surface(file);
      CHECK(s.normals.size() == s.places.size() && s.along.size() == s.places.size() && s.across.size() == s.places.size());
      if (name.starts_with("Skin_")) { CHECK(skin == 0 || skin == s.places.size()); skin = s.places.size(); }
      ++surfaces;
    } else if (name == "parts.bin" || name == "facebonepoint.bin") {
      auto read = montage::read_part_lists(file);
      lists += read.size();
      if (name == "parts.bin") parts = std::move(read);
    } else if (name == "skull.bin") {
      const auto s = montage::read_skull(file);
      for (const auto& p : s.points) CHECK(std::abs(p.shares[0] + p.shares[1] + p.shares[2] + p.shares[3] - 1) < 1e-4f);
      CHECK(s.bones.size() == 30 && s.points.size() == 1600 && s.triangles.size() == 2840);
      ++skulls;
    } else if (name.ends_with("FaceData.bin") || name.starts_with("baseFaceData")) {
      CHECK(montage::read_stands(file).size() == 40);
      ++stands;
    }
  }
  const auto* all = montage::find(parts, "_ALL_");
  CHECK(all && parts.size() == 9);
  if (all) for (const auto& r : all->rows) CHECK(r.point < 1600 && r.from < skin);
  std::printf("%zu surfaces, %zu lists, %zu skulls, %zu stands\n", surfaces, lists, skulls, stands);
  CHECK(surfaces > 60 && lists == 40 && skulls == 1 && stands >= 2);
  return fails != 0;
}

}  // namespace

int main(int argc, char**) try {
  if (argc > 1) return files();

  Maker surface;
  surface.put(16u, 2u, 12u, 2u, 40u, 2u, 5u, 64u, 3u, 5u).put(1.f, 2.f, 3.f, 4.f, 5.f, 6.f).put(0.f, 1.f, 0.f, 1.f, 0.f, 0.f);
  const auto s = montage::read_surface(surface.bytes);
  CHECK(s.places.size() == 2 && s.places[1][2] == 6 && s.normals[1][0] == 1 && s.along.empty());
  short_ones(surface.bytes, montage::read_surface);

  Maker lists;
  lists.put(12u, 1u, 28u).put(2u, 40u, 44u, 52u, 0u, 60u, 68u).name().put(7u, 8u).put(0.25f, 0.75f).put(0u, 1u).put(3u, 4u);
  const auto l = montage::read_part_lists(lists.bytes);
  CHECK(l.size() == 1 && l[0].name == "ab" && l[0].rows.size() == 2);
  CHECK(l[0].rows[1].point == 8 && l[0].rows[1].share == 0.75f && l[0].rows[1].corner == 1 && l[0].rows[1].from == 4);
  CHECK(montage::find(l, "ab") == &l[0] && !montage::find(l, "a"));
  short_ones(lists.bytes, montage::read_part_lists);

  Maker skull;
  skull.put(12u, 84u, 144u).put(12u, 1u, 8u, 20u, 24u).name().matrix(5);
  skull.put(1u, 20u, 36u, 52u, 56u).put(1.f, 0.f, 0.f, 0.f).put(0u, 0u, 0u, 0u).put(0u).put(0u).put(1u, 8u).put(0u, 0u, 0u);
  const auto k = montage::read_skull(skull.bytes);
  CHECK(k.bones.size() == 1 && k.bones[0].name == "ab" && k.bones[0].to_bone[0][3] == 5 && k.points.size() == 1 && k.points[0].shares[0] == 1 && k.triangles.size() == 1);
  short_ones(skull.bytes, montage::read_skull);
  auto broken = skull.bytes;
  broken[84 + 36] = 1;  // a bone that is not there
  try { (void)montage::read_skull(broken); CHECK(false); } catch (const montage::Error&) {}

  Maker stands;
  stands.put(12u, 1u, 8u, 20u, 24u).name().matrix(2).put(1.f, 2.f, 3.f, 0.f).put(4.f, 5.f, 6.f);
  const auto d = montage::read_stands(stands.bytes);
  CHECK(d.size() == 1 && d[0].name == "ab" && d[0].to_model[0][3] == 2 && d[0].place[2] == 3 && d[0].size[0] == 4);
  short_ones(stands.bytes, montage::read_stands);

  if (!fails) std::puts("montage: as it should be");
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("FAIL: %s\n", e.what());
  return 1;
}
