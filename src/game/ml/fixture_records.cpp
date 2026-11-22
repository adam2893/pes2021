#include "ml/fixture_records.h"

#include <algorithm>
#include <set>

#include "competition/fixtures.h"
#include "ml/season_detail.h"

namespace pes::ml {
using namespace season_detail;

namespace {
uint32_t index_of(const FixtureEntry& e) { return (e.word & 0x7C00000u) == 0x7C00000u ? 0xFFFFFFFFu : e.word >> 22 & 0x1F; }
// The +0xC word of entry `idx` of regulation `reg`, round `code` (the 0x37 case keeps bit 19 clear, as the game writes it).
uint32_t entry_word(int reg, uint32_t code, uint32_t idx) { return uint32_t(reg & 0xFFFF) | (code & 0x3F) << 16 | (idx & 0x1F) << 22; }
}  // namespace

FixtureRecords fixture_records(const World& w, const MlTables& t, const std::vector<int>& regs) {
  FixtureRecords R;
  const std::set<int> wanted(regs.begin(), regs.end());
  std::vector<const Match*> ms;
  for (const Match& m : w.matches) if (wanted.count(m.reg)) ms.push_back(&m);
  std::stable_sort(ms.begin(), ms.end(), [](const Match* a, const Match* b) { return a->record < b->record; });

  // Knockout bracket positions: the same knockout_matches call refile_regulation makes, in the same order as the regulation's records.
  std::map<int, std::vector<pes::competition::KnockoutMatch>> ko;
  std::map<int, size_t> ko_next;
  for (int r : regs) {
    const World::RegWords* rw = reg_of(w, r);
    const auto lt = w.reg_teams.find(r);
    if (!rw || rw->type != 3 || lt == w.reg_teams.end()) continue;
    std::vector<int32_t> none;
    const auto by = t.bye_tables.find(uint32_t(lt->second.size()));
    const auto& bye = by != t.bye_tables.end() ? by->second : none;
    const uint32_t type = uint32_t(rw->type), mode = rw->w300 >> 29, entrants = rw->w308 >> 16 & 0x7F;
    ko[r] = pes::competition::knockout_matches(lt->second, bye, [&](uint32_t rc) { return pes::competition::knockout_single_leg(type, mode, entrants, rc); });
  }

  std::map<std::pair<int, uint32_t>, size_t> rec_of;
  for (const Match* m : ms) {
    const World::RegWords* rw = reg_of(w, m->reg);
    if (!rw || (rw->type != 1 && rw->type != 3)) continue;
    const uint32_t code = uint32_t(m->round) & 0x3F;
    const auto key = std::pair{m->reg, code};
    auto it = rec_of.find(key);
    if (it == rec_of.end()) {  // Competition_FixtureRecord_Allocate
      it = rec_of.emplace(key, R.records.size()).first;
      R.records.push_back({m->reg, code, {}});
      R.round_index[m->reg].push_back(uint32_t(it->second));
    }
    FixtureRecord& fr = R.records[it->second];
    const uint16_t id = uint16_t(m->record);
    if (rw->type == 1) {
      // EmitLeague: the entry of the same pair in either order, else the next free one; mode 2.
      FixtureEntry* e = nullptr;
      for (FixtureEntry& x : fr.entries)
        if ((x.home == m->home && x.away == m->away) || (x.home == m->away && x.away == m->home)) { e = &x; break; }
      if (!e) {
        if (fr.entries.size() >= 16) continue;  // the game drops the overflow
        fr.entries.push_back({m->home, m->away, 0xFFFF, 0xFFFF, entry_word(m->reg, code, uint32_t(fr.entries.size())), {}});
        fr.entries.back().link = {0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu};
        e = &fr.entries.back();
      }
      e->id8 = id;
      e->id10 = 0xFFFF;
    } else {
      // EmitTie: the entry of the tie's bracket position, else the next free one (its sides set when new); the id by leg.
      auto& v = ko[m->reg];
      size_t& n = ko_next[m->reg];
      if (n >= v.size()) continue;
      const auto& k = v[n++];
      FixtureEntry* e = nullptr;
      for (FixtureEntry& x : fr.entries) if (index_of(x) == k.tie) { e = &x; break; }
      if (!e) {
        if (fr.entries.size() >= 16) continue;
        fr.entries.push_back({m->home, m->away, 0xFFFF, 0xFFFF, entry_word(m->reg, code, k.tie), {}});
        fr.entries.back().link = {0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu};
        e = &fr.entries.back();
      }
      if (k.kind == 1) e->id10 = id;
      else { e->id8 = id; if (k.kind == 2) e->id10 = 0xFFFF; }
    }
  }

  // Competition_Knockout_LinkRounds, per knockout regulation in +0x88 order.
  for (const auto& [reg, list] : R.round_index) {
    const World::RegWords* rw = reg_of(w, reg);
    if (!rw || rw->type != 3) continue;
    for (size_t a = 0; a < list.size(); ++a)
      for (FixtureEntry& e : R.records[list[a]].entries) {
        const uint32_t i = index_of(e);
        bool found = false;
        for (size_t b = a + 1; b < list.size() && !found; ++b)
          for (FixtureEntry& x : R.records[list[b]].entries)
            if (index_of(x) == (i >> 1)) {
              e.link[0] = x.word & 0x07FFFFFFu;
              x.link[(i & 1) ? 3 : 2] = e.word & 0x07FFFFFFu;
              found = true;
              break;
            }
      }
  }
  return R;
}

std::map<uint32_t, std::vector<int>> team_competitions(const World& w, const std::vector<int>& entered) {
  auto listed = [&](int id) {  // 0x141548510
    const World::RegWords* rw = reg_of(w, id);
    if (!rw) return false;
    if (rw->type == 1 || rw->type == 5 || rw->type == 6 || id == 9 || id == 41 || id == 77 || id == 104) return true;
    for (const auto& [c, cw] : w.reg_words) if (c != id && cw.w76 == id) return false;  // Competition_Regulation_GetChildIds non-empty
    return !(rw->type == 4 && rw->w230 == 0);
  };
  std::map<uint32_t, std::vector<int>> out;
  for (int id : entered) {
    const auto lt = w.reg_teams.find(id);
    if (lt == w.reg_teams.end() || !listed(id)) continue;
    for (uint32_t h : lt->second) {
      if (h == kInv) continue;
      auto& v = out[h];
      if (v.size() < 15 && std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id);
    }
  }
  return out;
}

std::vector<int> entered_competitions(const std::vector<int>& entered) {
  std::vector<int> v;
  for (int id : entered) if (v.size() < 200 && std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id);
  return v;
}

}  // namespace pes::ml

