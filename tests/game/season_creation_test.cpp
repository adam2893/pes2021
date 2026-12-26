// K6: the creation BuildSeason against probe 58 (Arsenal, 1 July 2020): the include vector BuildSeason received (IDS lines of run58.log)
// from the BuildSeason-entry World; then K6c: the whole build (run_creation_build) from S0 on probes 58, 59 (Arsenal) and 60 (an
// Argentine club, K6d) against their return dumps.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "ml/fixture_records.h"
#include "ml/season_creation.h"
#include "ml/world_diff.h"
#include <array>
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe58/edit58_bs.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  std::ifstream lg(std::string(priv) + "/probe58/run58.log");
  if (e.empty() || !lg) { std::printf("probe 58 missing: skipped\n"); return 77; }
  // The logged include vector: "IDS n=<n>" then dw lines (address, then up to 8 u16 words in hex).
  std::vector<int> want;
  size_t n = 0;
  for (std::string l; std::getline(lg, l);) {
    if (l.rfind("IDS n=", 0) == 0) { n = std::stoul(l.substr(6)); continue; }
    if (n && want.size() < n && l.size() > 20 && l[8] == '`') {
      std::istringstream in(l.substr(l.find(' ')));
      for (std::string w; in >> w && want.size() < n;) want.push_back(std::stoi(w, nullptr, 16));
    }
  }
  const ml::World w = platform::load_ml_world(e);
  const auto t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const auto got = ml::creation_build_regs(w, t.competitions);
  std::printf("include vector: logged %zu, built %zu, %s\n", want.size(), got.size(), got == want ? "equal" : "DIFFERENT");
  CHECK(want.size() == 91 && got == want);
  if (got != want)
    for (size_t i = 0; i < std::max(got.size(), want.size()); ++i)
      if (i >= got.size() || i >= want.size() || got[i] != want[i]) { std::printf("first difference at %zu\n", i); break; }

  // K6c: the whole build on probes 58 and 59 from S0, against the BuildSeason return dumps.
  auto t2 = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t2.competitions.derbies = platform::read_derbies(data);
  for (int probe : {58, 59, 60}) {  // 60: another user club (K6d)
    const std::string dir = std::string(priv) + "/probe" + std::to_string(probe) + "/";
    auto slurp = [](const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}); };
    const auto bsd = slurp(dir + "edit" + std::to_string(probe) + "_bs.bin"), rtd = slurp(dir + "edit" + std::to_string(probe) + "_ret.bin");
    if (bsd.empty() || rtd.empty()) { std::printf("probe %d missing: skipped\n", probe); if (probe == 60) continue; return 77; }
    std::array<uint32_t, 4> s0{}, s1{};
    std::ifstream lg2(dir + "run" + std::to_string(probe) + ".log");
    for (std::string l; std::getline(lg2, l);)
      for (auto [tag, dst] : {std::pair{"S0 ", &s0}, std::pair{"S1 ", &s1}})
        if (l.rfind(tag, 0) == 0) { std::istringstream in(l.substr(3)); for (auto& v : *dst) { std::string x; in >> x; v = uint32_t(std::stoul(x, nullptr, 16)); } }
    ml::World bw = platform::load_ml_world(bsd);
    const ml::World ref = platform::load_ml_world(rtd);
    competition::Xorshift128 rng;
    rng.s = s0;
    const auto rep = ml::run_creation_build(bw, t2, rng, 2020);
    std::printf("probe %d: %zu entries, %zu lists, %zu regulations filed, %zu records (%zu undated); generator at return %s\n", probe,
                rep.entries.size(), rep.lists_set, rep.regs_filed, rep.records_filed, rep.undated, rng.s == s1 ? "= S1" : "DIFFERS from S1");
    CHECK(rng.s == s1 && rep.records_filed == 6345 && rep.undated == 0);
    const auto d = ml::compare_worlds(ref, bw);
    for (const auto& f : d.fields) {
      const bool match = f.field.rfind("match.", 0) == 0, comp = f.field.rfind("competition.", 0) == 0 && f.field != "competition.next_entrants";
      // calendar.day_matches: row 365 is not a day (it overlaps calendar state that BuildSeason leaves to K8), so 365 of 366 rows
      const bool day = f.field == "calendar.day_matches";
      if (!match && !comp && !day) continue;
      const bool ok = f.only_ref == 0 && f.only_got == 0 && (day ? f.equal + 1 >= f.compared : f.equal == f.compared);
      std::printf("  %-26s %5zu of %5zu equal%s\n", f.field.c_str(), f.equal, f.compared, ok ? "" : "  <-");
      CHECK(ok);
    }
    // reg_words: every word of every regulation
    size_t same = 0, other = 0;
    for (const auto& [r, a] : ref.reg_words) {
      const auto& b = bw.reg_words.at(r);
      const bool eq = a.w300 == b.w300 && a.w308 == b.w308 && a.w30c == b.w30c && a.w304 == b.w304;
      if (eq) ++same;
      else { ++other; std::printf("  reg_words %d differ: w300 %08x/%08x w304 %08x/%08x w308 %08x/%08x\n", r, a.w300, b.w300, a.w304, b.w304, a.w308, b.w308); }
    }
    std::printf("  reg_words: %zu of %zu regulations equal in all four words\n", same, ref.reg_words.size());
    CHECK(other == 0);
    // K6e: OnCompetitionEntered's lists (ml::team_competitions, ml::entered_competitions) against the return dump: every team's 15 entries
    // at +0x2EC (id at +0, the rest of the 0x14 bytes unchanged from the entry dump) and the 32 lists at +0x178951C.
    {
      auto u16 = [](const std::vector<uint8_t>& e, size_t o) { return int(int16_t(e[o] | e[o + 1] << 8)); };
      auto u32 = [](const std::vector<uint8_t>& e, size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
      const auto tc = ml::team_competitions(bw, rep.entered);
      size_t teams_same = 0, nt = u32(rtd, 0xD0BCEC);
      for (size_t i = 0; i < nt; ++i) {
        const size_t o = 0xADF4BC + 0x690 * i;
        const auto it = tc.find(u32(rtd, o));
        bool eq = true;
        for (size_t k = 0; k < 15; ++k) {
          const int want = it != tc.end() && k < it->second.size() ? it->second[k] : -1;
          eq &= u16(rtd, o + 0x2EC + 0x14 * k) == want;
          eq &= std::equal(rtd.begin() + long(o + 0x2EE + 0x14 * k), rtd.begin() + long(o + 0x300 + 0x14 * k), bsd.begin() + long(o + 0x2EE + 0x14 * k));
        }
        teams_same += eq;
      }
      const auto ec = ml::entered_competitions(rep.entered);
      size_t lists_same = 0;
      for (size_t g = 0; g < 32; ++g) {
        bool eq = true;
        for (size_t k = 0; k < 200; ++k) {
          const size_t o = 0x1787A48 + 0x1AD0 + 0x640 * g + 8 * k;
          eq &= u32(rtd, o) == (k < ec.size() ? 0u : u32(bsd, o)) && u16(rtd, o + 4) == (k < ec.size() ? ec[k] : -1);
        }
        lists_same += eq;
      }
      std::printf("  entered %zu regulations; team competition lists equal %zu of %zu; the 32 entered lists equal %zu of 32\n", ec.size(), teams_same, nt, lists_same);
      CHECK(teams_same == nt && lists_same == 32);
    }
  }
  std::printf(fails ? "FAILED\n" : "season_creation ok\n");
  return fails ? 1 : 0;
}
