#include "ml/awards.h"

#include <algorithm>
#include <array>
#include <map>
#include <optional>

#include "competition/club_ranking.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/player_event.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "ml/user_dev_pass.h"

namespace pes::ml {
namespace {

using pes::competition::kInvalidTeamHandle;

constexpr size_t kTableRows = 40;   // a scorer table's capacity, and the most entries of one scorer award
constexpr int kNoPlace = 14;

int parent_of(const World::RegWords& r) { return r.w76; }
bool carries_on(const World::RegWords& r) { return (r.w304 & 1u) != 0; }  // +0x304 bit 0: the stage's statistics go on in the next stage

std::vector<int> children_of(const World& w, int reg) {
  std::vector<int> out;
  for (const auto& [id, r] : w.reg_words) if (id != reg && r.w76 == reg) out.push_back(id);
  return out;  // id order (0x141548B00 sorts them)
}

// The regulation before this one in its competition (row +0x7A); a group's is its parent's.
int previous_stage(const World& w, int reg) {
  const int top = regulation_parent_or_self(w, reg);
  for (const auto& [id, r] : w.regs) {
    const World::RegWords* rw = reg_of(w, id);
    if (rw && parent_of(*rw) < 0 && rw->next == top) return id;
  }
  return -1;
}

// The stages of a competition kind, first to last (0x14150BBE0): regulations without a parent, table order, chained by row +0x78.
std::vector<int> stage_chain(const World& w, int kind) {
  std::vector<int> l;
  for (const auto& [id, n] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && parent_of(*r) < 0 && r->kind == kind) l.push_back(id);
  for (size_t i = 0; i < l.size(); ++i)
    if (previous_stage(w, l[i]) < 0) { std::rotate(l.begin(), l.begin() + long(i), l.begin() + long(i) + 1); break; }
  for (size_t i = 0; i + 1 < l.size(); ++i)
    for (size_t j = i + 1; j < l.size(); ++j)
      if (reg_of(w, l[i])->next == l[j]) { std::rotate(l.begin() + long(i) + 1, l.begin() + long(j), l.begin() + long(j) + 1); break; }
  return l;
}

// The stages whose matches count together: those after the last one, itself included, that does not count and is not the final stage.
std::vector<int> counted_stages(const World& w, const std::vector<int>& chain) {
  std::vector<int> out;
  for (size_t i = 0; i < chain.size(); ++i) {
    if (carries_on(*reg_of(w, chain[i])) || i + 1 == chain.size()) out.push_back(chain[i]);
    else out.clear();
  }
  return out;
}

void add_unique(std::vector<int>& l, int v) { if (std::find(l.begin(), l.end(), v) == l.end()) l.push_back(v); }
void add_unique(std::vector<uint32_t>& l, uint32_t v) { if (std::find(l.begin(), l.end(), v) == l.end()) l.push_back(v); }

const std::vector<uint32_t>& teams_of(const World& w, int reg) {
  static const std::vector<uint32_t> none;
  const auto it = w.reg_teams.find(reg);
  return it == w.reg_teams.end() ? none : it->second;
}

// Player_GetTeamSlot: slot 0 the club, slot 1 the national team.
struct TeamSlots {
  explicit TeamSlots(const World& world) : w(world), national(world.players.size(), kInvalidTeamHandle) {
    for (const Team& t : w.teams) if (t.national) for (uint32_t idx : t.roster) national[idx] = t.handle;
  }
  uint32_t get(uint32_t idx, uint32_t slot) const { return slot == 0 ? w.players[idx].team0 : slot == 1 ? national[idx] : kInvalidTeamHandle; }
  // The slot the regulation's row names (+0x230: 1 = national teams), else the first valid one.
  uint32_t of_regulation(uint32_t idx, const World::RegWords& r) const {
    for (const uint32_t slot : {r.w230, 0u, 1u}) if (const uint32_t h = get(idx, slot); h != kInvalidTeamHandle) return h;
    return kInvalidTeamHandle;
  }
  const World& w;
  std::vector<uint32_t> national;
};

bool is_user_team(const World& w, uint32_t handle) { const Team* t = w.team_of(handle); return t && t->user; }

// One player's match ratings in a competition.
struct Rated { uint32_t player = 0; uint32_t sum = 0, matches = 0; };

bool better_average(const Rated& a, const Rated& b) {  // 0x140FC0070
  if (a.matches == 0) return false;
  if (b.matches == 0) return true;
  return float(a.sum) / float(a.matches) > float(b.sum) / float(b.matches);
}

// The regulations whose matches count for the awards of `reg` (0x140FC00C0). shortcut: a two-part league (type 5) gives no awards and is never asked for.
std::vector<int> award_stages(const World& w, int reg) {
  const World::RegWords& r = *reg_of(w, reg);
  const World::RegWords* top = reg_of(w, regulation_parent_or_self(w, reg));
  if (top && top->type == 5) return {reg};
  if (r.type == 6) {
    std::vector<int> out;
    for (const auto& [id, n] : w.regs)
      if (const World::RegWords* p = reg_of(w, id); p && area_of(*p) == area_of(r) && period_of(*p) >= 12 && period_of(*p) <= 15) out.push_back(id);
    return out;
  }
  if (r.next < 0 && previous_stage(w, reg) < 0) return {reg};
  std::vector<int> chain;  // with every stage's groups in its place
  for (const int s : stage_chain(w, r.kind)) {
    const std::vector<int> groups = children_of(w, s);
    if (groups.empty()) chain.push_back(s); else chain.insert(chain.end(), groups.begin(), groups.end());
  }
  return counted_stages(w, chain);
}

// Rating sums of the players of the regulation's teams (0x140FC15F0), best average first. `month`: only the matches of that date's month.
std::vector<Rated> ratings(const World& w, const TeamSlots& slots, int reg, std::optional<uint32_t> month) {
  const World::RegWords& r = *reg_of(w, reg);
  const std::vector<int> stages = award_stages(w, reg);
  std::vector<Rated> all(w.players.size());
  for (size_t i = 0; i < all.size(); ++i) all[i].player = uint32_t(i);
  for (const Match& m : w.matches) {
    if (!(m.played || m.recorded) || std::find(stages.begin(), stages.end(), m.reg) == stages.end()) continue;
    if (month && (date_year(m.date) != date_year(*month) || date_month(m.date) != date_month(*month))) continue;
    for (const auto& side : m.result)
      for (const Match::ResultEntry& e : side) {
        const uint32_t idx = uint32_t(e.ref);
        if (!e.played || idx >= all.size() || (e.ref >> 32) == 0) continue;
        all[idx].sum += uint32_t(e.rating);
        ++all[idx].matches;
      }
  }
  std::vector<uint32_t> teams;
  for (const int s : stages) for (const uint32_t h : teams_of(w, s)) add_unique(teams, h);
  std::vector<Rated> out;
  for (const Rated& p : all) {
    if (p.matches == 0 || p.sum == 0) continue;
    const uint32_t team = r.w230 <= 1 ? slots.get(p.player, r.w230) : slots.of_regulation(p.player, r);
    if (team != kInvalidTeamHandle && std::find(teams.begin(), teams.end(), team) != teams.end()) out.push_back(p);
  }
  pes::competition::msvc_sort(out, better_average);
  return out;
}

int player_class(const World& w, uint32_t idx) { return std::min<int>(7, w.dev[idx].f[0x30]); }

// An eleven being filled. `month`: the rules of the monthly one, which limits the user's players.
class Eleven {
 public:
  Eleven(const World& w, const TeamSlots& slots, int reg, std::vector<World::Award>& table, bool month)
      : w_(w), slots_(slots), reg_(reg), r_(*reg_of(w, reg)), table_(table), month_(month) {}

  bool complete() const { return first_open() == kNoPlace; }

  // 0x140FC3260. With `own_group` the player only takes a place of his position, or with `force` of its group; without it any open place.
  void add(const Rated& p, bool own_group, bool force) {
    for (const World::Award& a : table_) if (a.kind >= award::kFirstOfEleven && a.kind <= award::kLastOfEleven && a.player == p.player) return;
    const bool users = month_ && is_user_team(w_, slots_.get(p.player, r_.w230));
    if (users && user_count_ >= user_limit(slots_.get(p.player, r_.w230))) return;
    const int pos = w_.dev[p.player].f[0];
    int place = place_of(pos);
    if (place == kNoPlace && own_group) place = force ? group_place(pos) : kNoPlace;
    else if (place == kNoPlace) place = first_open();
    if (place == kNoPlace) return;
    const int value = p.matches ? int(float(p.sum) / float(p.matches) + 0.5f) : 0;
    table_.push_back({place, p.player, slots_.of_regulation(p.player, r_), date_year(w_.date), value});
    user_count_ += users;
  }
  void add_all(const std::vector<Rated>& l, bool own_group, bool force = false) { for (const Rated& p : l) add(p, own_group, force); }

 private:
  bool open(int place) const { return std::none_of(table_.begin(), table_.end(), [&](const World::Award& a) { return a.kind == place; }); }
  int first_of(std::initializer_list<int> places) const {
    for (const int p : places) if (open(p)) return p;
    return kNoPlace;
  }
  int place_of(int pos) const {  // 0x140FC08C0
    switch (pos) {
      case 0: return first_of({3});
      case 1: return first_of({5, 6});
      case 2: return first_of({4});
      case 3: return first_of({7});
      case 4: return first_of({9});
      case 5: return first_of({10, 8, 11});
      case 6: return first_of({8});
      case 7: return first_of({11});
      case 8: return first_of({10});
      default: return first_of({12, 13});
    }
  }
  int group_place(int pos) const {  // 0x140FC0C50
    if (pos >= 1 && pos <= 3) return first_of({5, 6, 4, 7});
    if (pos >= 4 && pos <= 8) return first_of({9, 8, 11, 10});
    return kNoPlace;
  }
  int first_open() const {  // 0x140FC0320
    for (int pos = 0; pos <= 12; ++pos) if (const int p = place_of(pos); p != kNoPlace) return p;
    return kNoPlace;
  }
  // How many players of the user's club the monthly eleven takes (0x140FC2430): none below half of the month's matches won, two below 70 %.
  int user_limit(uint32_t team) const {
    int matches = 0, won = 0;
    for (const Match& m : w_.matches) {
      if (m.reg != reg_ || date_year(m.date) != date_year(w_.date) || date_month(m.date) != date_month(w_.date) || (m.home != team && m.away != team)) continue;
      ++matches;
      won += m.goals.home != m.goals.away && (m.goals.home > m.goals.away ? m.home : m.away) == team;  // a league match
    }
    return 100 * won < 50 * matches ? 0 : 100 * won < 70 * matches ? 2 : 11;
  }

  const World& w_;
  const TeamSlots& slots_;
  int reg_;
  const World::RegWords& r_;
  std::vector<World::Award>& table_;
  bool month_;
  int user_count_ = 0;
};

// 0x140FBF8B0. `rounds` with `share`: the least share of matches played, in percent; `teams`: only players of these teams, empty = all.
struct Filter { bool quality = false; int rounds = 0, share = 0; const std::vector<uint32_t>* teams = nullptr; };

std::vector<Rated> select(const World& w, const TeamSlots& slots, const World::RegWords& r, const std::vector<Rated>& from, const Filter& f) {
  std::vector<Rated> out;
  for (const Rated& p : from) {
    if (f.quality && (p.sum / p.matches < 61 || (!is_user_team(w, slots.get(p.player, r.w230)) && player_class(w, p.player) < 6))) continue;
    if (f.teams && !f.teams->empty() &&
        std::none_of(f.teams->begin(), f.teams->end(), [&](uint32_t h) { return h == slots.get(p.player, 0) || h == slots.get(p.player, 1); })) continue;
    if (100 * int(p.matches) >= f.rounds * f.share) out.push_back(p);
  }
  return out;
}

// The order in which a competition's regulations are read for its rounds (0x1414CE390, by period).
constexpr std::array<int, 36> kPeriodOrder = {1,  2,  3,  4,  5,  6,  12, 13, 14, 15, 16, 17, 18, 20, 22, 24, 26, 28,
                                              30, 31, 32, 33, 34, 35, 36, 37, 39, 40, 42, 44, 46, 48, 49, 50, 52, 23};

// The matches the competition's winner has played (0x140FC26C0).
int season_rounds(const World& w, int reg) {
  const Team* winner = w.team_of(leader_or_winner(w, reg));
  if (!winner) return 0;
  std::vector<int> l;
  for (const int period : kPeriodOrder)
    for (const auto& [id, n] : w.regs)
      if (const World::RegWords* r = reg_of(w, id); r && r->kind == reg_of(w, reg)->kind && period_of(*r) == period) l.push_back(id);
  int rounds = 0;
  for (const int id : l) {
    if (!carries_on(*reg_of(w, id)) && id != l.back()) continue;
    int at = id;
    if (reg_of(w, id)->type == 2)
      for (const int c : children_of(w, id))
        if (const auto& ts = teams_of(w, c); std::find(ts.begin(), ts.end(), winner->handle) != ts.end()) { at = c; break; }
    if (const auto* s = competition_slot(*winner, at)) rounds += s->played;
  }
  return rounds;
}

uint32_t runner_up(const World& w, int reg) {  // 0x141516B40
  if (reg_of(w, reg)->type == 3) return cup_runner_up(w, reg);
  const auto table = reg_table(w, reg);
  return table.size() < 2 ? kInvalidTeamHandle : table[1].team;
}

// The best player (0x140FC4590): of the eleven, the best rated of the winner, then of the second, then of any club; at each step first the user's
// players and those of class 6 or more that hold the regulation in their competition entries.
// shortcut: a player of the regulation's teams stands for one that holds the entry (probe 77: true of every finished competition that gives awards).
std::optional<World::Award> best_player(const World& w, const TeamSlots& slots, int reg, const std::vector<Rated>& rated, const std::vector<World::Award>& table) {
  const World::RegWords& r = *reg_of(w, reg);
  std::array<std::vector<World::Award>, 2> lists;  // stars, others
  for (const Rated& p : rated)
    for (const World::Award& a : table)
      if (a.kind >= award::kFirstOfEleven && a.kind <= award::kLastOfEleven && a.player == p.player) {
        const bool star = is_user_team(w, slots.get(p.player, r.w230)) || player_class(w, p.player) >= 6;
        lists[star ? 0 : 1].push_back(a);
        break;
      }
  for (const uint32_t team : {leader_or_winner(w, reg), runner_up(w, reg), kInvalidTeamHandle})
    for (const auto& l : lists)
      for (World::Award a : l)
        if (team == kInvalidTeamHandle || slots.of_regulation(a.player, r) == team) { a.kind = award::kBestPlayer; return a; }
  return std::nullopt;
}

bool user_squad_holds(const World& w, uint32_t player) {
  const Team* u = w.user_team();
  return u && std::find(u->roster.begin(), u->roster.end(), player) != u->roster.end();
}

// The league of the day whose month is over (0x140FC4DC0 with 0x140FC2980): the first of today's league regulations with a user club and no match of
// this month left to play; -1 when none.
int month_over(World& w) {
  for (const Match* m : detail::todays_matches(w)) {
    const World::RegWords* r = reg_of(w, m->reg);
    const World::RegWords* top = reg_of(w, regulation_parent_or_self(w, m->reg));
    if (!r || !top || !(is_league_type(period_of(*r)) || is_league_type(period_of(*top))) || !children_of(w, m->reg).empty()) continue;
    if ((r->w308 & 0x7F0000u) == 0 || (r->w304 & 0x100u) == 0) continue;
    const auto& teams = teams_of(w, m->reg);
    if (std::none_of(teams.begin(), teams.end(), [&](uint32_t h) { return is_user_team(w, h); })) continue;
    if (std::none_of(w.matches.begin(), w.matches.end(), [&](const Match& n) {
          return n.reg == m->reg && !(n.played || n.recorded) && date_year(n.date) == date_year(w.date) && date_month(n.date) == date_month(w.date);
        })) return m->reg;
  }
  return -1;
}

}  // namespace

std::vector<ScorerRow> scorer_table(const World& w, int reg, bool assists) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r || r->type == 4) return {};  // 0x141548320
  const World::RegWords* parent = r->w76 < 0 ? nullptr : reg_of(w, r->w76);
  if (r->type != 5 && r->type != 6 && r->w76 >= 0 && !(parent && parent->type == 5)) return {};

  // The regulations whose matches count (0x140FBC3F0): the later stages of the continental competitions, the parts of a league.
  std::vector<int> from;
  if (const int area = area_of(*r); area == 1 || area == 25 || area == 26) from = counted_stages(w, stage_chain(w, r->kind));
  if (r->type == 5 || r->type == 6)
    for (const auto& [id, n] : w.regs)
      if (const World::RegWords* o = reg_of(w, id); id != reg && o && area_of(*o) == area_of(*r) && is_league_type(period_of(*o))) add_unique(from, id);
  add_unique(from, reg);
  const auto counts = [&](int m) {
    const int top = regulation_parent_or_self(w, m);
    return std::find(from.begin(), from.end(), m) != from.end() || (top != m && std::find(from.begin(), from.end(), top) != from.end());
  };

  // The game makes the table on a day with a match of the regulation, and takes the goals over when the stage before it ends (0x141348400): until
  // then a later stage has none.
  if (const int before = previous_stage(w, reg); before >= 0 && r->type != 2 && r->type != 5 && r->type != 6 && !regulation_complete(w, before)) return {};

  std::vector<uint32_t> order;  // the players in the order of their first goal or assist
  std::map<uint32_t, std::array<uint8_t, 2>> sums;  // goals, assists: bytes in the game
  for (const Match& m : w.matches) {
    if (!(m.played || m.recorded) || !counts(m.reg)) continue;
    for (const auto& side : m.result)
      for (const Match::ResultEntry& e : side) {
        const uint32_t idx = uint32_t(e.ref);
        if (idx >= w.players.size() || (e.ref >> 32) == 0 || (e.goals == 0 && e.assists == 0)) continue;
        const auto [it, fresh] = sums.try_emplace(idx);
        if (fresh) order.push_back(idx);
        it->second[0] = uint8_t(it->second[0] + e.goals);
        it->second[1] = uint8_t(it->second[1] + e.assists);
      }
  }

  // 0x140FBC780: the regulation's teams and those of the one or two stages before it while they count together.
  std::vector<uint32_t> eligible = teams_of(w, reg);
  for (int k = 0, at = previous_stage(w, reg); k < 2 && at >= 0 && carries_on(*reg_of(w, at)); ++k, at = previous_stage(w, at))
    for (const uint32_t h : teams_of(w, at)) add_unique(eligible, h);

  // The standings break a tie between two players of other clubs than the user's. A cup has none; of the group stages only those that the teams list.
  std::vector<uint32_t> standings;
  if (r->type == 1 || r->type == 5 || r->type == 6 || (r->type == 2 && lists_team_competition(w, reg))) for (const auto& s : reg_table(w, reg)) standings.push_back(s.team);

  const TeamSlots slots(w);
  std::vector<ScorerRow> rows;
  for (const uint32_t idx : order) {
    const int value = sums[idx][assists ? 1 : 0];
    if (value == 0) continue;
    uint32_t team = kInvalidTeamHandle;
    for (const uint32_t slot : {0u, 1u})
      if (const uint32_t h = slots.get(idx, slot); h != kInvalidTeamHandle && std::find(eligible.begin(), eligible.end(), h) != eligible.end()) { team = h; break; }
    if (team == kInvalidTeamHandle) continue;
    if (rows.size() == kTableRows && rows.back().value > value) continue;
    const bool users = is_user_team(w, team);
    const auto before = [&](const ScorerRow& e) {  // the new row goes before `e`
      if (value != e.value) return value > e.value;
      if (users || is_user_team(w, e.team)) return users && !is_user_team(w, e.team);
      for (const uint32_t h : standings) { if (h == team) return true; if (h == e.team) return false; }
      return false;
    };
    const auto at = std::find_if(rows.begin(), rows.end(), before);
    if (at == rows.end() && rows.size() == kTableRows) continue;
    rows.insert(at, {idx, team, value, 0});
    if (rows.size() > kTableRows) rows.pop_back();
  }
  for (size_t i = 0; i < rows.size(); ++i) rows[i].rank = i > 0 && rows[i].value == rows[i - 1].value ? rows[i - 1].rank : int(i) + 1;
  return rows;
}

bool gives_awards(const MlTables& t, int reg) {
  const pes::competition::KickoffRow* row = t.kickoff.find(reg);
  return reg == 99 || !row || row->awards;
}

std::vector<World::Award> season_awards(const World& w, const MlTables& t, int reg) {
  std::vector<World::Award> table;
  if (!reg_of(w, reg) || !gives_awards(t, reg) || !regulation_complete(w, reg)) return table;
  const World::RegWords& r = *reg_of(w, reg);
  const TeamSlots slots(w);
  const std::vector<Rated> rated = ratings(w, slots, reg, std::nullopt);
  for (const bool assists : {false, true})  // 0x140FC4130
    for (const ScorerRow& s : scorer_table(w, reg, assists))
      if (s.rank == 1) table.push_back({assists ? award::kTopAssists : award::kTopScorer, s.player, s.team, date_year(w.date), s.value});

  Eleven eleven(w, slots, reg, table, false);  // 0x140FC3940
  std::vector<Rated> scorers;
  for (const World::Award& a : table)
    if (a.kind == award::kTopScorer) for (const Rated& p : rated) if (p.player == a.player) scorers.push_back(p);
  eleven.add_all(scorers, true);  // from the assists' winners the game takes only its Become a Legend player: nobody in Master League
  const int rounds = season_rounds(w, reg);
  std::vector<uint32_t> top;
  if (r.type == 1) for (const auto& s : reg_table(w, reg)) if (top.size() < 7) top.push_back(s.team);
  if (!eleven.complete()) eleven.add_all(select(w, slots, r, rated, {.quality = true, .rounds = rounds, .share = 45}), true);
  if (!eleven.complete()) eleven.add_all(select(w, slots, r, rated, {.rounds = rounds, .share = 45, .teams = &top}), true);
  if (!eleven.complete()) eleven.add_all(select(w, slots, r, rated, {.teams = &top}), true);
  if (!eleven.complete()) eleven.add_all(select(w, slots, r, rated, {.teams = &top}), true, true);
  if (!eleven.complete()) eleven.add_all(rated, false);
  if (const auto best = best_player(w, slots, reg, rated, table)) table.push_back(*best);
  return table;
}

std::vector<World::Award> month_eleven(const World& w, const MlTables&, int reg) {
  std::vector<World::Award> table;
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return table;
  const TeamSlots slots(w);
  const std::vector<Rated> rated = ratings(w, slots, reg, w.date);
  int rounds = 0;  // 0x140FC21D0: the month's matches of the regulation's first team
  if (const auto& teams = teams_of(w, reg); !teams.empty())
    for (const Match& m : w.matches)
      rounds += m.reg == reg && (m.home == teams.front() || m.away == teams.front()) && date_year(m.date) == date_year(w.date) && date_month(m.date) == date_month(w.date);
  Eleven eleven(w, slots, reg, table, true);
  eleven.add_all(select(w, slots, *r, rated, {.quality = true, .rounds = rounds, .share = 60}), true);
  if (!eleven.complete()) eleven.add_all(select(w, slots, *r, rated, {.rounds = rounds, .share = 60}), true);
  if (!eleven.complete()) eleven.add_all(rated, true);
  if (!eleven.complete()) eleven.add_all(rated, true, true);
  if (!eleven.complete()) eleven.add_all(rated, false);
  return table;
}

void awards_day(World& w, const MlTables& t) {
  if (const int reg = month_over(w); reg >= 0) w.monthly_eleven = {reg, w.date, month_eleven(w, t, reg)};

  // FinishCheck and SplitCheck: today's regulations, then the league whose phases are all over. The parents the game puts in for groups and for
  // the parts of a two-part league give no awards.
  std::vector<int> finished;
  for (const Match* m : detail::todays_matches(w)) add_unique(finished, m->reg);
  for (size_t i = 0, n = finished.size(); i < n; ++i) {
    const World::RegWords* r = reg_of(w, finished[i]);
    if (!r || period_of(*r) < 12 || period_of(*r) > 15) continue;
    for (const auto& [id, c] : w.regs)
      if (const World::RegWords* o = reg_of(w, id); o && o->type == 6 && area_of(*o) == area_of(*r)) add_unique(finished, id);
  }
  for (const int reg : finished) {
    std::vector<World::Award> table = season_awards(w, t, reg);
    if (table.empty()) continue;
    for (const World::Award& a : table) {
      const uint32_t id = a.kind == award::kTopScorer ? msg::kTopScorer : a.kind == award::kTopAssists ? msg::kTopAssists : a.kind == award::kBestPlayer ? msg::kBestPlayer : 0;
      if (id && user_squad_holds(w, a.player)) {
        World::Message m = player_message(w, id, a.player);
        m.w28 = uint16_t(w.day);
        m.w30 = uint16_t(reg);
        post_message(w, m);
      }
      if (a.kind != award::kBestPlayer) continue;
      if (const auto meter = w.squad_meter.find(a.player); meter != w.squad_meter.end() && user_squad_holds(w, a.player) &&
          age_curve_class(t.pe, w.dev[a.player].f[0], w.players[a.player].age, w.players[a.player].age_adj) != 2)
        meter->second = std::min(100, meter->second + 3);
      if (w.scene_active) add_progress(w, a.player, 10);
    }
    w.awards[reg] = std::move(table);
  }
}

void monthly_eleven_message(World& w) {
  const World::MonthlyEleven& e = w.monthly_eleven;
  const Team* u = w.user_team();
  if (!u || e.reg < 0 || !w.duty_from || date_month(w.date) == date_month(w.duty_from) || date_month(e.date) != date_month(w.duty_from)) return;
  const int league = first_league_regulation(w, u->handle);
  if (league != regulation_parent_or_self(w, e.reg)) return;
  World::Message m = new_message(msg::kMonthlyEleven);
  int n = 0;
  for (const uint32_t idx : u->roster) {
    if (std::none_of(e.entries.begin(), e.entries.end(), [&](const World::Award& a) { return a.player == idx; })) continue;
    if (n < 3) (n == 0 ? m.a : n == 1 ? m.b : m.c) = player_message(w, 0, idx).a;
    ++n;
  }
  m.w28 = uint16_t(std::max(0, n - 3));
  m.w2c = e.date;
  m.w30 = uint16_t(league);
  post_message(w, m);
}

int best_player_terms(const World& w, uint32_t player) {
  int terms = 0;
  for (const auto& [reg, table] : w.awards) {
    const World::RegWords* r = reg_of(w, reg);
    if (!r || !(r->type == 5 || (r->type == 1 && r->w76 < 0))) continue;
    for (const World::Award& a : table) terms += a.kind == award::kBestPlayer && a.player == player ? 10 : 0;
  }
  return terms;
}

float star_terms(const World& w, uint32_t player) {
  const int state = w.dev[player].state;
  if (w.dev[player].f[0x30] < 5 || state == 1 || state == 3) return 0.0f;
  return float(best_player_terms(w, player)) / 100.0f;
}

}  // namespace pes::ml
