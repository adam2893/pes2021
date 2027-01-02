#include "ml/cup_draw.h"

#include <algorithm>
#include <array>
#include <optional>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "competition/worldcup_draw.h"
#include "ml/competition_mode.h"
#include "ml/creation_continental.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"

namespace pes::ml {
namespace {

namespace pc = pes::competition;
using List = std::vector<uint32_t>;
constexpr uint32_t kNone = pc::kInvalidTeamHandle;

bool has(const List& l, uint32_t h) { return std::find(l.begin(), l.end(), h) != l.end(); }
void append(List& to, const List& more) { to.insert(to.end(), more.begin(), more.end()); }

struct Cup {
  const CupDraw& c;
  pc::Xorshift128& rng;
  std::map<uint32_t, uint32_t> handle;
  std::map<uint32_t, int> value;
  const Regulation* stage = nullptr;
  size_t count = 0, groups = 0;

  Cup(const CupDraw& draw, pc::Xorshift128& r) : c(draw), rng(r), value(season_team_keys(draw.files, draw.tables.development)) {
    for (const Team& t : c.files.teams) handle.emplace(t.handle >> 14, t.handle);
    for (const Regulation& g : c.load) {
      if (g.id == c.regulation) stage = &g, count = g.w30c & 0x7F;
      if (g.parent == c.regulation) ++groups;
    }
  }

  void strongest_first(List& l) const {   // Competition_TeamList_SortByValueDesc
    pc::sort_by_key_desc(l, [this](uint32_t h) { const auto v = value.find(h); return uint8_t(v == value.end() ? 0 : v->second); });
  }
  List key(int number) const {   // Competition_EntryList_ForKey
    List out;
    if (const auto it = c.files.entry_keys.find(number); it != c.files.entry_keys.end())
      for (uint32_t id : it->second) if (const auto h = handle.find(id); h != handle.end()) out.push_back(h->second);
    return out;
  }
  List shuffled(List l) { pc::shuffle_teams(l, rng); return l; }
  int32_t association(uint32_t h) const { return association_key(c.files, h); }

  // Competition_Regulation_GetEntryKeys (0x14150C930), for the cups' first stages and the qualifiers of the nations.
  std::vector<int> entry_keys(int regulation) const {
    const auto with_leagues = [&](int confederation, std::initializer_list<int> more) {
      const auto* row = c.kickoff.find(regulation);
      std::vector<int> keys{row ? row->key : -1};
      const auto leagues = league_entry_keys(c.load, c.kickoff, confederation);
      keys.insert(keys.end(), leagues.begin(), leagues.end());
      keys.insert(keys.end(), more);
      return keys;
    };
    switch (regulation) {
      case 3: case 5: return with_leagues(1, {69});
      case 9: return with_leagues(5, {73});
      case 15: return with_leagues(2, {30, 70});
      case 34: return {0, 1, 2, 3, 4};
      case 36: case 41: return {0};
      case 37: return {2};
      case 38: return {3};
      case 39: case 44: return {4};
      case 40: case 46: return {1};
      case 104: return {2, 3};
    }
    return {};
  }
  List pool() const {   // the teams of the entry keys with eleven players or more; one that stands in two of them is in it twice
    List out;
    for (int k : entry_keys(c.regulation))
      for (uint32_t h : key(k)) if (c.files.team_of(h)->roster.size() >= 11 && !has(c.people, h)) out.push_back(h);
    return out;
  }

  // ---- the two European cups (0x141555150)

  void take(List& list, const List& from, bool limited) const {   // 0x14155E8F0
    const int type = c.regulation == 3 ? 0 : 2;
    for (uint32_t h : from) {
      if (list.size() >= count) return;
      if (has(list, h)) continue;
      if (limited) {
        const int32_t a = association(h);
        if (association_limit_reached(type, a, int(std::count_if(list.begin(), list.end(), [&](uint32_t x) { return association(x) == a; })), false)) continue;
      }
      list.push_back(h);
    }
  }
  List european() {
    constexpr std::array kLeagues{7, 9, 11, 8, 10, 12, 88, 91, 96, 94, 114, 105, 69};
    constexpr size_t kPassedOver = 20;   // the second cup leaves out the twenty strongest clubs
    List eligible, out;
    for (int k : kLeagues) append(eligible, key(k));
    for (int k : {16, 50, 52}) append(eligible, key(k));
    const auto of_key = [&](int k, bool lot) {
      List l = lot ? shuffled(key(k)) : key(k);
      std::erase_if(l, [&](uint32_t h) { return !has(eligible, h); });
      return l;
    };
    const auto without_strongest = [&](List l) {
      if (c.regulation == 5) l.erase(l.begin(), l.begin() + std::ptrdiff_t(std::min(kPassedOver, l.size())));
      return l;
    };
    take(out, c.people, false);
    if (c.regulation == 3) {
      take(out, of_key(25, false), true);
      take(out, of_key(23, true), false);
      if (out.size() < count) take(out, of_key(24, true), true);
    } else {
      take(out, of_key(24, true), false);
    }
    if (out.size() < count) {   // the leagues' clubs by strength; 0x14155ECB0 sets a newcomer before the first that is not stronger
      List merged;
      for (auto k = kLeagues.rbegin(); k != kLeagues.rend(); ++k) {
        List l = key(*k);
        strongest_first(l);
        if (merged.empty()) { merged = l; continue; }
        for (uint32_t h : l)
          merged.insert(std::find_if(merged.begin(), merged.end(), [&](uint32_t x) { return value.at(x) <= value.at(h); }), h);
      }
      take(out, without_strongest(std::move(merged)), true);
    }
    if (out.size() < count) { List l = key(16); strongest_first(l); take(out, l, true); }
    if (out.size() < count) {
      List all;
      for (int k : kLeagues) append(all, key(k));
      append(all, key(16));
      strongest_first(all);
      take(out, without_strongest(std::move(all)), false);
    }
    return out;
  }

  // ---- the Asian cup (0x141553A70): one half of the groups for the west, the other for the east

  List asian(const List& from, const List& people) {
    const size_t half = count / 2;
    List all, east, west, rest;
    for (const List* l : {&people, &from}) for (uint32_t h : *l) if (!has(all, h)) all.push_back(h);
    const auto of_half = [this](const List& l, int which) {
      List out;
      for (uint32_t h : l) if (in_asian_half(which, association(h))) out.push_back(h);
      return out;
    };
    const auto placed = [&](uint32_t h) { return has(east, h) || has(west, h); };
    const List eastern = of_half(from, 0), western = of_half(from, 1), all_eastern = of_half(all, 0), all_western = of_half(all, 1);
    for (uint32_t h : people)
      (east.size() < half && has(all_eastern, h) ? east : west.size() < half && has(all_western, h) ? west : rest).push_back(h);
    for (auto it = rest.begin(); it != rest.end();) {   // a person from neither half goes where fewer are
      const bool to_east = east.size() < half && east.size() < west.size();
      if (!to_east && west.size() >= half) { ++it; continue; }
      (to_east ? east : west).push_back(*it);
      it = rest.erase(it);
    }
    for (uint32_t h : eastern) if (east.size() >= half) rest.push_back(h); else if (!placed(h)) east.push_back(h);
    for (uint32_t h : western) if (west.size() >= half) rest.push_back(h); else if (!placed(h)) west.push_back(h);
    for (uint32_t h : from) if (!has(eastern, h) && !has(western, h) && !placed(h)) rest.push_back(h);
    const auto fill = [&] {
      pc::shuffle_teams(rest, rng);
      size_t n = 0;
      for (; n < rest.size() && (east.size() < half || west.size() < half); ++n) (east.size() < half ? east : west).push_back(rest[n]);
      rest.erase(rest.begin(), rest.begin() + std::ptrdiff_t(n));
    };
    fill();
    for (const List* l : {&eastern, &western}) for (uint32_t h : *l) if (!placed(h)) rest.push_back(h);
    fill();
    pc::shuffle_teams(east, rng);
    pc::shuffle_teams(west, rng);
    List out = west;
    append(out, east);
    for (uint32_t h : rest) if (out.size() < count) out.push_back(h);
    return out;
  }

  // ---- the International Cup (0x141557C20): so many of each confederation

  std::array<List, 5> confederations() const {
    std::array<List, 5> out;
    constexpr std::array kQualifiers{36, 39, 40, 37, 38};
    for (size_t i = 0; i < out.size(); ++i) for (int k : entry_keys(kQualifiers[i])) append(out[i], key(k));
    return out;
  }
  List international(List from) {
    constexpr std::array<size_t, 5> kPlaces{16, 4, 4, 3, 5};
    const auto confed = confederations();
    std::array<size_t, 5> taken{};
    List out;
    for (uint32_t h : c.people)
      for (size_t i = 0; i < confed.size(); ++i) if (out.size() < count && has(confed[i], h)) out.push_back(h), ++taken[i];
    pc::shuffle_teams(from, rng);
    for (uint32_t h : from) {
      if (out.size() >= count) break;
      if (has(out, h)) continue;
      for (size_t i = 0; i < confed.size(); ++i)
        if (taken[i] < kPlaces[i] && has(confed[i], h)) { out.push_back(h); ++taken[i]; break; }
    }
    return out;
  }

  // ---- Competition_Season_DrawByRegulation (0x14155A600) as it runs outside a career: strength stands for the rankings

  List european_groups(List list) {
    strongest_first(list);
    std::vector<pc::GroupDrawTeam> in;
    for (size_t i = 0; i < list.size(); ++i) in.push_back(group_draw_team(c.files, list[i], uint32_t(i)));
    List first;
    if (c.regulation == 3) {   // the champions of the strongest countries; here the first club of each league that takes part
      List champions;
      for (int32_t nation : pc::kChampionCountryOrder) {
        uint32_t champion = kNone;
        const int area = pc::country_index(nation);
        for (const auto& [id, n] : c.files.regs) {
          const World::RegWords* r = reg_of(c.files, id);
          const auto teams = c.files.reg_teams.find(id);
          if (champion != kNone || area < 0 || !is_league_type(period_of(*r)) || area_of(*r) != area || teams == c.files.reg_teams.end()) continue;
          for (uint32_t h : teams->second) if (has(list, h)) { champion = h; break; }
        }
        champions.push_back(champion);
      }
      first = pc::pot1_priority(kNone, in, unsigned(groups), champions);
    }
    return pc::draw_groups(in, unsigned(groups), first, rng).value_or(list);
  }
  List drawn(List list, bool by_association) {
    switch (c.regulation) {
      case 3: case 5: return european_groups(std::move(list));
      case 9:
        if (!by_association) return shuffled(std::move(list));
        strongest_first(list);
        return pc::place_by_association(list, unsigned(groups), [this](uint32_t h) { return association(h); }, rng);
      case 15: return asian(list, {});
      case 34: {
        const auto rank = [this](uint32_t h) { const auto v = value.find(h); return uint32_t(255 - (v == value.end() ? 0 : v->second)); };
        return pc::draw_world_cup(list, confederations(), rank, rng);
      }
      case 46:   // by the nations' ranking, which only a career has: as it comes
        if (const auto slots = c.tables.competitions.pot_tables.find(unsigned(list.size())); slots != c.tables.competitions.pot_tables.end()) pc::draw_pots(list, slots->second, rng);
        return list;
    }
    strongest_first(list);
    return season_detail::deal_pots(list, groups, rng);
  }

  List by_lot(bool by_association) {
    List from = pool(), out;
    switch (c.regulation) {
      case 3: case 5: out = european(); break;
      case 9: strongest_first(from); break;
      case 15: out = asian(from, c.people); break;
      case 34: out = international(from); break;
      default: pc::shuffle_teams(from, rng);
    }
    for (const List& l : {shuffled(c.people), from})
      for (uint32_t h : l) if (out.size() < count && !has(out, h)) out.push_back(h);
    return drawn(std::move(out), by_association);
  }

  // ---- the groups of the files (0x141556AB0)

  List of_files() {
    if (c.regulation != 3 && c.regulation != 15 && c.regulation != 41) return by_lot(true);
    List list;
    for (const Regulation& g : c.load)
      if (g.parent == c.regulation) {
        const auto it = c.places.find(g.id);
        for (size_t i = 0; i < kGroupSize; ++i) {
          const auto h = it == c.places.end() || i >= it->second.size() ? handle.end() : handle.find(it->second[i]);
          list.push_back(h == handle.end() ? kNone : h->second);
        }
      }
    if (c.regulation == 41) fill_empty(list);
    if (list.size() != count || has(list, kNone)) return by_lot(false);
    put_people_in(list);
    return list;
  }
  void fill_empty(List& list) {   // the places still open in the files: out of the finals' own list, then out of Europe
    for (int k : {45, 0}) {
      if (!has(list, kNone)) return;
      List from = shuffled(key(k));
      std::erase_if(from, [&](uint32_t h) { return has(list, h) || c.files.team_of(h)->roster.size() < 11; });
      for (uint32_t& h : list)
        if (h == kNone && !from.empty()) h = from.back(), from.pop_back();
    }
  }
  // A person's team that is not in the groups takes the place of the weakest of its association, or else any place. The original writes the last of the free
  // places over the one with the number of the place taken, not over the one that holds it; so a place may be given twice. Kept.
  void put_people_in(List& list) {
    std::vector<size_t> open(list.size());
    for (size_t i = 0; i < open.size(); ++i) open[i] = i;
    const auto drop = [&](size_t at) { open[at] = open.back(); open.pop_back(); };
    const auto base = [](uint32_t h) { return h >> 14 & 0x23FFF; };
    std::vector<std::pair<size_t, uint32_t>> as_variant;   // a person's club stands in the groups as another record of the same club
    for (uint32_t person : c.people) {
      const auto at = std::find_if(list.begin(), list.end(), [&](uint32_t h) { return base(h) == base(person); });
      if (at == list.end()) continue;
      const size_t place = size_t(at - list.begin());
      if (const auto it = std::find(open.begin(), open.end(), place); it != open.end()) drop(size_t(it - open.begin())), as_variant.push_back({place, person});
    }
    for (uint32_t person : c.people) {
      if (has(list, person)) continue;
      if (const auto it = std::find_if(as_variant.begin(), as_variant.end(), [&](const auto& v) { return v.second == person; }); it != as_variant.end()) {
        list[it->first] = person;
        continue;
      }
      if (open.empty()) return;
      std::optional<size_t> weakest;
      for (size_t place : open)
        if (association(list[place]) == association(person) && (!weakest || value.at(list[place]) < value.at(list[*weakest]))) weakest = place;
      if (weakest) {
        list[*weakest] = person;
        const size_t last = open.back();
        open.pop_back();
        if (*weakest < open.size()) open[*weakest] = last;
      } else {
        const size_t lot = rng.below(99) % open.size();
        list[open[lot]] = person;
        drop(lot);
      }
    }
  }
};

}  // namespace

std::vector<uint32_t> cup_of_files(const CupDraw& c, pc::Xorshift128& rng) { return Cup(c, rng).of_files(); }
std::vector<uint32_t> cup_by_lot(const CupDraw& c, pc::Xorshift128& rng) { return Cup(c, rng).by_lot(false); }

std::vector<uint32_t> further_clubs(const CupDraw& c, const std::vector<uint32_t>& list) {
  constexpr size_t kFrom = 12, kMore = 8;
  pc::Xorshift128 unused;
  const Cup cup(c, unused);
  List all, out;
  for (int k : league_entry_keys(c.load, c.kickoff, 1)) append(all, cup.key(k));
  cup.strongest_first(all);
  const auto in = [&](const List& l, uint32_t h) { return std::any_of(l.begin(), l.end(), [&](uint32_t x) { return ((x ^ h) >> 14 & 0x23FFF) == 0; }); };
  for (size_t i = kFrom; i < all.size() && out.size() < kMore; ++i) if (!in(list, all[i]) && !in(out, all[i])) out.push_back(all[i]);
  return out;
}

}  // namespace pes::ml
