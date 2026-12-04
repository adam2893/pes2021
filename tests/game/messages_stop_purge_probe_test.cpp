// S1d N3 (stop purge), acceptance AC2 on captured one-day dump pairs: on each of the 70 consecutive-day pairs of probes 38-75 whose
// EditData +0x1789474 changed (MLScene_MatchDayPrep_StoreStatusDate ran, so the stop purge FUN_1412F8780 ran first), the before dump's
// store after ml::messages_keep_only(kStopPurgeKeep) must
//  (a) keep every record the game kept byte-identical, and
//  (b) clear only records the game also changed (freed, or a slot reused by a later post the same step: posters are not ported).
// Reports the slots where our purged store equals the after dump exactly. Skips (77) without PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/messages.h"
#include "pc/editdata.h"

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static bool same(const pes::ml::World::Message& x, const pes::ml::World::Message& y) {
  return x.id == y.id && x.a == y.a && x.b == y.b && x.c == y.c && x.team == y.team && x.w20 == y.w20 && x.pad22 == y.pad22 &&
         x.w24 == y.w24 && x.w28 == y.w28 && x.w2a == y.w2a && x.w2c == y.w2c && x.w30 == y.w30 && x.pad32 == y.pad32 && x.date == y.date;
}

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("PES_PRIVATE needed, skipped\n"); return 77; }
  struct Pair { const char* dir; const char* a; const char* b; };
  static const Pair pairs[] = {
#include "messages_stop_pairs.inc"
  };
  int fails = 0, pairs_done = 0;
  size_t slots = 0, exact = 0, kept = 0, cleared = 0;
  for (const Pair& p : pairs) {
    const std::string dir = std::string(priv) + "/" + p.dir + "/";
    const auto ea = slurp(dir + p.a), eb = slurp(dir + p.b);
    if (ea.empty() || eb.empty()) { std::printf("missing %s or %s\n", p.a, p.b); ++fails; continue; }
    pes::ml::World before = pes::platform::load_ml_world(ea);
    const pes::ml::World after = pes::platform::load_ml_world(eb);
    if (before.messages.size() != 200 || after.messages.size() != 200) { std::printf("%s: no store\n", p.a); ++fails; continue; }
    if (before.duty_from == after.duty_from) { std::printf("%s: +0x1789474 unchanged\n", p.a); ++fails; continue; }
    const auto orig = before.messages;
    pes::ml::messages_keep_only(before, pes::ml::kStopPurgeKeep);
    for (size_t i = 0; i < 200; ++i) {
      ++slots;
      const bool game_kept = same(after.messages[i], orig[i]);
      const bool ours_cleared = orig[i].id != 0xFF && !same(before.messages[i], orig[i]);
      if (game_kept && !same(before.messages[i], orig[i])) { std::printf("%s slot %zu: game kept id 0x%x, ours cleared\n", p.a, i, orig[i].id); ++fails; }
      if (ours_cleared && game_kept) continue;  // counted above
      if (ours_cleared) ++cleared;
      if (game_kept && orig[i].id != 0xFF) ++kept;
      exact += same(before.messages[i], after.messages[i]);
    }
    ++pairs_done;
  }
  std::printf("messages_stop_purge_probe: %d pairs, %zu slots, %zu kept records, %zu cleared by the purge, %zu slots equal to the after dump, %d failures\n",
              pairs_done, slots, kept, cleared, exact, fails);
  return fails ? 1 : 0;
}
