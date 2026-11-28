// K9: a Master League Original Lineup career (EditData +0x17893F4 = 0) from the files and the career settings, against probe 62 (Arsenal,
// default settings; private-reference/probe62/out), or with OL_PROBE / OL_CLUB another probe's career (62j to 62l are Club Team
// Lineup careers). The constructor runs over an empty base World:
//   - at BuildSeason entry (the constructor's world_s0: after the creation job and the first day's club pass, K9): every constructed field
//     against the BuildSeason-entry dump (the finance block separately, 2a);
//   - with the coach (the creation job and BuildSeason): S0 against the probe log's BuildSeason-entry generator, the built match, day and
//     competition groups against the BuildSeason-return dump, and the generator at the return (S1).
// The seed word is the clock word the probe logged at MLSetup_Run entry. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA / PES_PRIVATE not set: skipped\n"); return 77; }
  // OL_PROBE (default probe62): the probe directory under PES_PRIVATE, its dump prefix edit<N>_, log tag B<N> (upper case) and
  // OL_CLUB the user club (default 101, Arsenal) - probe 62b runs with OL_PROBE=62b and its club
  const std::string pn = std::getenv("OL_PROBE") ? std::getenv("OL_PROBE") : "62";
  std::string tag = "B" + pn;
  for (auto& ch : tag) ch = char(std::toupper(static_cast<unsigned char>(ch)));
  const std::string dir = std::string(priv) + "/probe" + pn + "/out/";
  auto slurp = [](const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}); };
  const auto bsd = slurp(dir + "edit" + pn + "_bs.bin"), rtd = slurp(dir + "edit" + pn + "_ret.bin");
  if (bsd.empty() || rtd.empty()) { std::printf("probe %s missing: skipped\n", pn.c_str()); return 77; }
  // the probe log's generator at MLSetup_Run entry (the seed word is its first word), BuildSeason entry (S0) and return (S1)
  std::array<uint32_t, 4> run{}, s0{}, s1{};
  {
    std::ifstream lg(dir + "run" + pn + ".log");
    const std::string rng_tag = tag + "_RNG";
    std::string l, last;
    while (std::getline(lg, l)) {
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (l.rfind(tag + " ", 0) == 0) last = l;
      if (l.rfind(rng_tag, 0) == 0) {
        std::istringstream in(l.substr(l.find(' ', rng_tag.size() + 5) + 1));
        std::array<uint32_t, 4> s{};
        for (auto& x : s) { std::string h; in >> h; x = uint32_t(std::stoul(h, nullptr, 16)); }
        if (last.find("MLSetup_Run_entry") != std::string::npos) run = s;
        if (last.find("BuildSeason_entry") != std::string::npos) s0 = s;
        if (last.find("BuildSeason_return") != std::string::npos) s1 = s;
      }
    }
  }
  std::printf("probe %s log:", pn.c_str());
  std::printf(" run %08x, S0 %08x %08x %08x %08x, S1 %08x\n", run[0], s0[0], s0[1], s0[2], s0[3], s1[0]);
  CHECK(run[0] != 0 && s0[0] != 0 && s1[0] != 0);
  const ml::World bs = platform::load_ml_world(bsd), ret = platform::load_ml_world(rtd);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  vfs::Vfs v;
  v.mount_game(data);
  auto u32 = [&](size_t o) { return uint32_t(bsd[o]) | uint32_t(bsd[o + 1]) << 8 | uint32_t(bsd[o + 2]) << 16 | uint32_t(bsd[o + 3]) << 24; };
  platform::CareerSettings st;
  st.coach = u32(0x17B54D8);
  st.budget_level = bsd[0x1789487];
  st.own_fake_slots = bsd[0x1789466] != 0;
  st.club_team_lineup = bsd[0x17893F4] != 0;
  // the user league (+0x1789400): the creation menu's choice for a club in no league; for any other club the same as the derived one
  const int menu_league = int(uint16_t(bsd[0x1789400] | bsd[0x1789401] << 8));
  // a Club Team Lineup dump (+0x17893F4 = 1, probes 62j to 62l) runs the same checks with that setting
  std::printf("lineup: %s\n", st.club_team_lineup ? "Club Team Lineup" : "Original Lineup");
  const uint32_t club = std::getenv("OL_CLUB") ? uint32_t(std::stoul(std::getenv("OL_CLUB"))) : 101u;
  st.user_league = menu_league;  // equal to the derived league for a club in one (probes 62, 62b, 62e to 62g)

  // 1. BuildSeason entry: the World the constructor keeps there (world_s0, after the creation job and the first day's club pass). With
  //    the coach it is the full run's; the constructor without the coach also stops there, but cannot run the club pass (K9), so it is
  //    used only when the dump has no coach.
  const auto cb = platform::construct_world(v, exe, club, run[0], ml::World{}, st);
  platform::CareerSettings nc = st;
  nc.coach = 0;
  const auto c = st.coach && cb.world_s0 ? cb : platform::construct_world(v, exe, club, run[0], ml::World{}, nc);
  const ml::World& at_s0 = c.world_s0 ? *c.world_s0 : c.world;
  for (const auto& s : c.issues) std::printf("issue: %s\n", s.c_str());
  for (const auto& s : c.notes) std::printf("note: %s\n", s.c_str());
  // EditData's 366th day row: Calendar_FillEventSlots writes 365 rows, the last keeps memory from before (creation_constructed_test's rule)
  auto same = [](const ml::FieldStat& f) {
    return f.field == "calendar.day_matches" ? f.only_ref == 0 && f.only_got == 0 && f.equal + 1 >= f.compared : f.same();
  };
  size_t differ = 0;
  for (const auto& f : ml::compare_worlds(bs, at_s0, c.stand_ins()).fields) {
    // the finance block is the creation job's (ml::reset_club_finance), so it is checked with the coach (2a)
    if (same(f) || f.field.rfind("finance.", 0) == 0) continue;
    ++differ;
    const auto pv = c.provenance.find(f.field);
    std::printf("  BuildSeason entry: %-28s %6zu of %6zu equal (%s)\n", f.field.c_str(), f.equal, f.compared,
                pv == c.provenance.end() ? "no provenance" : platform::source_name(pv->second));
    for (const auto& x : f.examples) std::printf("      %s\n", x.c_str());
  }
  std::printf("Original Lineup at BuildSeason entry: %zu fields differ\n", differ);
  CHECK(c.ok() && differ == 0);

  // 2. with the coach: S0, the build, S1
  const bool s0_eq = cb.s0 && cb.rng_s0.s == s0, s1_eq = cb.rng.s == s1;
  std::printf("S0 %s, S1 %s (coach %u)\n", s0_eq ? "equal" : "DIFFERENT", s1_eq ? "equal" : "DIFFERENT", st.coach);
  CHECK(s0_eq && s1_eq);
  // 2a. the finance block (the creation job's, then Finance_InitBudgets) against the BuildSeason-entry dump
  size_t fdiff = 0;
  for (const auto& f : ml::compare_worlds(bs, cb.world_s0 ? *cb.world_s0 : cb.world, cb.stand_ins()).fields) {
    // finance.step is the constructor's record of the last step's bookings (World::Finance::step_add, month_*), not EditData: a dump
    // never holds it
    if (f.field.rfind("finance.", 0) != 0 || f.same() || f.field == "finance.step") continue;
    ++fdiff;
    std::printf("  finance at BuildSeason entry: %-28s %6zu of %6zu equal\n", f.field.c_str(), f.equal, f.compared);
    for (const auto& x : f.examples) std::printf("      %s\n", x.c_str());
  }
  CHECK(fdiff == 0);
  // 2b. the build's fields against the BuildSeason-return dump
  size_t bdiff = 0;
  for (const auto& f : ml::compare_worlds(ret, cb.world, cb.stand_ins()).fields) {
    const bool built = f.field.rfind("match.", 0) == 0 || f.field == "calendar.day_matches" || f.field.rfind("competition.", 0) == 0;
    if (!built || same(f) || f.field == "competition.next_entrants") continue;
    ++bdiff;
    std::printf("  BuildSeason return: %-28s %6zu of %6zu equal\n", f.field.c_str(), f.equal, f.compared);
    for (const auto& x : f.examples) std::printf("      %s\n", x.c_str());
  }
  std::printf("Original Lineup build: %zu built fields differ\n", bdiff);
  CHECK(bdiff == 0);
  std::printf(fails ? "FAILED\n" : "original_lineup ok\n");
  return fails ? 1 : 0;
}
