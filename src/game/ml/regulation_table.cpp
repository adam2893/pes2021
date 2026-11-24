#include "ml/regulation_table.h"

#include <map>
#include <tuple>

#include "competition/club_ranking.h"

namespace pes::ml {
namespace {

uint32_t u32(const std::vector<uint8_t>& r, size_t o) { return uint32_t(r[o] | r[o + 1] << 8 | r[o + 2] << 16 | uint32_t(r[o + 3]) << 24); }
uint32_t u32(const std::array<uint8_t, pesdb::kCompetitionSize>& r, size_t o) {
  return uint32_t(r[o] | r[o + 1] << 8 | r[o + 2] << 16 | uint32_t(r[o + 3]) << 24);
}
int u16_or_none(const std::vector<uint8_t>& r, size_t o) { const int v = r[o] | r[o + 1] << 8; return v == 0 ? -1 : v; }
int id_of(const pesdb::CompetitionRegulation& r) { return r.raw[2] | r.raw[3] << 8; }
int parent_of(const pesdb::CompetitionRegulation& r) { return r.raw[6] | r.raw[7] << 8; }
uint32_t stage_of(const pesdb::CompetitionRegulation& r) { return u32(r.raw, 0x10) >> 18 & 7; }

// Rows sorted by the loader's pair key ((dword +0x10 >> 18) & 7) << 16 | comp << 20 | id (u32).
std::vector<const pesdb::CompetitionRegulation*> sorted(std::vector<const pesdb::CompetitionRegulation*> v) {
  auto key = [](const pesdb::CompetitionRegulation* r) { return stage_of(*r) << 16 | uint32_t(r->raw[8]) << 20 | uint32_t(id_of(*r)); };
  pes::competition::msvc_sort(v, [&](const auto* a, const auto* b) { return key(a) < key(b); });
  return v;
}

// CompetitionKind_GetType (0x1414EFB90): byte 1 bits 3-5 (main) or 0-2 (child) of the kind row, mapped; 0 for an unknown kind.
int kind_type(const std::vector<pesdb::CompetitionKind>& kinds, int id, bool main) {
  uint32_t v = 7;
  for (const auto& k : kinds)
    if (k.id == id) { v = uint32_t(k.unknown[0]) >> (main ? 3 : 0) & 7; break; }
  static constexpr int map[8] = {0, 2, 3, 1, 4, 5, 6, 0};
  return map[v];
}

}  // namespace

std::vector<Regulation> build_regulation_table(const std::vector<pesdb::CompetitionRegulation>& regs,
                                               const std::vector<pesdb::Competition>& comps,
                                               const std::vector<pesdb::CompetitionKind>& kinds,
                                               const std::vector<pesdb::CompetitionEntry>& entries, const RegulationRules& rules) {
  std::map<int, const pesdb::Competition*> comp;  // by id; a later row of the same id replaces the earlier
  for (const auto& c : comps) comp[c.id] = &c;
  // CompetitionEntry rows by the 16-bit key (slot byte - 1) | comp << 8 (MSVC std::sort, as Pesdb_BuildEntryTable)
  struct E { uint16_t k; uint32_t team; int comp; };
  std::vector<E> ent;
  for (const auto& e : entries) ent.push_back({uint16_t((int(e.slot & 0xFF) - 1) | int(e.comp_id) << 8), e.team_id, int(e.comp_id)});
  pes::competition::msvc_sort(ent, [](const E& a, const E& b) { return a.k < b.k; });

  std::vector<const pesdb::CompetitionRegulation*> mains, kids;
  for (const auto& r : regs) (parent_of(r) == 0 ? mains : kids).push_back(&r);
  mains = sorted(mains);
  kids = sorted(kids);
  // main chain: next/prev ids of the sorted neighbours whose stage bits are non-zero
  std::map<int, std::pair<int, int>> chain;  // main id -> (next, prev)
  for (size_t i = 0; i < mains.size(); ++i) {
    const int prev = stage_of(*mains[i]) != 0 && i > 0 ? id_of(*mains[i - 1]) : -1;
    const int next = i + 1 < mains.size() && stage_of(*mains[i + 1]) != 0 ? id_of(*mains[i + 1]) : -1;
    chain[id_of(*mains[i])] = {next, prev};
  }
  std::map<int, const pesdb::CompetitionRegulation*> main_row;
  for (const auto* m : mains) main_row[id_of(*m)] = m;

  std::vector<Regulation> out;
  std::map<int, size_t> at;  // main id -> index in out
  auto parse = [&](const pesdb::CompetitionRegulation& r, const pesdb::CompetitionRegulation* parent) {
    const auto& f = r.raw;
    const uint32_t d8 = u32(f, 8), dc = u32(f, 0xC), d10 = u32(f, 0x10);
    const auto ci = comp.find(f[8]);
    static const std::array<uint8_t, pesdb::kCompetitionSize> none{};
    const auto& c = ci == comp.end() ? none : ci->second->raw;
    const uint32_t c0 = u32(c, 0), c4 = u32(c, 4);
    Regulation g;
    g.id = id_of(r);
    g.comp = f[8];
    uint32_t type = dc >> 12 & 0x3F;
    if (type >= 0x35) type = 0;
    if (!parent) {
      // teams: the previous main's when it is of the same competition, else the competition's entries
      if (!out.empty() && out.back().comp == g.comp) {
        g.teams = out.back().teams;
      } else {
        for (const E& e : ent)
          if (e.comp == g.comp && g.teams.size() < 48) g.teams.push_back(e.team < 0x40000 ? e.team << 14 : 0xFFFFFFFFu);
      }
      std::tie(g.next, g.prev) = chain[g.id];
      g.kind = kind_type(kinds, f[9], true);
      g.w230 = rules.pot_key[c4 >> 19 & 3];
    } else {
      g.parent = id_of(*parent);
      std::tie(g.next, g.prev) = chain[g.parent];
      g.kind = kind_type(kinds, parent->raw[9], false);
      if (type != 0)
        for (const auto& [from, to] : rules.child_type)
          if (from == type) { if (to != 0) type = to; break; }
      const auto p = at.find(g.parent);
      g.w230 = p == at.end() ? 0 : out[p->second].w230;
    }
    if (g.kind == 1) {
      g.link = u16_or_none(f, 4);
      g.below = u16_or_none(f, 0);
    }
    g.w2f4 = d10 >> 21 & 7;
    g.w2f8 = (d10 >> 5 & 0xF) < 9 ? d10 >> 5 & 0xF : 0;
    const uint32_t date = (d10 >> 9 & 7) < 5 ? d10 >> 9 & 7 : 0;
    g.w300 = rules.owner_word | (rules.w300_mid[d10 >> 30 & 1] & 7) << 16 | (rules.region[c[6] & 7] & 0xF) << 25 | date << 29;
    uint32_t mode = 0;  // w30c bits 17-20, from Competition.bin dword +4 bit 21 and the competition id
    if (c4 >> 21 & 1) {
      const uint8_t k = uint8_t(g.comp + 0x91);
      mode = k <= 14 && (0x4141u >> k & 1) ? 2 : 1;
    }
    g.w304 = (d8 >> 30 & 1) | (dc >> 30 & 1) << 1 | (dc >> 31) << 2 | (d10 >> 27 & 1) << 3 | (d10 >> 25 & 1) << 4 | (f[0x13] & 1u) << 5 |
             (d10 >> 26 & 1) << 6 | uint32_t((c4 >> 21 & 1) == 0) << 7 | (d10 >> 28 & 1) << 9 | (f[0xC] & 0x1Fu) << 10 |
             (dc >> 6 & 0x1F) << 15 | (dc >> 18 & 0xF) << 20 | (f[0x10] & 0x1Fu) << 24 | (d10 >> 15 & 3) << 30;
    g.w308 = 0xFFFF | uint32_t(g.teams.size()) << 16 | type << 23 | (d10 >> 12 & 7) << 29;
    const uint32_t c27 = (c0 >> 27) < 0x1D ? c0 >> 27 : 0;
    g.w30c = (f[0xB] & 0x3Fu) | c27 << 7 | (f[0xA] & 0xFu) << 13 | mode << 17 | (c4 >> 22 & 1) << 21;
    out.push_back(std::move(g));
  };
  for (const auto* m : mains) {
    parse(*m, nullptr);
    at[out.back().id] = out.size() - 1;
  }
  for (const auto* k : kids) {
    const auto p = main_row.find(parent_of(*k));
    if (p != main_row.end()) parse(*k, p->second);  // shortcut: a child of a missing main crashes the game; skipped here
  }
  pes::competition::msvc_sort(out, [](const Regulation& a, const Regulation& b) { return uint16_t(a.id) < uint16_t(b.id); });
  return out;
}

uint16_t regulation_ball(const std::vector<uint8_t>& ball_condition, const std::vector<uint8_t>& ball) {
  int id = -1;
  for (size_t i = 0; i + 8 <= ball_condition.size(); i += 8)
    if ((ball_condition[i + 4] & 0x3F) == 0x1A) id = ball_condition[i] | ball_condition[i + 1] << 8;
  if (id >= 0) return uint16_t(id);
  // shortcut: the game takes the loaded ball table's record 0, filled after a sort that is not read; we take the file's first record
  // (vanilla never gets here: BallCondition.bin has a 0x1A row). Read the sort if modded data without a 0x1A row matters.
  return ball.size() >= 2 ? uint16_t(ball[0] | ball[1] << 8) : 0;
}

}  // namespace pes::ml
