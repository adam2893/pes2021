// Club ranking: msvc_sort unit checks always; with PES_DATA, 555 recorded strengths and ranks from game files only.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "competition/club_ranking.h"
#include "pc/team_keys.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
using namespace pes::competition;

static void unit() {
  CHECK(club_strength(std::vector<uint8_t>{}) == 0);
  CHECK(club_strength(std::vector<uint8_t>{5, 7}) == 12);
  std::vector<uint8_t> v(13);
  for (int i = 0; i < 13; ++i) v[i] = uint8_t(i + 1);
  CHECK(club_strength(v) == 13 + 12 + 11 + 10 + 9 + 8 + 7 + 6 + 5 + 4 + 3);
  struct E { int k, order; };
  auto lt = [](const E& a, const E& b) { return a.k < b.k; };
  // insertion path (<= 32): equal keys keep input order
  std::vector<E> s;
  for (int i = 0; i < 30; ++i) s.push_back({(i * 7) % 5, i});
  msvc_sort(s, lt);
  for (size_t i = 1; i < s.size(); ++i)
    CHECK(s[i - 1].k < s[i].k || (s[i - 1].k == s[i].k && s[i - 1].order < s[i].order));
  // partition path: sorted, same multiset (tie order not asserted)
  for (int n : {33, 100, 555, 2000}) {
    std::vector<E> b;
    for (int i = 0; i < n; ++i) b.push_back({(i * 7919) % 97, i});
    msvc_sort(b, lt);
    CHECK(std::is_sorted(b.begin(), b.end(), lt));
    std::vector<int> ord;
    for (auto& e : b) ord.push_back(e.order);
    std::sort(ord.begin(), ord.end());
    for (int i = 0; i < n; ++i) CHECK(ord[i] == i);
  }
  // heap fallback (ideal exhausted) is only reached on adversarial input; check it sorts
  {
    std::vector<E> b;
    for (int i = 0; i < 200; ++i) b.push_back({(i * 31) % 17, i});
    pes::competition::detail::MsvcSort<E, decltype(lt)> m{b, lt};
    m.heap_sort(0, 200);
    CHECK(std::is_sorted(b.begin(), b.end(), lt));
  }
  CHECK(rank_clubs({{1, 5}, {2, 9}, {3, 7}}) == (std::vector<uint32_t>{2, 3, 1}));
}

static void from_data(const char* data) {
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const auto st = pes::platform::compute_club_strengths(vfs, std::string(data) + "/../PES2021.exe");
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/club_ranking_2026-11-05.txt");
  CHECK(f.good());
  std::string tag;
  std::vector<ClubStrength> clubs;
  std::vector<uint32_t> dumped;  // club team ids in dumped record order (probe 23)
  std::map<uint32_t, std::pair<uint32_t, uint32_t>> want;  // handle -> rank, strength
  while (f >> tag) {
    if (tag == "RECORD") {
      uint32_t id, idx, flags, b41c;
      f >> id >> idx >> flags >> b41c;
      if (flags != 0 || b41c == 123) continue;
      CHECK(idx == dumped.size());
      dumped.push_back(id);
    } else if (tag == "RANK") {
      std::string h; uint32_t r, s;
      f >> h >> r >> s;
      want[uint32_t(std::stoul(h, nullptr, 16))] = {r, s};
    } else f.ignore(1 << 16, '\n');
  }
  // Record order rebuilt from game files must equal the dump; the ranking below uses the rebuilt order.
  const auto recs = pes::platform::ml_club_records(vfs, std::string(data) + "/../PES2021.exe");
  size_t same = 0;
  for (size_t i = 0; i < recs.size() && i < dumped.size(); ++i) same += recs[i] == dumped[i];
  std::printf("club records from files: %zu, equal to the dump: %zu of %zu\n", recs.size(), same, dumped.size());
  CHECK(recs == dumped);
  // The whole ML team set from the MapTeam order: 659 teams, the clubs first, and the 10 Team.bin teams no ML dump holds left out
  // (they were the dump-taken exclusion list until 2026-11-24).
  const auto all = pes::platform::ml_team_records(vfs, std::string(data) + "/../PES2021.exe");
  std::printf("ML team records from files: %zu\n", all.size());
  CHECK(all.size() == 659 && std::equal(recs.begin(), recs.end(), all.begin()));
  for (uint32_t id : {140u, 2469u, 2696u, 2703u, 2704u, 65831u, 65846u, 69630u, 70709u, 70931u})
    CHECK(std::find(all.begin(), all.end(), id) == all.end());
  for (size_t i = 0; i < recs.size(); ++i) {
    const auto it = st.find(recs[i]);
    clubs.push_back({(recs[i] << 14) | uint32_t(i), it == st.end() ? 0 : it->second});
  }
  int sok = 0, rok = 0;
  for (const auto& c : clubs) {
    const auto w = want.find(c.handle);
    if (w != want.end() && w->second.second == c.strength) ++sok;
  }
  const auto order = rank_clubs(clubs);
  for (size_t i = 0; i < order.size(); ++i) {
    const auto w = want.find(order[i]);
    if (w != want.end() && w->second.first == i + 1) ++rok;
  }
  std::printf("clubs %zu, RANK lines %zu\nstrengths match %d of %zu\nranks match %d of %zu\n", clubs.size(), want.size(), sok, want.size(), rok, want.size());
  CHECK(clubs.size() == 555 && want.size() == 555 && sok == 555 && rok == 555);
}

int main() {
  unit();
  if (const char* d = std::getenv("PES_DATA"); d && *d) from_data(d);
  else std::printf("PES_DATA unset: data check skipped\n");
  std::printf(fails ? "FAILED\n" : "club_ranking ok\n");
  const char* d = std::getenv("PES_DATA");
  return fails ? 1 : (d && *d) ? 0 : 77;  // 77: the data check did not run (reported as skipped)
}
