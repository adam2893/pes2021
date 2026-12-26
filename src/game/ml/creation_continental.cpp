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
  std::map<uint32_t, uint32_t> handle_of_id;
  std::map<uint32_t, size_t> rank;  // club-ranking position, 1 = best
  const Step& step;  // the lists this build has stored, by regulation
  Ctx(const World& world, const MlTables& tab, const Step& st) : w(world), t(tab), step(st) {
    for (const Team& tm : w.teams) handle_of_id[tm.handle >> 14] = tm.handle;
    for (size_t i = 0; i < w.club_ranking.size(); ++i) rank.emplace(w.club_ranking[i], i + 1);
  }
  uint32_t rank_of(uint32_t h) const { const auto it = rank.find(h); return it == rank.end() ? 0xFFFFFFFFu : uint32_t(it->second); }
  // TieredByRank's tier lists come from Competition_Entries_CollectHandles mode 2 (0x141519300): each entry's id and its base id
  // (Team_IdFromHandle, id & 0x23FFF), so a club whose variant (id | 0x10000) is in the key is in the tier (key 30 holds the AFC
  // variants of J1 and K League clubs; probes 62e/62g/62i-62l, under pesemu: private-reference/k9/afc_cuprow).
  bool in_key(int key, uint32_t h) const {
    const auto it = w.entry_keys.find(key);
    if (it == w.entry_keys.end()) return false;
    for (uint32_t id : it->second)
      if (id == h >> 14 || (id & 0x23FFFu) == h >> 14) return true;
    return false;
  }
  List key_handles(int key) const {
    List v;
    if (const auto it = w.entry_keys.find(key); it != w.entry_keys.end())
      for (uint32_t id : it->second) if (const auto h = handle_of_id.find(id); h != handle_of_id.end()) v.push_back(h->second);
    return v;
  }
  // Competition_Season_GetEntrantTeams, as Helper57470 reads a league: the step's list, else the live one.
  List entrants(int reg) const {
    if (const auto it = step.find(reg); it != step.end() && !it->second.empty()) return it->second;
    const auto it = w.reg_teams.find(reg);
    return it == w.reg_teams.end() ? List{} : it->second;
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

// The three confederations of Competition_NextList_BuildByKind (0x141355C90) by qual type (Competition_QualType_ToRegulation 0x1413535E0): types 0, 1, 2
// (regs 3, 2, 5) are group 0, types 3, 4 (regs 9, 8) group 1, type 7 (reg 15) group 2.
int group_of(int type) { return type <= 2 ? 0 : type <= 4 ? 1 : 2; }
int target_reg(int type) { static constexpr int kReg[] = {3, 2, 5, 9, 8, -1, -1, 15}; return kReg[type]; }
size_t target_size(int type) { static constexpr size_t kSize[] = {24, 16, 40, 28, 8, 0, 0, 32}; return kSize[type]; }
int pool_kind(int group) { return group == 0 ? 0x45 : group == 1 ? 0x49 : 0x46; }
int confederation(int group) { return group == 0 ? 1 : group == 1 ? 5 : 2; }
// TieredByRank's tier entry keys (first, second; -1 none).
std::pair<int, int> tier_keys(int type) {
  if (group_of(type) == 0) return type == 2 ? std::pair{24, 23} : std::pair{23, 24};
  return group_of(type) == 1 ? std::pair{26, 28} : std::pair{30, -1};
}

// Competition_NextList_Helper53890 (0x141553890): true when a list holding `n` clubs of association `a` may take no further one. The tables (association
// code, limit) are exe data: type 0 0x142988D00 (less one outside game kind 7), type 2 0x142988D30, type 3 0x142988D80, type 7 0x142988D90.
// Type 1 counts from the clubs present, so only its cap of four remains. The "+1 association" list of the slot picks is empty for group 0.
// shortcut: the tables are copied from the exe as constants; move them to MlTables when the platform layer exposes them.
bool assoc_limit_reached(int type, int32_t a, int n) {
  struct Row { int32_t assoc, limit; };
  auto find = [&](std::initializer_list<Row> rows, int def) {
    for (const Row& r : rows) if (r.assoc == (a & 0xFFFF)) return r.limit;
    return def;
  };
  switch (type) {
    case 0: return n >= find({{0xCC, 4}, {0xEC, 4}, {0xD2, 4}, {0xFFFE, 4}, {0xD7, 3}, {0xE4, 3}}, 2) - 1;
    case 2:
      return n >= find({{0xCC, 4}, {0xEC, 4}, {0xD2, 4}, {0xFFFE, 5}, {0xD7, 4}, {0xE4, 5}, {0xD0, 5}, {0xE0, 5}, {0xE6, 4}, {0xEF, 4}}, 3);
    case 3: return n >= find({{0x92, 4}, {0x90, 4}}, 2);
    case 4: return n >= 1;
    case 7: return n >= find({{0xF0, 3}, {0xA2, 2}, {0x24, 2}}, 4);
    default: return n >= 4;
  }
}

// Competition_NextList_IsAlreadyPlaced (0x1413541F0): the lists this build has stored for the group's regulations.
bool already_placed(const Ctx& c, int group, uint32_t h) {
  for (int reg : group == 0 ? std::initializer_list<int>{3, 2, 5} : group == 1 ? std::initializer_list<int>{9, 8} : std::initializer_list<int>{15}) {
    const auto it = c.step.find(reg);
    if (it != c.step.end() && has(it->second, h)) return true;
  }
  return false;
}

// Competition_NextList_TieredByRank (0x141352830) with the placed check (param_11): the candidates by club rank, with `tiers` (param_10) in three tiers
// (members of the type's two entry keys, the rest) and without a user club of an original line-up; up to `count` clubs not in `list` or in the step's
// stored lists of the group, with `limit` (param_9) under the association limit over the list and the step's stored lists of the type.
List tiered(const Ctx& c, int type, List cands, size_t count, const List& list, bool limit, bool tiers) {
  const int group = group_of(type);
  const auto [first, second] = tier_keys(type);
  c.sort_rank(cands);
  if (tiers) {
    List part[3];
    for (uint32_t h : cands) part[c.in_key(first, h) ? 0 : second >= 0 && c.in_key(second, h) ? 1 : 2].push_back(h);
    cands.clear();
    for (List& p : part) {
      c.sort_rank(p);
      cands.insert(cands.end(), p.begin(), p.end());
    }
  }
  List counted = list;
  for (int reg : type <= 1 ? std::initializer_list<int>{3, 2} : std::initializer_list<int>{target_reg(type)})
    if (const auto it = c.step.find(reg); it != c.step.end()) counted.insert(counted.end(), it->second.begin(), it->second.end());
  List out;
  for (uint32_t h : cands) {
    if (out.size() >= count) break;
    if ((tiers && c.user_skipped(h)) || already_placed(c, group, h)) continue;
    if (limit) {
      const int32_t a = c.assoc(h);
      if (assoc_limit_reached(type, a, int(std::count_if(counted.begin(), counted.end(), [&](uint32_t p) { return c.assoc(p) == a; })))) continue;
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
  for (const auto& q : c.t.competitions.qual_slots)
    if (const auto* sr = reg_of(c.w, q.reg); sr && q.target == target && area_of(*sr) == area_of(*lr)) ++n;
  return n;
}

// Competition_NextList_Helper55750 (0x141355750): the clubs of the group's pool kind by club rank, with `first_only` national sides and those with team
// +0x420 bit 25 only, without the clubs whose association has a league unless `keep_league`; then TieredByRank up to the type's size.
struct PoolPass { bool limit, first_only, keep_league; };
void pool_pass(const Ctx& c, int type, bool tiers, const PoolPass& p, List& list) {
  if (list.size() >= target_size(type)) return;
  List pool;
  for (const Team& tm : c.w.teams)
    if (tm.kind == pool_kind(group_of(type)) && (!p.first_only || tm.national || tm.pool_first)) pool.push_back(tm.handle);
  c.sort_rank(pool);
  if (!p.keep_league)
    std::erase_if(pool, [&](uint32_t h) { return association_has_league(c, c.w.team_of(h)->country); });
  const List got = tiered(c, type, pool, target_size(type) - list.size(), list, p.limit, tiers);
  list.insert(list.end(), got.begin(), got.end());
}

// Competition_NextList_FillFromLeagues (0x141352020) when the passes leave the list short: every club of the confederation's league regulations (Competition_LeagueRegulationList order; the live list,
// then the list this build has stored), without national sides, the user's club and the clubs already placed, by club rank up to the type's size.
void fill_from_leagues(const Ctx& c, int type, List& list) {
  const int group = group_of(type);
  List cand;
  auto offer = [&](const List& l) {
    for (uint32_t h : l) {
      const Team* tm = c.w.team_of(h);
      if (tm && !tm->non_club && !tm->user && !has(list, h) && !has(cand, h) && !already_placed(c, group, h)) cand.push_back(h);
    }
  };
  for (const auto& [id, n] : c.w.regs) {
    const auto* r = reg_of(c.w, id);
    if (!r || !is_league_type(period_of(*r)) || conf_of(*r) != confederation(group)) continue;
    if (const auto it = c.w.reg_teams.find(id); it != c.w.reg_teams.end()) offer(it->second);
    if (const auto it = c.step.find(id); it != c.step.end()) offer(it->second);
  }
  c.sort_rank(cand);
  for (uint32_t h : cand) {
    if (list.size() >= target_size(type)) break;
    list.push_back(h);
  }
}

}  // namespace

void complete_continental_list(const World& w, const MlTables& t, int type, bool tiers, const std::map<int, std::vector<uint32_t>>& step,
                               std::vector<uint32_t>& list) {
  const Ctx c(w, t, step);
  for (const PoolPass& p : {PoolPass{true, true, false}, PoolPass{true, false, false}, PoolPass{false, true, false}, PoolPass{false, false, false},
                            PoolPass{false, false, true}})
    pool_pass(c, type, tiers, p, list);
  if (list.size() < target_size(type)) fill_from_leagues(c, type, list);
  if (list.size() > target_size(type)) list.resize(target_size(type));
}

std::vector<uint32_t> unplayed_league_picks(const World& w, const MlTables& t, int league, int type, const std::map<int, std::vector<uint32_t>>& step,
                                            const std::vector<uint32_t>& list) {
  const Ctx c(w, t, step);
  return tiered(c, type, c.entrants(league), size_t(rows_for(c, league, target_reg(type))), list, false, true);
}

namespace creation_continental_detail {

std::vector<uint32_t> libertadores_list(const World& w, const MlTables& t, int type, const Step& step) {
  List list;
  // SlotPicks (0x1413561F0), group 1: LibertadoresHolder (0x14135DC40: the holder is ResultWinner(reg 10), invalid at creation: none), then
  // every league of confederation 5 (+0x304 top bits 01, periods 1, 6, 11, table order). None is complete at creation (Flag90750 false
  // for every regulation, probe 59's empty runtime block), so each takes Helper57470.
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r)) || (r->w304 & 0xC0000000u) != 0x40000000u || conf_of(*r) != 5 || !is_league(*r)) continue;
    const List got = unplayed_league_picks(w, t, id, type, step, list);
    list.insert(list.end(), got.begin(), got.end());
  }
  // Helper571C0 returns at once for group 1.
  complete_continental_list(w, t, type, true, step, list);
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

// Competition_Season_SortRelatedByValue (0x14152D840 -> the relocated ordinary body 0x144ADF700, read 2026-11-29): an exchange sort, swapping
// when value(i) < value(j), value = the club-ranking entry's +4 word (equal to the position, 1 = best, on all 555 entries of probes 38, 40
// and 62), 0xFFFFFFFF without an entry; so the best club ends last, where the builder takes from.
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

// Competition_NextList_SplitWestEast (0x141354590), group 2 type 7, tier flag set: the picks `l` of the leagues and the kind-0x46 pool are
// split into two halves of 16 by association (k = 0 table -> `w`, k = 1 table -> `e`), best club first; the list is e then w. Returns false (list
// cleared) when it does not reach 32.
// shortcut: the k = 2 branch (never selects a club) is not ported.
bool afc_halves(const Ctx& c, List& l, bool tiers) {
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
    List o = tiered(c, 7, part, part.size(), {}, false, tiers);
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

void complete_afc_list(const World& w, const MlTables& t, bool tiers, const std::map<int, std::vector<uint32_t>>& step, std::vector<uint32_t>& list) {
  const Ctx c(w, t, step);
  if (!afc_halves(c, list, tiers) && !afc_halves(c, list, tiers))
    for (const PoolPass& p : {PoolPass{false, true, false}, PoolPass{false, false, false}, PoolPass{false, false, true}}) pool_pass(c, 7, tiers, p, list);
  if (list.size() < target_size(7)) fill_from_leagues(c, 7, list);
  if (list.size() > target_size(7)) list.resize(target_size(7));
}

std::vector<ContinentalList> creation_libertadores(const World& w, const MlTables& t, pc::Xorshift128& rng, const Step* stored) {
  std::vector<ContinentalList> out;
  Step step = stored ? *stored : Step{};
  for (const int type : {3, 4}) {
    ContinentalList cl;
    cl.reg = target_reg(type);
    cl.list = creation_continental_detail::libertadores_list(w, t, type, step);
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
  const Step step = stored ? *stored : Step{};
  List list;
  // FUN_1413636C0: the leagues of confederation 2 (FUN_141361C30: +0x304 top bits 01), periods 1, 6, 11; Helper57470 per league (none complete)
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r)) || (r->w304 & 0xC0000000u) != 0x40000000u || conf_of(*r) != 2 || !is_league(*r)) continue;
    // Helper57470: the league's slot-row count for qual type 7 (cup rows included), then TieredByRank with tier key 30. The cup rows
    // need no rule of their own at creation: the cup clubs are in key 30's tier (read 0x141357470, 0x141352830).
    const List got = unplayed_league_picks(w, t, id, 7, step, list);
    list.insert(list.end(), got.begin(), got.end());
  }
  // Helper571C0 returns for group 2.
  complete_afc_list(w, t, true, step, list);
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
