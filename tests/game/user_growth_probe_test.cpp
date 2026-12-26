// B10b (user training growth, ml/user_growth.h) against probe 81 leg B. Acceptance, written before the port (private-reference/b10/notes.md,
// 2026-12-04 session 82):
//  A1. Pairs 1 and 3 (days 176, 178; no prepared user match): from edit81b_n_in, user_growth_step(days 1) gives edit81b_n_out's
//      accumulators at the 28 ability ids of every table entry and the 28 ability values of every member exactly.
//  A2. The member set equals the day's GROW_IN refs in run81b.log.
//  A3. Reported: members' progress (+0x155) in/out; other accumulator ids that differ (other helpers of the weekly step).
//  A4. Pairs 2 and 4 (match days 177, 179: the user match's result record supplies the match term) exact as in A1.
// Needs PES_DATA (the pinned exe beside it) and PES_PRIVATE; skips (77) otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/user_growth.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const pes::ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.development.user_growth.loaded || !t.development.season_dev.complete()) { std::printf("tables not loaded\n"); return 1; }
  const std::string dir = std::string(priv) + "/probe81/out/";
  // GROW_IN refs per weekly step n (WS_IN n=<n> starts a step).
  std::vector<std::set<uint64_t>> grow(5);
  {
    std::ifstream log(dir + "run81b.log");
    if (!log) { std::printf("missing run81b.log\n"); return 1; }
    std::string line;
    int n = 0;
    while (std::getline(log, line)) {
      if (line.rfind("WS_IN n=", 0) == 0) n = std::atoi(line.c_str() + 8);
      else if (line.rfind("GROW_IN ref=", 0) == 0 && n >= 1 && n <= 4) grow[size_t(n)].insert(std::stoull(line.substr(12, 16), nullptr, 16));
    }
  }
  std::vector<int> ids(t.development.season_dev.ids.begin(), t.development.season_dev.ids.end());
  ids.insert(ids.end(), t.development.user_growth.extra_ids.begin(), t.development.user_growth.extra_ids.end());
  int fails = 0;
  for (int n = 1; n <= 4; ++n) {
    const auto ein = slurp(dir + "edit81b_" + std::to_string(n) + "_in.bin"), eout = slurp(dir + "edit81b_" + std::to_string(n) + "_out.bin");
    if (ein.empty() || eout.empty()) { std::printf("missing pair %d\n", n); ++fails; continue; }
    pes::ml::World w = pes::platform::load_ml_world(ein);
    const pes::ml::World out = pes::platform::load_ml_world(eout);
    const bool match_day = n == 2 || n == 4;
    std::set<uint64_t> members;
    for (uint32_t i = 0; i < w.players.size(); ++i)
      if (pes::ml::in_user_club(w, i)) members.insert(uint64_t(w.players[i].id30) << 32 | i);
    const pes::ml::UserGrowthReport r = pes::ml::user_growth_step(w, t.development, 1);
    int acc_bad = 0, acc_ok = 0, ab_bad = 0, ab_ok = 0, other_acc = 0, prog_bad = 0;
    for (size_t k = 0; k < w.training.size() && k < out.training.size(); ++k) {
      const auto &a = w.training[k], &b = out.training[k];
      if (a.ref >> 32 == 0) continue;
      for (size_t id = 0; id < a.acc.size(); ++id) {
        const bool listed = std::find(ids.begin(), ids.end(), int(id)) != ids.end();
        if (!listed) { other_acc += a.acc[id] != b.acc[id]; continue; }
        if (a.acc[id] == b.acc[id]) { ++acc_ok; continue; }
        ++acc_bad;
        if (acc_bad <= 5)
          std::printf("pair %d entry %zu ref %016llx id %zu: ours %d game %d\n", n, k, (unsigned long long)a.ref, id, a.acc[id], b.acc[id]);
      }
    }
    for (uint64_t ref : members) {
      const uint32_t i = uint32_t(ref & 0xFFFF);
      for (int id : ids) {
        if (w.dev[i].f[size_t(id)] == out.dev[i].f[size_t(id)]) { ++ab_ok; continue; }
        ++ab_bad;
        if (ab_bad <= 5) std::printf("pair %d player %u id %d: ours %d game %d\n", n, i, id, w.dev[i].f[size_t(id)], out.dev[i].f[size_t(id)]);
      }
      prog_bad += w.dev[i].progress != out.dev[i].progress;
    }
    const bool same_members = members == grow[size_t(n)];
    std::printf("pair %d%s: %zu members (log %zu, %s), %d carries, %d progress; accumulators %d equal %d differ; abilities %d equal %d differ; "
                "other ids differing %d; progress differing %d; %zu issues\n",
                n, match_day ? " (match day)" : "", members.size(), grow[size_t(n)].size(), same_members ? "same" : "DIFFERENT",
                r.carries, r.progress, acc_ok, acc_bad, ab_ok, ab_bad, other_acc, prog_bad, r.issues.size());
    if (!same_members) ++fails;
    if (acc_bad || ab_bad || !r.issues.empty()) ++fails;
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
