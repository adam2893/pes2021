// run_until (src/game/ml/season_run.h) against the sequence ml_audit_test ran itself before it moved onto the driver. Acceptance criteria,
// written first (docs/ml-orchestration-phase1-2026-11-19.md, sections 5 to 7):
//  1. Equivalence: from probe 38 dump 1 (16 March 2021, user flags cleared, sim_user_matches on, the audit's fixed seed) to 1 October 2023,
//     three season switches. The reference loop below is the audit's loop with its metrics removed. Both emit the same stages in the same
//     order; at every stage the date, the step's planned stop and the generator state are equal, and the full world snapshot
//     (src/game/ml/world_state.h, every component) is equal at every stage except BeforeStep and AfterDay (equal to the previous
//     stage's state and to AfterStep's minus the window days; hashed there in run 1 only when PES_SEASON_RUN_FULL=1, see the timing note).
//  2. Stop and resume at 1 July (until = 1 July, then 1 October) ends in the same world and generator state as one run to 1 October, with
//     exactly one switch (in the first part); the second part starts on 1 July and does not switch again.
//  3. max_steps counts run_day calls only: the run limited to the steps that reach 1 July 2021 ends on 1 July after its switch, build and
//     1 July window day, equal to the full run's SeasonStart state.
//  4. A run started inside the summer window (a world copied at a mid-July step) runs that window's remaining days without a switch of its
//     own and ends equal to the full run.
//  5. A step that does not advance the date is not possible through run_day; not tested (the driver throws).
//  6. Save and load (src/game/ml/world_save.h): the run of 2 with the second generator on (the audit's seed), split at 15 May 2021 (mid
//     season) and 20 July 2021 (inside the summer window). At each split the world and both generators go through save_world / load_world;
//     the same split run continued in memory is the reference. At each split and at 1 October the two saves are byte-identical (every World
//     field and both generators, not only the hashed ones). These are session snapshots (world_save.h).
//  9. The page between two seasons (src/game/ml/season_turn_view.h): asked for every league with a division below it as its season ends, in summer or in December,
//     the clubs it names change divisions and no other club of the two leagues does; what it says of the manager's league is where that club goes.
//  8. Scouting on (B3): the splits of 6 and the career restart of 7 with MlOptions::scout_day and probe 92's scout block (idle policy).
//  7. Career save (restart path): at 15 May 2021 the world goes through save_career / load_world; the host seeds a fresh generator (fixed
//     seed) and the second generator from the audit's seed, as at a boot. The reference is the in-memory world with the same process-lifetime
//     state reset (objective_latch 0, renewal table unset) and the same generators. Both run to 1 October 2021 and end
//     byte-identical (session snapshots compared): the career kind carries every persistent field.
// Skips (77) without PES_DATA / PES_PRIVATE or without the start dump.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/scene_automation.h"
#include "ml/regulation_queries.h"
#include "ml/season_run.h"
#include "ml/season_turn_view.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/world_state.h"
#include "ml/world_save.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

struct Rec {
  RunStage stage;
  uint32_t date, from, to;
  std::string rng, world;  // world: the "all" hash, empty where not taken
  bool operator==(const Rec& o) const { return stage == o.stage && date == o.date && from == o.from && to == o.to && rng == o.rng && world == o.world; }
};

static bool g_full = false;
static std::string all_hash(const World& w, const Xorshift128& r) {
  for (const auto& [name, h] : world_state::snapshot(w, r)) if (name == "all") return h;
  return {};
}
static std::string rng_hex(const Xorshift128& r) {
  char b[40];
  std::snprintf(b, sizeof b, "%08x%08x%08x%08x", r.s[0], r.s[1], r.s[2], r.s[3]);
  return b;
}
static Rec record(const RunEvent& e, const World& w, const Xorshift128& r) {
  const bool hash = g_full || (e.stage != RunStage::BeforeStep && e.stage != RunStage::AfterDay);
  return {e.stage, w.date, e.step_from, e.step_to, rng_hex(r), hash ? all_hash(w, r) : std::string()};
}

// The audit's own loop (ml_audit_test.cpp before the move), metrics and diagnostics removed, the stall guard kept; since C2 its switch is
// split around the build as the driver's is.
static void reference_run(World& w, const MlTables& tab, Xorshift128& rng, int seasons, const MlOptions& opt, const RunObserver& obs) {
  auto emit = [&](const RunEvent& e) { obs(e, w, rng); };
  const int start_year = int(w.date & 0xFFFF);
  int switches_done = 0, last_switch_year = 0;
  size_t stalls = 0;
  const int64_t end_guard = day_number(make_date(start_year + seasons + 2, 1, 1));
  while (day_number(w.date) < end_guard) {
    const int year = int(w.date & 0xFFFF);
    if ((w.date >> 16 & 0xFF) == 7 && (w.date >> 24) == 1 && last_switch_year != year) {
      if (switches_done >= seasons) break;
      emit({RunStage::SeasonEnd, w.date, w.date});
      SwitchReport sw = run_season_switch_pre(w, tab, rng);  // the switch split around the build (correction C2, 2026-11-19)
      const auto keys = season_team_keys(w, tab.development);
      emit({RunStage::BeforeBuild, w.date, w.date});
      const SeasonBuildReport br = run_season_build(w, tab, rng, &keys);
      (void)br;
      emit({RunStage::AfterBuild, w.date, w.date});
      run_season_switch_post(w, tab, rng, sw);
      emit({RunStage::SwitchDone, w.date, w.date});
      (void)run_preseason_day(w, tab.development, 181, rng);
      emit({RunStage::SeasonStart, w.date, w.date});
      last_switch_year = year;
      ++switches_done;
    }
    const int64_t today = day_number(w.date);
    const int64_t j1 = day_number(make_date(year + (today >= day_number(make_date(year, 7, 1)) ? 1 : 0), 7, 1));
    MlOptions o = opt;
    const int64_t nx = next_stop_day(w, tab.competitions, today);
    if (nx <= 0 || nx > j1) o.stop_date = date_from_day_number(j1);
    if (switches_done >= seasons) {
      const int64_t oct1 = day_number(make_date(year, 10, 1));
      if (today >= oct1) break;
      if (nx <= 0 || nx > oct1) o.stop_date = date_from_day_number(oct1);
    }
    const uint32_t from = w.date;
    emit({RunStage::BeforeStep, from, o.stop_date});
    DayReport r;
    run_day(w, tab, rng, &r, o);
    if (day_number(w.date) <= today) { if (++stalls > 5) break; } else stalls = 0;
    emit({RunStage::AfterDay, from, w.date});
    const int64_t j = day_number(make_date(int(w.date & 0xFFFF), 7, 1));
    for (int64_t d = std::max<int64_t>(today + 1, j + 1); d <= day_number(w.date) && d <= j + 61 && last_switch_year == int(w.date & 0xFFFF); ++d) {
      (void)run_preseason_day(w, tab.development, int(181 + (d - j)), rng);
      manager_offers_day(w, tab.competitions, date_from_day_number(d), rng);  // S1e: the manager's offers and the coaches' moves follow the clubs' agents
      coach_moves_day(w, tab, date_from_day_number(d), rng);
    }
    emit({RunStage::AfterStep, from, w.date});
  }
}

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto raw = slurp(std::string(priv) + "/probe38/edit38_1.bin");
  if (raw.empty()) { std::printf("probe 38 dump 1 missing: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  if (!tab.complete()) { std::printf("exe tables incomplete\n"); return 1; }
  g_full = std::getenv("PES_SEASON_RUN_FULL") && std::string(std::getenv("PES_SEASON_RUN_FULL")) == "1";

  World start = pes::platform::load_ml_world(raw);
  for (Team& tm : start.teams) tm.user = false;  // the audit's CPU policy
  Xorshift128 seed;
  seed.s = {123456789u, 362436069u, 521288629u, 88675123u};
  MlOptions opt;
  opt.scene_answer = first_answer();
  opt.sim_user_matches = true;

  {  // 1. equivalence over three seasons
    std::vector<Rec> ref, drv;
    World a = start, b = start;
    Xorshift128 ra = seed, rb = seed;
    reference_run(a, tab, ra, 3, opt, [&](const RunEvent& e, const World& w, const Xorshift128& r) { ref.push_back(record(e, w, r)); });
    struct Moved { uint32_t team; int league; bool there; };  // what the page says of a club: whether it plays in that league next
    std::vector<Moved> moved;
    size_t pages = 0, winter_pages = 0, movers = 0;
    const RunReport rep = run_until(b, tab, rb, make_date(2023, 10, 1), opt, [&](const RunEvent& e, const World& w, const Xorshift128& r) {
      drv.push_back(record(e, w, r));
      const bool winter = date_month(w.date) == 12;
      if (e.stage == RunStage::SeasonStart || (e.stage == RunStage::AfterStep && date_month(w.date) == 1 && date_month(e.step_from) == 12))
        for (const Moved& m : moved) {
          const int now = first_league_regulation(w, m.team);
          CHECK((now == m.league) == m.there, "team %u plays in league %d, the page said %s %d", m.team, now, m.there ? "in" : "not in", m.league);
        }
      if (e.stage != RunStage::SeasonEnd && !(e.stage == RunStage::BeforeStep && winter)) return;
      moved.clear();   // of the leagues that are over: those of the calendar year change in the winter
      for (const auto& [id, _] : w.regs) {
        const int below = reg_of(w, id)->below;
        const auto table = reg_table(w, id);
        if (!reg_of(w, below) || !regulation_complete(w, id) || !regulation_complete(w, below) || table.empty() || first_league_regulation(w, table.front().team) != id) continue;
        const auto page = view::division_exchange(w, tab.competitions, table.front().team);
        CHECK(page && page->upper == id && page->lower == below, "no page for league %d", id);
        if (!page) continue;
        CHECK(!page->up.empty() && page->up.size() == page->down.size(), "league %d: %zu down, %zu up", id, page->down.size(), page->up.size());
        ++(winter ? winter_pages : pages), movers += page->up.size();
        for (const auto& row : table) {
          const bool down = std::count(page->down.begin(), page->down.end(), row.team);
          const auto turn = view::season_turn(w, tab.competitions, row.team);
          // The original's words go to the last three only (two in league 20, 0x1415141C0), also where four go down.
          const bool told = table.data() + table.size() - &row <= (id == 20 ? 2 : 3);
          CHECK((turn.outlook == view::Outlook::relegated) == told && (!told || (down && turn.league == below)), "league %d team %u: the page and the window disagree", id, row.team);
          moved.push_back({row.team, down ? below : id, true});
        }
        for (const auto& row : reg_table(w, below))
          moved.push_back({row.team, id, std::count(page->up.begin(), page->up.end(), row.team) != 0});
      }
    });
    std::printf("pages between the seasons: %zu leagues in summer, %zu in December's steps, %zu clubs up\n", pages, winter_pages, movers);
    CHECK(pages > 0 && winter_pages > 0, "no league with a division below it");
    size_t first_diff = SIZE_MAX;
    for (size_t i = 0; i < std::min(ref.size(), drv.size()); ++i) if (!(ref[i] == drv[i])) { first_diff = i; break; }
    std::printf("equivalence: reference %zu stages, driver %zu stages, %zu steps, %zu switches, %zu window deals; end %08x / %08x\n", ref.size(), drv.size(),
                rep.steps, rep.switches, rep.preseason_deals, a.date, b.date);
    if (first_diff != SIZE_MAX)
      std::printf("  first difference at stage %zu: reference %s %08x rng %s world %s; driver %s %08x rng %s world %s\n", first_diff,
                  run_stage_name(ref[first_diff].stage), ref[first_diff].date, ref[first_diff].rng.c_str(), ref[first_diff].world.c_str(),
                  run_stage_name(drv[first_diff].stage), drv[first_diff].date, drv[first_diff].rng.c_str(), drv[first_diff].world.c_str());
    CHECK(ref.size() == drv.size() && first_diff == SIZE_MAX, "stage sequences differ");
    CHECK(rep.switches == 3 && b.date == make_date(2023, 10, 1), "switches %zu, end %08x", rep.switches, b.date);
    CHECK(world_state::snapshot(a, ra) == world_state::snapshot(b, rb), "final per-component snapshots differ");
  }

  // One run to 1 October 2021, recording the stages; reused by 2 to 4.
  std::vector<Rec> full;
  World mid;
  Xorshift128 mid_rng;
  size_t steps_to_july = 0;
  bool have_mid = false;
  World f = start;
  Xorshift128 rf = seed;
  const uint32_t oct21 = make_date(2021, 10, 1), jul21 = make_date(2021, 7, 1);
  {
    size_t n = 0;
    const RunReport rep = run_until(f, tab, rf, oct21, opt, [&](const RunEvent& e, const World& w, const Xorshift128& r) {
      if (e.stage == RunStage::AfterStep) ++n;
      if (e.stage == RunStage::SeasonEnd) steps_to_july = n;
      if (e.stage == RunStage::AfterStep && !have_mid && (w.date >> 16 & 0xFF) == 7 && (w.date >> 24) >= 10) { mid = w; mid_rng = r; have_mid = true; }
      full.push_back(record(e, w, r));
    });
    CHECK(rep.switches == 1 && f.date == oct21, "one season: switches %zu end %08x", rep.switches, f.date);
  }
  const auto final_snap = world_state::snapshot(f, rf);
  std::string season_start_hash;
  for (const Rec& r : full) if (r.stage == RunStage::SeasonStart) season_start_hash = r.world;

  {  // 2. stop at 1 July, resume to 1 October
    World w = start;
    Xorshift128 r = seed;
    const RunReport p1 = run_until(w, tab, r, jul21, opt);
    CHECK(p1.switches == 1 && w.date == jul21, "to 1 July: switches %zu end %08x", p1.switches, w.date);
    CHECK(all_hash(w, r) == season_start_hash, "the world stopped on 1 July is not the full run's SeasonStart state");
    size_t ends = 0;
    const RunReport p2 = run_until(w, tab, r, oct21, opt, [&](const RunEvent& e, const World&, const Xorshift128&) { ends += e.stage == RunStage::SeasonEnd; });
    CHECK(p2.switches == 0 && ends == 0, "resumed on 1 July: switches %zu", p2.switches);
    CHECK(world_state::snapshot(w, r) == final_snap, "stop-and-resume ends in another state");
    std::printf("stop and resume at 1 July: %zu + %zu steps, switches %zu + %zu\n", p1.steps, p2.steps, p1.switches, p2.switches);
  }
  {  // 3. max_steps
    World w = start;
    Xorshift128 r = seed;
    const RunReport p = run_until(w, tab, r, oct21, opt, {}, steps_to_july);
    CHECK(p.steps == steps_to_july && p.switches == 1 && w.date == jul21, "max_steps %zu: steps %zu switches %zu end %08x", steps_to_july, p.steps, p.switches, w.date);
    CHECK(all_hash(w, r) == season_start_hash, "the step-limited run is not at the full run's SeasonStart state");
    std::printf("max_steps %zu: ended %08x after %zu switch(es)\n", steps_to_july, w.date, p.switches);
  }
  {  // 4. start inside the summer window
    CHECK(have_mid, "no mid-July step recorded");
    if (have_mid) {
      const uint32_t at = mid.date;
      const RunReport p = run_until(mid, tab, mid_rng, oct21, opt);
      CHECK(p.switches == 0 && p.preseason_deals > 0, "from %08x: switches %zu window deals %zu", at, p.switches, p.preseason_deals);
      CHECK(world_state::snapshot(mid, mid_rng) == final_snap, "the run resumed in the window ends in another state");
      std::printf("resumed in the window at %08x: %zu steps, %zu window deals\n", at, p.steps, p.preseason_deals);
    }
  }
  {  // 6. save and load mid-season and inside the summer window
    MlOptions o6 = opt;
    pes::competition::XorshiftAlt alt_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), alt_ld = alt_ref;
    World wr = start, wl = start;
    Xorshift128 rr = seed, rl = seed;
    size_t bytes = 0;
    for (const uint32_t until : {make_date(2021, 5, 15), make_date(2021, 7, 20), oct21}) {
      o6.alt_random = &alt_ref;
      run_until(wr, tab, rr, until, o6);
      o6.alt_random = &alt_ld;
      run_until(wl, tab, rl, until, o6);
      const std::vector<uint8_t> ref = save_session(wr, rr, &alt_ref), got = save_session(wl, rl, &alt_ld);
      CHECK(ref == got, "at %08x the loaded run's save differs from the in-memory run's (%zu / %zu bytes)", until, ref.size(), got.size());
      bytes = got.size();
      if (until == oct21) break;
      WorldSave ld = load_world(got);
      wl = std::move(ld.world);
      CHECK(ld.kind == SaveKind::SessionSnapshot && ld.rng.has_value(), "not a session snapshot");
      if (ld.rng) rl = *ld.rng;
      CHECK(ld.alt.has_value(), "the second generator was not saved");
      if (ld.alt) alt_ld = *ld.alt;
    }
    CHECK(wl.date == oct21, "save and load: end %08x", wl.date);
    std::printf("save and load at 15 May and 20 July: equal to the in-memory run at both splits and 1 October (save %zu bytes)\n", bytes);
  }
  {  // 7. career save at 15 May, restart with fresh generators
    MlOptions o7 = opt;
    World w = start;
    Xorshift128 r = seed;
    pes::competition::XorshiftAlt alt0 = pes::competition::XorshiftAlt::from_seed(0x2F3D2);
    o7.alt_random = &alt0;
    run_until(w, tab, r, make_date(2021, 5, 15), o7);
    WorldSave ld = load_world(save_career(w));
    CHECK(ld.kind == SaveKind::Career && !ld.rng && !ld.alt, "career save carried process state");
    World ref = w;  // the same restart applied in memory
    ref.objective_latch = {};
    ref.renew_thr = {};
    ref.renew_thr_set = false;
    Xorshift128 boot;
    boot.s = {0x0BADC0DEu, 362436069u, 521288629u, 88675123u};
    Xorshift128 r_ref = boot, r_ld = boot;
    pes::competition::XorshiftAlt a_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), a_ld = a_ref;
    o7.alt_random = &a_ref;
    run_until(ref, tab, r_ref, oct21, o7);
    o7.alt_random = &a_ld;
    run_until(ld.world, tab, r_ld, oct21, o7);
    CHECK(save_session(ref, r_ref, &a_ref) == save_session(ld.world, r_ld, &a_ld), "career load and in-memory restart end in different states");
    std::printf("career save at 15 May, restart with fresh generators: equal to the in-memory restart at 1 October\n");
  }
  {  // 8. scouting (B3, MlOptions::scout_day): the idle policy (the user club keeps its flag; Step needs it) with probe 92's scout block
     // as the audit fixture. The run of 6 split at 15 May and 20 July through session snapshots equals the in-memory run at each split
     // and at 1 October; a career save at 15 May restarts equal to the in-memory restart with the ratings (runtime state) zeroed.
    const auto blk = slurp(std::string(priv) + "/probe92/out/recs92_nat.bin");
    CHECK(blk.size() == 0x92C, "probe 92 scout fixture missing");
    if (blk.size() == 0x92C) {
      World s0 = pes::platform::load_ml_world(raw);
      s0.scout = pes::platform::load_scout_block(blk);
      auto tab8 = tab;
      const auto st = pes::platform::load_scout_edit_tables(raw);
      tab8.transfers.scout.country_region = st.country_region;
      tab8.transfers.scout.first_country_region = st.first_country_region;
      MlOptions o8 = opt;
      o8.scout_day = true;
      pes::competition::XorshiftAlt alt_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), alt_ld = alt_ref;
      World wr = s0, wl = s0;
      Xorshift128 rr = seed, rl = seed;
      size_t steps = 0;
      for (const uint32_t until : {make_date(2021, 5, 15), make_date(2021, 7, 20), oct21}) {
        o8.alt_random = &alt_ref;
        const RunReport rep = run_until(wr, tab8, rr, until, o8, [&](const RunEvent& e, const World&, const Xorshift128&) {
          if (e.stage == RunStage::AfterStep && e.day) steps += e.day->scout_steps;
        });
        (void)rep;
        o8.alt_random = &alt_ld;
        run_until(wl, tab8, rl, until, o8);
        const std::vector<uint8_t> ref = save_session(wr, rr, &alt_ref), got = save_session(wl, rl, &alt_ld);
        CHECK(ref == got, "scouting: at %08x the loaded run's save differs from the in-memory run's", until);
        if (until == oct21) break;
        WorldSave ld = load_world(got);
        wl = std::move(ld.world);
        if (ld.rng) rl = *ld.rng;
        if (ld.alt) alt_ld = *ld.alt;
      }
      CHECK(steps > 0 && wl.scout.has_value(), "scouting: no scout step ran (%zu)", steps);
      // career save at 15 May
      World w = s0;
      Xorshift128 r = seed;
      pes::competition::XorshiftAlt alt0 = pes::competition::XorshiftAlt::from_seed(0x2F3D2);
      o8.alt_random = &alt0;
      run_until(w, tab8, r, make_date(2021, 5, 15), o8);
      WorldSave ld = load_world(save_career(w));
      World ref = w;
      ref.objective_latch = {};
      ref.renew_thr = {};
      ref.renew_thr_set = false;
      if (ref.scout) ref.scout->ratings = {};
      const bool zeroed = ld.world.scout.has_value() && std::all_of(ld.world.scout->ratings.begin(), ld.world.scout->ratings.end(), [](uint32_t x) { return x == 0; });
      CHECK(zeroed, "scouting: the career save carried the ratings");
      Xorshift128 boot;
      boot.s = {0x0BADC0DEu, 362436069u, 521288629u, 88675123u};
      Xorshift128 r_ref = boot, r_ld = boot;
      pes::competition::XorshiftAlt a_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), a_ld = a_ref;
      o8.alt_random = &a_ref;
      run_until(ref, tab8, r_ref, oct21, o8);
      o8.alt_random = &a_ld;
      run_until(ld.world, tab8, r_ld, oct21, o8);
      CHECK(save_session(ref, r_ref, &a_ref) == save_session(ld.world, r_ld, &a_ld), "scouting: career load and in-memory restart differ");
      std::printf("scouting (idle, probe 92 fixture): %zu steps to 1 October; session splits and career restart equal\n", steps);
    }
  }
  std::puts(fails ? "FAILED" : "season_run ok");
  return fails ? 1 : 0;
}
