// The colours of a face that is built from parts. By itself: the layers of a made-up row of the table of appearances, and how they lie over each other. With
// PES_DATA and the argument "files": the skins of everybody are there, and with PES_PRIVATE ten faces equal those in a captured picture of the running game
// (2027-01-02) as far as its packing into blocks allows.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

#include "formats/afp/afp.h"
#include "formats/fpk/fpk.h"
#include "scene/assets.h"
#include "scene/built_face.h"
#include "vfs/vfs.h"

using namespace pes;

static int fails = 0;
#define CHECK(c) do { if (!(c)) ++fails, std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } while (0)

namespace {

void layers() {
  std::array<uint32_t, 14> row{};
  auto l = scene::face_layers(row);
  CHECK(l.size() == 6 && l[0].file == "face_skin/FaceSKIN100Montage" && l[1].file == "eyelid/EyelidU01C1" && l[2].file == "eyelid/EyelidL01C1" && l[3].file == "forehead/Forehead01C1");
  CHECK(l[4].file == "eyebrow/Eyebrow001Middle" && l[4].opacity == 63 && l[4].tinted && l[5].file == "beard/Beard00" && l[5].times == 1);
  row[8] = 3u << 8 | 2u << 11 | 4u << 16 | 7u << 19 | 3u << 24 | 5u << 27;
  row[9] = 6 | 2u << 16 | 3u << 21;
  row[11] = 2u << 14 | 1u << 8 | 2u << 16 | 3u << 22 | 63u << 24 | 1u << 30;
  row[12] = 4u << 12 | 5u << 18 | 6u << 24 | 3u << 30;
  l = scene::face_layers(row);
  CHECK(l.size() == 8 && l[0].file == "face_skin/FaceSKIN302Montage" && scene::face_normals(row) == "face_skin/FaceSKIN302MontageNml");
  CHECK(l[1].file == "eyelid/EyelidU06C3" && l[2].file == "eyelid/EyelidL07C3" && l[3] == (scene::FaceLayer{"wrinkles/Wrinkles02", 127}) && l[4].file == "forehead/Forehead05C3");
  CHECK(l[5].file == "chin/cleft_chin");
  CHECK(l[6] == (scene::FaceLayer{"eyebrow/Eyebrow008Thin", 255, true, {4, 8, 252}}));
  CHECK(l[7] == (scene::FaceLayer{"beard/Beard07", 255, true, {16, 20, 24}, 4}));
}

// One colour all over, in blocks as the game has them.
scene::Picture plain(uint32_t side, uint16_t colour, uint8_t opacity) {
  auto t = std::make_shared<ftex::Texture>();
  t->format = ftex::PixelFormat::BC3, t->width = t->height = side, t->mip_count = 1;
  auto& blocks = t->mips.emplace_back(size_t(side) * side);
  for (size_t i = 0; i < blocks.size(); i += 16) blocks[i] = blocks[i + 1] = opacity, std::memcpy(&blocks[i + 8], &colour, 2), std::memcpy(&blocks[i + 10], &colour, 2);
  return t;
}

void painting() {
  const std::map<std::string, scene::Picture> files{{"skin", plain(1024, 0xffff, 255)}, {"half", plain(512, 0, 128)}, {"hair", plain(1024, 0x8410, 255)}};
  const auto file = [&](const std::string& n) { const auto at = files.find(n); return at == files.end() ? nullptr : at->second; };
  const auto first = [&](std::vector<scene::FaceLayer> l) { const auto p = scene::painted_face(l, file); return std::array<int, 3>{p->mips[0][2], p->mips[0][1], p->mips[0][0]}; };
  const auto p = scene::painted_face(std::vector<scene::FaceLayer>{{"skin"}}, file);
  CHECK(p->width == 512 && p->height == 512 && p->mips.size() == 10 && p->mips[0].size() == 512 * 512 * 4 && p->mips[0][3] == 255);
  CHECK((first({{"skin"}, {"gone"}}) == std::array{255, 255, 255}));
  CHECK((first({{"skin"}, {"half"}}) == std::array{127, 127, 127}));
  CHECK((first({{"skin"}, {"half", 127}}) == std::array{191, 191, 191}));
  CHECK((first({{"skin"}, {"half", 255, false, {}, 2}}) == std::array{63, 63, 63}));
  const auto tinted = first({{"skin"}, {"hair", 255, true, {200, 100, 0}}});  // grey 132, 130, 132: a little above the middle
  CHECK(std::abs(tinted[0] - 202) <= 1 && std::abs(tinted[1] - 103) <= 1 && std::abs(tinted[2] - 9) <= 1);
  bool thrown = false;
  try { first({{"gone"}}); } catch (const std::runtime_error&) { thrown = true; }
  CHECK(thrown);
}

int files() {
  const char* data = std::getenv("PES_DATA");
  const char* kept = std::getenv("PES_PRIVATE");
  if (!data || !*data || !kept || !*kept) return std::puts("skipped: PES_DATA or PES_PRIVATE is not set"), 77;
  std::ifstream in(std::string(kept) + "/gfx-scope/helpers/captured-face-pictures.bin", std::ios::binary);
  const std::vector<uint8_t> seen{std::istreambuf_iterator<char>(in), {}};
  constexpr size_t kBlocks = 512 * 512;
  if (seen.size() != 4 + 10 * (4 + kBlocks)) return std::puts("skipped: no captured pictures"), 77;
  vfs::Vfs files;
  if (!files.mount_game(data)) return std::puts("skipped: no archives in PES_DATA"), 77;
  const std::vector<uint8_t> table = fpk::plain(files.read("common/character0/model/character/appearance/PlayerAppearance.bin"));
  std::map<uint32_t, std::array<uint32_t, 14>> rows;
  for (size_t at = 0; at + 60 <= table.size(); at += 60) { uint32_t id; std::memcpy(&id, &table[at], 4); std::memcpy(rows[id].data(), &table[at + 4], 56); }
  scene::Assets assets(files);
  const auto path = [](const std::string& name) { const size_t cut = name.find('/'); return "Asset/model/character/face/montage/" + name.substr(0, cut) + "/#windx11" + name.substr(cut) + ".ftex"; };
  std::map<std::string, size_t> missing;
  for (const auto& [id, row] : rows) {
    for (const auto& l : scene::face_layers(row)) if (!files.exists(path(l.file))) ++missing[l.file];
    if (const auto n = scene::face_normals(row); !files.exists(path(n))) ++missing[n];
  }
  for (const auto& [name, n] : missing) std::printf("no %s: %zu people\n", name.c_str(), n);
  CHECK(missing.empty());
  const scene::PatternFile file = [&](const std::string& name) { return assets.picture(path(name)); };
  // What is left is the game's packing, which is coarse: most of it lies in thick beards. Mixing by the eye's scale of brightness instead would be 3 to 6 apart.
  double all = 0, worst = 0, points = 0;
  for (size_t n = 0; n < 10; ++n) {
    const uint8_t* at = &seen[4 + n * (4 + kBlocks)];
    uint32_t id;
    std::memcpy(&id, at, 4);
    std::vector<uint8_t> blocks(at + 4, at + 4 + kBlocks);
    afp::exchange_bytes(blocks);
    const auto game = afp::bc3_to_rgba(blocks.data(), blocks.size(), 512, 512);
    const auto ours = scene::painted_face(scene::face_layers(rows.at(id)), file);
    for (size_t y = 0; y < 512; y += 4)
      for (size_t x = 0; x < 512; x += 4)
        for (size_t c = 0; c < 3; ++c) {
          double sum = 0;
          for (size_t i = 0; i < 16; ++i) {
            const size_t p = ((y + i / 4) * 512 + x + i % 4) * 4;
            const double d = double(ours->mips[0][p + 2 - c]) - game[p + c];
            sum += d, points += std::abs(d);
          }
          all += std::abs(sum / 16), worst = std::max(worst, std::abs(sum / 16));
        }
  }
  all /= 10 * 128 * 128 * 3, points /= 10 * 512 * 512 * 3;
  std::printf("%zu people; ten faces of the running game: blocks %.2f apart (at most %.1f), points %.2f, of 255\n", rows.size(), all, worst, points);
  CHECK(rows.size() > 10000 && all < 1.9 && points < 2.5);
  return fails != 0;
}

}  // namespace

int main(int argc, char**) try {
  if (argc > 1) return files();
  layers(), painting();
  if (!fails) std::puts("face picture: ok");
  return fails != 0;
} catch (const std::exception& e) {
  return std::printf("FAIL: %s\n", e.what()), 1;
}
