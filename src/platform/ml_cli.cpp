#include "ml_cli.h"

#include <cstdio>
#include <fstream>
#include <iterator>

#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace pes::platform {

int run_ml_days(const std::string& data_dir, const std::string& dump_path, int days) {
  std::ifstream f(dump_path, std::ios::binary);
  const std::vector<uint8_t> edit((std::istreambuf_iterator<char>(f)), {});
  const auto tables = read_ml_tables(data_dir + "/../PES2021.exe");
  if (edit.empty() || !tables.complete()) {
    std::fprintf(stderr, "--ml-days: cannot read %s or the exe tables under %s/..\n", dump_path.c_str(), data_dir.c_str());
    return 2;
  }
  pes::ml::World w = load_ml_world(edit);
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};  // fixed seed: runs repeat
  pes::ml::MlOptions opt;
  for (int i = 0; i < days; ++i) {
    pes::ml::DayReport r;
    const uint32_t d = w.date;
    pes::ml::run_day(w, tables, rng, &r, opt);
    std::printf("day %d (%04u-%02u-%02u) -> %d (+%d): matches %zu, user matches skipped %zu, weekly hits %zu, dev stepped %zu, "
                "condition %zu teams / %zu players, boost %d\n  blocks:",
                r.day_before, d & 0xFFFF, d >> 16 & 0xFF, d >> 24, r.day_after, r.days_passed, r.matches_played,
                r.user_matches_skipped.size(), r.weekly_hits, r.dev_stepped, r.cond_teams, r.cond_players, r.boost_raises);
    // match blocks are summarised: one count and their draw total
    size_t nm = 0, dm = 0;
    for (const auto& b : r.blocks) {
      if (b.kind == pes::ml::Block::Match) { ++nm; dm += b.draws; continue; }
      if (nm) { std::printf(" match x%zu:%zu", nm, dm); nm = dm = 0; }
      std::printf(" %s:%u", pes::ml::block_name(b.kind), b.draws);
    }
    if (nm) std::printf(" match x%zu:%zu", nm, dm);
    std::printf("\n");
  }
  return 0;
}

}  // namespace pes::platform
