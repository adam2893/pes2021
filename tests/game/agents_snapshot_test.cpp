// T7 (session 88): deterministic continuation of the CPU agents' process-lifetime state (World::agents: the search layers and the persistent
// player-search index with its marks) across the index's rebuild days. Acceptance, written first:
//  1. January: from probe 51 dump 1 (19 December 2022), agents on, fixed generators. A run split at 31 December (before the 1 January step
//     and its index rebuild) and at 2 January (after it), each split through save_session / load_world, ends on 4 January byte-identical
//     (session save) to the run continued in memory, and their world_state snapshots (with the "agents" component) are equal at every split.
//  2. July: the same from probe 69's day-180 dump with splits at 30 June (before the switch and the 1 July rebuild) and 2 July, to 4 July.
//  3. The state the splits carry is non-trivial: after the rebuild day the index holds stale entries (a player whose current 0xD rating
//     is filed in another bucket) and marked entries (flags 0), and the "agents" component is present (absent before the index exists).
// Skips (77) without PES_DATA / PES_PRIVATE or the dumps.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "competition/xorshift_alt.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/season_run.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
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
static void index_counts(const World& w, const MlTables& t, size_t& stale, size_t& marked, size_t& total) {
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

static void run_case(const char* name, const World& start, const MlTables& t, const std::vector<uint32_t>& splits) {
  MlOptions opt;
  opt.agent_transfers = true;
  Xorshift128 seed;
  seed.s = {123456789u, 362436069u, 521288629u, 88675123u};
  pes::competition::XorshiftAlt alt_ref = pes::competition::XorshiftAlt::from_seed(0x2F3D2), alt_ld = alt_ref;
  World wr = start, wl = start;
  Xorshift128 rr = seed, rl = seed;
  CHECK(!has_agents(wr, rr), "%s: an agents component before any agent pass", name);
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
    index_counts(wr, t, stale, marked, total);
    std::printf("%s: split %04u-%02u-%02u: index built %d, entries %zu, stale %zu, marked %zu, agents component %d, save %zu bytes\n", name,
                until & 0xFFFF, until >> 16 & 0xFF, until >> 24, int(wr.agents.index.built), total, stale, marked, int(has_agents(wr, rr)),
                got.size());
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

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const auto jan = slurp(std::string(priv) + "/probe51/edit51_1.bin"), jul = slurp(std::string(priv) + "/probe69/out/edit69_180.bin");
  if (!t.complete() || jan.empty() || jul.empty()) { std::printf("tables or dumps missing: skipped\n"); return 77; }
  run_case("january", pes::platform::load_ml_world(jan), t, {make_date(2022, 12, 31), make_date(2023, 1, 2), make_date(2023, 1, 4)});
  run_case("july", pes::platform::load_ml_world(jul), t, {make_date(2022, 6, 30), make_date(2022, 7, 2), make_date(2022, 7, 4)});
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
