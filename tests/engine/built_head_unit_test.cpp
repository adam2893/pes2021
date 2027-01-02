// Which hair a head gets that is put together from parts, by made-up rows of the table of appearances; with PES_DATA and the argument "files" by all its rows:
// every file that is named is there.
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "formats/fpk/fpk.h"
#include "scene/built_head.h"
#include "vfs/vfs.h"

using pes::scene::Hair, pes::scene::hair_of;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

struct Row {
  uint32_t kind = 0, cut = 0, length = 0, wave = 0, band = 0, fall = 0, amount = 0, strands = 0, line = 0, width = 0, number = 0;
  Hair hair() const {
    std::array<uint32_t, 14> r{};
    r[11] = kind | cut << 4, r[12] = length | wave << 3 | band << 8;
    r[13] = number << 4 | fall << 16 | amount << 19 | strands << 22 | line << 25 | width << 28;
    return hair_of(r);
  }
};

void colours() {
  std::array<uint32_t, 14> r{};
  const auto near = [](const pes::fmdl::Float4& a, float x, float y, float z) { return std::fabs(a[0] - x) < 1e-4f && std::fabs(a[1] - y) < 1e-4f && std::fabs(a[2] - z) < 1e-4f; };
  r[10] = 5u << 14 | 4u << 20 | 3u << 26, r[12] = 1u << 9;
  auto c = pes::scene::hair_colours(r);
  CHECK(near(c.colour, 0.0929f, 0.0775f, 0.0620f) && near(c.screen, 0, 0, 0) && near(c.multiply, 0, 0, 0) && near(c.band, 0.1701f, 0.1701f, 0.1701f));
  r[13] = 3u << 12 | 7;  // a dye, as one man of the captured picture has it
  c = pes::scene::hair_colours(r);
  CHECK(near(c.colour, 0.0774f, 0.0620f, 0.0466f) && near(c.screen, 0.4275f, 0.2941f, 0.1843f) && near(c.multiply, 0.5176f, 0.4392f, 0.3294f));
  CHECK(pes::scene::eye_colour(r) == 7);
  r[13] = 11;
  CHECK(pes::scene::eye_colour(r) == 0);
}

int files() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return std::puts("skipped: PES_DATA is not set"), 77;
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const auto rows = pes::fpk::plain(vfs.read("common/character0/model/character/appearance/PlayerAppearance.bin"));
  const std::string folder = "Asset/model/character/face/edithair/";
  std::map<std::string, size_t> names;
  size_t people = 0, usual = 0;
  for (size_t at = 0; at + 60 <= rows.size(); at += 60, ++people) {
    std::array<uint32_t, 14> row;
    std::memcpy(row.data(), &rows[at + 4], sizeof row);
    const Hair h = hair_of(row);
    usual += h == hair_of(std::array<uint32_t, 14>{});
    ++names[folder + "model/" + h.model + "/#Win/face.fpk"], ++names[folder + "shell/#windx11/" + h.scalp + "_bsm_alp.ftex"];
    if (!h.strands.empty() && !h.strands.starts_with("sp_")) ++names[folder + "parts/#windx11/" + h.strands + "_bsm_alp.ftex"];
    if (!h.wave.starts_with("sp_")) for (const char* more : {"_nrm", "_srm", "_trm"}) ++names[folder + "shell/#windx11/S_" + h.wave + more + ".ftex"];
  }
  for (const auto& [path, times] : names) if (!vfs.exists(path)) std::printf("FAIL: no %s, %zu times\n", path.c_str(), times), ++fails;
  std::printf("%zu people, %zu files, %zu with the usual hair\n", people, names.size(), usual);
  CHECK(people > 10000 && names.size() > 500 && usual * 20 < people);
  return fails != 0;
}

}  // namespace

int main(int argc, char**) try {
  if (argc > 1) return files();
  colours();
  const Hair usual{"vs_nr_up_00_NM", "S_st1_O_NM_pt10", "st1_sb3", "st1"};
  CHECK(Row{}.hair() == usual);
  const Row plain{.kind = 1, .cut = 3, .length = 5, .wave = 6, .fall = 3, .amount = 6, .strands = 4, .line = 3, .width = 2};
  CHECK((plain.hair() == Hair{"lg_nr_bk_19_NM", "S_cl1_M_NM_pt01", "cl1_sb3", "cl1"}));
  Row r = plain;
  r.band = 1;
  CHECK(r.hair().model == "lg_nr_bk_19_NM_acc");
  r.length = 3;
  CHECK(r.hair().model == "st_nr_bk_19_NM");                                     // only medium and long hair takes a band
  r = plain, r.strands = 1;
  CHECK(r.hair().scalp == "S_cl1_M_NM_pt10" && r.hair().strands == "cl1_sb0");    // the thinner strands go with one picture of the scalp
  r.length = 2;
  CHECK(r.hair().scalp == "S_cl1_M_NM_pt01" && r.hair().strands == "cl1_sb3");    // very short: always the last
  r = plain, r.kind = 3, r.amount = 0;
  CHECK(r.hair().model == "lg_mh_bk_NM" && r.hair().strands == "cl1_sb3");
  r.kind = 4, r.wave = 1;
  CHECK((r.hair() == Hair{"lg_af_bk_NM", "S_cl1_M_NM_pt01", "af_sb3", "cl1"}));   // strands of their own, and their own waves below
  r.kind = 6;
  CHECK(r.hair().wave == "cl2");
  CHECK((Row{.cut = 1, .length = 1, .wave = 1, .line = 1, .width = 1}.hair() == Hair{"sh_NW", "S_sh_st1_O_NW_pt10", "", "st1"}));
  CHECK((Row{.kind = 7, .number = 12}.hair() == Hair{"sp_ty012", "S_sp_ty012", "sp_ty012", "sp_ty012"}));
  CHECK(Row{.kind = 7}.hair() == usual);
  r = plain, r.width = 0;
  CHECK(r.hair() == usual);                                                       // something missing
  r = plain, r.fall = 7;
  CHECK(r.hair() == usual);                                                       // a number without a name
  if (!fails) std::puts("built_head: as it should be");
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("FAIL: %s\n", e.what());
  return 1;
}
