#include "audit_saves.h"

#include <cinttypes>
#include <cstdio>
#include <fstream>
#include <vector>

#include "ml/save_slots.h"
#include "ml/season_run.h"

using namespace pes::ml;

namespace {

// The world save's own checksum over every saved field, the process state and both generators.
uint64_t fingerprint(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt) {
  const std::vector<uint8_t> b = save_session(w, rng, &alt);
  uint64_t h = 0;
  for (size_t i = 1; i <= 8; ++i) h = h << 8 | b[b.size() - i];
  return h;
}

}  // namespace

SaveTrail::SaveTrail(const std::string& folder) : files_(folder), ends_(folder + "/ends.txt") { std::ofstream(ends_, std::ios::trunc); }

void SaveTrail::before_step(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt) {
  save_slot(files_, ++stop_, w, "audit", 0, &rng, &alt);
}

void SaveTrail::after_step(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt) {
  std::ofstream(ends_, std::ios::app) << std::hex << fingerprint(w, rng, alt) << '\n';
}

int check_save_trail(const std::string& folder, const MlTables& tab, uint32_t until, MlOptions opt) {
  pes::platform::FileStorage files(folder);
  std::vector<uint64_t> ends;
  {
    std::ifstream in(folder + "/ends.txt");
    for (uint64_t h; in >> std::hex >> h;) ends.push_back(h);
  }
  int differ = 0;
  for (size_t stop = ends.size(); stop > 0; --stop) {
    WorldSave s = load_slot(files, int(stop));
    const uint32_t from = s.world.date;
    opt.alt_random = &*s.alt;
    const RunReport r = run_until(s.world, tab, *s.rng, until, opt, {}, 1);
    if (r.steps != 1 || fingerprint(s.world, *s.rng, *s.alt) != ends[stop - 1]) {
      ++differ;
      std::printf("stop %zu (%02u.%02u.%u): carried on differently\n", stop, from >> 24, from >> 16 & 0xFF, from & 0xFFFF);
    } else {
      remove_slot(files, int(stop));
    }
  }
  std::printf("saved in one process, carried on in another: %zu stops, %d different\n", ends.size(), differ);
  return ends.empty() ? -1 : differ;
}
