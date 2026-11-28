// K9: the search half of the creation-day club pass (scout/player_search.h) against probe 62c / 62d (Wuhan Zall 4095, 1 January 2020).
// Input: EditData at MLSetup_Run's return (edit62c_mr.bin), the generator state there (run62c.log, the B62C_RNG line after
// MLSetup_Run_return) advanced by the creation job's 6 draws, then ComAgent_SearchPassClubs. Expected, from probe 62d's log (run62d.log): the
// search thread's draws are the TopUpPositions draws (bounds in the log, ret 0x140FB29E2 / 0x140FB2A22 / the Below(3) site), and every other
// draw there belongs to ComAgent_PlanTransfer (Below(100) at 0x140F29AC1, Below(3) at 0x140F2BC62). The offers are not ported, so each planned
// entry consumes those two draws as a stand-in right after its club's results (the AfterClub hook); they are cut from the search's draws.
// The players that moved in the real game (edit62c_bs.bin against edit62c_mr.bin: slot-0 team changed) must be among the planned entries.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/player_search.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

static std::vector<std::string> lines(const std::string& p) {
  std::ifstream f(p);
  std::vector<std::string> out;
  for (std::string l; std::getline(f, l);) out.push_back(l);
  return out;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string d62c = std::string(priv) + "/probe62c/out/", d62d = std::string(priv) + "/probe62d/out/";
  const auto mr = slurp(d62c + "edit62c_mr.bin"), bs = slurp(d62c + "edit62c_bs.bin");
  const auto l62c = lines(d62c + "run62c.log"), l62d = lines(d62d + "run62d.log");
  if (mr.empty() || bs.empty() || l62c.empty() || l62d.empty()) { std::printf("probe 62c / 62d files missing: skipped\n"); return 77; }

  // The generator at MLSetup_Run's return.
  std::array<uint32_t, 4> state{};
  bool have_state = false;
  for (size_t i = 0; i + 1 < l62c.size() && !have_state; ++i)
    if (l62c[i].find("B62C 20 MLSetup_Run_return") != std::string::npos) {
      std::istringstream in(l62c[i + 1]);
      std::string tag, ptr;
      in >> tag >> ptr;
      for (auto& v : state) { std::string w; in >> w; v = uint32_t(std::stoul(w, nullptr, 16)); }
      have_state = tag == "B62C_RNG";
    }
  CHECK(have_state);

  // The search thread's draws in probe 62d: every C62D_BELOW after C62D_ADV n=6, minus ComAgent_PlanTransfer's two sites.
  std::vector<uint32_t> want_search;
  size_t want_plan = 0;
  bool after6 = false;
  for (const std::string& l : l62d) {
    if (l.find("C62D_ADV n=6 ") != std::string::npos) after6 = true;
    if (!after6 || l.find("C62D_BELOW") == std::string::npos) continue;
    const size_t r = l.find("ret="), b = l.find("bound=");
    const uint64_t ret = std::stoull(l.substr(r + 4, 16), nullptr, 16);
    const uint32_t bound = uint32_t(std::stoul(l.substr(b + 6), nullptr, 16));  // cdb prints %x
    if (ret == 0x140f29ac1ull || ret == 0x140f2bc62ull) ++want_plan; else want_search.push_back(bound);
  }
  std::printf("probe 62d: %zu search draws, %zu PlanTransfer draws\n", want_search.size(), want_plan);
  CHECK(want_search.size() == 6 && want_plan == 12);

  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.rating.complete() && t.renew.loaded && t.search.loaded && t.search.player_loaded);
  const ml::World w = platform::load_ml_world(mr), after = platform::load_ml_world(bs);
  std::printf("world: %zu teams, %zu players, date %08x\n", w.teams.size(), w.players.size(), w.date);

  competition::Xorshift128 rng;
  rng.s = state;
  for (int i = 0; i < 6; ++i) rng.next();  // the creation job: Below(21) and five Next
  std::vector<uint32_t> trace;
  rng.trace = &trace;
  std::set<size_t> standin;
  const auto clubs = scout::search_pass_clubs(w, platform::load_team_search_fields(mr), t, rng, [&](const scout::ClubSearch& cs, competition::Xorshift128& g) {
    // Stand-in for ComAgent_PlanTransfer's two draws per entry (the sale roll Below(100); probe 62d logs bounds in hex, ContractLength bound 3) until the offers are ported.
    for (size_t i = 0; i < cs.results.size(); ++i) {
      standin.insert(trace.size());
      g.below(100);
      standin.insert(trace.size());
      g.below(3);
    }
  });
  std::vector<uint32_t> got_search;
  for (size_t i = 0; i < trace.size(); ++i) if (!standin.count(i)) got_search.push_back(trace[i]);
  std::printf("search draws (bounds):");
  for (uint32_t b : got_search) std::printf(" %u", b);
  std::printf("\nexpected             :");
  for (uint32_t b : want_search) std::printf(" %u", b);
  std::printf("\n");
  CHECK(got_search == want_search);

  std::set<uint32_t> planned;
  size_t entries = 0;
  for (const auto& cs : clubs)
    for (const auto& r : cs.results) {
      ++entries;
      planned.insert(r.player);
      std::printf("planned: club %08x (team %zu) player %u process %u kind %u\n", r.club, cs.team, r.player, unsigned(r.process), r.kind);
    }
  CHECK(entries == 6);

  std::set<uint32_t> moved;
  for (size_t i = 0; i < w.players.size() && i < after.players.size(); ++i)
    if (w.players[i].team0 != after.players[i].team0) moved.insert(uint32_t(i));
  std::printf("moved in the game (slot 0 team changed):");
  for (uint32_t p : moved) std::printf(" %u%s", p, planned.count(p) ? "(planned)" : "(NOT planned)");
  std::printf("\n");
  CHECK(!moved.empty() && std::includes(planned.begin(), planned.end(), moved.begin(), moved.end()));

  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
