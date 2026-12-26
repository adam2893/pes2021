// T7 (session 88): deterministic continuation of the CPU agents' process-lifetime state (World::agents: the search layers and the persistent
// player-search index with its marks) across the index's rebuild days. Acceptance, written first:
//  1. January: from probe 51 dump 1 (19 December 2022), agents on, fixed generators. A run split at 31 December (before the 1 January step
//     and its index rebuild) and at 2 January (after it), each split through save_session / load_world, ends on 4 January byte-identical
//     (session save) to the run continued in memory, and their world_state snapshots (with the "agents" component) are equal at every split.
//  2. July: the same from probe 69's day-180 dump with splits at 30 June (before the switch and the 1 July rebuild) and 2 July, to 4 July.
//  3. The state the splits carry is non-trivial: after the rebuild day the index holds stale entries (a player whose current 0xD rating
//     is filed in another bucket) and marked entries (flags 0), and the "agents" component is present (absent before the index exists).
// T7 A6 (session 89), build at load. ComAgentComponent_Ctor builds the index at every career load (probe 89); BuildLayers draws nothing.
//  4. With agents on, the first step of a run started from a dump (a load) builds the index from the World as loaded, before that day's
//     processing: at the first split (31 December / 30 June, no agent pass yet) the index is built and its bucket membership equals a
//     build on the World at load; the build draws nothing (generator unchanged by build_index).
//  5. It is rebuilt only on the event day: membership at the second split (2 January / 2 July) differs from the load build, and at the
//     third split (4 January / 4 July) equals the second's.
//  6. In a window (probe 69's dump edit69_181, dated 1 July, past the switch): a player whose abilities change between the step's run_day
//     and its agent pass stays filed under his load rating (a build at the first pass would file him elsewhere; fails before A6). A
//     second load of the same dump gives the same fresh build (two loads, independent indexes).
//  7. Agents off: no index is built (the gates' idle and five-season audits cover the rest: SAME as C23).
//  8. The career-load boundary (ml::career_loaded): a change made after it and before the first step (a menu action in the host; here a
//     player's abilities) does not reach the index, which keeps the load build; without the call, run_day's fallback build would see the
//     change. career_loaded is a no-op with agents off and on a World whose index is built (a session snapshot).
//  9. The retirees reset by the event-day step (1 July, 1 January) are 16 on the day after: the 1 January youth path runs after the ageing
//     (probe 114: 502 resets on 3 January 2024, all 16; fails before session 145, when they were aged to 17).
//  10. T7 W3: a career saved and loaded inside a window goes on with the search cycle where it stood. From probe 69's dump edit69_181 to
//     10 July 2022, then a career save / load with a fresh generator against the run continued in memory: the four layers (clubs, cursors,
//     sets) equal after the load, the index built again, and on every day to 31 July the same cursors, sets and list lengths in both runs
//     (the orders differ once a list has ended: its shuffle draws from another generator). Fails before save v32: the loaded career
//     started again at set 2, cursor 0.
//  11. T7 J2: the agent keeps a club's plan until the squad's size or id sum changes (0x140F2B670 / 0x140F5DA70). Probe 73 logged results of
//     process 12 (no young talent) on 21 July 2022 and of process 10 (a starter 6 or more under the average) twice on 22 July for clubs whose
//     squads had not changed since 1 July: the plan of 1 July asks for them, a plan built that day does not. A squad change or a load gives
//     a new plan, a session snapshot keeps the old one, and with the search off (no index) every plan is of today's squad.
// Skips (77) without PES_DATA / PES_PRIVATE or the dumps.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "competition/xorshift_alt.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_plan.h"
#include "scout/club_pass.h"
#include "scout/player_search.h"
#include "team/rating.h"

using namespace pes::ml;
using pes::competition::Xorshift128;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static bool has_agents(const World& w, const Xorshift128& r) {
  for (const auto& [k, v] : world_state::snapshot(w, r)) if (k == "agents") return true;
  return false;
}

// Stale entries (filed in a bucket other than the player's current 0xD rating) and marked entries (flags 0) of the index.
static void index_counts(const World& w, const DevelopmentTables& t, size_t& stale, size_t& marked, size_t& total) {
  stale = marked = total = 0;
  for (size_t b = 0; b < w.agents.index.buckets.size(); ++b)
    for (const SearchIndexEntry& e : w.agents.index.buckets[b]) {
      ++total;
      marked += e.flags == 0;
      std::array<int32_t, pes::team::kGetters> g{};
      std::copy_n(w.dev[e.player].f.begin(), g.size(), g.begin());
      stale += size_t((pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF) - 0x28) != b;
    }
}

// The index's bucket membership (players per bucket in order; flags ignored: marks and refreshes change them, not the filing).
static std::vector<std::vector<uint32_t>> members(const World& w) {
  std::vector<std::vector<uint32_t>> m(w.agents.index.buckets.size());
  for (size_t b = 0; b < m.size(); ++b)
    for (const SearchIndexEntry& e : w.agents.index.buckets[b]) m[b].push_back(e.player);
  return m;
}

// The index ComAgentComponent_Ctor would build on this World (a copy; the generator must not move).
static std::vector<std::vector<uint32_t>> load_build(const World& start, const MlTables& t) {
  World w = start;
  Xorshift128 r;
  r.s = {1u, 2u, 3u, 4u};
  const auto before = r.s;
  pes::scout::Searcher(w, t, r).build_index();
  CHECK(r.s == before, "build_index drew from the generator");
  CHECK(w.agents.index.built, "build_index left the index unbuilt");
  return members(w);
}

static void run_case(const char* name, const World& start, const MlTables& t, const std::vector<uint32_t>& splits) {
  MlOptions opt;
  opt.scene_answer = first_answer();
  opt.agent_transfers = true;
  Xorshift128 seed;
  seed.s = {123456789u, 362436069u, 521288629u, 88675123u};
  pes::competition::XorshiftAlt alt_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), alt_ld = alt_ref;
  World wr = start, wl = start;
  Xorshift128 rr = seed, rl = seed;
  CHECK(!has_agents(wr, rr), "%s: an agents component before any agent pass", name);
  const auto at_load = load_build(start, t);
  std::vector<std::vector<uint32_t>> prev;
  for (size_t i = 0; i < splits.size(); ++i) {
    const uint32_t until = splits[i];
    opt.alt_random = &alt_ref;
    run_until(wr, t, rr, until, opt);
    opt.alt_random = &alt_ld;
    run_until(wl, t, rl, until, opt);
    const std::vector<uint8_t> ref = save_session(wr, rr, &alt_ref), got = save_session(wl, rl, &alt_ld);
    CHECK(ref == got, "%s: at %08x the loaded run's save differs (%zu / %zu bytes)", name, until, ref.size(), got.size());
    CHECK(world_state::snapshot(wr, rr) == world_state::snapshot(wl, rl), "%s: at %08x the state snapshots differ", name, until);
    size_t stale, marked, total;
    index_counts(wr, t.development, stale, marked, total);
    std::printf("%s: split %04u-%02u-%02u: index built %d, entries %zu, stale %zu, marked %zu, agents component %d, save %zu bytes\n", name,
                until & 0xFFFF, until >> 16 & 0xFF, until >> 24, int(wr.agents.index.built), total, stale, marked, int(has_agents(wr, rr)),
                got.size());
    const auto now = members(wr);
    // A split at the load date runs no step, so nothing is built yet (probe 69's dump is dated 30 June).
    if (i == 0 && wr.date != start.date) CHECK(wr.agents.index.built && now == at_load, "%s: at the first split the index is not the load build", name);
    if (i == 0 && wr.date == start.date) CHECK(!wr.agents.index.built, "%s: an index built before any step", name);
    if (i == 1) {
      CHECK(now != at_load, "%s: no rebuild on the event day", name);
      size_t reset = 0, other = 0;
      for (size_t p = 0; p < start.players.size() && p < start.dev.size(); ++p) {
        if (!start.dev[p].present || !wr.dev[p].present || wr.players[p].age >= start.players[p].age) continue;
        ++reset;
        other += wr.players[p].age != 16;
      }
      std::printf("%s: %zu players reset, %zu not 16\n", name, reset, other);
      CHECK(reset > 0 && other == 0, "%s: %zu of %zu reset players are not 16", name, other, reset);
    }
    if (i == 2) CHECK(now == prev, "%s: the index was rebuilt after the event day", name);
    prev = now;
    if (i + 1 == splits.size()) {
      CHECK(wr.agents.index.built && has_agents(wr, rr) && stale > 0 && marked > 0,
            "%s: the carried index is trivial (built %d, stale %zu, marked %zu)", name, int(wr.agents.index.built), stale, marked);
      break;
    }
    WorldSave ld = load_world(got);
    CHECK(ld.kind == SaveKind::SessionSnapshot && ld.rng && ld.alt, "%s: not a full session snapshot", name);
    wl = std::move(ld.world);
    if (ld.rng) rl = *ld.rng;
    if (ld.alt) alt_ld = *ld.alt;
  }
}

// Check 6: a load inside the summer window; two steps with agent passes keep the load build.
static void window_case(const std::vector<uint8_t>& dump, const MlTables& t) {
  const World start = pes::platform::load_ml_world(dump);
  const auto at_load = load_build(start, t);
  MlOptions opt;
  opt.scene_answer = first_answer();
  opt.agent_transfers = true;
  pes::competition::XorshiftAlt alt = pes::competition::XorshiftAlt::from_seed(0x2F3D2);
  opt.alt_random = &alt;
  World w = start;
  Xorshift128 r;
  r.s = {123456789u, 362436069u, 521288629u, 88675123u};
  // run_until's order for one step: run_day, then the window day's agents. Between them a player's abilities change (as a day's
  // processing can change them): a build at the load files him under his load rating, a build at the first pass under the new one.
  const uint32_t d0 = w.date;
  run_day(w, t, r, nullptr, opt);
  constexpr uint32_t kNone = UINT32_MAX;
  uint32_t p = kNone, q = kNone;
  for (size_t b = 0; b < at_load.size() && p == kNone; ++b) if (!at_load[b].empty()) p = at_load[b][0];
  for (size_t b = at_load.size(); b-- > 0 && q == kNone;) if (!at_load[b].empty()) q = at_load[b][0];
  CHECK(p != kNone && q != kNone && p != q, "window: no players to swap");
  if (p == kNone || q == kNone) return;
  w.dev[p].f = w.dev[q].f;
  const auto ag = pes::scout::run_agents_day(w, t, r, w.date);
  size_t stale, marked, total;
  index_counts(w, t.development, stale, marked, total);
  std::printf("window: load %04u-%02u-%02u, agents day %04u-%02u-%02u ran %d, entries %zu, stale %zu, marked %zu\n", d0 & 0xFFFF,
              d0 >> 16 & 0xFF, d0 >> 24, w.date & 0xFFFF, w.date >> 16 & 0xFF, w.date >> 24, int(ag.ran), total, stale, marked);
  CHECK(ag.ran, "window: no agents day");
  CHECK(members(w) == at_load, "window: the index is not the load build after the pass");
  CHECK(stale > 0, "window: the changed player is not stale");
  World w2 = pes::platform::load_ml_world(dump);
  Xorshift128 r2 = r;
  pes::competition::XorshiftAlt alt2 = pes::competition::XorshiftAlt::from_seed(0x2F3D2);
  opt.alt_random = &alt2;
  run_day(w2, t, r2, nullptr, opt);
  CHECK(w2.agents.index.built && members(w2) == at_load, "window: a second load does not give a fresh load build");
  // Check 8: the load boundary. The menu gap's change comes after career_loaded; then the step and its agents.
  {
    World w8 = start, w8b = start;
    Xorshift128 r8 = r, r8b = r;
    career_loaded(w8, t, opt);
    CHECK(w8.agents.index.built && members(w8) == at_load, "check 8: career_loaded did not give the load build");
    for (auto& bk : w8.agents.index.buckets) if (!bk.empty()) { bk.clear(); break; }  // a built index unlike a fresh build
    const auto snap = members(w8);
    career_loaded(w8, t, opt);
    CHECK(members(w8) == snap, "check 8: career_loaded rebuilt a built index");
    w8 = start;
    career_loaded(w8, t, opt);
    w8.dev[p].f = start.dev[q].f;
    w8b.dev[p].f = start.dev[q].f;  // the same change with no load call: run_day's fallback builds after it
    pes::competition::XorshiftAlt a8 = pes::competition::XorshiftAlt::from_seed(0x2F3D2), a8b = a8;
    opt.alt_random = &a8;
    run_day(w8, t, r8, nullptr, opt);
    opt.alt_random = &a8b;
    run_day(w8b, t, r8b, nullptr, opt);
    CHECK(members(w8) == at_load, "check 8: the menu-gap change reached the index");
    CHECK(members(w8b) != at_load, "check 8: the fallback build did not see the change (the check would be vacuous)");
    World w8c = start;
    MlOptions off8;
    career_loaded(w8c, t, off8);
    CHECK(!w8c.agents.index.built, "check 8: career_loaded built with agents off");
  }
  // Check 7: agents off builds nothing.
  World w3 = start;
  Xorshift128 r3 = r;
  MlOptions off;
  off.scene_answer = first_answer();
  off.alt_random = &alt2;
  run_day(w3, t, r3, nullptr, off);
  CHECK(!w3.agents.index.built, "agents off: the index was built");
}

// Check 10: the search cycle over a career save and load inside the window.
static void resume_case(const World& start, const MlTables& t) {
  MlOptions opt;
  opt.scene_answer = first_answer();
  opt.agent_transfers = true;
  pes::competition::XorshiftAlt alt = pes::competition::XorshiftAlt::from_seed(0x2F3D2), alt2 = alt;
  Xorshift128 r, r2;
  r.s = {123456789u, 362436069u, 521288629u, 88675123u};
  r2.s = {0x0BADC0DEu, 362436069u, 521288629u, 88675123u};
  World w = start;
  opt.alt_random = &alt;
  run_until(w, t, r, make_date(2022, 7, 10), opt);
  WorldSave ld = load_world(save_career(w));
  World& v = ld.world;
  CHECK(!v.agents.index.built, "resume: a career save carried the index");
  career_loaded(v, t, opt);
  CHECK(v.agents.index.built, "resume: no index after the load");
  size_t started = 0, turned = 0;
  for (size_t l = 0; l < 4; ++l) {
    const SearchLayer &a = w.agents.layers[l], &b = v.agents.layers[l];
    CHECK(a.layer == b.layer && a.clubs == b.clubs && a.cursor == b.cursor && a.set == b.set, "resume: layer %zu differs after the load", l);
    started += a.cursor != 0 || a.set != 2;
  }
  CHECK(started == 4, "resume: only %zu layers had left their starting point (the check would be weak)", started);
  for (uint32_t d = 11; d <= 31; ++d) {
    std::array<int, 4> sets{};
    for (size_t l = 0; l < 4; ++l) sets[l] = w.agents.layers[l].set;
    opt.alt_random = &alt;
    run_until(w, t, r, make_date(2022, 7, d), opt);
    opt.alt_random = &alt2;
    run_until(v, t, r2, make_date(2022, 7, d), opt);
    for (size_t l = 0; l < 4; ++l) {
      const SearchLayer &a = w.agents.layers[l], &b = v.agents.layers[l];
      CHECK(a.clubs.size() == b.clubs.size() && a.cursor == b.cursor && a.set == b.set, "resume: 2022-07-%02u layer %zu: %u/%d/%zu against %u/%d/%zu", d, l,
            b.cursor, b.set, b.clubs.size(), a.cursor, a.set, a.clubs.size());
      turned += a.set != sets[l];
    }
  }
  CHECK(turned > 0, "resume: no layer reached its list's end (the check would be weak)");
  std::printf("resume: career save on 10 July 2022, 21 days on: same cycle in both runs, %zu set changes\n", turned);
}

// Check 11: the kept club plans.
static void kept_plan_case(const World& july, const std::string& probe73, const MlTables& t) {
  MlOptions opt;
  opt.scene_answer = first_answer();
  opt.agent_transfers = true;
  const auto asks = [](const pes::scout::ClubPlan& p, int process) {
    if (process == 12) return std::none_of(p.squad.begin(), p.squad.end(), [](const auto& e) { return (e.flags & pes::scout::kYoungAbove) != 0; });
    return std::any_of(p.starters.begin(), p.starters.end(), [&](uint32_t i) { return int(p.squad[i].rating) <= int(p.average) - 6; });
  };
  struct Case { int day; size_t team; int process; };
  for (const Case& c : {Case{202, 291, 12}, Case{203, 519, 10}, Case{203, 535, 10}}) {
    const auto dump = slurp(probe73 + "/edit73_" + std::to_string(c.day) + ".bin");
    if (dump.empty()) { std::printf("FAIL edit73_%d.bin missing\n", c.day); ++fails; continue; }
    World first = july, w = pes::platform::load_ml_world(dump);
    career_loaded(first, t, opt);
    const pes::scout::ClubPlan old = pes::scout::agent_club_plan(first, t, c.team);
    w.agents.plans = first.agents.plans;
    CHECK(!asks(pes::scout::agent_club_plan(w, t, c.team), c.process), "plans: search off, process %d on day %d: not today's squad", c.process, c.day);
    career_loaded(w, t, opt);
    const pes::scout::ClubPlan kept = pes::scout::agent_club_plan(w, t, c.team);
    CHECK(kept.average == old.average && kept.id_sum == old.id_sum && asks(kept, c.process), "plans: process %d on day %d: the 1 July plan is not used", c.process, c.day);
    CHECK(!asks(pes::scout::build_club_plan(w, t, c.team), c.process), "plans: process %d on day %d fits a new plan too (the check would be weak)", c.process, c.day);
    Xorshift128 r;
    r.s = {1, 2, 3, 4};
    CHECK(load_world(save_session(w, r, nullptr)).world.agents.plans.size() == 1, "plans: lost by the session snapshot");
    CHECK(load_world(save_career(w)).world.agents.plans.empty(), "plans: carried by the career save");
    World swapped = w;  // same size, another id sum
    swapped.teams[c.team].roster.back() = w.teams[c.team == 0].roster.back();
    CHECK(pes::scout::club_plan(swapped, t, c.team).id_sum != old.id_sum, "plans: kept over a change of player");
    w.teams[c.team].roster.pop_back();
    CHECK(pes::scout::agent_club_plan(w, t, c.team).squad.size() == w.teams[c.team].roster.size(), "plans: kept over a change of size");
  }
  std::printf("kept plans: 3 results of probe 73 asked for by the 1 July plans only\n");
}
int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const auto jan = slurp(std::string(priv) + "/probe51/edit51_1.bin"), jul = slurp(std::string(priv) + "/probe69/out/edit69_180.bin");
  if (!t.complete() || jan.empty() || jul.empty()) { std::printf("tables or dumps missing: skipped\n"); return 77; }
  run_case("january", pes::platform::load_ml_world(jan), t, {make_date(2022, 12, 31), make_date(2023, 1, 2), make_date(2023, 1, 4)});
  run_case("july", pes::platform::load_ml_world(jul), t, {make_date(2022, 6, 30), make_date(2022, 7, 2), make_date(2022, 7, 4)});
  const auto win = slurp(std::string(priv) + "/probe69/out/edit69_181.bin");
  if (win.empty()) { std::printf("FAIL edit69_181.bin missing\n"); ++fails; } else { window_case(win, t); resume_case(pes::platform::load_ml_world(win), t); }
  const auto lay = slurp(std::string(priv) + "/probe69/out/edit69_lay.bin");
  if (lay.empty()) { std::printf("FAIL edit69_lay.bin missing\n"); ++fails; } else kept_plan_case(pes::platform::load_ml_world(lay), std::string(priv) + "/probe73/out", t);
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
