#include "ml/competition_mode.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <set>

#include "competition/season_select.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/season_creation.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"
#include "ml/standings_world.h"

namespace pes::ml {
namespace {

using Xorshift128 = pes::competition::Xorshift128;
using Kind = World::Mode::Kind;
using Format = World::Mode::Format;

int area_of_load(const Regulation& r) { return int(r.w30c >> 7 & 0x3F); }
bool left_out(const Regulation& r) { return r.id == 149 || r.id == 150 || r.id == 157 || r.id == 158; }   // 0x141547070
void put(uint32_t& word, int bit, int width, uint32_t value) { word = (word & ~(((1u << width) - 1) << bit)) | (value & ((1u << width) - 1)) << bit; }

void set_teams(World& w, int reg, const std::vector<uint32_t>& teams) {
  put(w.reg_words.at(reg).w308, 16, 7, uint32_t(teams.size()));
  for (auto& [id, n] : w.regs) if (id == reg) n = int(teams.size());
  if (teams.empty()) w.reg_teams.erase(reg); else w.reg_teams[reg] = teams;
}

void by_strength(const World& w, const DevelopmentTables& t, std::vector<uint32_t>& teams) {
  const auto keys = season_team_keys(w, t);
  pes::competition::sort_by_key_desc(teams, [&](uint32_t h) { const auto k = keys.find(h); return uint8_t(k == keys.end() ? 0 : k->second); });
}

bool is_person(const World& w, uint32_t team) { const Team* t = w.team_of(team); return t && t->user; }

}  // namespace

std::vector<int> groups_of(const World& w, int parent) {
  std::vector<int> out;
  for (const auto& [id, n] : w.regs) if (w.reg_words.at(id).w76 == parent) out.push_back(id);
  return out;
}

int entrants_regulation(const World::Mode& m) {
  if (m.kind == Kind::league) return kKonamiLeagueTable;
  if (own_rules(m)) return m.format == Format::knockout ? kKonamiKnockout : kKonamiGroups;
  const auto cup = std::find_if(kCups.begin(), kCups.end(), [&](const CupOf& c) { return c.competition == m.competition; });
  return cup == kCups.end() ? -1 : cup->regulation;
}

std::vector<Regulation> mode_regulations(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, const World::Mode& mode) {
  std::vector<Regulation> out;
  const auto take = [&](int id) { for (const Regulation& r : load) if (r.id == id) out.push_back(r); };
  if (mode.kind == Kind::league && own_rules(mode)) {
    take(kKonamiLeagueTable);
    for (Regulation& r : out) {
      r.w2f4 = mode.cards;
      r.w2f8 = mode.standings;
      r.w304 |= 0x100;
    }
  } else if (mode.kind == Kind::league) {
    const auto chosen = std::find_if(load.begin(), load.end(), [&](const Regulation& r) { return r.comp == mode.competition; });
    if (chosen == load.end()) return out;
    for (const Regulation& r : load) {
      const int area = area_of_load(r), period = period_of(r);
      if (mode.people.size() <= 1) {
        const bool nobody = area == 0 || area == 25 || area == 26 || area == 29;   // no country; national teams; the KONAMI cups and friendlies
        if (!nobody && period != 32 && !left_out(r)) out.push_back(r);
      } else if (area == area_of_load(*chosen) && !is_cup_period(period) && period != 3 && period != 23) {
        out.push_back(r);
      }
    }
    for (Regulation& r : out) {
      if (mode.people.size() > 1) r.link = r.below = -1;
      if ((r.kind == 1 && r.parent == -1) || r.kind == 5 || r.kind == 6) r.w304 |= 0x100;
    }
  } else if (mode.kind == Kind::cup) {
    if (own_rules(mode)) {
      take(kKonamiKnockout);
      if (mode.format == Format::groups) {
        take(kKonamiGroups);
        for (size_t g = 1; g <= mode.teams / kGroupSize; ++g) take(int(g << 10) | kKonamiGroups);
      }
      for (Regulation& r : out) {
        r.w2f4 = mode.cards;
        put(r.w304, 9, 1, mode.third_place);
        put(r.w300, 29, 3, mode.two_legs);
        put(r.w308, 29, 3, mode.two_legs ? 2 : 1);
        if (r.id == kKonamiGroups) put(r.w304, 24, 6, uint32_t(mode.teams / kGroupSize));
      }
    } else {   // each stage of the kick-off table, its groups after it (0x1414FDDE0)
      for (const auto& row : kickoff.rows) {
        const auto r = std::find_if(load.begin(), load.end(), [&](const Regulation& x) { return x.id == row.id; });
        if (!row.in_cup || r == load.end() || r->comp != mode.competition || left_out(*r)) continue;
        out.push_back(*r);
        for (const auto& a : kickoff.aliases) if (a.id == row.id) for (int group : a.members) take(group);
      }
    }
    for (Regulation& r : out)
      if (std::none_of(out.begin(), out.end(), [&](const Regulation& o) { return o.id == r.prev; })) r.w304 |= 0x100;
  }
  return out;
}

CupRules cup_rules(const std::vector<Regulation>& load, int competition) {
  CupRules out;
  for (const Regulation& r : load) {
    if (r.comp != competition || r.parent >= 0) continue;
    const int teams = int(r.w30c & 0x7F);
    if (r.kind == 2) out.groups = true, out.teams = teams;
    if (r.kind != 3) continue;
    if (!out.groups) out.teams = teams;
    out.two_legs = r.w300 >> 29 != 0, out.final_two_legs = r.w300 >> 29 == 2, out.third_place = r.w304 >> 9 & 1;
  }
  return out;
}

std::vector<int> league_entry_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, std::optional<int> confederation) {
  constexpr int kNone = 0x7B;
  std::vector<int> keys;
  for (const auto& row : kickoff.rows) {
    if (row.key == kNone || std::count(keys.begin(), keys.end(), row.key)) continue;
    const auto r = std::find_if(load.begin(), load.end(), [&](const Regulation& x) { return x.id == row.id; });
    if (r == load.end() || (confederation && int(r->w300 >> 25 & 0xF) != *confederation)) continue;
    const int period = period_of(*r);
    if (period == 1 || period == 6 || period == 11) keys.push_back(row.key);   // the cups' periods, 37 to 48, are none of them
  }
  return keys;
}

std::vector<int> konami_entry_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff) {
  std::vector<int> keys = league_entry_keys(load, kickoff);
  keys.insert(keys.end(), {69, 73, 30, 70, 0, 1, 2, 3, 4, 5, 6});   // 0x14297EB90, 0x14297EBA0 (the nations), 0x14297EBB8
  return keys;
}

std::vector<int> choice_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, const World::Mode& mode) {
  const auto leagues = [&](int confederation, std::initializer_list<int> more) {
    std::vector<int> keys = league_entry_keys(load, kickoff, confederation);
    keys.insert(keys.end(), more);
    return keys;
  };
  switch (mode.competition) {
    case 2: case 3: case 4: return leagues(1, {69});
    case 5: return leagues(5, {73});
    case 8: return leagues(2, {30, 70});
    case 27: return {0, 1, 2, 3, 4};
    case 33: return {0};
    case 34: return {2, 3};
    case 35: return {4};   // 0x141508490 puts 40 and 41 before it in the Japanese edition
    case 36: return {1};
  }
  return konami_entry_keys(load, kickoff);
}

std::vector<uint32_t> konami_pool(const World& w, const std::vector<int>& keys) {
  std::map<uint32_t, uint32_t> handle;
  for (const Team& t : w.teams) if (t.roster.size() >= 11) handle.emplace(t.handle >> 14, t.handle);
  std::vector<uint32_t> out;
  std::set<uint32_t> held;
  for (int k : keys)
    if (const auto it = w.entry_keys.find(k); it != w.entry_keys.end())
      for (uint32_t id : it->second)
        if (const auto h = handle.find(id); h != handle.end() && held.insert(id).second) out.push_back(h->second);
  return out;
}

void draw_places(const World& w, const DevelopmentTables& t, std::vector<uint32_t>& teams, Xorshift128& rng) {
  if (entrants_regulation(w.mode) != kKonamiGroups) return pes::competition::shuffle_teams(teams, rng);
  by_strength(w, t, teams);
  teams = season_detail::deal_pots(teams, teams.size() / kGroupSize, rng);
}

std::vector<uint32_t> draw_entrants(const World& w, const DevelopmentTables& t, const std::vector<uint32_t>& pool, Xorshift128& rng) {
  const size_t want = w.mode.teams;
  std::vector<uint32_t> people, others, drawn;
  for (uint32_t h : pool) if (!is_person(w, h)) others.push_back(h);
  const auto add = [want](std::vector<uint32_t>& list, uint32_t h) { if (list.size() < want && !std::count(list.begin(), list.end(), h)) list.push_back(h); };
  if (others.size() < 25) {
    pes::competition::shuffle_teams(others, rng);
    drawn = others;
  } else {
    // 0x14155F090: every fifth to fourteenth of the pool from the first on, so that the countries mix, then the pool in its order.
    const size_t step = rng.below(100) % 10 + 5;
    for (size_t i = 0; i < others.size(); i += step) drawn.push_back(others[i]);
    for (size_t i = 0; i < others.size() && drawn.size() < want; ++i) add(drawn, others[i]);
    pes::competition::shuffle_teams(drawn, rng);
  }
  people = w.mode.people;
  pes::competition::shuffle_teams(people, rng);
  std::vector<uint32_t> out;
  for (uint32_t h : people) add(out, h);
  for (uint32_t h : drawn) add(out, h);
  draw_places(w, t, out, rng);
  return out;
}

void set_people(World& w, const std::vector<uint32_t>& teams) {
  w.mode.people = teams;
  for (Team& t : w.teams) t.user = std::count(teams.begin(), teams.end(), t.handle) != 0;
  w.manager_club = teams.empty() ? pes::competition::kInvalidTeamHandle : teams.front();
}

void set_entrants(World& w, const std::vector<uint32_t>& teams) {
  const int reg = entrants_regulation(w.mode);
  set_teams(w, reg, teams);
  const auto groups = groups_of(w, reg);   // none of a knockout
  for (size_t g = 0; g < groups.size(); ++g) {
    const size_t from = std::min(g * kGroupSize, teams.size()), to = std::min(from + kGroupSize, teams.size());
    set_teams(w, groups[g], {teams.begin() + std::ptrdiff_t(from), teams.begin() + std::ptrdiff_t(to)});
  }
}

std::vector<uint32_t> entrants_of(const World& w) {
  const auto it = w.reg_teams.find(entrants_regulation(w.mode));
  return it == w.reg_teams.end() ? std::vector<uint32_t>{} : it->second;
}

std::vector<int> mode_event_keys(const World& w, const CompetitionTables& t) {
  if (w.mode.kind != Kind::cup) return creation_event_keys(t, w.day, w.year);
  std::vector<int> keys;
  for (const auto& e : t.season_events) if (e.day == w.day) keys.push_back(e.key);
  return keys;
}

size_t build_own_fixtures(World& w, const MlTables& t, const std::vector<int>& keys, Xorshift128& rng) {
  std::vector<int> due;
  for (const auto& [id, n] : w.regs)
    if (w.reg_words.at(id).may_enter() &&
        std::any_of(t.competitions.include_table.begin(), t.competitions.include_table.end(),
                    [&, reg = id](const auto& e) { return e.first == reg && std::count(keys.begin(), keys.end(), e.second); }))
      due.push_back(id);
  for (int r : due) season_detail::free_records(w, r);
  clear_competition_slots(w, due);
  const bool cup = w.mode.kind == Kind::cup;
  const int year = !cup ? 0 : date_year(w.date) + (w.day > 0);
  std::vector<std::vector<uint32_t>> filed;
  for (int r : due) {
    std::vector<uint32_t> teams = w.reg_teams.count(r) ? w.reg_teams.at(r) : std::vector<uint32_t>{};
    if (w.mode.kind == Kind::league) pes::competition::shuffle_teams(teams, rng);
    if (w.reg_words.at(r).type == 2) {   // the groups' parent has no matches of its own
      enter_competition(w, r, teams);
      continue;
    }
    filed.push_back(refile_regulation(w, t.competitions, r, teams, rng, false, nullptr, year, cup ? w.day : 0));
  }
  size_t n = 0;
  for (const auto& records : filed)   // the hours and the grounds are drawn when every match is there
    for (uint32_t record : records) {
      const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.record == record; });
      file_match(w, t.competitions, *m, rng);
      ++n;
    }
  return n;
}

std::vector<uint32_t> konami_knockout_entrants(const World& w, const MlTables& t, Xorshift128& rng) {
  std::vector<uint32_t> winners, seconds, others;
  for (int g : groups_of(w, kKonamiGroups)) {
    const auto table = standings_table(w, g);
    if (table.size() < 2) return {};
    (is_person(w, table[0].team) ? winners : others).push_back(table[0].team);
    (is_person(w, table[1].team) ? seconds : others).push_back(table[1].team);
  }
  pes::competition::shuffle_teams(winners, rng);
  pes::competition::shuffle_teams(seconds, rng);
  by_strength(w, t.development, others);
  std::vector<uint32_t> order = winners;
  order.insert(order.end(), seconds.begin(), seconds.end());
  order.insert(order.end(), others.begin(), others.end());
  const auto slots = t.competitions.pot_tables.find(unsigned(order.size()));
  if (slots == t.competitions.pot_tables.end() || slots->second.size() != order.size()) return {};
  std::vector<uint32_t> out;
  for (int32_t place : slots->second) out.push_back(order.at(size_t(place - 1)));
  return out;
}

}  // namespace pes::ml
