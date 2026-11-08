#include "pc/exe_tables.h"

#include <cstring>
#include <iterator>
#include <tuple>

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

std::vector<pes::team::YoungRollRow> read_young_roll_table(const std::string& exe) {
  const std::string raw = pe_read(exe, 0x1428C3A80, 22 * 8);
  std::vector<pes::team::YoungRollRow> t;
  if (raw.size() != 22 * 8) return t;
  for (size_t i = 0; i < 22; ++i) {
    pes::team::YoungRollRow r;
    r.age = uint8_t(raw[i * 8]);
    r.in_xi = raw[i * 8 + 1] != 0;
    const uint32_t bits = pe_u32(raw, i * 8 + 4);
    std::memcpy(&r.percent, &bits, 4);
    t.push_back(r);
  }
  return t;
}

pes::team::DevTables read_dev_tables(const std::string& exe) {
  auto ints = [&](uint64_t va, size_t n) {
    std::vector<int32_t> v;
    const std::string raw = pe_read(exe, va, n * 4);
    if (raw.size() == n * 4) for (size_t i = 0; i < n; ++i) v.push_back(int32_t(pe_u32(raw, i * 4)));
    return v;
  };
  auto flt = [](const std::string& raw, size_t o) { const uint32_t b = pe_u32(raw, o); float f; std::memcpy(&f, &b, 4); return f; };
  pes::team::DevTables t;
  const auto e = ints(0x1429852A0, 29 * 7);
  for (size_t i = 0; i + 7 <= e.size(); i += 7) t.entries.push_back({e[i], e[i + 1], e[i + 2], e[i + 3], e[i + 4], e[i + 5], e[i + 6]});
  const std::string rows = pe_read(exe, 0x1429855D0, 8 * 24);
  if (rows.size() == 8 * 24)
    for (size_t r = 0; r < 8; ++r) {
      pes::team::DevTables::Row row;
      row.cat = int32_t(pe_u32(rows, r * 24));
      for (size_t k = 0; k < 5; ++k) row.factor[k] = flt(rows, r * 24 + 4 + 4 * k);
      t.rows.push_back(row);
    }
  const auto s = ints(0x142985690, 41 * 5);
  for (size_t i = 0; i + 5 <= s.size(); i += 5) t.skills.push_back({s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4]});
  t.ability_ids = ints(0x142978FD0, 29);
  t.skill_ids = ints(0x142979100, 41);
  t.pairs = ints(0x14297B0C0, 8);
  const std::string ph = pe_read(exe, 0x1429848E0, 23 * 0x30);
  if (ph.size() == 23 * 0x30) for (size_t i = 0; i < 23; ++i) t.phase_category.push_back(uint8_t(ph[i * 0x30]));
  return t;
}

pes::team::BoostPhaseTable read_boost_phase_table(const std::string& exe) {
  pes::team::BoostPhaseTable t;
  const std::string raw = pe_read(exe, 0x142984F60, 23 * 0x24);
  if (raw.size() != 23 * 0x24) return t;
  for (size_t i = 0; i < 23; ++i) {
    t.cls.push_back(uint8_t(raw[i * 0x24 + 1]));
    std::array<int, 5> tr{};
    for (size_t k = 0; k < 5; ++k) tr[k] = int(pe_u32(raw, i * 0x24 + 0x10 + 4 * k));
    t.traits.push_back(tr);
  }
  return t;
}

pes::ml::MlTables read_ml_tables(const std::string& exe) {
  pes::ml::MlTables t;
  t.rating = read_rating_tables(exe);
  t.dev = read_dev_tables(exe);
  t.roll = read_young_roll_table(exe);
  t.boost = read_boost_phase_table(exe);
  t.rivals = read_rival_pairs(exe);
  // Competition_Calendar_GetRoundDates case 0x38 copies 12 entries {day of year, round, flags} from 0x14298E6B0;
  // NationalTeam_DutyStamina takes the latest of these days as the duty date.
  const std::string cal = pe_read(exe, 0x14298E6B0, 12 * 12);
  if (cal.size() == 12 * 12)
    for (size_t i = 0; i < 12; ++i) t.duty_days.push_back(int(int32_t(pe_u32(cal, i * 12))));
  // Finance_MonthlyIncomeOfPlayer's phase inputs: byte 0 of the 0x142984F60 rows (0x24 each) and byte 0x27 of the
  // PlayerDev_Phases rows at 0x1429848E0 (0x30 each).
  {
    const std::string a = pe_read(exe, 0x142984F60, 23 * 0x24), b = pe_read(exe, 0x1429848E0, 23 * 0x30);
    if (a.size() == 23 * 0x24 && b.size() == 23 * 0x30)
      for (size_t i = 0; i < 23; ++i) {
        t.finance.income_class.push_back(uint8_t(a[i * 0x24]));
        t.finance.phase_flag.push_back(uint8_t(b[i * 0x30 + 0x27]));
      }
  }
  // Competition_Calendar_GetRoundDates case 29 (regs 83 and 84): 4 entries at 0x14298FDA8.
  const std::string po = pe_read(exe, 0x14298FDA8, 4 * 12);
  if (po.size() == 4 * 12)
    for (size_t i = 0; i < 4; ++i)
      t.playoff_dates.push_back({int32_t(pe_u32(po, i * 12)), int32_t(pe_u32(po, i * 12 + 4)), int32_t(pe_u32(po, i * 12 + 8))});
  // Qualification slots: 0x70 entries {u16 reg, pad, u32 pos, u32 key} at 0x1434EECC0; the key maps to a target regulation
  // through 9 entries {u16 reg, pad, u32 key} at 0x143509750 (FUN_1415561c0; 0xFFFF when absent).
  {
    const std::string sl = pe_read(exe, 0x1434EECC0, 0x70 * 12), kt = pe_read(exe, 0x143509750, 9 * 8);
    if (sl.size() == 0x70 * 12 && kt.size() == 9 * 8)
      for (size_t i = 0; i < 0x70; ++i) {
        pes::ml::MlTables::QualSlot q{int(pe_u32(sl, i * 12) & 0xFFFF), int(pe_u32(sl, i * 12 + 4)), -1};
        for (size_t k = 0; k < 9; ++k)
          if (pe_u32(kt, k * 8 + 4) == pe_u32(sl, i * 12 + 8)) { q.target = int(pe_u32(kt, k * 8) & 0xFFFF); break; }
        t.qual_slots.push_back(q);
      }
  }
  // Date cases 52 (reg 151) and 55 (reg 159): 2 entries each at 0x14298F308 and 0x14298F168.
  for (auto [id, va] : {std::pair<int, uint64_t>{151, 0x14298F308}, {159, 0x14298F168}}) {
    const std::string r = pe_read(exe, va, 2 * 12);
    if (r.size() == 2 * 12)
      for (size_t i = 0; i < 2; ++i)
        t.euro_playoff_dates[id].push_back({int32_t(pe_u32(r, i * 12)), int32_t(pe_u32(r, i * 12 + 4)), int32_t(pe_u32(r, i * 12 + 8))});
  }
  // Competition_Calendar_GetRoundDates case 1, ids 3 and 5: 6 entries at 0x14298DFD0 (CL / EL group rounds).
  const std::string gr = pe_read(exe, 0x14298DFD0, 6 * 12);
  if (gr.size() == 6 * 12)
    for (size_t i = 0; i < 6; ++i)
      t.group_dates.push_back({int32_t(pe_u32(gr, i * 12)), int32_t(pe_u32(gr, i * 12 + 4)), int32_t(pe_u32(gr, i * 12 + 8))});
  // The same case's lists for id 4 (7 entries at 0x14298DF00) and id 6 (9 entries at 0x14298DF60): CL / EL knockouts.
  for (auto [va, n, dst] : {std::tuple<uint64_t, size_t, std::vector<pes::competition::RoundDate>*>{0x14298DF00, 7, &t.cl_ko_dates},
                            {0x14298DF60, 9, &t.el_ko_dates}}) {
    const std::string kr = pe_read(exe, va, n * 12);
    if (kr.size() == n * 12)
      for (size_t i = 0; i < n; ++i)
        dst->push_back({int32_t(pe_u32(kr, i * 12)), int32_t(pe_u32(kr, i * 12 + 4)), int32_t(pe_u32(kr, i * 12 + 8))});
  }
  return t;
}

}  // namespace pes::platform
