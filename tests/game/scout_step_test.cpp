// ScoutComponent_Step (scout/scout_step.h) against probe 66f's three captured steps (9, 12 and 23 September 2022, mode byte 0): EditData at
// each step's entry (edit66f_N.bin), the scout component's three records at entry and at return (recs66f_N.bin, recs66f_N_ret.bin), the
// generator's four words at entry and return (run66f.log, B66F_RNG), the per-player TierOf results (TI lines) and the tracked-table
// membership (C8 lines). Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted per step: the generator words at return, the Next count (13, 4 and 12: FINDINGS 2026-11-29), every byte of the three records at
// return, and the TierOf value of every player the log shows the step asking about.
//
// Stated substitutions:
//   - The tracked table (block +0x5AC) is not in the dump; it is rebuilt from the C8 lines (ScoutComponent_IsTracked returned 1 for exactly
//     its members), membership only, in sorted order. The step reads membership only.
//   - The user club's agent plan: the plan the step used (plan66f_N.bin header and vecA66f_N.bin entries) is compared with
//     scout::build_club_plan on the entry World; the captured plan is what TierOf reads in the test either way (the game's plan is cached
//     and can be stale), and the comparison is reported.
//   - Unmodelled record bytes: none. Fields carried without meaning: record +8 and +0x1C, the entry pad bytes +0x19..+0x1B (all in the
//     round trip load_scout_record / store_scout_record). Unmodelled inputs: the reserve-link branch of Player_BelongsToUserClub (team
//     +0x62C, invalid in every vanilla team), the stored age and rating bytes of Finance_Player_Value (+0x178, +0x179), and a record's
//     entry +0xC when the mode byte is 0 (stack garbage in the game; 0 in every capture).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_plan.h"
#include "scout/scout_step.h"
#include "team/rating.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static uint32_t u32(const std::vector<uint8_t>& b, size_t o) { return b[o] | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24; }
static uint64_t u64(const std::vector<uint8_t>& b, size_t o) { return u32(b, o) | uint64_t(u32(b, o + 4)) << 32; }

struct LogStep {
  int idx = 0, mode = 0;
  std::array<uint32_t, 4> rng_in{}, rng_out{};
  std::map<uint32_t, int> tier;           // TI lines: player index -> TierOf
  std::set<uint64_t> tracked;             // C8 lines with al=1
};

static std::map<int, LogStep> parse_log(const std::string& path) {
  std::map<int, LogStep> steps;
  std::ifstream f(path);
  std::string line;
  const std::regex entry(R"(B66F Step_entry n=(\d+) idx=(\d+) mode=(\d+).*)"), ret(R"(B66F Step_return n=(\d+).*)"),
      rng(R"(B66F_RNG (\w+) (\w+) (\w+) (\w+))"), ti(R"(TI n=(\d+) ref=(\w+) eax=(\w+))"), c8(R"(C8 n=(\d+) ref=(\w+) al=1)");
  int cur = 0;
  enum { None, Entry, Return } last = None;
  std::smatch m;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (std::regex_match(line, m, entry)) { cur = std::stoi(m[1]); steps[cur].idx = std::stoi(m[2]); steps[cur].mode = std::stoi(m[3]); last = Entry; }
    else if (std::regex_match(line, m, ret)) last = Return;
    else if (std::regex_match(line, m, rng) && cur && last != None) {
      auto& a = last == Entry ? steps[cur].rng_in : steps[cur].rng_out;
      for (int i = 0; i < 4; ++i) a[size_t(i)] = uint32_t(std::stoul(m[size_t(i) + 1], nullptr, 16));
      last = None;
    } else if (std::regex_match(line, m, ti)) {
      const uint64_t ref = std::stoull(m[2], nullptr, 16);
      steps[std::stoi(m[1])].tier[uint32_t(ref & 0xFFFF)] = int(std::stoul(m[3], nullptr, 16));
    } else if (std::regex_match(line, m, c8)) steps[std::stoi(m[1])].tracked.insert(std::stoull(m[2], nullptr, 16));
  }
  return steps;
}

// The captured plan: header +0 team handle, +0x188 starters per position, +0x195 lowest starter ratings, +0x1A2 average; entries of 0x20 bytes
// {ref, slot, rating, reg_pos, slot_pos, age, flags at +0x1C}. Only what TierOf reads is filled.
static scout::ClubPlan captured_plan(const std::vector<uint8_t>& h, const std::vector<uint8_t>& a) {
  scout::ClubPlan p;
  p.team = u32(h, 0);
  for (size_t i = 0; i < 13; ++i) { p.starters_at[i] = h[0x188 + i]; p.low[i] = h[0x195 + i]; }
  p.average = h[0x1A2];
  for (size_t o = 0; o + 0x20 <= a.size(); o += 0x20) {
    scout::PlanEntry e;
    e.player = uint32_t(u64(a, o) & 0xFFFF);
    e.slot = uint8_t(u32(a, o + 8));
    e.rating = uint8_t(u32(a, o + 0xC));
    e.reg_pos = int(u32(a, o + 0x10));
    e.slot_pos = int(u32(a, o + 0x14));
    e.age = int(u32(a, o + 0x18));
    e.flags = u32(a, o + 0x1C);
    p.squad.push_back(e);
  }
  return p;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe66f/out/";
  if (slurp(dir + "edit66f_1.bin").empty()) { std::printf("probe 66f dumps missing: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const ml::MlTables t = platform::read_ml_tables(exe);
  CHECK(t.development.rating.complete() && t.development.dev.complete());
  const auto log = parse_log(dir + "run66f.log");
  CHECK(log.size() == 3);
  const size_t expect_next[4] = {0, 13, 4, 12};

  for (int n = 1; n <= 3 && log.count(n); ++n) {
    const LogStep& ls = log.at(n);
    const std::string tag = "step " + std::to_string(n) + ": ";
    const auto edit = slurp(dir + "edit66f_" + std::to_string(n) + ".bin");
    const auto recs = slurp(dir + "recs66f_" + std::to_string(n) + ".bin"), want = slurp(dir + "recs66f_" + std::to_string(n) + "_ret.bin");
    if (edit.empty() || recs.size() != 3 * 0x1E4 || want.size() != 3 * 0x1E4) { std::printf("%smissing files\n", tag.c_str()); ++fails; continue; }
    const ml::World w = platform::load_ml_world(edit);
    scout::ScoutTables st = platform::load_scout_edit_tables(edit);
    CHECK(platform::read_scout_filter_rows(exe, st));
    CHECK(w.date == (0x0907E6u | uint32_t(n == 1 ? 9 : n == 2 ? 12 : 23) << 24));

    scout::ScoutBlock block;
    for (size_t r = 0; r < 3; ++r) block.records[r] = platform::load_scout_record(&recs[r * 0x1E4]);
    {  // the round trip leaves every byte of the entry records as it was
      std::vector<uint8_t> back(recs.size());
      for (size_t r = 0; r < 3; ++r) platform::store_scout_record(block.records[r], &back[r * 0x1E4]);
      CHECK(back == recs);
    }
    size_t ti = 0;
    for (const uint64_t ref : ls.tracked) if (ti < 32) block.tracked[ti++].ref = ref;

    // The plan: captured, and compared with the rebuilt one.
    const scout::ClubPlan cap = captured_plan(slurp(dir + "plan66f_" + std::to_string(n) + ".bin"), slurp(dir + "vecA66f_" + std::to_string(n) + ".bin"));
    const ml::Team* user = w.user_team();
    CHECK(user != nullptr);
    if (!user) continue;
    size_t ui = size_t(user - w.teams.data());
    const scout::ClubPlan built = scout::build_club_plan(w, t, ui);
    size_t flag_diff = 0;
    for (const auto& e : cap.squad) {
      const auto it = std::find_if(built.squad.begin(), built.squad.end(), [&](const scout::PlanEntry& b) { return b.player == e.player; });
      if (it == built.squad.end() || it->flags != e.flags) ++flag_diff;
    }
    std::printf("%splan: captured team %08x avg %d, built team %08x avg %d, low %s, entries %zu vs %zu, %zu with different flags\n", tag.c_str(),
                cap.team, cap.average, built.team, built.average, cap.low == built.low ? "equal" : "DIFFER", cap.squad.size(), built.squad.size(), flag_diff);

    competition::Xorshift128 rng;
    rng.s = ls.rng_in;
    scout::ScoutStepInput in;
    in.tables = &t;
    in.scout = &st;
    in.plan = &cap;
    in.mode = uint8_t(ls.mode);
    const scout::ScoutStepReport rep = scout::scout_step(w, block, size_t(ls.idx), in, rng);
    for (const auto& s : rep.issues) std::printf("%sissue: %s\n", tag.c_str(), s.c_str());
    CHECK(rep.ran && rep.issues.empty());

    const bool rng_ok = rng.s == ls.rng_out;
    std::printf("%sidx %d mode %d: generator %s (%08x %08x %08x %08x), Next %zu (want %zu) and Below %zu, results %zu\n", tag.c_str(), ls.idx, ls.mode,
                rng_ok ? "equal" : "DIFFERS", rng.s[0], rng.s[1], rng.s[2], rng.s[3], rep.next_calls, expect_next[n], rep.below_calls, rep.found);
    std::printf("%s  |X| %zu k %u codes %zu, code shuffles %zu, candidates %zu\n", tag.c_str(), rep.excluded, rep.k, rep.codes.size(), rep.code_shuffles, rep.candidates.size());
    CHECK(rng_ok);
    CHECK(rep.next_calls == expect_next[n]);

    std::vector<uint8_t> got(recs.size());
    for (size_t r = 0; r < 3; ++r) platform::store_scout_record(block.records[r], &got[r * 0x1E4]);
    size_t diff = 0, first = 0;
    for (size_t i = 0; i < got.size(); ++i) if (got[i] != want[i]) { if (!diff) first = i; ++diff; }
    std::printf("%srecords at return: %s", tag.c_str(), diff ? "DIFFER" : "equal");
    if (diff) std::printf(" at %zu bytes (first %#zx)", diff, first);
    std::printf("\n");
    CHECK(diff == 0);

    // TierOf: every player the log shows the step asking about gets the game's value, and the step asks about the same players.
    // The log's TI hook sits after the "tier 1: skip" jump, so the step asks about tier-1 players too without a log line.
    std::map<uint32_t, int> mine;
    for (const auto& p : rep.tiers) mine[p.first] = p.second;
    size_t tier_bad = 0, missing = 0, extra_not_one = 0;
    for (const auto& kv : ls.tier) {
      const auto it = mine.find(kv.first);
      if (it == mine.end()) ++missing;
      else if (it->second != kv.second) ++tier_bad;
    }
    for (const auto& kv : mine) if (!ls.tier.count(kv.first) && kv.second != 1) ++extra_not_one;
    std::printf("%sTierOf: %zu logged, %zu asked by the port, %zu missing, %zu different, %zu unlogged with a tier other than 1\n", tag.c_str(),
                ls.tier.size(), mine.size(), missing, tier_bad, extra_not_one);
    CHECK(tier_bad == 0 && missing == 0 && extra_not_one == 0);

    // M1 (b3 notes "Step mode byte 1"): the same entry state with the mode byte forced to 1 and the record's chosen player cleared (CallerB
    // runs mode 1 only then). Probe 66f's inputs are used instead of leg A's, which has neither the plan nor the tracked table. No capture
    // of a mode-1 step exists, so this checks the read rules on real inputs, not the game's output (M2 needs a forced probe).
    // Variant 1 (constructed) empties every slot of the three records: the exclusion list is then empty, k = 3, and R can hold more than one
    // result, so the shuffle and the single write are exercised (every captured step has k = 1).
    for (int variant = 0; variant < 2; ++variant) {
      scout::ScoutBlock b1;
      for (size_t r = 0; r < 3; ++r) b1.records[r] = platform::load_scout_record(&recs[r * 0x1E4]);
      if (variant == 1)
        for (auto& r : b1.records) r.slots.fill(scout::ScoutEntry{});
      ti = 0;
      for (const uint64_t ref : ls.tracked) if (ti < 32) b1.tracked[ti++].ref = ref;
      scout::ScoutRecord& rec = b1.records[size_t(ls.idx)];
      rec.ref = scout::kInvalidRef;
      const scout::ScoutRecord before = rec;
      competition::Xorshift128 r1;
      r1.s = ls.rng_in;
      in.mode = 1;
      const scout::ScoutStepReport m1 = scout::scout_step(w, b1, size_t(ls.idx), in, r1);
      for (const auto& s : m1.issues) std::printf("M1 issue: %s\n", s.c_str());
      CHECK(m1.ran && m1.issues.empty());
      size_t tier1 = 0;
      for (const auto& p : m1.tiers) tier1 += p.second == 1;
      size_t tier1_kept = 0;
      for (const uint32_t c : m1.candidates)
        for (const auto& p : m1.tiers) if (p.first == c && p.second == 1) ++tier1_kept;
      std::printf("M1 v%d: candidates %zu (tier-1 asked %zu, kept %zu), results %zu of %zu, Next %zu, Below %zu\n", variant, m1.candidates.size(), tier1, tier1_kept,
                  m1.found, m1.results.size(), m1.next_calls, m1.below_calls);
      CHECK(m1.found <= 1);
      CHECK(b1.found.size() == m1.found);
      std::vector<size_t> added;
      for (size_t s = 0; s < 16; ++s)
        if (!scout::ref_valid(before.slots[s].ref) && scout::ref_valid(rec.slots[s].ref)) added.push_back(s);
      CHECK(added.size() == m1.found);
      if (m1.found == 1 && added.size() == 1) {
        const scout::ScoutEntry& e = rec.slots[added[0]];
        CHECK(rec.ref == e.ref);
        CHECK(b1.found[0].ref == e.ref && b1.found[0].grade == e.grade);
        CHECK(std::any_of(b1.tracked.begin(), b1.tracked.end(), [&](const scout::ScoutEntry& x) { return x.ref == e.ref; }));
        CHECK((rec.flags & 0xC00) == 0);
        // The grade, recomputed from the World by the read rule: 6 when the phase is set, else 7 with 3+ skills, else 8 with 4+ positions.
        const uint32_t pi = uint32_t(e.ref & 0xFFFF);
        const auto& f = w.dev[pi].f;
        int sk = 0, pos = 0;
        for (size_t j = 0; j < 0x29; ++j) sk += f[size_t(t.development.dev.skill_ids[j]) % f.size()] == 1;
        std::array<int32_t, team::kGetters> g;
        std::copy_n(f.begin(), g.size(), g.begin());
        for (int j = 0; j < 13; ++j) pos += team::position_flag(g, j) != 0;
        const uint32_t grade = w.dev[pi].phase != 0 ? 6 : sk >= 3 ? 7 : pos >= 4 ? 8 : 0;
        std::printf("M1: result player %u grade %u (rule %u), code %u\n", pi, e.grade, grade, e.code);
        CHECK(grade != 0 && e.grade == grade);
        CHECK(std::any_of(m1.results.begin(), m1.results.end(), [&](const scout::ScoutEntry& x) { return x.ref == e.ref; }));
        for (const auto& x : m1.results) CHECK(x.grade >= 6 && x.grade <= 8);
      } else {
        CHECK(rec.flags == before.flags);  // no result: no 0xC00 mark and no news post in mode 1
      }
    }

    // R1 (constructed, b3 notes "session 90"): the stepped record's mode set to 1. (a) The rating table rebuilt by scout_update_ratings on the
    // entry World: every result must beat max(ratings[code], ratings[14]) with its rating at 0xD. (b) The table zeroed (its state after a
    // load): every rating beats 0, so the step must equal the default branch (record mode 0) byte for byte, generator included. No capture
    // has record mode 1. The no-result news post (unported, reported as an issue) is tolerated here.
    auto run_mode = [&](uint32_t mode, bool rebuild, scout::ScoutBlock& b, competition::Xorshift128& r) {
      for (size_t k = 0; k < 3; ++k) b.records[k] = platform::load_scout_record(&recs[k * 0x1E4]);
      ti = 0;
      for (const uint64_t ref : ls.tracked) if (ti < 32) b.tracked[ti++].ref = ref;
      b.records[size_t(ls.idx)].mode = mode;
      if (rebuild) scout::scout_update_ratings(w, t, b);
      r.s = ls.rng_in;
      in.mode = 0;
      const scout::ScoutStepReport rep = scout::scout_step(w, b, size_t(ls.idx), in, r);
      for (const auto& s : rep.issues) {
        std::printf("R1 issue: %s\n", s.c_str());
        CHECK(s.find("posts a news item") != std::string::npos);
      }
      CHECK(rep.ran);
      return rep;
    };
    {
      scout::ScoutBlock b2;
      competition::Xorshift128 r2;
      const scout::ScoutStepReport rm = run_mode(1, true, b2, r2);
      for (const auto& e : rm.results) {
        const uint32_t pi = uint32_t(e.ref & 0xFFFF);
        std::array<int32_t, team::kGetters> g;
        std::copy_n(w.dev[pi].f.begin(), g.size(), g.begin());
        const uint32_t rate = uint32_t(team::position_rating(g, t.development.rating, 0xD, 2) & 0xFF);
        CHECK(rate > std::max(b2.ratings[e.code], b2.ratings[14]));
      }
      scout::ScoutBlock bz, bd;
      competition::Xorshift128 rz, rd;
      const scout::ScoutStepReport mz = run_mode(1, false, bz, rz), md = run_mode(0, false, bd, rd);
      std::vector<uint8_t> gz(3 * 0x1E4), gd(3 * 0x1E4);
      bz.records[size_t(ls.idx)].mode = 0;  // the only intended difference
      for (size_t k = 0; k < 3; ++k) { platform::store_scout_record(bz.records[k], &gz[k * 0x1E4]); platform::store_scout_record(bd.records[k], &gd[k * 0x1E4]); }
      std::printf("R1: rebuilt table (mean %u): %zu results; zero table: %zu results, %s the default branch\n", b2.ratings[14], rm.results.size(),
                  mz.results.size(), gz == gd && rz.s == rd.s ? "equal to" : "DIFFERS from");
      CHECK(gz == gd && rz.s == rd.s && mz.results.size() == md.results.size());
    }
  }
  // M2 (probes 91 and 92, 2026-12-05): the game's Step forced into mode byte 1 on probe 81 leg A's save, 16 March 2021, record 0.
  // CallerB's Below(1000) result was set to 0 and record 0's ref to SquadRef_Invalid before the branch (manipulated state; the generator
  // untouched). Inputs at Step entry: EditData, the records, the generator. Probe 92 also dumped the tracked table (block +0x5AC, 20
  // entries); probe 91 did not, and uses probe 92's (same save; the records differ only in the entries' uninitialised pad bytes). The plan
  // is build_club_plan on the entry World (equal to the captured plan in probe 86, user_plan_test L2). In both runs the game found no
  // result and drew twice; without the tracked table the port takes player 839, which the table holds.
  // Probe 93 (2026-12-06) repeats probe 92 with a breakpoint on FUN_140F1CB00 that would clear the user team's preference fields: the
  // game never called it (cbcleared=0), so no candidate reached the preference test; the port must make no call either.
  {
    struct Run { const char* dir; const char* n; const char* blk; std::array<uint32_t, 4> in, out; };
    const Run runs[3] = {{"/probe91/out/", "91", "/probe92/out/recs92_entry.bin", {0x9ea5fb3e, 0x8bf2c31e, 0xe6925bbb, 0xb9df1957}, {0xe6925bbb, 0xb9df1957, 0x08127959, 0x15e5a176}},
                         {"/probe92/out/", "92", "/probe92/out/recs92_entry.bin", {0xbf36532a, 0x3a4d6e19, 0x7c5d6336, 0xa6969b2c}, {0x7c5d6336, 0xa6969b2c, 0xab3423d7, 0xfa58ad0e}},
                         {"/probe93/out/", "93", "/probe93/out/recs93_entry.bin", {0x1136f17c, 0xb9b8bdb7, 0xd190e506, 0xf8cfd8d5}, {0xd190e506, 0xf8cfd8d5, 0x5ed46ba1, 0x22fd30c9}}};
    for (const Run& run : runs) {  // in/out: the B9x_RNG lines of run9x.log
      const auto blk = slurp(std::string(priv) + run.blk);
      const std::string d = std::string(priv) + run.dir, tag = std::string("M2 probe ") + run.n + ": ";
      const auto edit = slurp(d + "edit" + run.n + ".bin"), inr = slurp(d + "recs" + run.n + "_entry.bin"), want = slurp(d + "recs" + run.n + "_ret.bin");
      if (edit.empty() || inr.size() < 3 * 0x1E4 || want.size() < 3 * 0x1E4 || blk.size() != 0x5AC + 32 * 0x1C) {
        std::printf("%sfiles missing, not checked\n", tag.c_str());
        continue;
      }
      const ml::World w = platform::load_ml_world(edit);
      scout::ScoutTables st = platform::load_scout_edit_tables(edit);
      CHECK(platform::read_scout_filter_rows(exe, st));
      scout::ScoutBlock b;
      for (size_t r = 0; r < 3; ++r) b.records[r] = platform::load_scout_record(&inr[r * 0x1E4]);
      for (size_t k = 0; k < 32; ++k) b.tracked[k].ref = u64(blk, 0x5AC + k * 0x1C);  // the step reads membership only
      const ml::Team* user = w.user_team();
      CHECK(user != nullptr);
      if (!user) continue;
      const scout::ClubPlan plan = scout::build_club_plan(w, t, size_t(user - w.teams.data()));
      competition::Xorshift128 rng;
      rng.s = run.in;
      scout::ScoutStepInput in;
      in.tables = &t;
      in.scout = &st;
      in.plan = &plan;
      in.mode = 1;
      const scout::ScoutStepReport rep = scout::scout_step(w, b, 0, in, rng);
      for (const auto& s : rep.issues) std::printf("%sissue: %s\n", tag.c_str(), s.c_str());
      std::vector<uint8_t> got(3 * 0x1E4);
      for (size_t r = 0; r < 3; ++r) platform::store_scout_record(b.records[r], &got[r * 0x1E4]);
      const bool rec_ok = std::equal(got.begin(), got.end(), want.begin());
      std::printf("%sgenerator %s, Next %zu Below %zu, results %zu (game: none), records %s, candidates %zu, k %u, preference calls %zu\n",
                  tag.c_str(), rng.s == run.out ? "equal" : "DIFFERS", rep.next_calls, rep.below_calls, rep.results.size(),
                  rec_ok ? "equal" : "DIFFER", rep.candidates.size(), rep.k, rep.preference_calls);
      CHECK(rep.ran && rep.issues.empty());
      CHECK(rng.s == run.out);
      CHECK(rep.results.empty() && b.found.empty());
      CHECK(rec_ok);
      if (std::string(run.n) == "93") CHECK(rep.preference_calls == 0);
    }
  }
  // M2c (probe 94, 2026-12-06): probe 92's forcing plus every tracked-table ref set to 0xFFFF at Step entry, after the entry dumps (so the
  // test clears them too). The game found player 839 (0x347:0x9FE9), code 0, grade 6, drew three times, made him record 0's player, and
  // put him in the tracked table and the +0xA68 list (B94 lines of run94.log). Checks the positive mode-1 path: the records byte for byte,
  // the generator, the list entry, and the tracked table's refs (entry fields the step does not write keep stale bytes in the game).
  {
    const std::string d = std::string(priv) + "/probe94/out/", tag = "M2c probe 94: ";
    const auto edit = slurp(d + "edit94.bin"), inr = slurp(d + "recs94_entry.bin"), want = slurp(d + "recs94_ret.bin"),
               list = slurp(d + "list94_ret.bin");
    if (edit.empty() || inr.size() != 0x92C || want.size() != 0x92C || list.size() != 0x1C) {
      std::printf("%sfiles missing, not checked\n", tag.c_str());
    } else {
      const ml::World w = platform::load_ml_world(edit);
      scout::ScoutTables st = platform::load_scout_edit_tables(edit);
      CHECK(platform::read_scout_filter_rows(exe, st));
      scout::ScoutBlock b;
      for (size_t r = 0; r < 3; ++r) b.records[r] = platform::load_scout_record(&inr[r * 0x1E4]);
      // tracked: every ref invalid (the manipulation), the default-constructed entries
      const ml::Team* user = w.user_team();
      CHECK(user != nullptr);
      if (user) {
        const scout::ClubPlan plan = scout::build_club_plan(w, t, size_t(user - w.teams.data()));
        competition::Xorshift128 rng;
        rng.s = {0x9277371b, 0xce1c5e9b, 0xde2cb0f4, 0x5ef51bdb};
        scout::ScoutStepInput in;
        in.tables = &t;
        in.scout = &st;
        in.plan = &plan;
        in.mode = 1;
        const scout::ScoutStepReport rep = scout::scout_step(w, b, 0, in, rng);
        for (const auto& s : rep.issues) std::printf("%sissue: %s\n", tag.c_str(), s.c_str());
        std::vector<uint8_t> got(3 * 0x1E4);
        for (size_t r = 0; r < 3; ++r) platform::store_scout_record(b.records[r], &got[r * 0x1E4]);
        const bool rec_ok = std::equal(got.begin(), got.end(), want.begin());
        bool trk_ok = true;
        for (size_t k = 0; k < 32; ++k) trk_ok &= b.tracked[k].ref == u64(want, 0x5AC + k * 0x1C);
        const auto e0 = [&](size_t o) { return want[0x5AC + o]; };
        trk_ok &= b.tracked[0].code == u32(want, 0x5AC + 8) && b.tracked[0].date == u32(want, 0x5AC + 0x10) &&
                  b.tracked[0].club == u32(want, 0x5AC + 0x14) && b.tracked[0].flag == e0(0x18);
        const bool list_ok = b.found.size() == 1 && b.found[0].ref == u64(list, 0) && b.found[0].code == u32(list, 8) &&
                             b.found[0].grade == u32(list, 0xC) && b.found[0].date == u32(list, 0x10) &&
                             b.found[0].club == u32(list, 0x14) && b.found[0].flag == list[0x18];
        const std::array<uint32_t, 4> out = {0x5ef51bdb, 0x751130f1, 0x59d5504e, 0xe2c5e090};
        std::printf("%sgenerator %s, Next %zu Below %zu, results %zu kept %zu, records %s, tracked %s, list %s, candidates %zu, k %u, "
                    "preference calls %zu\n", tag.c_str(), rng.s == out ? "equal" : "DIFFERS", rep.next_calls, rep.below_calls,
                    rep.results.size(), b.found.size(), rec_ok ? "equal" : "DIFFER", trk_ok ? "equal" : "DIFFER",
                    list_ok ? "equal" : "DIFFERS", rep.candidates.size(), rep.k, rep.preference_calls);
        CHECK(rep.ran && rep.issues.empty());
        CHECK(rng.s == out);
        CHECK(rec_ok && trk_ok && list_ok);
      }
    }
  }
  std::printf("%s\n", fails ? "scout_step_test: FAILED" : "scout_step_test: ok");
  return fails ? 1 : 0;
}
