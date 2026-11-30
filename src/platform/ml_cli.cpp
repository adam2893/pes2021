#include "ml_cli.h"

#include <array>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "ml/season_run.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace pes::platform {

int run_ml_days(const std::string& data_dir, const std::string& dump_path, int days) {
  std::ifstream f(dump_path, std::ios::binary);
  const std::vector<uint8_t> edit((std::istreambuf_iterator<char>(f)), {});
  const auto tables = read_ml_tables(data_dir + "/../PES2021.exe");
  if (edit.empty() || !tables.complete()) {
    std::fprintf(stderr, "--ml-days: cannot read %s, or %s/../PES2021.exe is missing or not the pinned exe (FINDINGS section 1)\n", dump_path.c_str(), data_dir.c_str());
    return 2;
  }
  pes::ml::World w = load_ml_world(edit);
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};  // fixed seed: runs repeat
  pes::ml::MlOptions opt;
  // PES_ML_AGENTS=1: the CPU agents' transfers (MlOptions::agent_transfers) and one "moves" line per step: the club changes of the step by kind
  // (free signing, loan, permanent, released), from the club rosters before and after.
  const char* agents_env = std::getenv("PES_ML_AGENTS");
  const bool moves = agents_env && agents_env[0] == '1';
  opt.agent_transfers = moves;
  auto club_of = [](const pes::ml::World& x) {
    std::vector<int32_t> c(x.players.size(), -1);
    for (size_t k = 0; k < x.teams.size(); ++k)
      if (pes::ml::is_club_team(x.teams[k])) for (uint32_t idx : x.teams[k].roster) if (idx < c.size() && c[idx] < 0) c[idx] = int32_t(k);
    return c;
  };
  std::vector<int32_t> before = moves ? club_of(w) : std::vector<int32_t>{};
  auto ymd = [](uint32_t d) { return std::array<unsigned, 3>{d & 0xFFFF, d >> 16 & 0xFF, d >> 24}; };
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
        size_t fs = 0, loan = 0, perm = 0, rel = 0;
        for (size_t i = 0; i < after.size() && i < before.size(); ++i) {
          if (after[i] == before[i]) continue;
          if (after[i] < 0) ++rel;
          else if (before[i] < 0) ++fs;
          else if (cw.players[i].loan_end != 0) ++loan;
          else ++perm;
        }
        std::printf("moves %04u-%02u-%02u: agent deals %zu, free %zu, loan %zu, perm %zu, released %zu\n", d[0], d[1], d[2], r.agent_deals, fs, loan, perm, rel);
        before = after;
      }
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
  const auto rep = pes::ml::run_until(w, tables, rng, pes::ml::make_date(int(w.date & 0xFFFF) + 1000, 1, 1), opt, print, size_t(days));
  std::printf("ml-days: %zu day steps, %zu season switches, %zu window deals, ended %04u-%02u-%02u\n", rep.steps, rep.switches, rep.preseason_deals,
              ymd(w.date)[0], ymd(w.date)[1], ymd(w.date)[2]);
  return 0;
}

}  // namespace pes::platform
