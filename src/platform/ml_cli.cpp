#include "ml_cli.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "ml/world_diff.h"
#include "ml/world_save.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "pc/probe_layers.h"
#include "scout/search_layers.h"
#include "team/rating.h"

namespace pes::platform {

int run_ml_days(const std::string& data_dir, const std::string& dump_path, int days) {
  std::ifstream f(dump_path, std::ios::binary);
  const std::vector<uint8_t> edit((std::istreambuf_iterator<char>(f)), {});
  auto tables = read_ml_tables(data_dir + "/../PES2021.exe");
  tables.competitions.grounds = read_grounds(data_dir);  // Stadium.bin: gate receipts
  tables.competitions.derbies = read_derbies(data_dir);  // Derby.bin: league ordering, gate receipts and the derby objectives read it
  if (edit.empty() || !tables.complete()) {
    std::fprintf(stderr, "--ml-days: cannot read %s, or %s/../PES2021.exe is missing or not the pinned exe (FINDINGS section 1)\n", dump_path.c_str(), data_dir.c_str());
    return 2;
  }
  pes::ml::World w = load_ml_world(edit);
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};  // fixed seed: runs repeat
  // PES_ML_SEED=<n> (research, T7 A3 reconstruction spread): a different fixed start for the main generator; unset = the default above.
  if (const char* sd = std::getenv("PES_ML_SEED"); sd && *sd) {
    const uint32_t n = uint32_t(std::strtoul(sd, nullptr, 10));
    rng.s[0] ^= n * 0x9E3779B9u;
    rng.s[3] ^= n;
  }
  pes::ml::MlOptions opt = pes::ml::career_options(w);
  if (std::getenv("PES_ML_BARE")) opt = {};  // research: the options before 2026-12-23 (no player events, no offers, no scouts)
  opt.scene_answer = pes::ml::first_answer();  // nobody sits at this run
  // The game's second generator (owner objective 39), seeded from the clock at boot in the game; fixed here like rng so runs repeat.
  pes::competition::XorshiftAlt alt = pes::competition::XorshiftAlt::from_seed(0x2F3D2);
  opt.alt_random = &alt;
  // PES_ML_AGENTS=1 (research): the CPU agents' transfers (MlOptions::agent_transfers) and one "moves" line per step: the club changes of the step by
  // kind (free signing, loan, permanent, released), from the club rosters before and after. 0: the behaviour model. Unset: the career's default, no lines.
  const char* agents_env = std::getenv("PES_ML_AGENTS");
  const bool moves = agents_env && agents_env[0] == '1';
  if (agents_env && *agents_env) opt.agent_transfers = moves;
  auto club_of = [](const pes::ml::World& x) {
    std::vector<int32_t> c(x.players.size(), -1);
    for (size_t k = 0; k < x.teams.size(); ++k)
      if (pes::ml::is_club_team(x.teams[k])) for (uint32_t idx : x.teams[k].roster) if (idx < c.size() && c[idx] < 0) c[idx] = int32_t(k);
    return c;
  };
  std::vector<int32_t> before = moves ? club_of(w) : std::vector<int32_t>{};
  // PES_ML_LAYERS=<probe log> (research): the agents' four search layers from the first LAYERS block of a probe log (LAYER and L lines,
  // probe 69/70 format), each advanced by PES_ML_LAYER_PASSES batches (default 1: a dump taken after that pass). Without it a dumped World
  // builds its layers at the first window day (scout::run_agents_day's shortcut).
  if (const char* lp = std::getenv("PES_ML_LAYERS"); lp && *lp) {
    if (!pes::pc::load_probe_layers(lp, w.agents)) { std::fprintf(stderr, "PES_ML_LAYERS: no complete LAYERS block in %s\n", lp); return 2; }
    // PES_ML_LAYER_PASSES (default 1): how many passes ran between the logged one's entry and the dump. Cursor and set follow from the
    // count alone; the list order after a wrap is our shuffle (a copy of the run's generator), not the game's.
    const char* np = std::getenv("PES_ML_LAYER_PASSES");
    const long passes = np && *np ? std::strtol(np, nullptr, 10) : 1;
    pes::competition::Xorshift128 lr = rng;
    for (long k = 0; k < passes; ++k) for (auto& L : w.agents.layers) pes::scout::next_club_batch(L, tables.transfers.search, w.agents.difficulty, lr);
    std::printf("layers from %s: cursor/set/n", lp);
    for (const auto& L : w.agents.layers) std::printf(" %u/%d/%zu", L.cursor, L.set, L.clubs.size());
    std::printf("\n");
  }
  auto ymd = [](uint32_t d) { return std::array<unsigned, 3>{unsigned(pes::ml::date_year(d)), unsigned(pes::ml::date_month(d)), unsigned(pes::ml::date_day(d))}; };
  // PES_ML_DIFF=<EditData dump> (research): after the step that reaches the dump's date, print compare_worlds(dump, run) (world_diff.h),
  // to find the first state our run gets wrong against a later capture of the same career.
  pes::ml::World diff_ref;
  bool diff_on = false;
  if (const char* dp = std::getenv("PES_ML_DIFF"); dp && *dp) {
    std::ifstream df(dp, std::ios::binary);
    const std::vector<uint8_t> de((std::istreambuf_iterator<char>(df)), {});
    if (de.empty()) { std::fprintf(stderr, "PES_ML_DIFF: cannot read %s\n", dp); return 2; }
    diff_ref = load_ml_world(de);
    diff_on = true;
  }
  // PES_ML_SIGNED_FROM=<earlier EditData dump> (research, with PES_ML_DIFF): the players club-less in the earlier dump and at a club in
  // the PES_ML_DIFF dump (the game's signings between the two), aged 15-19, by their 0xD rating (condition 2) in the earlier dump: the
  // index rating the search buckets them by.
  pes::ml::World signed_from;
  bool signed_on = false;
  if (const char* sp = std::getenv("PES_ML_SIGNED_FROM"); sp && *sp && diff_on) {
    std::ifstream sf(sp, std::ios::binary);
    const std::vector<uint8_t> se((std::istreambuf_iterator<char>(sf)), {});
    if (se.empty()) { std::fprintf(stderr, "PES_ML_SIGNED_FROM: cannot read %s\n", sp); return 2; }
    signed_from = load_ml_world(se);
    signed_on = true;
  }
  // One line per day step (run_day calls; `days` counts these), plus the season switch, build and 1 July window day when a step reaches 1 July.
  auto print = [&](const pes::ml::RunEvent& e, const pes::ml::World& cw, const pes::competition::Xorshift128&) {
    using pes::ml::RunStage;
    if (e.stage == RunStage::AfterStep) {
      const pes::ml::DayReport& r = *e.day;
      const auto d = ymd(e.step_from);
      std::printf("day %d (%04u-%02u-%02u) -> %d (+%d): matches %zu, user matches skipped %zu, weekly hits %zu, dev stepped %zu, "
                  "condition %zu teams / %zu players, boost %d, window deals %zu\n  blocks:",
                  r.day_before, d[0], d[1], d[2], r.day_after, r.days_passed, r.matches_played, r.user_matches_skipped.size(), r.weekly_hits,
                  r.dev_stepped, r.cond_teams, r.cond_players, r.boost_raises, e.preseason_deals);
      // match blocks are summarised: one count and their draw total
      size_t nm = 0, dm = 0;
      for (const auto& b : r.blocks) {
        if (b.kind == pes::ml::Block::Match) { ++nm; dm += b.draws; continue; }
        if (nm) { std::printf(" match x%zu:%zu", nm, dm); nm = dm = 0; }
        std::printf(" %s:%u", pes::ml::block_name(b.kind), b.draws);
      }
      if (nm) std::printf(" match x%zu:%zu", nm, dm);
      std::printf("\n");
      if (moves) {
        const auto after = club_of(cw);
        size_t fs = 0, fs_young = 0, loan = 0, perm = 0, rel = 0;  // fs_young: free signings aged under 18
        for (size_t i = 0; i < after.size() && i < before.size(); ++i) {
          if (after[i] == before[i]) continue;
          if (after[i] < 0) ++rel;
          else if (before[i] < 0) { ++fs; fs_young += (cw.players[i].age & 0xFF) < 18; }
          else if (cw.players[i].loan_end != 0) ++loan;
          else ++perm;
        }
        size_t clubs = 0, big = 0, rostered = 0;  // squad sizes after the step: clubs with 36 or more players (the processes' squad < 36 gates)
        for (const auto& tm : cw.teams) if (pes::ml::is_club_team(tm)) { ++clubs; rostered += tm.roster.size(); big += tm.roster.size() >= 36; }
        std::printf("moves %04u-%02u-%02u: agent deals %zu, free %zu (under 18: %zu), loan %zu, perm %zu, released %zu; squads >= 36: %zu, mean %.2f\n",
                    d[0], d[1], d[2], r.agent_deals, fs, fs_young, loan, perm, rel, big, clubs ? double(rostered) / double(clubs) : 0.0);
        if (cw.agents.layers_built) {  // the four search layers after the step: cursor/set/size (which process set the next batch runs)
          std::printf("  layers:");
          for (const auto& L : cw.agents.layers) std::printf(" %u/%d/%zu", L.cursor, L.set, L.clubs.size());
          std::printf("\n");
        }
        before = after;
      }
      if (diff_on && cw.date == diff_ref.date) {
        // the listing supply the agents buy from: +0x14A bit 1 transfer-listed, bit 2 loan-listed (club players only)
        auto listed = [&](const pes::ml::World& x, bool (*on_list)(const pes::ml::Player&)) {
          size_t n = 0;
          for (const auto& tm : x.teams) if (pes::ml::is_club_team(tm)) for (uint32_t i : tm.roster) n += i < x.players.size() && on_list(x.players[i]);
          return n;
        };
        std::printf("listings: transfer %zu (dump %zu), loan %zu (dump %zu)\n", listed(cw, pes::ml::transfer_listed), listed(diff_ref, pes::ml::transfer_listed), listed(cw, pes::ml::loan_listed), listed(diff_ref, pes::ml::loan_listed));
        auto room = [](const pes::ml::World& x, size_t& big, size_t& small, double& mean) {
          size_t clubs = 0, n = 0; big = small = 0;
          for (const auto& tm : x.teams) if (pes::ml::is_club_team(tm)) { ++clubs; n += tm.roster.size(); big += tm.roster.size() >= 36; small += tm.roster.size() < 25; }
          mean = clubs ? double(n) / double(clubs) : 0.0;
        };
        size_t b0, s0, b1, s1; double m0, m1;
        room(cw, b0, s0, m0); room(diff_ref, b1, s1, m1);
        auto pool = [&](const pes::ml::World& x, size_t& young, size_t& adult) {  // club-less present players by age (under 18 / 18+)
          const auto c = club_of(x); young = adult = 0;
          for (size_t i = 0; i < x.players.size(); ++i)
            if (c[i] < 0 && i < x.dev.size() && x.dev[i].present) ((x.players[i].age & 0xFF) < 18 ? young : adult)++;
        };
        size_t y0, a0, y1, a1; pool(cw, y0, a0); pool(diff_ref, y1, a1);
        std::printf("club-less: under 18 %zu (dump %zu), 18+ %zu (dump %zu)\n", y0, y1, a0, a1);
        // club-less players aged 15-19 by their best position rating (positions 0..12, condition 2): process 12's criteria take 0x41 (65)
        // and up at the starter positions, so this is the supply it can find
        auto youth_band = [&](const pes::ml::World& x, std::array<size_t, 3>& n) {
          const auto c = club_of(x); n = {};
          for (size_t i = 0; i < x.players.size() && i < x.dev.size(); ++i) {
            const int age = x.players[i].age & 0xFF;
            if (c[i] >= 0 || !x.dev[i].present || age < 15 || age > 19) continue;
            std::array<int32_t, pes::team::kGetters> g{};
            std::copy_n(x.dev[i].f.begin(), g.size(), g.begin());
            int best = 0;
            for (int pos = 0; pos < 13; ++pos) best = std::max(best, pes::team::position_rating(g, tables.development.rating, pos, 2) & 0xFF);
            ++n[best >= 0x41 ? 2 : best >= 60 ? 1 : 0];
          }
        };
        if (signed_on) {
          const auto c0 = club_of(signed_from), c1 = club_of(diff_ref);
          std::map<int, size_t> hist;  // 0xD rating -> signings
          for (size_t i = 0; i < c0.size() && i < c1.size() && i < signed_from.dev.size(); ++i) {
            const int age = signed_from.players[i].age & 0xFF;
            if (c0[i] >= 0 || c1[i] < 0 || age < 15 || age > 19) continue;
            std::array<int32_t, pes::team::kGetters> g{};
            std::copy_n(signed_from.dev[i].f.begin(), g.size(), g.begin());
            ++hist[pes::team::position_rating(g, tables.development.rating, 0xD, 2) & 0xFF];
          }
          std::printf("game signings aged 15-19 between the dumps, by 0xD rating:");
          for (const auto& [r, n] : hist) std::printf(" %d:%zu", r, n);
          std::printf("\n");
        }
        std::array<size_t, 3> yb0, yb1; youth_band(cw, yb0); youth_band(diff_ref, yb1);
        std::printf("club-less 15-19 by best rating: <60 %zu (dump %zu), 60-64 %zu (dump %zu), >=65 %zu (dump %zu)\n",
                    yb0[0], yb1[0], yb0[1], yb1[1], yb0[2], yb1[2]);
        std::printf("squads: mean %.2f (dump %.2f), >= 36: %zu (dump %zu), < 25: %zu (dump %zu)\n", m0, m1, b0, b1, s0, s1);
      }
      if (diff_on && cw.date == diff_ref.date) std::printf("world diff at %04u-%02u-%02u (reference = PES_ML_DIFF dump):\n%s", ymd(cw.date)[0], ymd(cw.date)[1], ymd(cw.date)[2], pes::ml::format_diff(pes::ml::compare_worlds(diff_ref, cw)).c_str());
    } else if (e.stage == RunStage::SwitchDone) {
      const auto d = ymd(e.step_from);
      std::printf("season switch %04u-%02u-%02u: developed %zu, retired %zu, renewed %zu, loans returned %zu, regens placed %zu, deals %zu; "
                  "build: %zu regulations touched, %zu filed, %zu records filed, %zu undated\n",
                  d[0], d[1], d[2], e.sw->developed, e.sw->retired, e.sw->renewed, e.sw->loans_returned, e.sw->regens_placed, e.sw->deals,
                  e.build->touched, e.build->regs_filed, e.build->records_filed, e.build->undated);
    } else if (e.stage == RunStage::SeasonStart) {
      std::printf("1 July window day: deals %zu\n", e.preseason_deals);
    }
  };
  if (days <= 0) return 0;
  const auto rep = pes::ml::run_until(w, tables, rng, pes::ml::make_date(pes::ml::date_year(w.date) + 1000, 1, 1), opt, print, size_t(days));
  std::printf("ml-days: %zu day steps, %zu season switches, %zu window deals, ended %04u-%02u-%02u\n", rep.steps, rep.switches, rep.preseason_deals,
              ymd(w.date)[0], ymd(w.date)[1], ymd(w.date)[2]);
  // PES_ML_SAVE_OUT=<file> (research): the run's final World as a session save (world_save.h), for offline per-record comparison.
  if (const char* so = std::getenv("PES_ML_SAVE_OUT"); so && *so) {
    const auto bytes = pes::ml::save_session(w, rng, &alt);
    std::ofstream(so, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  }
  return 0;
}

}  // namespace pes::platform
