// The user club's agent plan in Master League (session 86, private-reference/b3/notes.md "Team_AutoSelectLineup mode 2"):
//  L1 Team_AutoSelectLineup in context mode 2 (match::auto_lineup_slots, cap 0x17) gives the lineup table probe 81 leg A logged after
//     the call in FUN_140F1D080, all 40 slots, on 16, 17 and 18 March 2021.
//  L2 build_club_plan for the user club (starters from that lineup, ComAgent_ClubPlan_CollectStarters) built from the 16 March dump equals
//     the plan probe 86 captured inside the 18 March ScoutComponent_Step: team, average, lows, starters, and each entry's slot, covered
//     position and flags. The game's plan is cached (rebuilt on a squad change only), so it is the one from before the 18 March growth.
//  L3 scout_step with that built plan, the records and IsTracked refs probe 86 logged and its generator reproduces the step: generator
//     and records at return.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "match/match_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_plan.h"
#include "scout/scout_step.h"

using namespace pes;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static uint32_t u32(const std::vector<uint8_t>& b, size_t o) { return b[o] | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24; }
static std::array<uint32_t, 4> words(const std::string& l, size_t at) {
  std::array<uint32_t, 4> r{};
  std::istringstream is(l.substr(at));
  for (auto& x : r) { std::string h; is >> h; x = uint32_t(std::stoul(h, nullptr, 16)); }
  return r;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string a = std::string(priv) + "/probe81/out/", b = std::string(priv) + "/probe86/out/";
  if (slurp(a + "edit81a_1.bin").empty() || slurp(b + "edit86_1.bin").empty()) { std::printf("probe 81 / 86 files missing: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const ml::MlTables t = platform::read_ml_tables(exe);
  CHECK(t.development.rating.complete() && t.development.dev.complete());

  // L1. The logged tables: "B81A Lineup n=<n>" then cdb `db` lines.
  std::vector<std::vector<int>> logged(4);
  {
    std::ifstream f(a + "run81a.log");
    int cur = 0;
    for (std::string l; std::getline(f, l);) {
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (l.rfind("B81A Lineup n=", 0) == 0) { cur = std::stoi(l.substr(14)); continue; }
      if (cur && l.size() > 68 && l[8] == '`') {
        std::string hex = l.substr(19, 49);
        std::replace(hex.begin(), hex.end(), '-', ' ');
        std::istringstream is(hex);
        for (std::string x; is >> x && logged[size_t(cur)].size() < 40;) logged[size_t(cur)].push_back(int(std::stoul(x, nullptr, 16)));
        if (logged[size_t(cur)].size() >= 40) cur = 0;
      } else {
        cur = 0;
      }
    }
  }
  for (int n = 1; n <= 3; ++n) {
    const ml::World w = platform::load_ml_world(slurp(a + "edit81a_" + std::to_string(n) + ".bin"));
    const ml::Team* u = w.user_team();
    CHECK(u != nullptr && logged[size_t(n)].size() == 40);
    if (!u || logged[size_t(n)].size() != 40) continue;
    const auto s = match::auto_lineup_slots(ml::sim_team(w, *u), t.development.rating, 0x17, 2);
    size_t ok = 0;
    for (size_t k = 0; k < 40; ++k) ok += s[k] == (logged[size_t(n)][k] == 0xFF ? -1 : logged[size_t(n)][k]);
    std::printf("L1 day %d: mode 2 lineup equals the logged table in %zu of 40 slots\n", n, ok);
    CHECK(ok == 40);
  }

  // L2. The captured plan: header +0 team, +0x188 starters per position, +0x195 lows, +0x1A2 average; entries of 0x20 bytes {ref, slot,
  // rating, reg_pos, slot_pos, age, flags}.
  const auto hdr = slurp(b + "plan86_1.bin"), vec = slurp(b + "vecA86_1.bin");
  CHECK(hdr.size() >= 0x1A3 && !vec.empty() && vec.size() % 0x20 == 0);
  if (hdr.size() < 0x1A3) { std::printf("user_plan_test: FAILED\n"); return 1; }
  const ml::World w16 = platform::load_ml_world(slurp(a + "edit81a_1.bin"));
  const scout::ClubPlan plan = scout::build_club_plan(w16, t, size_t(w16.user_team() - w16.teams.data()));
  CHECK(plan.team == u32(hdr, 0) && plan.average == hdr[0x1A2]);
  size_t lows = 0;
  for (size_t i = 0; i < 13; ++i) lows += plan.low[i] == hdr[0x195 + i] && plan.starters_at[i] == hdr[0x188 + i];
  size_t entries = 0, equal = 0;
  for (size_t o = 0; o + 0x20 <= vec.size(); o += 0x20, ++entries) {
    const uint32_t idx = u32(vec, o) & 0xFFFF;
    const auto it = std::find_if(plan.squad.begin(), plan.squad.end(), [&](const scout::PlanEntry& e) { return e.player == idx; });
    if (it != plan.squad.end() && it->slot == uint8_t(u32(vec, o + 8)) && it->slot_pos == int(u32(vec, o + 0x14)) && it->flags == u32(vec, o + 0x1C))
      ++equal;
  }
  std::printf("L2: plan from 16 March: average %d (game %d), positions %zu of 13, entries %zu of %zu (built %zu)\n", plan.average, hdr[0x1A2], lows,
              equal, entries, plan.squad.size());
  CHECK(lows == 13 && equal == entries && entries == plan.squad.size());

  // L3. The step on 18 March with that plan.
  std::array<uint32_t, 4> rng_in{}, rng_out{};
  std::vector<uint64_t> tracked;
  {
    std::ifstream f(b + "run86.log");
    int state = 0;  // 1 after Step_entry, 2 after Step_return
    for (std::string l; std::getline(f, l);) {
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (l.rfind("B66F Step_entry n=1", 0) == 0) state = 1;
      else if (l.rfind("B66F Step_return n=1", 0) == 0) state = 2;
      else if (l.rfind("B66F_RNG ", 0) == 0 && state) { (state == 1 ? rng_in : rng_out) = words(l, 9); state = state == 1 ? -1 : 0; }
      else if (l.rfind("C8 n=1 ref=", 0) == 0 && l.find(" al=1") != std::string::npos) tracked.push_back(std::stoull(l.substr(11, 16), nullptr, 16));
    }
  }
  const auto edit = slurp(b + "edit86_1.bin"), recs = slurp(b + "recs86_1.bin"), want = slurp(b + "recs86_1_ret.bin");
  CHECK(recs.size() == 3 * 0x1E4 && want.size() == 3 * 0x1E4 && tracked.size() <= 32);
  if (recs.size() == 3 * 0x1E4 && want.size() == 3 * 0x1E4) {
    const ml::World w = platform::load_ml_world(edit);
    scout::ScoutTables st = platform::load_scout_edit_tables(edit);
    CHECK(platform::read_scout_filter_rows(exe, st));
    scout::ScoutBlock block;
    for (size_t r = 0; r < 3; ++r) block.records[r] = platform::load_scout_record(&recs[r * 0x1E4]);
    for (size_t i = 0; i < tracked.size() && i < 32; ++i) block.tracked[i].ref = tracked[i];
    competition::Xorshift128 rng;
    rng.s = rng_in;
    scout::ScoutStepInput in;
    in.tables = &t;
    in.scout = &st;
    in.plan = &plan;
    const scout::ScoutStepReport rep = scout::scout_step(w, block, 0, in, rng);
    std::vector<uint8_t> got(recs.size());
    for (size_t r = 0; r < 3; ++r) platform::store_scout_record(block.records[r], &got[r * 0x1E4]);
    std::printf("L3: step ran %d, issues %zu, Next %zu, Below %zu, results %zu; generator %s, records %s\n", int(rep.ran), rep.issues.size(),
                rep.next_calls, rep.below_calls, rep.found, rng.s == rng_out ? "equal" : "DIFFER", got == want ? "equal" : "DIFFER");
    CHECK(rep.ran && rep.issues.empty() && rng.s == rng_out && got == want);
  }
  // L4 (A1). FUN_140F1D080 from zeros on 16 March, then on 17 and 18 March from the previous array: the arrays leg A logged after D080
  // ("B81A PostD080 n=<n>", then B81A_E8 and four `dd` lines; the 16th word lies outside the array).
  {
    std::vector<std::vector<uint32_t>> e8(4);
    std::ifstream f(a + "run81a.log");
    int cur = 0;
    bool armed = false;
    for (std::string l; std::getline(f, l);) {
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (l.rfind("B81A PostD080 n=", 0) == 0) { cur = std::stoi(l.substr(16)); armed = false; continue; }
      if (cur && l == "B81A_E8") { armed = true; continue; }
      if (cur && armed && l.size() > 19 && l[8] == '`') {
        std::istringstream is(l.substr(19));
        for (std::string x; is >> x;) e8[size_t(cur)].push_back(uint32_t(std::stoul(x, nullptr, 16)));
        if (e8[size_t(cur)].size() >= 16) cur = 0;
      } else if (armed) {
        cur = 0;
        armed = false;
      }
    }
    scout::ScoutBlock blk;
    for (int n = 1; n <= 3; ++n) {
      const ml::World w = platform::load_ml_world(slurp(a + "edit81a_" + std::to_string(n) + ".bin"));
      scout::scout_update_ratings(w, t, blk);
      size_t ok = 0;
      for (size_t k = 0; k < 15 && k < e8[size_t(n)].size(); ++k) ok += blk.ratings[k] == e8[size_t(n)][k];
      std::printf("L4 day %d: D080 array equals the logged one in %zu of 15 values\n", n, ok);
      CHECK(e8[size_t(n)].size() >= 15 && ok == 15);
    }
  }
  std::printf("%s\n", fails ? "user_plan_test: FAILED" : "user_plan_test: ok");
  return fails ? 1 : 0;
}
