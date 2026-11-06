#include "pc/exe_tables.h"

#include <iterator>

#include "pc/pe_read.h"

namespace pes::platform {

std::vector<int32_t> read_slot_table(const std::string& exe, unsigned n) {
  static const uint64_t addr[] = {0x142988338, 0x142988348, 0x142988360, 0x142988380, 0x1429883a8, 0x1429883d8, 0x142988410,
                                  0x142988450, 0x1429884a0, 0x1429884f0, 0x142988550, 0x1429885d0, 0x142988670, 0x142988710,
                                  0x1429887c0, 0x142988870, 0x142988920, 0x1429889d0, 0x142988a90, 0x142988b50, 0x142988c10};
  static const unsigned tn[] = {4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 32, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48};
  size_t ti = 0;
  while (ti < std::size(tn) && tn[ti] != n) ++ti;
  if (ti == std::size(tn)) return {};
  const std::string raw = pe_read(exe, addr[ti], n * 4);
  if (raw.size() != n * 4) return {};
  std::vector<int32_t> t;
  for (unsigned i = 0; i < n; ++i) t.push_back(int32_t(pe_u32(raw, i * 4)));
  return t;
}

std::vector<pes::competition::RivalPair> read_rival_pairs(const std::string& exe) {
  const std::string raw = pe_read(exe, 0x142991AE0, 0x50 * 8);
  if (raw.size() != 0x50 * 8) return {};
  std::vector<pes::competition::RivalPair> p;
  for (size_t i = 0; i < 0x50; ++i) p.push_back({int32_t(pe_u32(raw, i * 8)), int32_t(pe_u32(raw, i * 8 + 4))});
  return p;
}

pes::team::RatingTables read_rating_tables(const std::string& exe) {
  auto ints = [&](uint64_t va, size_t n) {
    std::vector<int32_t> v;
    const std::string raw = pe_read(exe, va, n * 4);
    if (raw.size() == n * 4) for (size_t i = 0; i < n; ++i) v.push_back(int32_t(pe_u32(raw, i * 4)));
    return v;
  };
  pes::team::RatingTables t;
  t.pairs = ints(0x14297BD10, 0x27 * 2);
  t.positions = ints(0x142B47AD0, 13);
  t.slots = ints(0x142B47B10, 23);
  t.weights = ints(0x142B47B70, 23 * 13);
  t.bonus_natural = ints(0x142B48020, 13);
  t.bonus_canplay = ints(0x142B48090, 13);
  t.bonus_nopos = ints(0x142B48058, 13);
  t.slots22 = ints(0x142B480D0, 22);
  t.table = ints(0x142B48130, 100);
  return t;
}

}  // namespace pes::platform
