#include <bit>
#include <algorithm>
#include <array>
#include "pc/exe_tables.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <tuple>

#include "ml/venue_table.h"
#include "pc/pe_read.h"
#include "vfs/vfs.h"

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

std::vector<std::string> read_clip_names(const std::string& exe) {
  constexpr size_t kClips = 4389, kLongest = 128;
  const std::string table = pe_read(exe, 0x14351E590, 8 * kClips);
  if (table.size() != 8 * kClips) return {};
  std::vector<uint64_t> at;
  for (size_t i = 0; i < kClips; ++i) at.push_back(pe_u32(table, 8 * i) | static_cast<uint64_t>(pe_u32(table, 8 * i + 4)) << 32);
  const auto [first, last] = std::minmax_element(at.begin(), at.end());
  if (*last - *first > 1u << 20) return {};
  const std::string text = pe_read(exe, *first, *last - *first + kLongest);  // the names lie together
  std::vector<std::string> names;
  for (const uint64_t a : at) {
    const size_t from = a - *first, to = text.find('\0', from);
    if (from >= text.size() || to == std::string::npos || to == from) return {};
    names.push_back(text.substr(from, to - from));
  }
  return names;
}

std::vector<pes::competition::RivalPair> read_rival_pairs(const std::string& exe) {
  const std::string raw = pe_read(exe, 0x142991AE0, 0x50 * 8);
  if (raw.size() != 0x50 * 8) return {};
  std::vector<pes::competition::RivalPair> p;
  for (size_t i = 0; i < 0x50; ++i) p.push_back({int32_t(pe_u32(raw, i * 8)), int32_t(pe_u32(raw, i * 8 + 4))});
  return p;
}

std::map<uint32_t, std::array<uint8_t, 4>> read_tactic_options(const std::string& exe) {
  constexpr size_t kRows = 459;
  static constexpr struct { uint64_t va; size_t stores; } kRuns[] = {{0x1414F89DC, 890}, {0x1414FABCF, 2}, {0x1414FABE8, 26}};  // between them: other code
  std::vector<uint32_t> values;
  for (const auto& run : kRuns) {
    const std::string code = pe_read(exe, run.va, run.stores * 10);  // the longest form
    size_t at = 0;
    for (size_t i = 0; i < run.stores && at + 10 <= code.size(); ++i) {
      if (uint8_t(code[at]) != 0xC7) return {};
      size_t length = 0;  // mov dword [rsp + disp8], [rbp + disp8] or [rbp + disp32], imm32
      switch (uint8_t(code[at + 1])) {
        case 0x44: length = 8; break;
        case 0x45: length = 7; break;
        case 0x85: length = 10; break;
        default: return {};
      }
      values.push_back(pe_u32(code, at + length - 4));
      at += length;
    }
  }
  if (values.size() != 2 * kRows) return {};
  std::map<uint32_t, std::array<uint8_t, 4>> out;
  for (size_t i = 0; i < values.size(); i += 2)
    out[values[i]] = {uint8_t(values[i + 1]), uint8_t(values[i + 1] >> 8), uint8_t(values[i + 1] >> 16), uint8_t(values[i + 1] >> 24)};
  return out;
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
  const auto stats = ints(0x14297FB80, 59 * 4);
  for (size_t i = 0; i + 4 <= stats.size(); i += 4) t.stat_terms.push_back({stats[i], stats[i + 1], (stats[i + 2] & 0xFF) == 1, std::bit_cast<float>(stats[i + 3])});
  return t;
}

CreationTables read_creation_tables(const std::string& exe) {
  CreationTables t;
  const std::string keys = pe_read(exe, 0x1428BFAB0, 11 * 4), lists = pe_read(exe, 0x1428BFB20, 4 * 4), keys13 = pe_read(exe, 0x1428BFAE0, 16 * 4);
  if (keys.size() != 11 * 4 || lists.size() != 4 * 4 || keys13.size() != 16 * 4) return t;
  for (size_t i = 0; i < 16; ++i) t.team_keys.push_back(int(int32_t(pe_u32(keys13, i * 4))));
  for (size_t i = 0; i < 11; ++i) t.extra_keys.push_back(int(int32_t(pe_u32(keys, i * 4))));
  for (size_t i = 0; i < 4; ++i) t.newface_lists.push_back(int(int32_t(pe_u32(lists, i * 4))));
  const std::string ranks = pe_read(exe, 0x1428BFB30, 7 * 8);
  for (size_t i = 0; i < 7; ++i) t.variant_rank.push_back({pe_u32(ranks, i * 8), pe_u32(ranks, i * 8 + 4)});
  return t;
}

pes::ml::EntryRules read_entry_rules(const std::string& exe) {
  pes::ml::EntryRules r;
  const std::string cat = pe_read(exe, 0x14297D090, 10 * 4);
  if (cat.size() != 40) return r;
  for (size_t i = 0; i < 10; ++i) r.category_key[i] = int(int32_t(pe_u32(cat, i * 4)));
  const struct { uint64_t va; size_t n; int dst; } agg[] = {{0x14297D0B8, 2, 76}, {0x14297D0C0, 2, 77}, {0x14297D0C8, 5, 78}, {0x14297D0E0, 0x57, 79},
                                                             {0x14297D240, 3, 80}};
  for (const auto& a : agg) {
    const std::string raw = pe_read(exe, a.va, a.n * 4);
    if (raw.size() != a.n * 4) return {};
    std::vector<int> src;
    for (size_t i = 0; i < a.n; ++i) src.push_back(int(int32_t(pe_u32(raw, i * 4))));
    r.aggregates.emplace_back(a.dst, src);
  }
  return r;
}

pes::ml::RegulationRules read_regulation_rules(const std::string& exe, const pes::vfs::Vfs& vfs) {
  pes::ml::RegulationRules r;
  const auto bc = vfs.read("common/etc/pesdb/BallCondition.bin"), ba = vfs.read("common/etc/pesdb/Ball.bin");
  r.owner_word = pes::ml::regulation_ball(pesdb::unwrap(bc.data(), bc.size()), pesdb::unwrap(ba.data(), ba.size()));
  const std::string pot = pe_read(exe, 0x14297D290, 16), reg = pe_read(exe, 0x14297D270, 32), mid = pe_read(exe, 0x14297D268, 8),
                    ct = pe_read(exe, 0x142979AC0, 11 * 8), nl = pe_read(exe, 0x142979EB8, 8 * 4);
  if (pot.size() != 16 || reg.size() != 32 || mid.size() != 8 || ct.size() != 88 || nl.size() != 32) return {};
  for (size_t i = 0; i < 8; ++i) r.no_link_types[i] = pe_u32(nl, i * 4);
  for (size_t i = 0; i < 4; ++i) r.pot_key[i] = pe_u32(pot, i * 4);
  for (size_t i = 0; i < 8; ++i) r.region[i] = pe_u32(reg, i * 4);
  for (size_t i = 0; i < 2; ++i) r.w300_mid[i] = pe_u32(mid, i * 4);
  for (size_t i = 0; i < 11; ++i) r.child_type.emplace_back(pe_u32(ct, i * 8), pe_u32(ct, i * 8 + 4));
  return r;
}

std::vector<int> read_lineup_rebuild_kinds(const std::string& exe) {
  const std::string mask = pe_read(exe, 0x14133392C, 10), test = pe_read(exe, 0x14133396E, 6);
  std::vector<int> kinds;
  // 49 BC imm64 (mov r12, imm64); 83 C0 imm8 (add eax, imm8); 83 F8 imm8 (cmp eax, imm8)
  if (mask.size() != 10 || test.size() != 6 || uint8_t(mask[0]) != 0x49 || uint8_t(mask[1]) != 0xBC || uint8_t(test[0]) != 0x83 ||
      uint8_t(test[1]) != 0xC0 || uint8_t(test[3]) != 0x83 || uint8_t(test[4]) != 0xF8)
    return kinds;
  const uint64_t bits = uint64_t(pe_u32(mask, 2)) | uint64_t(pe_u32(mask, 6)) << 32;
  const int base = -int(int8_t(test[2])), limit = int(uint8_t(test[5])) + 1;  // `ja` after the cmp (0x141333974): kind - base <= imm8
  for (int k = 0; k < limit && k < 64; ++k)
    if (bits >> k & 1) kinds.push_back(base + k);
  return kinds;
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

bool read_scout_filter_rows(const std::string& exe, pes::scout::ScoutTables& t) {
  const std::string raw = pe_read(exe, 0x1427EA780, 25 * 16);
  if (raw.size() != 25 * 16) return false;
  for (size_t i = 0; i < 25; ++i)
    for (size_t j = 0; j < 4; ++j) t.filter_rows[i][j] = pe_u32(raw, i * 16 + j * 4);
  t.filter_loaded = true;
  return true;
}

pes::ml::PlayerEventTables read_player_event_tables(const std::string& exe) {
  pes::ml::PlayerEventTables t;
  const std::string rows = pe_read(exe, 0x1427F5D00, 22 * 0x24), cur = pe_read(exe, 0x142981FA0, 13 * 0x6C);
  if (rows.size() != 22 * 0x24 || cur.size() != 13 * 0x6C) return t;
  for (size_t i = 0; i < 22; ++i) {
    const std::string r = rows.substr(i * 0x24, 0x24);
    const uint32_t bits = pe_u32(r, 4);
    std::memcpy(&t.rows[i].p, &bits, 4);
    const uint32_t mbits = pe_u32(r, 8);
    std::memcpy(&t.rows[i].p_mature, &mbits, 4);
    t.rows[i].lo = uint8_t(r[0x1C]);
    t.rows[i].hi = uint8_t(r[0x1D]);
    t.rows[i].allow_state3 = r[0x1F] != 0;
    t.rows[i].clubs = uint8_t(r[0xC]);
    const uint32_t fbits = pe_u32(r, 0x10), gbits = pe_u32(r, 0x14);
    std::memcpy(&t.rows[i].value_factor, &fbits, 4);
    std::memcpy(&t.rows[i].gate, &gbits, 4);
    t.rows[i].mask_width = int(int32_t(pe_u32(r, 0x18)));
    t.rows[i].fee_arg = r[0x1E] != 0;
    t.rows[i].offer_flag = uint8_t(r[0x20]);
  }
  for (size_t r = 0; r < 13; ++r) {
    std::array<int, 26> c{};
    for (size_t j = 0; j < 26; ++j) c[j] = int(int32_t(pe_u32(cur, r * 0x6C + 4 + 4 * j)));
    t.curves.push_back(c);
    t.curve_pos.push_back(uint8_t(cur[r * 0x6C]));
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
  if (ph.size() == 23 * 0x30)
    for (size_t i = 0; i < 23; ++i) {
      t.phase_category.push_back(uint8_t(ph[i * 0x30]));
      std::array<uint8_t, 0x30> row{};
      std::copy_n(ph.begin() + std::ptrdiff_t(i * 0x30), 0x30, row.begin());
      t.phase_rows.push_back(row);
    }
  return t;
}

pes::team::TrainingTables read_training_tables(const std::string& exe) {
  pes::team::TrainingTables t;
  const std::string a = pe_read(exe, 0x142982B50, 364 * 12), c = pe_read(exe, 0x1429859D0, 21 * 20), k = pe_read(exe, 0x142979080, 22 * 4),
                    f = pe_read(exe, 0x142598578, 4), s = pe_read(exe, 0x142979060, 22);
  if (a.size() != 364 * 12 || c.size() != 21 * 20 || k.size() != 22 * 4 || f.size() != 4 || s.size() != 22) return t;
  t.style_of_key.assign(s.begin(), s.end());
  for (size_t i = 0; i < 364; ++i)
    t.amounts.push_back({int32_t(pe_u32(a, i * 12)), int32_t(pe_u32(a, i * 12 + 4)), int32_t(pe_u32(a, i * 12 + 8))});
  for (size_t i = 0; i < 21; ++i) {
    std::array<int32_t, 5> r{};
    for (size_t j = 0; j < 5; ++j) r[j] = int32_t(pe_u32(c, i * 20 + 4 * j));
    t.caps.push_back(r);
  }
  for (size_t i = 0; i < 22; ++i) t.style_keys.push_back(int32_t(pe_u32(k, i * 4)));
  const uint32_t b = pe_u32(f, 0);
  std::memcpy(&t.apply_scale, &b, 4);
  const std::string skills = pe_read(exe, 0x1428C2EB0, 48 * 8);
  for (size_t i = 0; i < skills.size() / 8; ++i)
    if (const uint32_t id = pe_u32(skills, i * 8); id >= 60 && id < 108) t.skill_sessions[id - 60] = int32_t(pe_u32(skills, i * 8 + 4));
  const std::string needs = pe_read(exe, 0x1429843F0, 88 * 12), before = pe_read(exe, 0x142984810, 6 * 8);
  for (size_t i = 0; i < needs.size() / 12; ++i) t.skill_needs.push_back({int32_t(pe_u32(needs, i * 12)), int32_t(pe_u32(needs, i * 12 + 4)), int32_t(pe_u32(needs, i * 12 + 8))});
  for (size_t i = 0; i < before.size() / 8; ++i) t.skill_before.push_back({int32_t(pe_u32(before, i * 8)), int32_t(pe_u32(before, i * 8 + 4))});
  const std::string kinds = pe_read(exe, 0x142983D90, 156 * 8);  // the rows of the 21 styles; the others are answered without the table
  for (size_t i = 0; i < kinds.size() / 8; ++i)
    if (const uint32_t kind = pe_u32(kinds, i * 8); kind >= 1 && kind <= 21) t.kind_positions.push_back({int32_t(kind), int32_t(pe_u32(kinds, i * 8 + 4))});
  return t;
}

pes::team::SeasonDevTables read_season_dev_tables(const std::string& exe) {
  pes::team::SeasonDevTables t;
  const std::string ids = pe_read(exe, 0x1429829F0, 25 * 4), rows = pe_read(exe, 0x142981510, 25 * 0x6C);
  if (ids.size() != 25 * 4 || rows.size() != 25 * 0x6C) return t;
  for (size_t k = 0; k < 25; ++k) {
    t.ids[k] = int32_t(pe_u32(ids, k * 4));
    size_t r = 0;  // the game finds the row by ability id; the rows are not in draw order
    while (r < 25 && int32_t(pe_u32(rows, r * 0x6C)) != t.ids[k]) ++r;
    if (r == 25) return {};
    for (size_t c = 0; c < 26; ++c) t.coef[k][c] = int32_t(pe_u32(rows, r * 0x6C + 4 + 4 * c));
  }
  return t;
}

pes::team::RegenTables read_regen_tables(const std::string& exe) {
  pes::team::RegenTables t;
  const std::string adj = pe_read(exe, 0x142982828, 11 * 4), rows = pe_read(exe, 0x142982860, 8 * 48), cur = pe_read(exe, 0x142981FA0, 13 * 0x6C);
  if (adj.size() != 44 || rows.size() != 8 * 48 || cur.size() != 13 * 0x6C) return t;
  for (size_t j = 0; j < 11; ++j) t.adjust[j] = int32_t(pe_u32(adj, j * 4));
  for (size_t r = 0; r < 8; ++r) for (size_t j = 0; j < 12; ++j) t.rows[r][j] = int32_t(pe_u32(rows, r * 48 + j * 4));
  for (size_t r = 0; r < 13; ++r) {
    std::array<int32_t, 26> c{};
    for (size_t j = 0; j < 26; ++j) c[j] = int32_t(pe_u32(cur, r * 0x6C + 4 + 4 * j));
    t.curves.push_back(c);
    t.curve_pos.push_back(uint8_t(cur[r * 0x6C]));
  }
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

pes::competition::KickoffTable read_kickoff_table(const std::string& exe) {
  using pes::competition::KickoffRow;
  constexpr uint64_t kBase = 0x1434FDF00, kEnd = 0x1401F987D, kCode = 0x1401E7130;
  constexpr size_t kRow = 0x108, kRows = 165;
  pes::competition::KickoffTable out;
  // The table is built by a straight-line static initialiser (the game fills it at start-up): replay its stores. The only
  // forms in the range are mov [rip+X], imm / eax / ax / rax, lea rax,[rip+X], mov eax,[rip+X], mov eax, imm and ret.
  std::string tab = pe_read(exe, kBase, kRow * kRows);
  if (tab.size() != kRow * kRows) tab.assign(kRow * kRows, '\0');
  const std::string code = pe_read(exe, kCode, kEnd + 1 - kCode);
  if (code.empty()) return out;
  uint64_t rax = 0;
  auto at = [&](size_t i) { return uint8_t(code[i]); };
  auto rel = [&](size_t i, size_t len, size_t disp_at) { return kCode + i + len + uint64_t(int64_t(int32_t(pe_u32(code, i + disp_at)))); };
  auto store = [&](uint64_t va, uint64_t v, size_t n) {
    if (va >= kBase && va + n <= kBase + tab.size()) for (size_t k = 0; k < n; ++k) tab[va - kBase + k] = char(v >> (8 * k));
  };
  for (size_t i = 0; i < code.size();) {
    if (at(i) == 0xC3) break;
    if (at(i) == 0xC7 && at(i + 1) == 0x05) { store(rel(i, 10, 2), pe_u32(code, i + 6), 4); i += 10; }
    else if (at(i) == 0x48 && at(i + 1) == 0xC7 && at(i + 2) == 0x05) { store(rel(i, 11, 3), uint64_t(int64_t(int32_t(pe_u32(code, i + 7)))), 8); i += 11; }
    else if (at(i) == 0xC6 && at(i + 1) == 0x05) { store(rel(i, 7, 2), at(i + 6), 1); i += 7; }
    else if (at(i) == 0x48 && at(i + 1) == 0x8D && at(i + 2) == 0x05) { rax = rel(i, 7, 3); i += 7; }
    else if (at(i) == 0x48 && at(i + 1) == 0x89 && at(i + 2) == 0x05) { store(rel(i, 7, 3), rax, 8); i += 7; }
    else if (at(i) == 0x8B && at(i + 1) == 0x05) { const std::string v = pe_read(exe, rel(i, 6, 2), 4); rax = v.size() == 4 ? pe_u32(v, 0) : 0; i += 6; }
    else if (at(i) == 0x89 && at(i + 1) == 0x05) { store(rel(i, 6, 2), rax, 4); i += 6; }
    else if (at(i) == 0x66 && at(i + 1) == 0x89 && at(i + 2) == 0x05) { store(rel(i, 7, 3), rax, 2); i += 7; }
    else if (at(i) == 0xB8) { rax = pe_u32(code, i + 1); i += 5; }
    else return {};  // an instruction form this replayer does not know: the build differs
  }
  auto u64 = [&](size_t o) { return uint64_t(pe_u32(tab, o)) | uint64_t(pe_u32(tab, o + 4)) << 32; };
  auto ints = [&](uint64_t va, uint32_t n) {
    std::vector<int> v;
    const std::string raw = n && n < 400 ? pe_read(exe, va, n * 4) : std::string();
    for (size_t k = 0; k + 4 <= raw.size(); k += 4) v.push_back(int(int32_t(pe_u32(raw, k))));
    return v;
  };
  for (size_t r = 0; r < kRows; ++r) {
    const size_t o = r * kRow;
    KickoffRow row;
    row.id = int(uint8_t(tab[o]) | uint8_t(tab[o + 1]) << 8);
    row.share = pe_u32(tab, o + 0x100);
    row.key = int(pe_u32(tab, o + 4));
    row.music = int(pe_u32(tab, o + 0x68));
    row.in_cup = tab[o + 0x28] != 0;
    row.awards = tab[o + 0x29] != 0;
    row.promoted = int(pe_u32(tab, o + 0x30));
    row.relegated = int(pe_u32(tab, o + 0x34));
    row.title = pe_u32(tab, o + 0x40);
    row.format = pe_u32(tab, o + 0x44);
    row.eligibility = pe_u32(tab, o + 0x48);
    for (int off : {0x70, 0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}) row.lists[off] = ints(u64(o + off), pe_u32(tab, o + off + 8));
    row.prizes = ints(u64(o + 0x18), pe_u32(tab, o + 0x20));
    if (const uint32_t n = pe_u32(tab, o + 0x10); n && n < 400) {
      const std::string raw = pe_read(exe, u64(o + 8), n * 2);
      for (size_t k = 0; k + 2 <= raw.size(); k += 2) row.links.push_back(int(uint8_t(raw[k]) | uint8_t(raw[k + 1]) << 8));
    }
    out.rows.push_back(std::move(row));
  }
  // Alias table (Competition_KickoffConfig_Get): 28 entries of 0x18 bytes at 0x14297D800: u32 id, u64 pointer at +8, u32 count at +0x10.
  const std::string al = pe_read(exe, 0x14297D800, 28 * 0x18);
  if (al.size() == 28 * 0x18)
    for (size_t k = 0; k < 28; ++k) {
      pes::competition::KickoffTable::Alias a;
      a.id = int(pe_u32(al, k * 0x18));
      a.members = ints(uint64_t(pe_u32(al, k * 0x18 + 8)) | uint64_t(pe_u32(al, k * 0x18 + 12)) << 32, pe_u32(al, k * 0x18 + 0x10));
      out.aliases.push_back(std::move(a));
    }
  return out;
}

std::map<int, int> read_card_rules(const pes::vfs::Vfs& vfs) {
  const auto b = vfs.read("common/etc/pesdb/CompetitionRegulation.bin");
  std::map<int, int> out;
  for (const auto& r : pes::pesdb::parse_regulations(b.data(), b.size())) out[r.id] = r.raw[0x12] >> 5 & 7;   // dword +0x10, bits 21 to 23
  return out;
}

std::vector<pes::pesdb::Derby> read_derbies(const pes::vfs::Vfs& vfs) {
  const auto b = vfs.read("common/etc/pesdb/Derby.bin");
  return pes::pesdb::parse_derbies(b.data(), b.size());
}

std::map<int, uint32_t> read_grounds(const pes::vfs::Vfs& vfs) {
  const auto b = vfs.read("common/etc/pesdb/Stadium.bin");
  return pes::ml::ground_capacities(pes::pesdb::unwrap(b.data(), b.size()));
}

std::vector<pes::pesdb::Derby> read_derbies(const std::string& data_dir) {
  pes::vfs::Vfs vfs;
  vfs.mount_game(data_dir);
  return read_derbies(vfs);
}

std::map<int, uint32_t> read_grounds(const std::string& data_dir) {
  pes::vfs::Vfs vfs;
  vfs.mount_game(data_dir);
  return read_grounds(vfs);
}

bool exe_is_pinned(const std::string& exe) {
  // The steps of FNV-1a 64 over words of eight bytes, four rows of them side by side: every step can be undone, so one changed byte always changes the result. It tells
  // the build and is no security check. The file has 459 MB, and byte by byte this was most of the wait for a career. SHA-256 of the same file is in FINDINGS section 1.
  constexpr uint64_t kSize = 458739200, kSum = 0x6458ff3c2c8bdaabull, kBegin = 0xcbf29ce484222325ull, kStep = 0x100000001b3ull;
  static_assert(kSize % 32 == 0);
  std::ifstream f(exe, std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  if (uint64_t(f.tellg()) != kSize) return false;
  f.seekg(0);
  std::array<uint64_t, 4> h{kBegin, kBegin + 1, kBegin + 2, kBegin + 3};
  std::vector<char> buf(1 << 20);
  for (uint64_t left = kSize; left;) {
    const size_t n = size_t(std::min<uint64_t>(left, buf.size()));
    if (!f.read(buf.data(), std::streamsize(n))) return false;
    for (size_t i = 0; i < n; i += 32) {
      std::array<uint64_t, 4> w;
      std::memcpy(w.data(), &buf[i], 32);   // the lowest byte first on every machine this is built for
      for (size_t k = 0; k < 4; ++k) h[k] = (h[k] ^ w[k]) * kStep;
    }
    left -= n;
  }
  uint64_t all = kBegin;
  for (const uint64_t lane : h) all = (all ^ lane) * kStep;
  return all == kSum;
}

std::vector<std::pair<uint32_t, uint32_t>> read_game_tips(const std::string& exe) {
  constexpr size_t kTips = 253, kTip = 12;   // the third number of each, 0 or 1, is not read; tips with both have been seen
  const std::string raw = pe_read(exe, 0x1434C2594, kTips * kTip);
  std::vector<std::pair<uint32_t, uint32_t>> out;
  for (size_t at = 0; at + kTip <= raw.size(); at += kTip) out.push_back({pe_u32(raw, at), pe_u32(raw, at + 4)});
  return out;
}

SoundTables read_sound_tables(const std::string& exe) {
  const auto text = [&](const std::string& raw, size_t at) {
    const std::string s = pe_read(exe, uint64_t(pe_u32(raw, at)) | uint64_t(pe_u32(raw, at + 4)) << 32, 64);
    return s.substr(0, s.find('\0'));
  };
  SoundTables t;
  constexpr size_t kCues = 172, kKinds = 37, kRow = 16;
  const std::string cues = pe_read(exe, 0x1427B6660, kCues * kRow), kinds = pe_read(exe, 0x1434FB0C0, kKinds * kRow);
  if (cues.size() != kCues * kRow || kinds.size() != kKinds * kRow) return t;
  for (size_t i = 0; i < kCues; ++i) t.cues.push_back(text(cues, i * kRow));
  size_t lists = 0;
  for (size_t i = 0; i < kKinds; ++i) {
    using Way = pes::audio::MusicKind::Way;
    const uint32_t way = pe_u32(kinds, i * kRow + 8);
    if (way == 1) t.music.push_back({Way::list, lists++, ""});
    else if (way == 2) t.music.push_back({Way::cue, 0, text(kinds, i * kRow)});
    else t.music.push_back({});
  }
  return t;
}

pes::ml::WeatherTables read_weather_tables(const std::string& exe) {
  constexpr size_t kLeagues = 26, kRows = 84, kRow = 28;
  pes::ml::WeatherTables t;
  const std::string leagues = pe_read(exe, 0x142987A40, kLeagues * 8), rows = pe_read(exe, 0x142987110, kRows * kRow);
  if (leagues.size() != kLeagues * 8 || rows.size() != kRows * kRow) return t;
  for (size_t i = 0; i < kLeagues; ++i) t.part_of_league[int(pe_u32(leagues, 8 * i))] = int(pe_u32(leagues, 8 * i + 4));
  for (size_t at = 0; at < rows.size(); at += kRow) {
    pes::ml::WeatherTables::Row r;
    r.part = int(pe_u32(rows, at));
    for (size_t k = 0; k < r.months.size(); ++k) r.months[k] = uint8_t(rows[at + 4 + k]);
    for (size_t k = 0; k < r.shares.size(); ++k) r.shares[k] = int(pe_u32(rows, at + 8 + 4 * k));
    t.rows.push_back(r);
  }
  return t;
}

pes::ml::MlTables read_ml_tables(const std::string& exe) {
  pes::ml::MlTables t;
  if (!exe_is_pinned(exe)) return t;
  t.development.rating = read_rating_tables(exe);
  read_scout_filter_rows(exe, t.transfers.scout);  // the scout step's filter rows (0x1427EA780); country regions come from EditData (the host)
  {  // ComAgent_RenewContracts: contract years by tier * 3 + age class (0x1427EC4E0), squad-average fallback (0x1427F5A68)
    const std::string y = pe_read(exe, 0x1427EC4E0, 24 * 4), f = pe_read(exe, 0x1427F5A68, 32);
    if (y.size() == 24 * 4 && f.size() == 32) {
      for (size_t i = 0; i < 24; ++i) t.transfers.renew.years[i] = int32_t(pe_u32(y, i * 4));
      for (size_t i = 0; i < 32; ++i) t.transfers.renew.avg_fallback[i] = uint8_t(f[i]);
      t.transfers.renew.loaded = true;
    }
  }
  t.development.dev = read_dev_tables(exe);
  t.development.training = read_training_tables(exe);
  t.development.season_dev = read_season_dev_tables(exe);
  {  // FUN_141535AE0's term tables, the three extra ability ids and the teammate class (ml/user_growth.h)
    const std::string terms = pe_read(exe, 0x142982A58, 4 * 3 * 16), ids = pe_read(exe, 0x1429829E0, 12), rows = pe_read(exe, 0x142984F60, 23 * 0x24);
    if (terms.size() == 4 * 3 * 16 && ids.size() == 12 && rows.size() == 23 * 0x24) {
      static_assert(sizeof(t.development.user_growth.terms) == 4 * 3 * 16);
      std::memcpy(t.development.user_growth.terms.data(), terms.data(), terms.size());
      for (size_t k = 0; k < 3; ++k) t.development.user_growth.extra_ids[k] = int32_t(pe_u32(ids, 4 * k));
      for (size_t i = 0; i < 23; ++i) {
        t.development.user_growth.teammate_class[i] = uint8_t(rows[i * 0x24 + 2]);
        for (size_t k = 0; k < 3; ++k) t.development.user_growth.captain_traits[i][k] = int32_t(pe_u32(rows, i * 0x24 + 4 + 4 * k));
      }
      t.development.user_growth.loaded = true;
    }
  }
  t.development.regen = read_regen_tables(exe);
  {  // FUN_1412DBE20's tables (ml/career_growth.h)
    const std::string adj = pe_read(exe, 0x1428C3530, 11 * 4), rows = pe_read(exe, 0x1428C3560, 8 * 0x30), caps = pe_read(exe, 0x1428C34D0, 8 * 12);
    if (adj.size() == 11 * 4 && rows.size() == 8 * 0x30 && caps.size() == 8 * 12) {
      for (size_t j = 0; j < 11; ++j) std::memcpy(&t.development.growth.adjust[j], adj.data() + 4 * j, 4);
      for (size_t c = 0; c < 8; ++c) {
        for (size_t j = 0; j < 11; ++j) std::memcpy(&t.development.growth.weights[c][j], rows.data() + 0x30 * c + 4 + 4 * j, 4);
        for (size_t j = 0; j < 3; ++j) std::memcpy(&t.development.growth.caps[c][j], caps.data() + 12 * c + 4 * j, 4);
      }
      t.development.growth.loaded = true;
    }
  }
  {  // PlayerSearch_LayerRows (0x1427FA4B8): 4 rows of 7 bytes (scout/search_layers.h)
    const std::string r = pe_read(exe, 0x1427FA4B8, 4 * 7);
    if (r.size() == 4 * 7) {
      for (size_t l = 0; l < 4; ++l) for (size_t j = 0; j < 7; ++j) t.transfers.search.rows[l][j] = uint8_t(r[7 * l + j]);
      t.transfers.search.loaded = true;
    }
    const std::string band = pe_read(exe, 0x1427F5A68, 20), cap = pe_read(exe, 0x1427F5A90, 10), tries = pe_read(exe, 0x1427FD430, 16);
    if (band.size() == 20 && cap.size() == 10 && tries.size() == 16) {
      for (size_t i = 0; i < 20; ++i) t.transfers.search.tier_band[i] = uint8_t(band[i]);
      for (size_t i = 0; i < 10; ++i) t.transfers.search.tier_field_max[i] = uint8_t(cap[i]);
      for (size_t i = 0; i < 4; ++i) t.transfers.search.tries_l1[i] = int32_t(pe_u32(tries, i * 4));
      const std::string t2 = pe_read(exe, 0x1427FD440, 16), t3 = pe_read(exe, 0x1427FD450, 16), t3y = pe_read(exe, 0x1427FD460, 16),
                        tc = pe_read(exe, 0x1427FD470, 24), ap = pe_read(exe, 0x1427FD688, 6);
      if (t2.size() == 16 && t3.size() == 16 && t3y.size() == 16 && tc.size() == 24 && ap.size() == 6) {
        for (size_t i = 0; i < 4; ++i) {
          t.transfers.search.tries_l2[i] = int32_t(pe_u32(t2, i * 4));
          t.transfers.search.tries_l3[i] = int32_t(pe_u32(t3, i * 4));
          t.transfers.search.tries_l3young[i] = int32_t(pe_u32(t3y, i * 4));
        }
        for (size_t i = 0; i < 6; ++i) { t.transfers.search.tries_coin[i] = int32_t(pe_u32(tc, i * 4)); t.transfers.search.age_pairs[i] = uint8_t(ap[i]); }
        t.transfers.search.player_loaded = true;
      }
    }
  }
  t.development.roll = read_young_roll_table(exe);
  t.transfers.pe = read_player_event_tables(exe);
  t.development.boost = read_boost_phase_table(exe);
  t.competitions.rivals = read_rival_pairs(exe);
  t.competitions.weather = read_weather_tables(exe);
  {  // Calendar_EventsForDate's table: 200 rows of 20 bytes (FUN_141575D40 copies them in order)
    const std::string c = pe_read(exe, 0x14298A9E0, 200 * 20);
    if (c.size() == 200 * 20)
      for (size_t i = 0; i < 200; ++i) {
        const size_t o = i * 20;
        pes::ml::CompetitionTables::CalendarEvent e;
        e.month = uint8_t(c[o]);
        e.day = int(uint8_t(c[o + 2]) | uint8_t(c[o + 3]) << 8);
        e.type = int(int32_t(pe_u32(c, o + 4)));
        e.flag8 = uint8_t(c[o + 8]);
        e.flag9 = uint8_t(c[o + 9]);
        e.value = pe_u32(c, o + 12);
        e.cls = int(int32_t(pe_u32(c, o + 16)));
        t.competitions.calendar_events.push_back(e);
      }
  }
  {  // FUN_14151C000: 99 {team id, player id} pairs (0x1429809E0, 8 bytes each)
    const std::string c = pe_read(exe, 0x1429809E0, 99 * 8);
    if (c.size() == 99 * 8)
      for (size_t i = 0; i < 99; ++i) t.development.club_icons.push_back({int(int32_t(pe_u32(c, i * 8))), int(int32_t(pe_u32(c, i * 8 + 4)))});
  }
  for (unsigned n : {4u, 6u, 8u, 10u, 12u, 14u, 16u, 18u, 20u, 24u, 32u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u})
    if (auto st = read_slot_table(exe, n); !st.empty()) t.competitions.pot_tables[n] = std::move(st);
  // Competition_Calendar_GetRoundDates case 0x38 copies 12 entries {day of year, round, flags} from 0x14298E6B0;
  // NationalTeam_DutyStamina takes the latest of these days as the duty date.
  const std::string cal = pe_read(exe, 0x14298E6B0, 12 * 12);
  if (cal.size() == 12 * 12)
    for (size_t i = 0; i < 12; ++i) t.competitions.duty_days.push_back(int(int32_t(pe_u32(cal, i * 12))));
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
  if (const std::string f = pe_read(exe, 0x14298A270, sizeof t.finance.budget_level); f.size() == sizeof t.finance.budget_level) std::memcpy(t.finance.budget_level.data(), f.data(), f.size());
  // Qualification slots: 0x70 entries {u16 reg, pad, u32 pos, u32 key} at 0x1434EECC0; the key maps to a target regulation
  // through 9 entries {u16 reg, pad, u32 key} at 0x143509750 (FUN_1415561c0; 0xFFFF when absent).
  {
    const std::string sl = pe_read(exe, 0x1434EECC0, 0x70 * 12), kt = pe_read(exe, 0x143509750, 9 * 8);
    if (sl.size() == 0x70 * 12 && kt.size() == 9 * 8)
      for (size_t i = 0; i < 0x70; ++i) {
        pes::ml::CompetitionTables::QualSlot q{int(pe_u32(sl, i * 12) & 0xFFFF), int(pe_u32(sl, i * 12 + 4)), -1, int(pe_u32(sl, i * 12 + 8))};
        for (size_t k = 0; k < 9; ++k)
          if (pe_u32(kt, k * 8 + 4) == pe_u32(sl, i * 12 + 8)) { q.target = int(pe_u32(kt, k * 8) & 0xFFFF); break; }
        t.competitions.qual_slots.push_back(q);
      }
  }
  // Competition_Knockout_HasByeAfter's tables for 2 to 6 teams (reg 85's bracket): {team count, address, entries}.
  // The same function's tables for the larger cups (the 1 July build files them) and the sizes of a KONAMI Cup; 8 and 32 teams have none.
  for (auto [n, va, cnt] : {std::tuple<uint32_t, uint64_t, size_t>{2, 0x142988DB0, 2}, {3, 0x142988DB8, 4}, {4, 0x142988DC8, 4}, {5, 0x142988DD8, 6}, {6, 0x142988DF0, 6}, {7, 0x142988E08, 7}, {9, 0x142988E48, 9},
                            {11, 0x142988E98, 11}, {13, 0x142988EF8, 13}, {15, 0x142988F68, 15}, {28, 0x1429890F0, 28},
                            {10, 0x142988E70, 10}, {12, 0x142988EC8, 12}, {14, 0x142988F30, 14}, {16, 0x142988FB0, 16}, {18, 0x142988FF0, 18}, {20, 0x142989040, 20}, {24, 0x142989090, 24},
                            {40, 0x142989300, 40}, {42, 0x142989450, 42}, {44, 0x1429895B0, 44}}) {
    const std::string r = pe_read(exe, va, cnt * 4);
    if (r.size() == cnt * 4) for (size_t i = 0; i < cnt; ++i) t.competitions.bye_tables[n].push_back(int32_t(pe_u32(r, i * 4)));
  }
  // Match filing: the kick-off table and the venue pick tables (FUN_14154e6c0: 4 entries at 0x142986F80, 3 at 0x142986F90).
  t.competitions.kickoff = read_kickoff_table(exe);
  // Owner objective rewards: FUN_140FB6C00's 17 rows {key, id1, id2} at 0x1427FD7C0 and FUN_140FB62E0's 12 rows
  // {key, amount, flags} at 0x1427FD890.
  if (const std::string raw = pe_read(exe, 0x1427FD7C0, 17 * 12); raw.size() == 17 * 12)
    for (size_t i = 0; i < 17; ++i) t.finance.owner_pairs.push_back({int(pe_u32(raw, i * 12)), int(pe_u32(raw, i * 12 + 4)), int(pe_u32(raw, i * 12 + 8))});
  if (const std::string raw = pe_read(exe, 0x1427FD890, 12 * 12); raw.size() == 12 * 12)
    for (size_t i = 0; i < 12; ++i)
      t.finance.owner_rewards.push_back({int(pe_u32(raw, i * 12)), int(int32_t(pe_u32(raw, i * 12 + 4))), uint8_t(raw[i * 12 + 8]) != 0, uint8_t(raw[i * 12 + 9]) != 0});
  // The story scenes (ml/scenes.h): schedule, effects, objective keys, points bands and follower factors.
  if (const std::string raw = pe_read(exe, 0x1427EE8A0, pes::ml::kSceneCount * 24); raw.size() == pes::ml::kSceneCount * 24)
    for (size_t i = 0; i < pes::ml::kSceneCount; ++i)
      t.scenes.rows.push_back({int(pe_u32(raw, i * 24 + 4)), int(pe_u32(raw, i * 24 + 8)), uint8_t(raw[i * 24 + 12]) != 0, uint8_t(raw[i * 24 + 13])});
  if (const std::string raw = pe_read(exe, 0x1427EFEF0, pes::ml::kSceneCount * 52); raw.size() == pes::ml::kSceneCount * 52)
    for (size_t i = 0; i < pes::ml::kSceneCount; ++i) {
      const auto word = [&](size_t k) { return pe_u32(raw, i * 52 + k * 4); };
      pes::ml::SceneTables::Effect e;
      e.type = int(word(1)), e.answers = int(word(2)), e.credit = int(word(12));
      for (size_t k = 0; k < 3; ++k) e.followers[k] = std::bit_cast<float>(word(3 + k)), e.points[k] = int32_t(word(6 + k)), e.morale[k] = int32_t(word(9 + k));
      t.scenes.effects.push_back(e);
    }
  if (const std::string raw = pe_read(exe, 0x1427FD6A0, 35 * 8); raw.size() == 35 * 8)
    for (size_t i = 0; i < 35; ++i) t.scenes.objective_keys.push_back({int(pe_u32(raw, i * 8)), int(pe_u32(raw, i * 8 + 4))});
  if (const std::string raw = pe_read(exe, 0x1427EFC10, 32); raw.size() == 32)
    for (size_t i = 0; i < 16; ++i) t.scenes.points_band.push_back(uint16_t(uint8_t(raw[2 * i]) | uint8_t(raw[2 * i + 1]) << 8));
  if (const std::string raw = pe_read(exe, 0x142BFF300, 64); raw.size() == 64)
    for (size_t i = 0; i < 16; ++i) t.scenes.ultimatum_points[i] = int32_t(pe_u32(raw, i * 4));
  if (const std::string raw = pe_read(exe, 0x142991130, 40); raw.size() == 40)
    for (size_t i = 0; i < 10; ++i) t.scenes.follower_rank[i] = std::bit_cast<float>(pe_u32(raw, i * 4));
  if (const std::string raw = pe_read(exe, 0x1429910C8, 28); raw.size() == 28)
    for (size_t i = 0; i < 3; ++i) t.scenes.star_followers[i] = int32_t(pe_u32(raw, i * 4)), t.scenes.star_followers_low[i] = int32_t(pe_u32(raw, 16 + i * 4));
  // The mails' texts (ml/text_tables.h).
  const auto line = [](const std::string& raw, size_t at) {
    pes::ml::TextTables::Line l{pe_u32(raw, at), {}};
    for (size_t k = 0; k < 4; ++k) l.values[k] = int(pe_u32(raw, at + 4 + 4 * k));
    return l;
  };
  if (const std::string rows = pe_read(exe, 0x1427E3400, 100 * 88), from = pe_read(exe, 0x1427E2F50, 100 * 12); rows.size() == 100 * 88 && from.size() == 100 * 12)
    for (size_t i = 0; i < 100; ++i)
      t.texts.mails.push_back({line(rows, i * 88 + 4), {line(rows, i * 88 + 24), line(rows, i * 88 + 44), line(rows, i * 88 + 64)}, int(pe_u32(from, i * 12 + 8))});
  if (const std::string rows = pe_read(exe, 0x1427E5660, 9 * 24); rows.size() == 9 * 24)
    for (size_t i = 0; i < 9; ++i) t.texts.senders.push_back(line(rows, i * 24 + 4));
  if (const std::string rows = pe_read(exe, 0x1427E5740, 65 * 24); rows.size() == 65 * 24)
    for (size_t i = 0; i < 65; ++i) {
      constexpr int kKinds[] = {0, 3, 15, pes::ml::TextTables::kSum, 22, pes::ml::TextTables::kNoValue};  // its own numbers: club, player, role, the sum, by how much it is more, none
      pes::ml::TextTables::Line l = line(rows, i * 24 + 4);
      for (int& k : l.values) k = k >= 0 && k < 6 ? kKinds[k] : pes::ml::TextTables::kNoValue;
      t.texts.talks.push_back(l);
    }
  for (auto [va, n, dst] : {std::tuple<uint64_t, size_t, std::vector<pes::ml::TextTables::Name>*>{0x1427D3770, 7, &t.texts.injuries}, {0x1427D37A8, 4, &t.texts.statuses}})
    if (const std::string raw = pe_read(exe, va, n * 8); raw.size() == n * 8)
      for (size_t i = 0; i < n; ++i) dst->push_back({int(pe_u32(raw, i * 8)), pe_u32(raw, i * 8 + 4)});
  if (const std::string raw = pe_read(exe, 0x1427D37D0, 30 * 4); raw.size() == 30 * 4)
    for (size_t i = 0; i < 30; ++i) t.texts.places.push_back(pe_u32(raw, i * 4));
  if (const std::string raw = pe_read(exe, 0x142984D30, 23 * 12); raw.size() == 23 * 12)
    for (size_t i = 0; i < 23; ++i) t.texts.roles.push_back(pe_u32(raw, i * 12));
  // The news report's stories and pictures (ml/text_tables.h, NewsTables).
  if (const std::string lists = pe_read(exe, 0x142924F30, pes::ml::NewsTables::kStories * 16); lists.size() == pes::ml::NewsTables::kStories * 16)
    for (size_t story = 0; story < pes::ml::NewsTables::kStories; ++story) {
      const uint64_t at = uint64_t(pe_u32(lists, story * 16)) | uint64_t(pe_u32(lists, story * 16 + 4)) << 32;
      const size_t n = pe_u32(lists, story * 16 + 8);
      const std::string rows = pe_read(exe, at, n * 76);
      auto& out = t.news.stories.emplace_back();
      for (size_t i = 0; rows.size() == n * 76 && i < n; ++i) {
        const auto word = [&](size_t k) { return int(int32_t(pe_u32(rows, i * 76 + 4 * k))); };
        const auto text = [&](size_t k) { return word(k) == -1 ? 0u : uint32_t(word(k)); };
        out.push_back({word(1), word(2), word(3), word(4), word(5), word(6), word(7), text(9), text(11), text(13), {word(15), word(16), word(18)}, word(17) != 0});
      }
    }
  if (const std::string raw = pe_read(exe, 0x1428E6CE0, 44 * 16); raw.size() == 44 * 16)
    for (size_t i = 0; i < 44; ++i) t.news.pictures.push_back(int(pe_u32(raw, i * 16 + 4)));
  // Finance_MatchBonusAmount's table (0x14298A290): 37 rows of {reg, stage code, amount}, 12 bytes each.
  if (const std::string raw = pe_read(exe, 0x14298A290, 37 * 12); raw.size() == 37 * 12)
    for (size_t i = 0; i < 37; ++i)
      t.finance.bonus_table.push_back({int(pe_u32(raw, i * 12) & 0xFFFF), int(pe_u32(raw, i * 12 + 4)), int(int32_t(pe_u32(raw, i * 12 + 8)))});
  for (auto [va, n, dst] : {std::tuple<uint64_t, size_t, std::vector<int>*>{0x142986F80, 4, &t.competitions.venue_fixed.pick4}, {0x142986F90, 3, &t.competitions.venue_fixed.pick3}}) {
    const std::string r = pe_read(exe, va, n * 4);
    if (r.size() == n * 4) for (size_t i = 0; i < n; ++i) dst->push_back(int(pe_u32(r, i * 4)));
  }
  // Season events (15 x {key, day, year, day2, year2}, 0x14298CA30) and the include table (246 x {u16 reg, ..., u32 key at +16},
  // 0x14298CB60): the regulations of the events that fire on day 0 (1 January) are rebuilt then, which frees their records.
  {
    const std::string ev = pe_read(exe, 0x14298CA30, 15 * 20), inc = pe_read(exe, 0x14298CB60, 246 * 20);
    if (ev.size() == 15 * 20 && inc.size() == 246 * 20) {
      for (size_t i = 0; i < 15; ++i)
        t.competitions.season_events.push_back({int(int32_t(pe_u32(ev, i * 20))), int(int32_t(pe_u32(ev, i * 20 + 4))), int(int32_t(pe_u32(ev, i * 20 + 8))),
                                   int(int32_t(pe_u32(ev, i * 20 + 12))), int(int32_t(pe_u32(ev, i * 20 + 16)))});
      std::vector<int32_t> keys;
      for (size_t i = 0; i < 15; ++i)
        if (int32_t(pe_u32(ev, i * 20 + 4)) == 0 || int32_t(pe_u32(ev, i * 20 + 12)) == 0) keys.push_back(int32_t(pe_u32(ev, i * 20)));
      for (size_t i = 0; i < 246; ++i)
        if (std::find(keys.begin(), keys.end(), int32_t(pe_u32(inc, i * 20 + 16))) != keys.end())
          t.competitions.year_turn_regs.push_back(int(uint16_t(pe_u32(inc, i * 20))));
      for (size_t i = 0; i < 246; ++i) {
        t.competitions.include_regs[int(pe_u32(inc, i * 20 + 16))].push_back(int(uint16_t(pe_u32(inc, i * 20))));
        t.competitions.include_table.push_back({int(uint16_t(pe_u32(inc, i * 20))), int(pe_u32(inc, i * 20 + 16))});
      }
    }
  }
  // Competition_SuperCup_SourceRegulations (0x141544680) builds its table from code immediates on the stack: transcribed here from a
  // run of the function under the oracle (pesemu, private-reference/k9/supercup_sources.py, 2026-11-28) for every period-3 regulation.
  // The pair is the record's +8 and +0x18 words, which Competition_Season_StoreSuperCupsFromKeys and the fix-ups read.
  t.competitions.supercup_sources = {{86, {17, 23}}, {87, {19, 25}}, {88, {20, 26}}, {89, {18, 24}}, {90, {21, 27}}, {91, {22, 28}}, {92, {30, 59}},
                        {95, {50, 53}}, {97, {52, 55}}, {128, {115, 122}}, {129, {116, 123}}, {130, {118, 125}}, {131, {168, 169}},
                        {132, {120, 127}}, {165, {162, 164}}};
  // The same run, the record's +2, +0x10 and +0x20 words: what the page "Regulations" names.
  t.competitions.supercup_shown = {{86, {17, 23, 17}}, {87, {19, 25, 25}}, {88, {20, 26, 20}}, {89, {18, 24, 24}}, {90, {21, 27, 21}}, {91, {22, 28, 28}},
                        {92, {30, 59, 59}}, {95, {50, 53, 50}}, {97, {52, 55, 55}}, {128, {115, 122, 122}}, {129, {116, 123, 116}}, {130, {118, 125, 125}},
                        {131, {160, 161, 161}}, {132, {120, 127, 127}}, {165, {162, 164, 164}}};
  // Season zones (K6b): FUN_14157F6F0's 5 x {event key, zone} at 0x14298CA00, and FUN_141576140's country-index (regulation area) zones:
  // 24 x {area, zone} at 0x14298B9B0 plus {0x18, 1} built in code.
  {
    const std::string kz = pe_read(exe, 0x14298CA00, 5 * 8), az = pe_read(exe, 0x14298B9B0, 24 * 8);
    if (kz.size() == 5 * 8 && az.size() == 24 * 8) {
      for (size_t i = 0; i < 5; ++i) t.competitions.key_zone[int32_t(pe_u32(kz, i * 8))] = int32_t(pe_u32(kz, i * 8 + 4));
      for (size_t i = 0; i < 24; ++i) t.competitions.area_zone[int32_t(pe_u32(az, i * 8))] = int32_t(pe_u32(az, i * 8 + 4));
      t.competitions.area_zone[0x18] = 1;
    }
  }
  // Season events due on day 181 (1 July): the 15 x {key, day, year, day2, year2} rows with day or day2 = 181 select the include
  // entries (keys 0 and 3) that the build re-runs.
  {
    const std::string ev = pe_read(exe, 0x14298CA30, 15 * 20), inc = pe_read(exe, 0x14298CB60, 246 * 20);
    if (ev.size() == 15 * 20 && inc.size() == 246 * 20) {
      std::vector<int32_t> keys;
      for (size_t i = 0; i < 15; ++i)
        // day -1 (key 14: reg 103) is due on every build (probe 47: reg 103's record is freed on the switch). probable.
        for (int off : {4, 12})
          if (const int32_t d = int32_t(pe_u32(ev, i * 20 + size_t(off))); d == 181 || d == -1) { keys.push_back(int32_t(pe_u32(ev, i * 20))); break; }
      for (size_t i = 0; i < 246; ++i)
        if (std::find(keys.begin(), keys.end(), int32_t(pe_u32(inc, i * 20 + 16))) != keys.end())
          t.competitions.switch_regs.push_back(int(uint16_t(pe_u32(inc, i * 20))));
    }
  }
  // Date-switch cases of the fixture dates (Competition_Calendar_GetRoundDates): the byte per regulation id (0x1415802E8) and the
  // lists / trim lists of each case, {day, round, flags} rows of 12 bytes and int32 trim lists.
  {
    const std::string bt = pe_read(exe, 0x1415802E8, 175);
    struct Spec { uint32_t kase; std::vector<std::pair<uint64_t, int>> rows, drop; };
    const std::vector<Spec> specs = {
      {1, {{0x14298E018, 2}, {0x14298DFD0, 6}, {0x14298DF00, 7}, {0x14298DF60, 9}}, {}}, {2, {{0x14298DEE8, 1}}, {}},
      {5, {{0x14298ED80, 38}}, {{0x14298EF78, 12}, {0x14298EF58, 8}, {0x14298EF48, 4}}}, {6, {{0x14298E950, 14}}, {}},
      {8, {{0x1429900A0, 25}}, {{0x1429901D0, 2}}}, {22, {{0x1429908C0, 38}}, {{0x142990AB8, 12}, {0x142990A98, 8}, {0x142990A88, 4}}},
      {25, {{0x14298E6B0, 12}}, {}}, {27, {{0x142990710, 12}}, {}}, {28, {{0x14298FB50, 46}}, {{0x14298FD88, 8}, {0x14298FD78, 4}}},
      {29, {{0x14298FDA8, 4}}, {}}, {30, {{0x14298FDE0, 7}}, {}}, {31, {{0x14298E7C0, 2}}, {}}, {32, {{0x14298E7F0, 2}}, {}},
      {34, {{0x14298E760, 3}}, {}}, {37, {{0x14298F830, 36}}, {}}, {38, {{0x14298EA00, 10}}, {}}, {39, {{0x14298EC80, 10}}, {}},
      {42, {{0x14298F660, 33}, {0x14298F7F0, 5}}, {}}, {43, {{0x14298EC00, 10}}, {}}, {47, {{0x14298EA80, 10}}, {}},
      {51, {{0x14298F180, 22}, {0x14298F290, 10}}, {}}, {54, {{0x14298EFB0, 30}, {0x14298F120, 6}}, {}}, {57, {{0x142990BE0, 8}}, {}},
      // The calendar-year regulations (probe 45, 1 January 2022 build). Read from the decompile of 0x14157F810, not yet captured as lists: ids 29, 67, 163
      // (case 7, trim tiers <17 and <19 teams), 31 and 68 (9), 54 (23), 55, 127, 164 (24), 97, 132, 165 (33), 126 (40), 131 (41), 166 and 167 (58, 59: tiers <15, <17, <19), 168, 169 (60, 61).
      {7, {{0x14298FE40, 46}}, {{0x142990078, 8}, {0x142990068, 4}}}, {9, {{0x142990660, 14}}, {}}, {23, {{0x1429907A0, 12}}, {}}, {24, {{0x142990AF0, 12}}, {}},
      {33, {{0x14298E820, 2}}, {}}, {40, {{0x142990830, 12}}, {}}, {41, {{0x14298E808, 2}}, {}},
      {58, {{0x1429901E0, 19}}, {{0x1429902E0, 6}, {0x1429902D0, 4}, {0x1429902C8, 2}}}, {59, {{0x142990420, 19}}, {{0x142990520, 6}, {0x142990510, 4}, {0x142990508, 2}}},
      {60, {{0x142990300, 23}}, {}}, {61, {{0x142990540, 23}}, {}},
      // The World Cup qualifiers (regs 36 to 40, include key 11), read from 0x14157F810 (case 0x24 tail-calls 0x141583430, 0x14298E480 = its table; cases 0x25 to 0x28 copy the tables inline):
      // 12 = Europe (6 rows), 13 (10), 14 (18), 15 (regs 39 and 40, 10); verbatim, no filter.
      {12, {{0x14298E480, 6}}, {}}, {13, {{0x14298E4D0, 10}}, {}}, {14, {{0x14298E550, 18}}, {}}, {15, {{0x14298E630, 10}}, {}},
      // Cases 10 (FUN_141583C50: ids 0x22, 0x2C, 0x68 and children) and 16 (FUN_141582350: id 0x29 and children), read 2026-11-29: the
      // 6-row list for +0x308 >> 29 == 2, the 3-row list for 1.
      {10, {{0x14298E240, 6}, {0x14298E288, 3}}, {}}, {16, {{0x14298E330, 6}, {0x14298E378, 3}}, {}},
      // The KONAMI Cup: 20 = its groups (0x141583830: three rounds, or six with two legs), 21 = its knockout (0x1415838E0, then the mode filter).
      {20, {{0x14298E8D0, 3}, {0x14298E900, 6}}, {}}, {21, {{0x14298E840, 12}}, {}},
      // Case 19 (FUN_141583DB0: id 0x2E, the 14-team knockout of include key 12): 10 rows, then the mode filter.
      {19, {{0x14298E1C0, 10}}, {}},
      // The other national knockouts, the same with their own rows: 11 = id 35 (0x141583290), 17 = id 42 (0x1415824B0), 18 = ids 43 and 45 (0x1415822B0).
      {11, {{0x14298E2B0, 10}}, {}}, {17, {{0x14298E3A0, 10}}, {}}, {18, {{0x14298E420, 8}}, {}},
      // Case 56 (reg 160, the Chilean first-part playoff, case 0xA0 of 0x14157F810: 8 rows like reg 161's case 57, then the mode filter); the 14 records of reg 160 in probes 45 and 47 equal.
      {56, {{0x142990B80, 8}}, {}},
      // The Libertadores (case 3: playoff legs, group rounds, knockout), the AFC Champions League (case 4: groups, knockout) and reg 106
      // (case 35), read 2026-11-28 from Competition_Calendar_DatesReg10 / DatesReg16 and case 0x6A of 0x14157F810
      {3, {{0x14298E0F8, 2}, {0x14298E0B0, 6}, {0x14298E030, 10}}, {}}, {4, {{0x14298E170, 6}, {0x14298E110, 8}}, {}}, {35, {{0x14298E788, 3}}, {}},
      // Lists only the competition's own builder takes (fixture_dates does not port these cases): the Club World Cup (reg 1; the flag 1 rows are the dates of the
      // single-leg matches), the user's yearly friendly (reg 103, 0x141584290: a club of the August-to-May zone day 179, the others day 356), reg 108's
      // one match (season event 8: day 177, round 53) and the European play-offs (regs 151 and 159).
      {0, {{0x14298DEA0, 6}}, {}}, {26, {{0x14298E740, 1}, {0x14298E750, 1}}, {}}, {36, {{0x14298E7B0, 1}}, {}}, {52, {{0x14298F308, 2}}, {}}, {55, {{0x14298F168, 2}}, {}}};
    // The continental competitions share a case: which of its lists is the competition's own (group rounds, knockout), and the World Cup's three group rounds.
    const std::map<int, int> own = {{3, 1}, {4, 2}, {5, 1}, {6, 3}, {9, 1}, {10, 2}, {16, 1}, {34, 1}};
    bool ok = bt.size() == 175;
    std::map<uint32_t, pes::ml::CompetitionFormat> cases;
    for (const Spec& sp : specs) {
      pes::ml::CompetitionFormat& st = cases[sp.kase];
      st.date_case = int(sp.kase);
      for (auto [va, n] : sp.rows) {
        const std::string r = pe_read(exe, va, size_t(n) * 12);
        ok = ok && r.size() == size_t(n) * 12;
        std::vector<pes::competition::RoundDate> v;
        for (size_t i = 0; i + 12 <= r.size(); i += 12) v.push_back({int32_t(pe_u32(r, i)), int32_t(pe_u32(r, i + 4)), int32_t(pe_u32(r, i + 8))});
        st.lists.push_back(std::move(v));
      }
      for (auto [va, n] : sp.drop) {
        const std::string r = pe_read(exe, va, size_t(n) * 4);
        ok = ok && r.size() == size_t(n) * 4;
        std::vector<int32_t> v;
        for (size_t i = 0; i + 4 <= r.size(); i += 4) v.push_back(int32_t(pe_u32(r, i)));
        st.drop.push_back(std::move(v));
      }
    }
    if (ok) {
      for (int id = 1; id <= 175; ++id) {
        const uint8_t date_case = uint8_t(bt[size_t(id - 1)]);
        pes::ml::CompetitionFormat f = cases.count(date_case) ? cases[date_case] : pes::ml::CompetitionFormat{.date_case = date_case};
        if (const auto o = own.find(id); o != own.end()) f.own = o->second;
        t.competitions.formats.emplace(id, std::move(f));
      }
    }
  }
  return t;
}

}  // namespace pes::platform
