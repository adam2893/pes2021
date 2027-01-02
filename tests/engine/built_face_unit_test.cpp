// The face that is built from parts. By itself: which files and values a made-up row of the table of appearances gives. With PES_DATA and the argument
// "files": every file that is named is there, and with PES_PRIVATE the faces equal those of the original's own code (src/tools/oracle/spec_built_face.py) and
// ten faces out of a captured picture of the running game (2027-01-02).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>

#include "formats/fpk/fpk.h"
#include "scene/built_face.h"
#include "vfs/vfs.h"

using namespace pes;
using Row = std::array<uint32_t, 14>;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

Row of_the_middle() {
  Row r{};
  for (size_t k = 2; k < 9; ++k) r[k] = 0x77777777;
  r[9] = 0x77000000;
  return r;
}

void values() {
  const auto middle = scene::face_values(of_the_middle());
  CHECK(middle.scale == 1.036f);
  CHECK(middle.set[0] && !middle.set[29] && !middle.set[75]);
  // The two halves mirror each other; an eyelid goes with its eye.
  for (int i = 0; i < 6; ++i) CHECK(middle.value[2 + i] == (i % 3 == 0 ? -1.0f : 1.0f) * middle.value[8 + i]);
  Row r = of_the_middle();
  r[6] = (r[6] & ~15u) | 14;
  const auto high = scene::face_values(r);
  CHECK(high.value[15] > middle.value[15] && std::fabs((high.value[22] - middle.value[22]) - (high.value[15] - middle.value[15])) < 1e-6f);
  // The depth of the outer brows has nothing below the middle; a choice of 15 means nothing, and stops at the limit too.
  for (const uint32_t c : {0u, 3u, 7u}) {
    r = of_the_middle(), r[3] = (r[3] & 0x0fffffff) | c << 28;
    CHECK(scene::face_values(r).value[7] == middle.value[7] && scene::face_values(r).value[13] == middle.value[13]);
  }
  r = of_the_middle(), r[3] |= 0xf0000000;
  CHECK(scene::face_values(r).value[7] == middle.value[7]);
}

void names() {
  const auto usual = scene::face_files(Row{});
  CHECK(usual[0] == "skin/Skin_1_00.bin" && usual[3] == "parts/FacePartsNoseXX.bin" && usual[7] == "parts/FacePartsUnderChinXX.bin");
}

struct Parts {  // the files of all faces, each read once
  const vfs::Vfs& vfs;
  const std::string folder = "Asset/model/character/face/montage/";
  std::map<std::string, montage::Surface> read;
  std::array<const montage::Surface*, 8> of(const Row& row) {
    std::array<const montage::Surface*, 8> out;
    const auto names = scene::face_files(row);
    for (size_t i = 0; i < 8; ++i) {
      auto at = read.find(names[i]);
      if (at == read.end()) at = read.emplace(names[i], montage::read_surface(fpk::plain(vfs.read(folder + names[i])))).first;
      out[i] = &at->second;
    }
    return out;
  }
};

std::vector<uint8_t> whole(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
float apart(const float* a, const float* b, int n) {
  float most = 0;
  for (int i = 0; i < n; ++i) most = std::max(most, std::fabs(a[i] - b[i]));
  return most;
}

int files() {
  const char* data = std::getenv("PES_DATA");
  const char* kept = std::getenv("PES_PRIVATE");
  if (!data || !*data || !kept || !*kept) return std::puts("skipped: PES_DATA or PES_PRIVATE is not set"), 77;
  const auto original = whole(std::string(kept) + "/gfx-scope/helpers/faces.bin"), seen = whole(std::string(kept) + "/gfx-scope/helpers/captured-faces.bin");
  if (original.empty() || seen.empty()) return std::puts("skipped: no faces of the original"), 77;
  vfs::Vfs vfs;
  vfs.mount_game(data);
  Parts parts{vfs};
  const auto plain = [&](const char* name) { return fpk::plain(vfs.read(parts.folder + name)); };
  const scene::FaceKit kit{montage::read_skull(plain("skull/skull.bin")), montage::read_stands(plain("skull/preset/resetFaceData.bin")),
                           montage::read_part_lists(plain("parts/parts.bin")), montage::read_part_lists(plain("facebonepoint.bin"))};

  std::map<uint32_t, Row> rows;
  const auto table = fpk::plain(vfs.read("common/character0/model/character/appearance/PlayerAppearance.bin"));
  for (size_t at = 0; at + 60 <= table.size(); at += 60) {
    uint32_t id;
    std::memcpy(&id, &table[at], 4);
    std::memcpy(rows[id].data(), &table[at + 4], sizeof(Row));
  }
  for (const auto& [id, row] : rows) parts.of(row);  // throws where a file is missing

  uint32_t people, points;
  std::memcpy(&people, &original[0], 4), std::memcpy(&points, &original[4], 4);
  std::vector<scene::FacePoint> before(points);
  static_assert(sizeof(scene::FacePoint) == 40);
  std::memcpy(before.data(), &original[8], points * 40);
  float place = 0, normal = 0, tangent = 0, value = 0, eyes = 0, mouth = 0, lids = 0, lips = 0;
  constexpr size_t kHead = 60 + 304 + 76 + 49 * 4;  // row, values, which are set, and what is no point
  const uint8_t* p = &original[8 + points * 40];
  for (uint32_t n = 0; n < people; ++n, p += kHead + points * 40) {
    Row row;
    std::memcpy(row.data(), p + 4, sizeof row);
    const auto values = scene::face_values(row);
    const auto face = scene::build_face(before, kit, parts.of(row), values);
    std::array<float, 76> v;
    std::array<float, 49> rest;
    std::memcpy(v.data(), p + 60, sizeof v), std::memcpy(rest.data(), p + 60 + 380, sizeof rest);
    value = std::max({value, apart(v.data(), values.value.data(), 76), std::fabs(rest[0] - values.lift), std::fabs(rest[1] - values.scale)});
    eyes = std::max({eyes, apart(&rest[2], face.left_eye.data(), 3), apart(&rest[6], face.right_eye.data(), 3), std::fabs(rest[10] - face.eye_size)});
    mouth = std::max(mouth, apart(&rest[14], face.mouth.data(), 3)), lids = std::max(lids, apart(&rest[18], face.lids.data(), 4));
    for (size_t i = 0; i < face.lips.size(); ++i) lips = std::max(lips, apart(&rest[22 + 3 * i], face.lips[i].data(), 3));
    for (uint32_t k = 0; k < points; ++k) {
      std::array<float, 10> q;
      std::memcpy(q.data(), p + kHead + k * 40, sizeof q);
      place = std::max(place, apart(&q[0], face.points[k].at.data(), 3)), normal = std::max(normal, apart(&q[3], face.points[k].normal.data(), 3));
      tangent = std::max(tangent, apart(&q[6], face.points[k].tangent.data(), 4));
    }
  }
  float game = 0, stored = 0;  // the game stores normals and tangents in 16 bits
  uint32_t men;
  std::memcpy(&men, &seen[0], 4);
  for (uint32_t n = 0; n < men; ++n) {
    const uint8_t* at = &seen[4 + n * (4 + points * 40)];
    uint32_t id;
    std::memcpy(&id, at, 4);
    const auto face = scene::build_face(before, kit, parts.of(rows.at(id)), scene::face_values(rows.at(id)));
    for (uint32_t k = 0; k < points; ++k) {
      std::array<float, 10> q;
      std::memcpy(q.data(), at + 4 + k * 40, sizeof q);
      game = std::max(game, apart(&q[0], face.points[k].at.data(), 3));
      stored = std::max({stored, apart(&q[3], face.points[k].normal.data(), 3), apart(&q[6], face.points[k].tangent.data(), 4)});
    }
  }
  std::printf("%zu people, %zu files; %u faces of the original's code: values %g, places %g, normals %g, tangents %g, eyes %g, mouth %g, lips %g, lids %g; %u men of the running game: places %g, directions %g\n",
              rows.size(), parts.read.size(), people, value, place, normal, tangent, eyes, mouth, lips, lids, men, game, stored);
  CHECK(rows.size() > 10000 && people > 50 && men == 10 && points == 1600);
  CHECK(value == 0 && place == 0 && eyes == 0 && mouth == 0 && lips == 0 && lids < 2e-4f && game == 0 && stored < 0.0006f);
  CHECK(normal < 1e-6f && tangent < 1e-6f);  // the original's square roots differ in the last place
  return fails != 0;
}

}  // namespace

int main(int argc, char**) try {
  if (argc > 1) return files();
  values(), names();
  if (!fails) std::puts("built face: ok");
  return fails != 0;
} catch (const std::exception& e) {
  return std::printf("FAIL: %s\n", e.what()), 1;
}
