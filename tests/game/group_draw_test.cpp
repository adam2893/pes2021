// Replays tests/behaviour/competition/groupdraw_run27_2026-11-05.txt and groupdraw_run50_2026-11-16.txt (season 3, 190 of
// 190 Random_Percent99 draws) through draw_groups, plus synthetic checks.
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "competition/group_draw.h"

using namespace pes::competition;
using Vec = std::vector<uint32_t>;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static Xorshift128 advanced(Xorshift128 r, unsigned n) {
  while (n--) r.below(99);
  return r;
}

static void replay(const char* file) {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/" + file);
  CHECK(f.good());
  struct D { unsigned reg = 0, groups = 0, draws = 0; uint32_t holder = 0; Xorshift128 st; Vec pri, champs, in, expect; std::vector<GroupDrawTeam> team; };
  std::vector<D> ds;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string k;
    if (!(is >> k) || k[0] == '#') continue;
    if (k == "DRAW") { ds.emplace_back(); is >> ds.back().reg; continue; }
    if (ds.empty()) continue;
    D& d = ds.back();
    auto hex = [](const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); };
    std::string t;
    if (k == "GROUPS") is >> d.groups;
    else if (k == "DRAWS") is >> d.draws;
    else if (k == "STATE") for (auto& s : d.st.s) { is >> t; s = hex(t); }
    else if (k == "PRIORITY") while (is >> t) d.pri.push_back(hex(t));
    else if (k == "CHAMPS") while (is >> t) d.champs.push_back(hex(t));
    else if (k == "HOLDER") { is >> t; d.holder = hex(t); }
    else if (k == "IN") while (is >> t) d.in.push_back(hex(t));
    else if (k == "EXPECT") while (is >> t) d.expect.push_back(hex(t));
    else if (k == "TEAM") {
      std::string h; long long r; int c, l, n = -1;
      is >> h >> r >> c >> l >> n;
      d.team.push_back({hex(h), uint32_t(r), c, l, n});
    }
  }
  CHECK(ds.size() == 2);
  for (auto& d : ds) {
    std::map<uint32_t, GroupDrawTeam> by;
    for (auto& t : d.team) by[t.handle] = t;
    std::vector<GroupDrawTeam> in;
    for (uint32_t h : d.in) { CHECK(by.count(h)); in.push_back(by[h]); }
    Vec pri;
    if (d.reg == 3) {  // pot 1 from the holder and the super cup champions alone (no supplied priority)
      CHECK(d.holder != 0 && d.champs.size() == 14);
      pri = pot1_priority(d.holder, in, d.groups, d.champs);
      CHECK(pri == d.pri);
      std::printf("reg %u: pot 1 rule %s\n", d.reg, pri == d.pri ? "match" : "MISMATCH");
    }
    Xorshift128 rng = d.st;
    auto out = draw_groups(in, d.groups, pri, rng);
    CHECK(out.has_value());
    if (out) CHECK(*out == d.expect);
    CHECK(rng.s == advanced(d.st, d.draws).s);
    std::printf("reg %u: groups %u draws %u %s\n", d.reg, d.groups, d.draws, out && *out == d.expect ? "match" : "MISMATCH");
  }
}

static void pot1_rules() {
  // Entrants: nation 1 ranks 1, 2; nation 2 ranks 3, 4; nation 3 ranks 5, 6. Order of nations as kChampionCountryOrder.
  const int32_t n0 = kChampionCountryOrder[0], n1 = kChampionCountryOrder[1], n2 = kChampionCountryOrder[2];
  const std::vector<GroupDrawTeam> in = {{10, 1, -1, -1, n0}, {11, 2, -1, -1, n0}, {12, 3, -1, -1, n1},
                                         {13, 4, -1, -1, n1}, {14, 5, -1, -1, n2}, {15, 6, -1, -1, n2}};
  const uint32_t none = kInvalidTeamHandle;
  CHECK((pot1_priority(10, in, 8, {}) == Vec{10, 12, 14}));            // rank rule; the holder already stands for nation 0
  CHECK((pot1_priority(none, in, 8, {}) == Vec{10, 12, 14}));
  CHECK((pot1_priority(10, in, 8, std::vector<uint32_t>{11, none, 15}) == Vec{10, 11, 12, 15}));  // champion is not the best rank
  CHECK((pot1_priority(10, in, 8, std::vector<uint32_t>{10, none, none}) == Vec{10, 12, 14}));    // champion already listed: nothing more for the country
  CHECK((pot1_priority(10, in, 8, std::vector<uint32_t>{99, none, none}) == Vec{10, 12, 14}));    // champion outside the draw: country settled, none added
  CHECK((pot1_priority(11, in, 3, {}) == Vec{11, 10, 12}));            // fallback takes the best rank (10) even though 11 holds the nation; stops at `groups`
  CHECK(country_index(0xCC) == 2 && country_index(0xEC) == 4 && country_index(-4) == 0x18 && country_index(0xD2) == -1);
}

static void synthetic() {
  // 16 teams, 4 groups: 4 clubs of one league (one per pot) plus 12 distinct countries.
  // Same-association clubs never share a group.
  std::vector<GroupDrawTeam> t;
  for (uint32_t i = 0; i < 16; ++i) {
    bool eng = i % 4 == 0;
    t.push_back({i + 1, i + 1, eng ? -1 : int32_t(100 + i), eng ? 7 : -1});
  }
  unsigned ok = 0;
  for (uint32_t seed = 1; seed < 20; ++seed) {
    Xorshift128 rng{{seed, seed * 7 + 1, seed * 13 + 5, seed * 31 + 9}};
    auto out = draw_groups(t, 4, {}, rng);
    CHECK(out.has_value());
    if (!out) continue;
    ++ok;
    CHECK(out->size() == 16);
    CHECK(std::set<uint32_t>(out->begin(), out->end()).size() == 16);
    for (size_t g = 0; g < 4; ++g) {
      int eng = 0;
      for (size_t s = 0; s < 4; ++s) eng += ((*out)[g * 4 + s] - 1) % 4 == 0;
      CHECK(eng == 1);
    }
  }
  CHECK(ok == 19);
  Xorshift128 rng{{1, 2, 3, 4}};
  CHECK(!draw_groups(std::vector<GroupDrawTeam>(7), 2, {}, rng));  // wrong size rejected, no draws consumed
  CHECK(rng.s == (std::array<uint32_t, 4>{1, 2, 3, 4}));
}

// Five and more clubs of one league over four groups: no draw can keep them apart, so the last ways of placing a club are
// taken. Every draw is complete all the same and lists each club once.
static void crowded() {
  for (uint32_t of_one = 5; of_one <= 16; ++of_one)
    for (uint32_t seed = 1; seed < 60; ++seed) {
      std::vector<GroupDrawTeam> t;
      for (uint32_t i = 0; i < 16; ++i) {
        const bool one = (i * 7 + seed) % 16 < of_one;
        t.push_back({i + 1, i + 1, one ? -1 : int32_t(100 + i), one ? 7 : -1});
      }
      Xorshift128 rng{{seed, seed * 7 + 1, seed * 13 + 5, seed * 31 + 9}};
      const auto out = draw_groups(t, 4, {}, rng);
      CHECK(out.has_value());
      if (!out) continue;
      const std::set<uint32_t> clubs(out->begin(), out->end());
      CHECK(out->size() == 16 && clubs.size() == 16 && *clubs.begin() == 1 && *clubs.rbegin() == 16);
    }
}

int main() {
  replay("groupdraw_run27_2026-11-05.txt");
  replay("groupdraw_run50_2026-11-16.txt");
  pot1_rules();
  synthetic();
  crowded();
  if (!fails) std::printf("group_draw ok\n");
  return fails ? 1 : 0;
}
