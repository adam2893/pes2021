// K9: the creation-day club pass (scout/club_pass.h: window status, ComAgent_SearchPassClubs, PlanTransfer's offers and checks, the deal
// execution) against probe 62c (Wuhan Zall 4095, Original Lineup, 1 January 2020). Input: EditData at MLSetup_Run's return
// (edit62c_mr.bin) with its club-pass fields (platform::load_club_pass_input), the generator there (run62c.log, the B62C_RNG line after
// MLSetup_Run_return) advanced by the creation job's 6 draws. Expected:
//   - the window status is 2 and the pass runs;
//   - the generator after the pass equals the one probe 62c logged at BuildSeason entry (S0), so every draw of the pass is reproduced;
//   - the draws come as probe 62d logged them for the same career (a different run, so only the seed-independent shape is compared): per
//     club one TopUpPositions draw, then per planned entry PlanTransfer's Below(100) and ContractLength's draw;
//   - the World after the deals against the BuildSeason-entry dump (edit62c_bs.bin): every player, development and team field equal
//     (compare_worlds; the club pass is the only step between the two dumps that writes them).
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "ml/world_diff.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_pass.h"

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

  // The generator at MLSetup_Run's return and at BuildSeason entry (S0).
  auto rng_after = [&](const char* boundary, std::array<uint32_t, 4>& out) {
    for (size_t i = 0; i + 1 < l62c.size(); ++i)
      if (l62c[i].find(boundary) != std::string::npos) {
        std::istringstream in(l62c[i + 1]);
        std::string tag, ptr;
        in >> tag >> ptr;
        for (auto& v : out) { std::string w; in >> w; v = uint32_t(std::stoul(w, nullptr, 16)); }
        return tag == "B62C_RNG";
      }
    return false;
  };
  std::array<uint32_t, 4> state{}, s0{};
  CHECK(rng_after("B62C 20 MLSetup_Run_return", state));
  CHECK(rng_after("B62C final BuildSeason_entry", s0));

  // Probe 62d's draws after the creation job's six advances, in order (cdb prints the bound in hex).
  std::vector<uint32_t> want;
  bool after6 = false;
  for (const std::string& l : l62d) {
    if (l.find("C62D_ADV n=6 ") != std::string::npos) after6 = true;
    if (!after6 || l.find("C62D_BELOW") == std::string::npos) continue;
    want.push_back(uint32_t(std::stoul(l.substr(l.find("bound=") + 6), nullptr, 16)));
  }
  CHECK(want.size() == 18);

  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.rating.complete() && t.renew.loaded && t.search.loaded && t.search.player_loaded);
  ml::World w = platform::load_ml_world(mr);
  const ml::World ref = platform::load_ml_world(bs);
  const scout::ClubPassInput in = platform::load_club_pass_input(mr);
  std::printf("world: %zu teams, %zu players, date %08x, ML month %d\n", w.teams.size(), w.players.size(), w.date, in.season_month);

  competition::Xorshift128 rng;
  rng.s = state;
  for (int i = 0; i < 6; ++i) rng.next();  // the creation job: Below(21) and five Next
  std::vector<uint32_t> trace;
  rng.trace = &trace;
  const auto rep = scout::run_creation_club_pass(w, in, t, rng);
  for (const auto& s : rep.issues) std::printf("issue: %s\n", s.c_str());
  CHECK(rep.window_status == 2 && rep.ran && rep.issues.empty());
  std::printf("draws:   ");
  for (uint32_t b : trace) std::printf(" %u", b);
  std::printf("\nexpected:");
  for (uint32_t b : want) std::printf(" %u", b);
  std::printf("\n%zu planned, %zu deals\n", rep.planned, rep.deals.size());
  CHECK(rng.s == s0);
  // the shape: as many draws; the search's and PlanTransfer's bounds as logged; the ContractLength bound depends on the player's age
  CHECK(trace.size() == want.size());
  for (size_t i = 0; i < trace.size() && i < want.size(); ++i)
    if (i % 3 != 2) CHECK(trace[i] == want[i]);
    else CHECK(trace[i] == 2 || trace[i] == 3);
  for (const auto& cs : rep.searches)
    for (const auto& r : cs.results)
      std::printf("planned: club %08x player %u (id %u) age %d state %u\n", r.club, r.player, w.players[r.player].id30, w.players[r.player].age,
                  w.players[r.player].w13c & 0xF);
  for (const auto& d : rep.deals)
    std::printf("deal: player %u (id %u) %08x -> %08x%s, contract %08x, wage %d, fee %d\n", d.player, w.players[d.player].id30, d.seller, d.buyer,
                d.loan ? " (loan)" : "", d.contract_end, d.wage, d.fee);

  size_t differ = 0;
  for (const auto& f : ml::compare_worlds(ref, w, {}).fields) {
    const bool ours = f.field.rfind("player.", 0) == 0 || f.field.rfind("dev.", 0) == 0 || f.field.rfind("team.", 0) == 0;
    if (!ours || f.same()) continue;
    ++differ;
    std::printf("  %-28s %6zu of %6zu equal\n", f.field.c_str(), f.equal, f.compared);
    for (const auto& x : f.examples) std::printf("      %s\n", x.c_str());
  }
  std::printf("after the pass against BuildSeason entry: %zu player / team fields differ\n", differ);
  CHECK(differ == 0);

  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
