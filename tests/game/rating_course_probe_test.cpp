// The table of a player's ratings (ml/rating_course.h) against the original's own in captured careers. Acceptance, written before the port:
//  A1. A career just created (both starts): the table worked back for every entry equals the original's 90 bytes.
//  A2. 1 July: whoever has an entry on the day before and after keeps his table, and the half year that begins is today's rating; the table of an entry made
//      on the day equals the one worked back on it.
// Needs PES_DATA (the pinned exe beside it) and PES_PRIVATE; skips (77) otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/rating_course.h"
#include "ml/user_training.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using pes::ml::World;

namespace {
int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

World dump(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  if (e.empty()) { std::printf("missing %s\n", p.c_str()); std::exit(1); }
  return pes::platform::load_ml_world(e);
}

World worked_back(World w, const pes::ml::DevelopmentTables& t) {
  for (auto& e : w.training) e.ratings = {};
  for (uint32_t i = 0; i < w.players.size(); ++i) pes::ml::start_ratings(w, t, i);
  return w;
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const pes::ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const std::string dir = std::string(priv) + "/";

  for (const char* fresh : {"probe115/out/edit115_t2n2w1s0_20200701.bin", "probe115/out/c2/edit115_t0n0w1s1_20200801.bin", "probe115/out/c3/edit115_t2n2w0s0_20200801.bin"}) {
    const World w = dump(dir + fresh), m = worked_back(w, t.development);
    int rows = 0, same = 0;
    for (size_t k = 0; k < w.training.size(); ++k)
      if (w.training[k].ref >> 32) { ++rows; same += w.training[k].ratings[0] != 0 && w.training[k].ratings == m.training[k].ratings; }
    std::printf("%s: %d of %d tables equal\n", fresh, same, rows);
    CHECK(rows > 60 && same == rows);
  }

  for (const auto& [before, after] : {std::pair{"probe42/edit42_7.bin", "probe42/edit42_8.bin"}, {"probe48/edit48_5.bin", "probe48/edit48_6.bin"}}) {
    const World a = dump(dir + before), b = dump(dir + after), m = worked_back(b, t.development);
    World n = b;
    for (size_t k = 0; k < n.training.size(); ++k)   // the table of the day before; the new half year is note_ratings' work
      if (const auto* e = b.training[k].ref >> 32 ? pes::ml::find_training_entry(a, uint32_t(b.training[k].ref & 0xFFFF)) : nullptr) n.training[k].ratings = e->ratings;
    pes::ml::note_ratings(n, t.development);
    int kept = 0, kept_same = 0, fresh = 0, fresh_same = 0;
    for (size_t k = 0; k < b.training.size(); ++k) {
      if (b.training[k].ref >> 32 == 0) continue;
      const bool old = pes::ml::find_training_entry(a, uint32_t(b.training[k].ref & 0xFFFF)) != nullptr;
      (old ? kept : fresh)++;
      const bool same = b.training[k].ratings == (old ? n : m).training[k].ratings;
      (old ? kept_same : fresh_same) += same;
      if (!same) {
        int shown = 0;
        for (size_t j = 0; j < 90 && shown < 4; ++j)
          if (const int x = b.training[k].ratings[j], y = (old ? n : m).training[k].ratings[j]; x != y) { std::printf("  %s player %u age %d half year %zu: %d, ours %d\n", old ? "kept" : "new", unsigned(b.training[k].ref & 0xFFFF), b.players[b.training[k].ref & 0xFFFF].age, j, x, y); ++shown; }
      }
    }
    std::printf("%s (%04d-%02d-%02d): %d of %d tables kept and noted, %d of %d new ones\n", after, pes::ml::date_year(b.date), pes::ml::date_month(b.date), pes::ml::date_day(b.date), kept_same, kept, fresh_same, fresh);
    CHECK(kept > 40 && kept_same == kept);
    CHECK(fresh_same == fresh);
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
