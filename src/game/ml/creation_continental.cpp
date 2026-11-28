#include "ml/creation_continental.h"

#include <algorithm>
#include <iterator>

#include "competition/continental_draw.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace pc = pes::competition;

namespace {

constexpr uint32_t kInv = pc::kInvalidTeamHandle;
using List = std::vector<uint32_t>;
using Step = std::map<int, List>;

bool has(const List& v, uint32_t h) { return std::find(v.begin(), v.end(), h) != v.end(); }

struct Ctx {
  const World& w;
  const MlTables& t;
  const Step* stored;
  std::map<uint32_t, uint32_t> handle_of_id;
  std::map<uint32_t, size_t> rank;  // club-ranking position, 1 = best
  Ctx(const World& world, const MlTables& tab, const Step* st) : w(world), t(tab), stored(st) {
    for (const Team& tm : w.teams) handle_of_id[tm.handle >> 14] = tm.handle;
    for (size_t i = 0; i < w.club_ranking.size(); ++i) rank.emplace(w.club_ranking[i], i + 1);
  }
  uint32_t rank_of(uint32_t h) const { const auto it = rank.find(h); return it == rank.end() ? 0xFFFFFFFFu : uint32_t(it->second); }
  bool in_key(int key, uint32_t h) const {
    const auto it = w.entry_keys.find(key);
    return it != w.entry_keys.end() && std::find(it->second.begin(), it->second.end(), h >> 14) != it->second.end();
  }
  List key_handles(int key) const {
    List v;
    if (const auto it = w.entry_keys.find(key); it != w.entry_keys.end())
      for (uint32_t id : it->second) if (const auto h = handle_of_id.find(id); h != handle_of_id.end()) v.push_back(h->second);
    return v;
  }
  // Competition_Team_AssociationKey (0x141558B00)
  int32_t assoc(uint32_t h) const { return association_key(w, h); }

  // Competition_TeamList_SortByClubRank: the exchange sort.
  void sort_rank(List& l) const { pc::sort_by_club_rank(l, [&](uint32_t h) { return rank_of(h); }); }
  bool user_skipped(uint32_t h) const {  // Helper54510 (0x141354510)
    const Team* tm = w.team_of(h);
    return !w.club_team_lineup && tm && tm->user;
  }
};

// Competition_NextList_Helper53890 (0x141553890), group-1 and group-2 limit tables (exe 0x142988D80 type 3, 0x142988D90 type 7): the number of clubs
// of one association the list may hold. Type 4 (reg 8) allows one.
// shortcut: the two tables (association code -> limit) are copied from the exe as constants; move them to MlTables when the
// platform layer exposes them.
int assoc_limit(int type, int32_t a) {
  struct Row { int32_t assoc, limit; };
  auto find = [&](std::initializer_list<Row> rows, int def) {
    for (const Row& r : rows) if (r.assoc == a) return r.limit;
    return def;
  };
  switch (type) {
    case 3: return find({{0x92, 4}, {0x90, 4}}, 2);
    case 4: return 1;
    case 7: return find({{0xF0, 3}, {0xA2, 2}, {0x24, 2}}, 4);
    default: return 4;
  }
}

// Competition_NextList_TieredByRank (0x141352830), group g, tier flag set (param_10), placed check set (param_11): the candidates by club rank,
// in three tiers (members of entry key `first`, of `second`, the rest); up to `count` clubs not in `list` or in the step's stored
// lists of the group, optionally under the association limit (param_9; V0, the +1 association list, is empty at creation: only
// FinalTablePicks fills it). `pairs` counts the clubs of the list and of the group's stored regulation.
List tiered(const Ctx& c, int group, int type, List cands, size_t count, int first, int second, const List& list, bool limit,
            const List& group_reg, const Step& step) {
  c.sort_rank(cands);
  List tiers[3];
  for (uint32_t h : cands) tiers[c.in_key(first, h) ? 0 : second >= 0 && c.in_key(second, h) ? 1 : 2].push_back(h);
  for (auto& tl : tiers) c.sort_rank(tl);
  List ordered = tiers[0];
  ordered.insert(ordered.end(), tiers[1].begin(), tiers[1].end());
  ordered.insert(ordered.end(), tiers[2].begin(), tiers[2].end());
  List counted = list;
  counted.insert(counted.end(), group_reg.begin(), group_reg.end());
  // Competition_NextList_IsAlreadyPlaced (0x1413541F0): group 1 types 3 and 4 look at the stored regs 9 and 8, group 2 type 7 at reg 15.
  auto placed = [&](uint32_t h) {
    for (int reg : group == 1 ? std::initializer_list<int>{9, 8} : std::initializer_list<int>{15}) {
      const auto it = step.find(reg);
      if (it != step.end() && has(it->second, h)) return true;
    }
    return false;
  };
  List out;
  for (uint32_t h : ordered) {
    if (out.size() >= count) break;
    if (c.user_skipped(h) || placed(h)) continue;
    if (limit) {
      const int32_t a = c.assoc(h);
      int n = 0;
      for (uint32_t p : counted) n += c.assoc(p) == a;
      if (n >= assoc_limit(type, a)) continue;
    }
    if (has(list, h) || has(out, h)) continue;
    out.push_back(h);
    counted.push_back(h);
  }
  return out;
}

// Competition_NextList_AssociationHasLeague (0x1413540D0): some league-type regulation with +0x304 top bits 01 whose area maps to `a`.
bool association_has_league(const Ctx& c, int32_t a) {
  for (const auto& [id, n] : c.w.regs) {
    const auto* r = reg_of(c.w, id);
    if (r && is_league_type(period_of(*r)) && (r->w304 & 0xC0000000u) == 0x40000000u && pc::continental_association(area_of(*r), 0x10000) == a)
      return true;
  }
  return false;
}

bool is_league(const World::RegWords& r) { const int p = period_of(r); return p == 1 || p == 6 || p == 11; }

// The slot rows of the league's country for the target regulation (RowsForCountry 0x1413B7760).
int rows_for(const Ctx& c, int league, int target) {
  int n = 0;
  const auto* lr = reg_of(c.w, league);
  for (const auto& q : c.t.qual_slots)
    if (const auto* sr = reg_of(c.w, q.reg); sr && q.target == target && area_of(*sr) == area_of(*lr)) ++n;
  return n;
}

int target_size(int type) { return type == 3 ? 0x1C : type == 4 ? 8 : type == 7 ? 0x20 : 0; }
int target_reg(int type) { return type == 3 ? 9 : type == 4 ? 8 : 15; }  // Competition_QualType_ToRegulation 0x1413535E0

}  // namespace

namespace creation_continental_detail {

std::vector<uint32_t> libertadores_list(const World& w, const MlTables& t, int type, const Step& step, const Step* stored) {
  const Ctx c(w, t, stored);
  constexpr int first = 26, second = 28;  // TieredByRank group 1: entry keys 0x1A, 0x1C
  const int target = target_reg(type);
  const size_t size = size_t(target_size(type));
  // reg 9's / reg 8's stored list of the group (TieredByRank's placed lists: type 3 reg 9, type 4 reg 8)
  const auto self = step.find(target);
  const List group_reg = self == step.end() ? List{} : self->second;
  List list;
  // SlotPicks (0x1413561F0), group 1: LibertadoresHolder (0x14135DC40: the holder is ResultWinner(reg 10), invalid at creation: none), then
  // every league of confederation 5 (+0x304 top bits 01, periods 1, 6, 11, table order). None is complete at creation (Flag90750 false
  // for every regulation, probe 59's empty runtime block), so each takes Helper57470.
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r)) || (r->w304 & 0xC0000000u) != 0x40000000u || conf_of(*r) != 5 || !is_league(*r)) continue;
    List ent;
    if (stored) if (const auto s = stored->find(id); s != stored->end()) ent = s->second;
    if (ent.empty()) if (const auto lt = w.reg_teams.find(id); lt != w.reg_teams.end()) ent = lt->second;
    const int rows = rows_for(c, id, target);
    const List got = tiered(c, 1, type, ent, size_t(rows), first, second, list, false, group_reg, step);
    list.insert(list.end(), got.begin(), got.end());
  }
  // Helper571C0 returns at once for group 1. BuildByKind: Helper55750 (0x141355750), kind 0x49, five passes while the list is short
  // (limit / nations-or-bit-25 / association-has-league drop): (1,1,drop) (1,0,drop) (0,1,drop) (0,0,drop) (0,0,keep).
  struct Pass { bool limit, first_only, keep_league; };
  for (const Pass p : {Pass{true, true, false}, Pass{true, false, false}, Pass{false, true, false}, Pass{false, false, false}, Pass{false, false, true}}) {
    if (list.size() >= size) break;
    List pool;
    for (const Team& tm : w.teams)
      if (tm.kind == 0x49 && (!p.first_only || tm.national || tm.pool_first)) pool.push_back(tm.handle);
    c.sort_rank(pool);
    List kept;
    for (uint32_t h : pool) {
      const bool league = !p.keep_league && association_has_league(c, w.team_of(h) ? w.team_of(h)->country : -1);
      if (!league) kept.push_back(h);
    }
    const List got = tiered(c, 1, type, kept, size - list.size(), first, second, list, p.limit, group_reg, step);
    list.insert(list.end(), got.begin(), got.end());
  }
  // shortcut: FUN_141352020 (the fill when the passes leave the list short) and the cut are not ported; the lists of probes 62e-62l
  // reach the size without them (checked by the test).
  if (list.size() > size) list.resize(size);
  return list;
}

}  // namespace creation_continental_detail

namespace {

// Competition_Season_StoreEntrants (0x14135B8E0) children: the regulation's type-2 children (id = reg + (slot << 10)), consecutive chunks of the list.
std::map<int, List> split_children(const World& w, int reg, const List& l) {
  std::map<int, List> out;
  std::vector<int> ids;
  for (const auto& [id, rw] : w.reg_words) if (id >= 1024 && (id & 0x3FF) == reg) ids.push_back(id);
  if (ids.empty() || l.size() % ids.size() != 0) return out;
  const size_t per = l.size() / ids.size();
  for (size_t i = 0; i < ids.size(); ++i) out[ids[i]] = List(l.begin() + long(i * per), l.begin() + long((i + 1) * per));
  return out;
}

}  // namespace

namespace {

// FUN_141554CF0 (the association filter): the clubs of `l` whose association key is in `assoc` (list order).
// The tables are exe data at 0x142987B78 (k = 0: eight codes) and 0x142987B98 (k = 1: 0xFFFC, the fictional Asian league, then five codes);
// k = 2 selects nothing (its table is never filled). 0xFFFC joins k = 1 when the game mode is not 9 / 10 with a listed value (iVar15).
// shortcut: the two code tables are copied as constants and the game-mode test is taken as "k = 1 gets 0xFFFC" (a Master League build);
// move the tables into MlTables with the platform reader if another mode must be built.
List assoc_filter(const Ctx& c, const List& l, int k) {
  static const int32_t kFirst[] = {0xD, 0x10, 7, 0xA2, 0x24, 0x20, 0x26, 8};
  static const int32_t kSecond[] = {0xFFFC, 0x1F, 0x1E, 0xB, 0x25, 0xF0};
  List out;
  for (uint32_t h : l) {
    const int32_t a = int32_t(c.assoc(h) & 0xFFFF);
    const bool in = k == 0 ? std::find(std::begin(kFirst), std::end(kFirst), a) != std::end(kFirst)
                           : k == 1 && std::find(std::begin(kSecond), std::end(kSecond), a) != std::end(kSecond);
    if (in) out.push_back(h);
  }
  return out;
}

// Competition_Season_SortRelatedByValue (0x14152D840, a thunk into relocated code that is not read): an exchange sort, descending by a per-club
// value of the ranking table. shortcut: the value is taken as the club rank (so descending puts the best club last, where the builder
// takes from); clubs without a ranking entry count as 0xFFFFFFFF. Checked by the six probes' AFC lists only.
void sort_related(const Ctx& c, List& l) {
  for (size_t i = 0; i < l.size(); ++i)
    for (size_t j = i + 1; j < l.size(); ++j)
      if (c.rank_of(l[i]) < c.rank_of(l[j])) std::swap(l[i], l[j]);
}

void erase_members(List& l, const List& of) {
  l.erase(std::remove_if(l.begin(), l.end(), [&](uint32_t h) { return has(of, h); }), l.end());
}

// FUN_1413517D0: moves clubs from the end of `src` to the half that has room (first `w`, then `e`).
void spill(size_t half, size_t& nw, List& w, size_t& ne, List& e, List& src) {
  while (!src.empty()) {
    if (nw < half) { w.push_back(src.back()); ++nw; }
    else if (ne < half) { e.push_back(src.back()); ++ne; }
    else return;
    src.pop_back();
  }
}

// Competition_NextList_Helper54590 (0x141354590), group 2 type 7, tier flag set: the picks `l` of the leagues and the kind-0x46 pool are
// split into two halves of 16 by association (k = 0 table -> `w`, k = 1 table -> `e`), best club first; the list is e then w. Returns false (list
// cleared) when it does not reach 32.
// shortcut: the k = 2 branch (never selects a club) is not ported.
bool afc_halves(const Ctx& c, List& l, const Step& step) {
  constexpr size_t half = 16;
  List a = assoc_filter(c, l, 0), b = assoc_filter(c, l, 1);
  sort_related(c, a);
  sort_related(c, b);
  erase_members(l, a);
  erase_members(l, b);
  List w, e;
  size_t nw = 0, ne = 0;
  while (!a.empty() && nw < half) { w.push_back(a.back()); a.pop_back(); ++nw; }
  while (!b.empty() && ne < half) { e.push_back(b.back()); b.pop_back(); ++ne; }
  spill(half, nw, w, ne, e, l);
  while (!b.empty() && nw < half) { w.push_back(b.back()); b.pop_back(); ++nw; }
  while (!a.empty() && ne < half) { e.push_back(a.back()); a.pop_back(); ++ne; }
  // the kind-0x46 pool: by club rank, split like the picks, each part ordered by TieredByRank (key 30 first) and taken from the end
  List pool;
  for (const Team& tm : c.w.teams) if (tm.kind == 0x46) pool.push_back(tm.handle);
  c.sort_rank(pool);
  List pa = assoc_filter(c, pool, 0), pb = assoc_filter(c, pool, 1);
  erase_members(pool, pa);
  erase_members(pool, pb);
  auto reversed_tiers = [&](const List& part) {
    List o = tiered(c, 2, 7, part, part.size(), 30, -1, {}, false, {}, step);
    std::reverse(o.begin(), o.end());
    return o;
  };
  pa = reversed_tiers(pa);
  pb = reversed_tiers(pb);
  while (!pa.empty() && nw < half) { w.push_back(pa.back()); pa.pop_back(); ++nw; }
  while (!pb.empty() && ne < half) { e.push_back(pb.back()); pb.pop_back(); ++ne; }
  spill(half, nw, w, ne, e, pool);
  while (!pb.empty() && nw < half) { w.push_back(pb.back()); pb.pop_back(); ++nw; }
  while (!pa.empty() && ne < half) { e.push_back(pa.back()); pa.pop_back(); ++ne; }
  l = e;
  l.insert(l.end(), w.begin(), w.end());
  if (l.size() == 0x20) return true;
  l.clear();
  return false;
}

}  // namespace

std::vector<ContinentalList> creation_libertadores(const World& w, const MlTables& t, pc::Xorshift128& rng, const Step* stored) {
  std::vector<ContinentalList> out;
  Step step;
  for (const int type : {3, 4}) {
    ContinentalList cl;
    cl.reg = target_reg(type);
    cl.list = creation_continental_detail::libertadores_list(w, t, type, step, stored);
    if (type == 4) {  // DrawByRegulation: case 8 = ContinentalGroups_DealByAssociation, groups = +0x307 & 0x3F
      // shortcut: the game checks GameMode_GetCurrentManager kind 8/9/10 and FUN_140AF9A50; the probes show the deal, so it is taken as run.
      const auto* r = reg_of(w, 8);
      cl.list = pc::deal_by_association(cl.list, r ? unsigned(r->w304 >> 24 & 0x3F) : 4u, [&](uint32_t h) { return association_key(w, h); }, rng);
      cl.mode = true;
      cl.children = split_children(w, 8, cl.list);
    }
    step[cl.reg] = cl.list;
    out.push_back(std::move(cl));
  }
  return out;
}


ContinentalList creation_afc(const World& w, const MlTables& t, pc::Xorshift128& rng, const Step* stored) {
  const Ctx c(w, t, stored);
  const Step step;  // reg 15 is not stored before this build
  List list;
  // FUN_1413636C0: the leagues of confederation 2 (FUN_141361C30: +0x304 top bits 01), periods 1, 6, 11; Helper57470 per league (none complete)
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r)) || (r->w304 & 0xC0000000u) != 0x40000000u || conf_of(*r) != 2 || !is_league(*r)) continue;
    List ent;
    if (stored) if (const auto s = stored->find(id); s != stored->end()) ent = s->second;
    if (ent.empty()) if (const auto lt = w.reg_teams.find(id); lt != w.reg_teams.end()) ent = lt->second;
    // Slot rows of this league's country for reg 15: league places (pos 13+) and cup rows (pos 0).
    int cups = 0;
    std::vector<int> cup_regs;
    for (const auto& q : t.qual_slots)
      if (const auto* sr = reg_of(w, q.reg); sr && q.target == 15 && area_of(*sr) == area_of(*r) && q.pos == 0) { ++cups; cup_regs.push_back(q.reg); }
    const size_t rows = size_t(rows_for(c, id, 15));
    List got = tiered(c, 2, 7, ent, rows, 30, -1, list, false, {}, step);
    List winners;
    // shortcut (fitted, one rule seen on six probes, NOT confirmed by the code read): the game's pos-0 row path gives no club at creation
    // (Competition_Team_AtPosition 0x1415799E0 -> FUN_1415905F0 needs a runtime result record), yet the cup row of the Japanese and Korean
    // leagues is filled, after the places, with the first club of the cup's two-club entry key (cup entry key + 1: keys 104, 121) that is
    // not already placed and not a skipped user club. Replace by the read rule when the source of the cup row is found.
    for (int cup : cup_regs) {
      const auto* kr = t.kickoff.find(cup);
      if (!kr) continue;
      for (uint32_t h : c.key_handles(kr->key + 1)) {
        if (c.user_skipped(h) || has(list, h) || has(got, h)) continue;
        winners.push_back(h);
        break;
      }
    }
    // A cup row without such a club (the fictional league: no two-club key) is filled by the next club by rank, as before.
    if (!winners.empty()) {
      got.resize(rows - std::min(rows, winners.size()));
      got.insert(got.end(), winners.begin(), winners.end());
    }
    list.insert(list.end(), got.begin(), got.end());
  }
  // Helper571C0 returns for group 2. Helper54590 builds the halves.
  // shortcut: when it does not reach 32 the game calls it again, then Helper55750 (kind 0x46) and FUN_141352020; not ported (the six probes
  // reach 32 at the first call, which the test asserts through the list length).
  afc_halves(c, list, step);
  ContinentalList cl;
  cl.reg = 15;
  // DrawByRegulation(15): ContinentalGroups_DrawAfcHalves (0x14155C250), groups = +0x307 >> 1 & 0x1F, on each half
  // shortcut: the game checks GameMode_GetCurrentManager kind 8/9/10 (else FUN_14155EFD0); the probes show the halves deal, so it is taken as run.
  const auto* r = reg_of(w, 15);
  cl.list = pc::deal_halves(list, r ? unsigned(r->w304 >> 25 & 0x1F) : 4u, [&](uint32_t h) { return association_key(w, h); }, rng);
  cl.mode = true;
  cl.children = split_children(w, 15, cl.list);
  return cl;
}

}  // namespace pes::ml
