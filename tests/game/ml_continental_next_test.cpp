// Next season's Libertadores and AFC entrant lists (src/game/ml/continental_next.cpp) against probe 45's captured
// SetEntrants / DrawByRegulation inputs. The worlds are the dumps after the step the game builds the lists in, because the
// build follows that day's matches (edit45_10, after the AFC step of 5 December: the last rounds of regs 52, 120 and 162 are
// dated 5 December, and the game's list is their final tables; edit45_13, the next dump after the Libertadores step of
// 12 December: the step plays that day's Colombian cup final, which the game saw when it built the lists. None of the lists
// reads the flags, which change).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "competition/continental_draw.h"
#include "ml/continental_next.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "probe45_log.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static size_t same_positions(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
  size_t n = 0;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) n += a[i] == b[i];
  return n;
}
static const P45Event* find(const std::vector<P45Event>& ev, const char* kind, int reg, int month, int day) {
  for (const auto& e : ev)
    if (e.kind == kind && e.reg == reg && int(e.date >> 16 & 0xFF) == month && int(e.date >> 24) == day) return &e;
  return nullptr;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe45/";
  const auto d9 = slurp(dir + "edit45_9.bin"), d12 = slurp(dir + "edit45_13.bin"), d10 = slurp(dir + "edit45_10.bin");
  const auto ev = read_probe45_log(dir + "run45.log");
  if (d9.empty() || d10.empty() || d12.empty() || ev.empty()) { std::printf("probe 45 capture missing: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());

  // AFC groups: DrawByRegulation(15) on 5 December receives 32 clubs.
  {
    const auto* dr = find(ev, "DR", 15, 12, 5);
    CHECK(dr && dr->list.size() == 32);
    const auto w = pes::platform::load_ml_world(d10);
    const auto got = pes::ml::next_afc(w, tab);
    std::printf("AFC 5 Dec: %zu clubs, %zu of 32 in the game's order, sets %s\n", got.size(), dr ? same_positions(got, dr->list) : 0,
                dr && std::set<uint32_t>(got.begin(), got.end()) == std::set<uint32_t>(dr->list.begin(), dr->list.end()) ? "equal" : "differ");
    CHECK(dr && got == dr->list);
  }
  // The dump before the AFC step (one round of regs 52, 120 and 162 unplayed: their live lists serve) for comparison only.
  {
    const auto* dr = find(ev, "DR", 15, 12, 5);
    const auto got = pes::ml::next_afc(pes::platform::load_ml_world(d9), tab);
    std::printf("AFC from the dump before the step (information): %zu of 32 in order\n", dr ? same_positions(got, dr->list) : 0);
  }
  // Libertadores: DrawByRegulation(8) on 12 December (8 clubs, in order); reg 9's 28 stored clubs seen by SetEntrants on 31 December.
  {
    const auto* dr = find(ev, "DR", 8, 12, 12);
    const auto* se = find(ev, "SE", 9, 12, 31);
    CHECK(dr && dr->list.size() == 8 && se && se->list.size() == 28);
    const auto w = pes::platform::load_ml_world(d12);
    const auto got = pes::ml::next_libertadores(w, tab);
    std::printf("Libertadores reg 8: %zu clubs, %zu of 8 in the game's order\n", got.playoff.size(), dr ? same_positions(got.playoff, dr->list) : 0);
    std::printf("Libertadores reg 9: %zu clubs, %zu of 28 in the game's order, sets %s\n", got.groups.size(), se ? same_positions(got.groups, se->list) : 0,
                se && std::set<uint32_t>(got.groups.begin(), got.groups.end()) == std::set<uint32_t>(se->list.begin(), se->list.end()) ? "equal" : "differ");
    CHECK(dr && got.playoff == dr->list);
    CHECK(se && got.groups == se->list);  // order too: slot picks by source league, then the pool in entry-key tiers
  }
  // 31 December: the build deals the stored reg 8 list (4 groups), then reg 15's (halves), starting from the step's
  // logged generator state. The deal must give the lists SetEntrants then receives, and leave the logged chain intact.
  {
    const auto* a = find(ev, "DR", 8, 12, 31);
    const auto* b = find(ev, "DR", 15, 12, 31);
    const auto* sa = find(ev, "SE", 8, 12, 31);
    const auto* sb = find(ev, "SE", 15, 12, 31);
    CHECK(a && b && sa && sb);
    const auto w = pes::platform::load_ml_world(slurp(dir + "edit45_20.bin"));
    pes::competition::Xorshift128 rng;
    for (int i = 0; i < 4; ++i) rng.s[size_t(i)] = a->state[i];
    auto assoc = [&](uint32_t h) { return pes::ml::association_key(w, h); };
    // Reg 8's deal (8 clubs, 4 groups of 2) is weak evidence: hundreds of generator positions give the logged result, so
    // only its existence is checked. Reg 15's (two halves of 16) is not: one position in the first two million draws of the step gives the
    // logged list (16! orders, so not by chance), 794521 draws after the day's logged state (the draws before it belong to the step's other consumers). The
    // association keys are cached to keep the replay fast.
    long found8 = -1;
    for (long k = 0; k < 30000 && found8 < 0; ++k) {
      auto r = rng;
      if (pes::competition::deal_by_association(a->list, 4, assoc, r) == sa->list) found8 = k;
      rng.next();
    }
    std::map<uint32_t, int32_t> cache;
    for (uint32_t h : b->list) cache[h] = assoc(h);
    pes::competition::Xorshift128 r15;
    for (int i = 0; i < 4; ++i) r15.s[size_t(i)] = a->state[i];
    for (long k = 0; k < 794521; ++k) r15.next();
    const auto dealt = pes::competition::deal_halves(b->list, 4, [&](uint32_t h) { return cache[h]; }, r15);
    std::printf("31 Dec deal: reg 8 reproduced after %ld draws of the step, reg 15 %s at draw 794521\n", found8, dealt == sb->list ? "reproduced" : "NOT reproduced");
    CHECK(dealt == sb->list);
    CHECK(found8 >= 0);
  }
  // 11 February: reg 9's 28 stored clubs plus the four playoff winners (tie order) go through the pot placement; the
  // placement (ported, probe 24) is looked for at the generator position where it reproduces the logged SetEntrants list.
  // The ranks come from the 30 December dump (the Feb ranking table is not in a dump).
  {
    const auto* dr = find(ev, "DR", 9, 2, 11);
    const auto* se = find(ev, "SE", 9, 2, 11);
    const auto* stored = find(ev, "SE", 9, 12, 31);
    const auto* po = find(ev, "SE", 8, 12, 31);
    CHECK(dr && se && stored && po && dr->list.size() == 32);
    if (dr && se && stored && po) {
      CHECK(std::vector<uint32_t>(dr->list.begin(), dr->list.begin() + 28) == stored->list);  // live list + winners
      for (size_t k = 0; k < 4; ++k) CHECK(dr->list[28 + k] == po->list[2 * k] || dr->list[28 + k] == po->list[2 * k + 1]);  // one per tie, tie order
      const auto w = pes::platform::load_ml_world(slurp(dir + "edit45_20.bin"));
      auto assoc = [&](uint32_t h) { return pes::ml::association_key(w, h); };
      auto rank = [&](uint32_t h) {
        const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
        return it == w.club_ranking.end() ? 0xFFFFFFFFu : uint32_t(it - w.club_ranking.begin()) + 1;
      };
      std::vector<uint32_t> a, b;  // not from the playoff first, then the playoff winners (the pot order), each by club rank
      for (size_t k = 0; k < 32; ++k) (k < 28 ? a : b).push_back(dr->list[k]);
      pes::competition::sort_by_club_rank(a, rank);
      pes::competition::sort_by_club_rank(b, rank);
      a.insert(a.end(), b.begin(), b.end());
      pes::competition::Xorshift128 rng;
      for (int i = 0; i < 4; ++i) rng.s[size_t(i)] = dr->state[i];
      long found = -1;
      for (long k = 0; k < 60000 && found < 0; ++k) {
        auto r = rng;
        if (pes::competition::place_by_association(a, 8, assoc, r) == se->list) found = k;
        rng.next();
      }
      std::printf("11 Feb: reg 9 pot placement reproduced after %ld draws of the step\n", found);
    }
  }
  if (fails) { std::printf("%d failure(s)\n", fails); return 1; }
  std::printf("ok\n");
  return 0;
}
