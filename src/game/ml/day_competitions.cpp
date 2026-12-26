// The day step's competition passes (moved from run_day in ml_day.cpp, 2026-11-20, engineering audit step 8 stage 5; no change). Each takes the
// step's DayCtx (ml_day_internal.h); run_day calls them in its order. So far: the season-end playoffs (day_playoffs).
#include "ml/standings_world.h"
#include "ml/calendar.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
#include "ml/creation_entrants.h"
#include "ml/national_knockouts.h"
#include "ml/regulation_queries.h"
#include "competition/knockout_draw.h"
#include "competition/reg106_pick.h"
#include "competition/worldcup_draw.h"
#include "match/match_day.h"
#include "team/condition.h"
#include "team/development.h"
#include "team/injury.h"
#include "team/rating.h"
#include "team/youth_intake.h"
#include "transfer/transfer_model.h"

namespace pes::ml {
using pes::competition::Xorshift128;

namespace {

// The calendar (365-day years) is in world_calendar.cpp; as in ml_day.cpp, the passes read it through the public date_from_day_number.
uint32_t date_from_day_number_impl(int64_t z) { return date_from_day_number(z); }

// FUN_14158eb80 (Libertadores round draw, read; fidelity probable): shuffle, bucket the clubs by association key in
// first-seen order, then write the even-sized buckets before the odd-sized ones. Consecutive pairs of the result are
// the ties, so same-association clubs meet whenever the bucket sizes allow it.
static void libertadores_pairing(const World& w, std::vector<uint32_t>& teams, pes::competition::Xorshift128& rng) {
  pes::competition::shuffle_teams(teams, rng);
  std::vector<std::pair<int32_t, std::vector<uint32_t>>> buckets;
  for (uint32_t h : teams) {
    const int32_t k = association_key(w, h);
    auto it = std::find_if(buckets.begin(), buckets.end(), [&](const auto& b) { return b.first == k; });
    if (it == buckets.end()) it = buckets.insert(buckets.end(), {k, {}});
    it->second.push_back(h);
  }
  std::vector<uint32_t> out;
  for (int parity : {0, 1})
    for (const auto& b : buckets)
      if (int(b.second.size() & 1) == parity) out.insert(out.end(), b.second.begin(), b.second.end());
  teams = out;
}

// FUN_141343110 (read): the next round's ties, in order. True when two ties between different associations share one,
// which is the only case where the game redraws the round (FUN_14158EB80).
static bool libertadores_needs_redraw(const World& w, const std::vector<uint32_t>& teams) {
  std::vector<int32_t> seen;
  for (size_t i = 0; i + 1 < teams.size() && i / 2 < 16; i += 2) {
    const int32_t a = association_key(w, teams[i]), b = association_key(w, teams[i + 1]);
    if (a == b) continue;
    if (std::find(seen.begin(), seen.end(), a) != seen.end() || std::find(seen.begin(), seen.end(), b) != seen.end()) return true;
    seen.push_back(a);
    seen.push_back(b);
  }
  return false;
}
}  // namespace

namespace detail {

// The bodies keep run_day's names: w, t, rng and R are the context's, block and file_records forward to it.
std::vector<uint32_t> european_playoff_clubs(const World& w, const CompetitionTables& t, int reg, const std::set<uint32_t>& held) {
  const auto listed = [](const std::vector<uint32_t>& l, uint32_t h) { return std::find(l.begin(), l.end(), h) != l.end(); };
  std::vector<uint32_t> clubs;
  size_t given_up = 0;
  for (const auto& q : t.qual_slots) {
    if (q.target != reg || q.pos < 13 || !regulation_complete(w, q.reg)) continue;
    const auto table = reg_table(w, q.reg);
    if (size_t(q.pos - 13) >= table.size()) continue;
    const uint32_t h = table[size_t(q.pos - 13)].team;
    if (listed(clubs, h)) continue;
    if (held.count(h)) ++given_up;
    clubs.push_back(held.count(h) ? kNoTeamSlot : h);
  }
  const int area = area_of(*reg_of(w, reg));
  const std::vector<size_t> order = area == 12 ? std::vector<size_t>{1, 0} : area == 8 ? std::vector<size_t>{0, 1} : std::vector<size_t>{};
  int league = -1;  // the country's split league (period 11)
  for (const auto& [id, r] : w.reg_words) if (league < 0 && area_of(r) == area && period_of(r) == 11) league = id;
  if (given_up != 0 && league >= 0)
    for (const auto& row : reg_table(w, league)) {
      if (given_up == 0) break;
      if (listed(clubs, row.team) || held.count(row.team)) continue;
      const auto free = std::find_if(order.begin(), order.end(), [&](size_t k) { return k < clubs.size() && clubs[k] == kNoTeamSlot; });
      if (free != order.end()) clubs[*free] = row.team;
      else clubs.push_back(row.team);
      --given_up;
    }
  std::erase(clubs, kNoTeamSlot);
  return clubs;
}

void day_playoffs(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  Xorshift128& rng = c.rng;
  DayReport& R = c.R;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // Promotion playoffs of the England and Spain second divisions (Competition_Season_ProgressionSwitch cases 0x4F and
  // 0x50 -> FUN_141347160). On the day the league's last match is played: its final table, clubs with a parent club
  // (team +0x628) skipped, the first 2 skipped (promoted), the next 4 (regulation +0x30C & 0x7F) enter as
  // [6th, 3rd, 5th, 4th]; ties (6th v 3rd, 5th v 4th) first legs at the lower-placed club. Records take the lowest
  // free indices; dates come from date case 29 after the regulation's mode filter (+0x300 >> 29); the final's sides
  // stay empty. Each filed record goes through file_match (the slot draw, Below(2) as the kick-off lists of rounds
  // 0x2E and 0x35 are empty for these regulations, then the single-leg final's venue draw). probe 40 day 161: records
  // 10316-10326, dates, sides and the 12 draws.
  // The period-12 split leagues (FUN_141343D70, regs 151 and 159 on probe 40 day 149) have their own block (split_stage_lists).
  for (auto [league, po] : {std::pair<int, int>{79, 83}, std::pair<int, int>{80, 84}}) {
    const auto rw = w.reg_words.find(po);
    if (rw == w.reg_words.end() || t.competitions.rounds(83).size() != 4) continue;
    bool any = false, all = true, today_last = false, exists = false;
    for (const Match& m : w.matches) {
      if (m.reg == po) exists = true;
      if (m.reg != league) continue;
      any = true;
      all = all && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (exists || !any || !all || !today_last) continue;
    std::vector<uint32_t> e;
    for (const auto& row : reg_table(w, league)) {
      const Team* tm = w.team_of(row.team);
      if (tm && tm->parent != pes::competition::kInvalidTeamHandle) continue;
      e.push_back(row.team);
    }
    const size_t n = rw->second.w30c & 0x7F;
    if (n != 4 || e.size() < 2 + n) continue;
    const std::array<uint32_t, 4> s{e[2 + 3], e[2], e[2 + 2], e[2 + 1]};
    enter_competition(w, po, {s.begin(), s.end()});  // the build's live list (this builder keeps it out of w.reg_teams)
    const auto dates = pes::competition::apply_date_mode(t.competitions.rounds(83), rw->second.w300 >> 29);
    auto date_of = [&](int round, int flags) {
      for (const auto& d : dates)
        if (d.round == round && d.flags == flags)  // days below 180 fall in the calendar year after a season start
          return date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
      return 0u;
    };
    std::set<uint32_t> used;
    for (const Match& m : w.matches) used.insert(m.record);
    uint32_t next_rec = 0;
    std::vector<Match> made;
    auto add = [&](int round, int leg, uint32_t home, uint32_t away) {
      while (used.count(next_rec)) ++next_rec;
      Match m;
      m.record = next_rec;
      used.insert(next_rec);
      m.reg = po;
      m.round = round;
      m.date = date_of(round, leg);
      m.home = home;
      m.away = away;
      m.rules.leg = leg;
      m.rules.penalties = leg != 0 && (rw->second.w304 >> 3 & 1);
      m.rules.extra_time = leg != 0 && (rw->second.w304 >> 4 & 1);
      m.rules.away_goals = leg == 1 && (rw->second.w304 >> 5 & 1);
      made.push_back(m);
    };
    for (size_t k = 0; k < 4; k += 2) {
      add(0x2E, 0, s[k], s[k + 1]);
      add(0x2E, 1, s[k + 1], s[k]);
    }
    const bool single_final = date_of(0x35, 2) != 0u;
    if (single_final) add(0x35, 2, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
    else {
      add(0x35, 0, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
      add(0x35, 1, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
    }
    block(Block::Filing, uint32_t(po), [&] { for (Match& m : made) file_match(w, t.competitions, m, rng); });
    for (Match& m : made) {
      w.matches.push_back(m);
      file_on_day(w, m);
    }
    std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    ++R.playoffs_created;
  }

  // The Chilean league playoffs (regs 160 and 161 after the two parts 168 and 169 of reg 119): probe 45 / 47 / 49. When the part's last match is played the playoff is
  // filed from the top 8 of its table (create_table_playoff); probable, three captures (probe 45 dump 20: regs 160 and 161 of 2021; probe 47 dump 1: reg 160 of 2022),
  // the creation day is inferred from the dates (reg 168 ends 2 May, reg 160 starts 13 May; reg 169 ends 7 November, reg 161 starts 18 November).
  for (auto [league, po] : {std::pair<int, int>{168, 160}, std::pair<int, int>{169, 161}}) {
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches) {
      if (m.reg != league) continue;
      any = true;
      all = all && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (!any || !all || !today_last) continue;
    bool made = false;
    block(Block::Filing, uint32_t(po), [&] { made = create_table_playoff(w, t.competitions, league, po, rng); });
    R.playoffs_created += made;
  }

  // The split leagues' second phases (ProgressionSwitch's split cases -> Competition_Playoff_BuildSplit, see create_split_stage): on the day the
  // period-12 phase plays its last match (OnRegulationFinished runs for the regulations with a match today), in regulation table order.
  for (const auto& [league, row_n] : w.regs) {
    if (const auto rw = w.reg_words.find(league); rw == w.reg_words.end() || (rw->second.w308 >> 23 & 0x3F) != 12) continue;
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches) {
      if (m.reg != league) continue;
      any = true;
      all = all && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (!any || !all || !today_last) continue;
    block(Block::Filing, uint32_t(league), [&] { R.split_stages_created += create_split_stage(w, t.competitions, league, rng).size(); });
  }

  // Italy's second division (case 0x52 -> Competition_Playoff_BuildItaly -> reg 85): see create_italy_playoff. probe 40:
  // reg 82's table has an 11 point gap between 3rd (70) and 4th (59), so the game files nothing (no reg 85 record in
  // any dump).
  {
    std::vector<uint32_t> recs;
    if (create_italy_playoff(w, t.competitions, recs)) {
      ++R.italy_playoff_entrants;
      if (!recs.empty()) file_records(85, recs);
    }
  }

  // European play-offs (period-23 regulations; 151 Denmark, 159 Belgium on probe 40): ProgressionSwitch case 4 (reg 4
  // finished, i.e. the Champions League final is played today) runs FUN_141346880 for every period-23 regulation
  // (FUN_1414CCF70). Each takes the clubs of its qualification slots (the table above, entries in order, a club once,
  // rows of finished leagues only) and files them when two or more. probe 40 day 149 (30 May 2021): 151 = records
  // 10313/10314 (17 and 24 June, two legs), 159 = record 10315 (21 June, single leg: the date case's mode filter),
  // home side = the first slot's club; each record is filed with file_match.
  // A slot club that already holds a European place gives its slot up (european_playoff_clubs). Only a 2-club bracket.
  {
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches)
      if (m.reg == 4) {
        any = true;
        all = all && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    std::optional<std::set<uint32_t>> held;
    if (any && all && today_last)
      for (const auto& [reg, row_n] : w.regs) {
        const auto rw = w.reg_words.find(reg);
        const auto format = t.competitions.formats.find(reg);
        if (rw == w.reg_words.end() || format == t.competitions.formats.end() || !format->second.european_playoff() || (rw->second.w308 >> 23 & 0x3F) != 23 ||
            (rw->second.w304 >> 8 & 1))
          continue;
        bool exists = false;
        for (const Match& m : w.matches) exists = exists || m.reg == reg;
        if (exists) continue;
        if (!held) held = european_place_holders(w, t);
        const std::vector<uint32_t> e = european_playoff_clubs(w, t.competitions, reg, *held);
        if (e.size() != 2) continue;
        enter_competition(w, reg, e);  // the build's live list (this builder keeps it out of w.reg_teams)
        const auto dates = pes::competition::apply_date_mode(t.competitions.rounds(reg), rw->second.w300 >> 29);
        std::set<uint32_t> used;
        for (const Match& m : w.matches) used.insert(m.record);
        uint32_t next_rec = 0;
        std::vector<Match> made;
        for (const auto& d : dates) {
          while (used.count(next_rec)) ++next_rec;
          used.insert(next_rec);
          Match m;
          m.record = next_rec;
          m.reg = reg;
          m.round = d.round;
          m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
          m.rules.leg = d.flags;
          m.home = d.flags == 1 ? e[1] : e[0];
          m.away = d.flags == 1 ? e[0] : e[1];
          m.rules.penalties = d.flags != 0 && (rw->second.w304 >> 3 & 1);
          m.rules.extra_time = d.flags != 0 && (rw->second.w304 >> 4 & 1);
          m.rules.away_goals = d.flags == 1 && (rw->second.w304 >> 5 & 1);
          made.push_back(m);
        }
        block(Block::Filing, uint32_t(reg), [&] { for (Match& m : made) file_match(w, t.competitions, m, rng); });
        for (const Match& m : made) {
          w.matches.push_back(m);
          file_on_day(w, m);
        }
        std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
        ++R.euro_playoffs_created;
      }
  }
}

// ML_CompetitionFinishCheck (0x141348470): does the finished second-leg round `round` of `reg` draw the next round?
bool knockout_round_drawn(int reg, int round) {
  switch (reg) {
    case 4: return round == 0x2E || round == 0x33;
    case 6: return round == 0x2F || round == 0x33;
    case 10: case 0x4E: return round == 0x2E || round == 0x33 || round == 0x34;
    case 0x10: return round == 0x2E;
    default: return false;
  }
}

void day_knockout_draws(DayCtx& c) {
  World& w = c.w;
  Xorshift128& rng = c.rng;
  DayReport& R = c.R;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };

  // In-season knockout draw (the continental quarter-finals in probe 38 days 75 and 76): when a competition's
  // two-legged round finished today (its second legs, rules.leg 1, all played) and the round after it has empty
  // match records, the winners in match-record order go through Random_ShuffleTeams and fill the empty records in
  // pairs (first leg: earlier pick at home; return leg reversed). probe 38: 4 of 4 ties for both draws
  // (cupdraw38.py). The semi-final -> final draw (two winners, one single-leg record) uses the same shuffle: probable, no
  // capture logs it (the final's home side is the earlier pick).
  // Correction 2026-11-29: the CL/EL semi-final -> final step does not draw (see below); the final is the fixed bracket.
  {
    std::map<int, std::vector<Match*>> by_reg;
    for (Match& m : w.matches) by_reg[m.reg].push_back(&m);
    for (auto& [reg, ms] : by_reg) {
      // ML_CompetitionFinishCheck (0x141348470, read 2026-11-29) draws the next round only for these regulations, after
      // a finished second-leg round of these codes; every other round (the CL/EL semi-final -> final step, the EL round of
      // 32, regs 84 and 126, the AFC after its round of 16) is the fixed bracket of day_brackets:
      //   reg 4: 0x2E, 0x33; reg 6: 0x2F, 0x33 (Random_ShuffleTeams); regs 10 and 0x4E: 0x2E, 0x33 (FUN_14158eb80 when
      //   FUN_141343110 asks for it), 0x34 (FUN_1413480C0); reg 0x10: 0x2E (two halves shuffled).
      // probe 40 dump 1: both finals (CL 6949, EL 7010) hold semi-final tie 0's winner at home and tie 1's away.
      const bool libertadores = reg == 10 || reg == 0x4E;
      std::vector<Match*> today_second;
      for (Match* m : ms) if (m->played && m->date == w.date && m->rules.leg == 1) today_second.push_back(m);
      if (today_second.empty() || !knockout_round_drawn(reg, today_second.back()->round)) continue;
      std::vector<Match*> empty;
      for (Match* m : ms)
        if (m->record > today_second.back()->record && m->home == pes::competition::kInvalidTeamHandle &&
            m->away == pes::competition::kInvalidTeamHandle && (empty.empty() || m->round == empty.front()->round))
          empty.push_back(m);
      // The next round holds one record per tie (single leg) or two; the final's draw pairs the two semi-final winners.
      const size_t ties = today_second.size() / 2;
      if (ties == 0 || (empty.size() != ties && empty.size() != 2 * ties)) continue;
      const bool two_legs = empty.size() == 2 * ties;
      std::vector<uint32_t> winners;
      for (Match* m : today_second) winners.push_back(tie_winner(*m));
      if (reg == 0x10) {
        // FUN_141348470 branch 0x10: the 8 winners in tie order split into halves (ties 0..3, ties 4..7), each shuffled.
        block(Block::KnockoutDraw, uint32_t(reg), [&] {
          std::vector<uint32_t> a(winners.begin(), winners.begin() + long(winners.size() / 2)), b(winners.begin() + long(winners.size() / 2), winners.end());
          pes::competition::shuffle_teams(a, rng);
          pes::competition::shuffle_teams(b, rng);
          winners = a;
          winners.insert(winners.end(), b.begin(), b.end());
        });
      } else if (libertadores) {
        // Libertadores: rounds 0x2E and 0x33 are redrawn (FUN_14158eb80) only when libertadores_needs_redraw; the
        // semi-finals -> final step (FUN_1413480C0) puts the club of association 0x7C first when the other is not.
        if (winners.size() == 2) {
          if (association_key(w, winners[0]) != 0x7C && association_key(w, winners[1]) == 0x7C) std::swap(winners[0], winners[1]);
        } else if (libertadores_needs_redraw(w, winners)) {
          block(Block::KnockoutDraw, uint32_t(reg), [&] { libertadores_pairing(w, winners, rng); });
        }
      } else {
        block(Block::KnockoutDraw, uint32_t(reg), [&] { pes::competition::shuffle_teams(winners, rng); });
      }
      for (size_t k = 0; k + 1 < winners.size(); k += 2) {
        const size_t i = two_legs ? k : k / 2;
        empty[i]->home = winners[k]; empty[i]->away = winners[k + 1];
        if (two_legs) { empty[i + 1]->home = winners[k + 1]; empty[i + 1]->away = winners[k]; }
      }
      ++R.ko_draws;
    }
  }
}

// A database may give a tournament another number of groups than the game's draw and calendar have (8 for regs 3 and 34, 12 for reg 5: six and three dated
// rounds in the exe). Such a stage is not built and is reported: the original has no rule for it.
static bool group_format_supported(DayCtx& c, int reg, int groups) {
  const auto n = std::count_if(c.w.reg_words.begin(), c.w.reg_words.end(), [&](const auto& r) { return r.second.w76 == reg; });
  if (n == groups) return true;
  c.R.unsupported.push_back("group stage of regulation " + std::to_string(reg) + ": the database has " + std::to_string(n) + " group(s), the game's draw and calendar " +
                            std::to_string(groups));
  return false;
}

void day_group_stages(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  Xorshift128& rng = c.rng;
  const MlOptions& opt = c.opt;
  DayReport& R = c.R;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // CL and EL group stages (Competition_Season_BuildEntrantLists3And5, read from probe 43 dumps 25 and 26). On the day the
  // last reg 2 return legs are played: reg 3's entrants = its live list + the 8 reg 2 winners (tie order), reg 5's = its
  // list + the 8 reg 2 losers (first-leg order = reg 2 list order); each goes through the group draw and the result is
  // the regulation's list, group k = entries 4(k-1)..4k-1 = child regulation (k << 10) | reg. The group matches
  // (12 per group, tag 2, pattern group_stage_matches) take the lowest free records, CL first; rounds 0..5 on date case 1's days (EL a day later, which
  // fixture_dates applies). probe 43 day 237: 32 + 48 entrants and records 6740..6979 equal the next dump
  // (ml_continental_test). Draw: pot 1 of reg 3 = pot1_priority(reg 7's first club, the super cup champions, ...), the rest of the ported draw.
  // The records are filed with file_match (kick-off slot only: group matches need no venue). unsupported: a draw that reaches the placement fallbacks
  // (draw_groups nullopt) keeps the input order and is reported (DayReport::unsupported). The holder is reg 7's entry 0 as in the game
  // (0x140A9D150); reg 7's list is {CL winner, EL winner} from the season build (season_lists.cpp), no holder when it is missing.
  {
    constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
    auto base_of = [](const Match& m) { return m.reg >= 1024 ? m.reg & 0x3FF : -1; };
    std::vector<const Match*> ties;
    bool done = true, today_last = false, groups_exist = false;
    for (const Match& m : w.matches) {
      if (base_of(m) == 3 || base_of(m) == 5) groups_exist = true;
      if (base_of(m) != 2) continue;
      ties.push_back(&m);
      done = done && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (!ties.empty() && done && today_last && !groups_exist && t.competitions.rounds(3).size() == 6) {
      std::vector<uint32_t> winners, out_losers;  // tie order; the losers in first-leg order (= reg 2 list order)
      for (const Match* m : ties)
        if (m->rules.leg != 0) winners.push_back(tie_winner(*m));
      for (const Match* m : ties)
        if (m->rules.leg == 0)
          for (uint32_t h : {m->home, m->away})
            if (std::find(winners.begin(), winners.end(), h) == winners.end()) out_losers.push_back(h);
      auto rank_of = [&](uint32_t h) {
        const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
        return it == w.club_ranking.end() ? 0xFFFFFFFFu : uint32_t(it - w.club_ranking.begin()) + 1;
      };
      auto draw_team = [&](uint32_t h) {
        pes::competition::GroupDrawTeam g{h, rank_of(h), -1, -1, -1};
        const Team* tm = w.team_of(h);
        g.nation = tm ? tm->country : -1;
        for (const auto& lk : w.league_keys)
          if (std::find(lk.teams.begin(), lk.teams.end(), h) != lk.teams.end()) { g.league = lk.key; return g; }
        g.country = g.nation;
        return g;
      };
      const auto dates_for = [&](int id) {
        pes::competition::DateCaseData dc;
        dc.rows[1] = t.competitions.rounds(3);
        return pes::competition::fixture_dates(1, uint32_t(id), {}, dc).value_or(std::vector<pes::competition::RoundDate>{});
      };
      std::set<uint32_t> used;
      for (const Match& m : w.matches) used.insert(m.record);
      uint32_t next_rec = 0;
      for (auto [base, groups, extra] : {std::tuple<int, int, const std::vector<uint32_t>*>{3, 8, &winners},
                                         std::tuple<int, int, const std::vector<uint32_t>*>{5, 12, &out_losers}}) {
        if (!group_format_supported(c, base, groups)) continue;
        std::vector<uint32_t> entrants = w.reg_teams[base];
        entrants.insert(entrants.end(), extra->begin(), extra->end());
        if (entrants.size() != size_t(4 * groups)) continue;
        std::vector<uint32_t> order;
        if (const auto f = opt.forced_group_order.find(base); f != opt.forced_group_order.end()) order = f->second;
        else {
          std::vector<pes::competition::GroupDrawTeam> in;
          for (uint32_t h : entrants) in.push_back(draw_team(h));
          std::vector<uint32_t> pri;
          if (base == 3) {
            const auto h7 = w.reg_teams.find(7);
            pri = pes::competition::pot1_priority(h7 != w.reg_teams.end() && !h7->second.empty() ? h7->second[0] : kInv, in, 8,
                                                  pot1_cup_champions(w));
          }
          block(Block::KnockoutDraw, uint32_t(base), [&] {
            if (auto d = pes::competition::draw_groups(in, unsigned(groups), pri, rng)) order = *d;
          });
          if (order.empty()) {
            // unsupported: the placement fallbacks (0x141598FC0, 0x141599F10; read, not ported: 0 of 13 draws reach them).
            order = entrants;
            R.unsupported.push_back("group draw fallback (reg " + std::to_string(base) + "): input order kept");
          }
        }
        if (order.size() != entrants.size()) continue;
        w.reg_teams[base] = order;
        std::vector<uint32_t> group_recs;
        for (int k = 1; k <= groups; ++k) {
          const int id = (k << 10) | base;
          const std::vector<uint32_t> grp(order.begin() + 4 * (k - 1), order.begin() + 4 * k);
          w.reg_teams[id] = grp;
          enter_competition(w, id, grp);  // the group children hold slots (probe 77: reg 1027, 4 clubs)
          const auto rw = w.reg_words.find(id);
          const uint32_t w304 = rw != w.reg_words.end() ? rw->second.w304 : 0;
          const auto dates = dates_for(base);  // case 1 knows ids 3 and 5 only (5 = EL, a day later; probe 43: all 12 EL groups)
          for (const auto& lm : group_matches(w, id, grp)) {
            while (used.count(next_rec)) ++next_rec;
            Match m;
            m.record = next_rec;
            used.insert(next_rec);
            m.reg = id;
            m.round = int(lm.round);
            for (const auto& d : dates) if (d.round == m.round && d.flags == 2) {
              m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
              break;
            }
            m.home = lm.slot14;
            m.away = lm.slot18;
            m.rules.leg = 2;
            m.rules.penalties = w304 >> 3 & 1;
            m.rules.extra_time = w304 >> 4 & 1;
            w.matches.push_back(m);
            group_recs.push_back(m.record);
            file_on_day(w, m);
          }
        }
        file_records(base, group_recs);
        ++R.group_stages_created;
      }
      std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    }
  }
}

void day_knockouts(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  DayReport& R = c.R;
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // CL / EL knockout stages (Competition_Season_ProgressionSwitch cases 3 and 5 -> DrawByRegulation 4 / 6): on the day
  // the last group match is played, CL first (its groups end a day before the EL's; the EL needs the CL thirds).
  // probe 38 dump 1: the pairing list, 29 + 61 records, dates and round codes equal the game's (ml_knockouts_test).
  // shortcut: the creation day (the last group match's) is assumed from the groups' own trigger.
  for (int base : {3, 5, 9, 15}) {
    bool any = false, done = true, today_last = false;
    for (const Match& m : w.matches)
      if (m.reg >= 1024 && (m.reg & 0x3FF) == base) {
        any = true;
        done = done && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    if (!(any && done && today_last)) continue;
    const int ko = knockout_target(w, base);
    if (ko != 4 && ko != 6 && ko != 10 && ko != 16) {
      // unsupported: DrawByRegulation's drawer for this target is not ported (the regulation data names a stage other than vanilla's).
      R.unsupported.push_back("knockout draw: group regulation " + std::to_string(base) + " -> " + std::to_string(ko) + " has no ported drawer");
      continue;
    }
    std::vector<uint32_t> recs;
    if (create_continental_knockout(w, t.competitions, base.competitions, &recs)) {
      file_records(ko, recs);
      ++R.knockouts_created;
    }
  }

  // The knockouts of the national teams' final tournaments, on the day the last group match is played. World Cup: probe 47 dump 20 -> 21 (9 -> 10 July
  // 2022). European championship: probe 42 (10 -> 11 July 2021). The other two are empty in every capture.
  for (const auto& [groups, drawn] : {std::pair{34, 35}, {41, 42}, {44, 45}, {104, 43}}) {
    const int ko = knockout_target(w, groups);
    if (!w.reg_words.count(ko)) continue;
    bool any = false, done = true, today_last = false, exists = false;
    for (const Match& m : w.matches) {
      if (m.reg == ko) exists = true;
      if (m.reg >= 1024 && (m.reg & 0x3FF) == groups) {
        any = true;
        done = done && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    }
    if (!any || !done || !today_last || exists) continue;
    const auto entrants = ko == drawn ? national_knockout_entrants(w, groups) : std::vector<uint32_t>{};
    if (entrants.empty()) {
      R.unsupported.push_back("knockout draw: group regulation " + std::to_string(groups) + " -> " + std::to_string(ko) + " has no ported drawer");
      continue;
    }
    file_records(ko, refile_regulation(w, t.competitions, ko, entrants, c.rng, false, nullptr, date_year(w.date)));
    ++R.knockouts_created;
  }
}

void day_results(DayCtx& c) {
  World& w = c.w;
  if (!w.last_results) return;
  std::set<int> kinds;  // the competitions with a match today
  for (const Match* m : todays_matches(w))
    if (const World::RegWords* r = reg_of(w, m->reg); r && m->played) kinds.insert(r->kind);
  if (kinds.empty()) return;
  for (const auto& [reg, r] : w.reg_words) {
    if (!kinds.count(r.kind) || !regulation_complete(w, reg)) continue;
    std::array<uint32_t, 2> clubs{cup_winner(w, reg), cup_runner_up(w, reg)};
    if (r.type != 3) {
      const auto table = reg_table(w, reg);
      for (size_t i = 0; i < 2; ++i) clubs[i] = i < table.size() ? table[i].team : pes::competition::kInvalidTeamHandle;
    }
    (*w.last_results)[reg] = clubs;
  }
}

// The Club World Cup's clubs (season event 5, 28 November: 0x141366200; read 2026-12-24). Europe: reg 7's first club (0x14135B7E0). Asia (0x14135A7D0) and
// South America (0x14135B080): the winner of reg 16 or 10; without one, the best-ranked club of the continent's league kinds and pool kind that is in the
// cup's entry key, or of all of them when the key holds none. Oceania (0x14135AD80): the best-ranked club of kind 0x4B. The order, and so the semi-finals
// (first against second, third against fourth), follows the confederation of the user's league: Europe 0x14135B6C0, South and North America 0x14135B750,
// Asia 0x14135B630. The first season's clubs equal probes 33, 37, 39 and 42; every capture has a European user, the other orders are probable.
static std::vector<uint32_t> club_world_cup_list(const World& w, const CompetitionTables& t) {
  std::map<uint32_t, uint32_t> rank;
  for (size_t i = 0; i < w.club_ranking.size(); ++i) rank.emplace(w.club_ranking[i], uint32_t(i + 1));
  const auto best = [&](std::vector<uint32_t> l) {
    pes::competition::sort_by_club_rank(l, [&](uint32_t h) { const auto r = rank.find(h); return r == rank.end() ? 0xFFFFFFFFu : r->second; });
    return l.empty() ? pes::competition::kInvalidTeamHandle : l.front();
  };
  const auto of_kinds = [&](std::initializer_list<int> kinds) {
    std::vector<uint32_t> l;
    for (const Team& tm : w.teams) if (!tm.non_club && std::find(kinds.begin(), kinds.end(), tm.kind) != kinds.end()) l.push_back(tm.handle);
    return l;
  };
  const auto cup_place = [&](int cup, std::initializer_list<int> kinds) {
    if (const uint32_t winner = cup_winner(w, cup); winner != pes::competition::kInvalidTeamHandle) return winner;
    if (const uint32_t last = last_season_champion(w, cup); last != pes::competition::kInvalidTeamHandle) return last;
    const std::vector<uint32_t> pool = of_kinds(kinds);
    std::vector<uint32_t> listed;
    if (const auto* row = t.kickoff.find(cup))
      if (const auto key = w.entry_keys.find(row->key); key != w.entry_keys.end())
        for (uint32_t h : pool)  // an entry stands for its club and the club's base id (Competition_Entries_CollectHandles mode 2)
          if (std::any_of(key->second.begin(), key->second.end(), [&](uint32_t id) { return id == h >> 14 || (id & 0x23FFFu) == h >> 14; })) listed.push_back(h);
    return best(listed.empty() ? pool : listed);
  };
  const auto holders = w.reg_teams.find(7);
  const uint32_t europe = holders == w.reg_teams.end() || holders->second.empty() ? pes::competition::kInvalidTeamHandle : holders->second.front();
  const uint32_t asia = cup_place(16, {18, 102, 119, 0x46}), america = cup_place(10, {13, 14, 15, 17, 0x54, 0x63, 0x7A, 0x49}), oceania = best(of_kinds({0x4B}));
  const Team* user = w.user_team();
  const World::RegWords* league = user ? reg_of(w, first_league_regulation(w, user->handle)) : nullptr;
  const int conf = league ? conf_of(*league) : 1;
  std::vector<uint32_t> l = conf == 3 || conf == 5 ? std::vector{america, asia, europe, oceania}
                            : conf == 2            ? std::vector{europe, oceania, america, asia}
                                                   : std::vector{europe, asia, america, oceania};
  std::erase(l, pes::competition::kInvalidTeamHandle);
  return l;
}

void day_next_continental(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  Xorshift128& rng = c.rng;
  DayReport& R = c.R;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // Next season's Libertadores and AFC Champions League, and this season's Club World Cup (probe 45, season 2).
  //  * Calendar event 0x3A (5 December): reg 15's entrants (next_afc), dealt by halves and stored (DrawByRegulation +
  //    StoreEntrants; the live list stays this season's).
  //  * Event 0x39 (12 December): reg 9's 28 clubs stored as built, reg 8's 8 clubs dealt into 4 groups of 2 and stored.
  //  * 31 December (BuildSeason, FillEntrantLists): the stored reg 8 and reg 15 lists are dealt again, then every stored
  //    list becomes the live list; the four playoff ties (children of reg 8, round 0x35, two legs) and the eight AFC
  //    groups are filed with the exe date tables.
  //  * The day the last reg 8 tie is played (February): the 28 stored clubs and the four tie winners (tie order) go
  //    through the pot placement and the eight Libertadores groups are filed.
  //  * 28 November onward until the first match: the Club World Cup (reg 1, club_world_cup_list): two semi-finals, then the
  //    final and the third place from their winners and losers.
  // probe 45: lists equal the game's (ml_continental_next); the 31 December deal of reg 8 and the February placement
  // reproduce the log at a generator position (ml_continental_next); reg 15's second deal does not (fidelity probable).
  // shortcuts: the creation days are the calendar events / dates seen, not the game's scheduler; the draw positions in
  // the step are not those of the game (the step's own draws are mostly unmodelled); the Sudamericana holder and other
  // holder rules are not ported.
  {
    auto assoc_of = [&](uint32_t h) { return association_key(w, h); };
    auto event_today = [&](uint16_t ty) { return calendar_has_event(w, ty, w.date); };
    const int month = int(w.date >> 16 & 0xFF), dom = int(w.date >> 24);
    if (event_today(0x3A) && !w.next_entrants.count(15)) {
      auto list = next_afc(w, t);
      if (list.size() == 32) {
        block(Block::KnockoutDraw, 15, [&] { list = pes::competition::deal_halves(list, 4, assoc_of, rng); });
        w.next_entrants[15] = list;
        ++R.next_lists_built;
      }
    }
    if (event_today(0x39) && !w.next_entrants.count(8)) {
      auto nl = next_libertadores(w, t);
      if (nl.groups.size() == 28 && nl.playoff.size() == 8) {
        block(Block::KnockoutDraw, 8, [&] { nl.playoff = pes::competition::deal_by_association(nl.playoff, 4, assoc_of, rng); });
        w.next_entrants[8] = nl.playoff;
        w.next_entrants[9] = nl.groups;
        ++R.next_lists_built;
      }
    }
    // 31 December: the build.
    if (month == 12 && dom == 31 && t.competitions.rounds(15).size() == 6 && t.competitions.rounds(8).size() == 2) {
      if (!w.next_entrants.count(15)) { auto l = next_afc(w, t); if (l.size() == 32) w.next_entrants[15] = l; }
      if (!w.next_entrants.count(8)) {
        auto nl = next_libertadores(w, t);
        if (nl.groups.size() == 28 && nl.playoff.size() == 8) { w.next_entrants[8] = nl.playoff; w.next_entrants[9] = nl.groups; }
      }
      if (w.next_entrants.count(8) && w.next_entrants.count(15) && w.next_entrants.count(9)) {
        block(Block::KnockoutDraw, 8, [&] { w.next_entrants[8] = pes::competition::deal_by_association(w.next_entrants[8], 4, assoc_of, rng); });
        block(Block::KnockoutDraw, 15, [&] { w.next_entrants[15] = pes::competition::deal_halves(w.next_entrants[15], 4, assoc_of, rng); });
        // ResetRegulation (FillEntrantLists, 1 January) frees the slots of 8, 9, 15 and their children with the records: probe 45 dump 20 ->
        // edit45_se15 (all freed), probe 46 dump 1 (re-entered with fresh statistics). Done here because this model builds the family on 31 December.
        std::vector<int> reset{8, 9, 15};
        for (const auto& [id, c] : w.reg_words) if (c.w76 == 8 || c.w76 == 9 || c.w76 == 15) reset.push_back(id);
        clear_competition_slots(w, reset);
        // The live lists go too: reg 9 holds the 28 direct clubs and its groups none until the February draw (edit45_se15, probe 114 of 3 January 2024).
        for (int id : reset) w.reg_teams.erase(id);
        for (int reg : {8, 9, 15}) w.reg_teams[reg] = w.next_entrants[reg];
        file_records(8, make_playoff(w, w.next_entrants[8], t.competitions.rounds(8)));
        file_records(15, make_group_stage(w, 15, w.next_entrants[15], t.competitions.rounds(15)));
        // The stored lists are the next season's and have just become the live ones (FillEntrantLists copies them over, probe 45); the game stores
        // new ones on 5 and 12 December. The copy empties the store (edit45_se15: regs 8 and 9 hold no stored list on 1 January).
        for (int reg : {8, 9, 15}) w.next_entrants.erase(reg);
        ++R.continental_builds;
      }
    }
    // February: the playoff is over, the Libertadores groups are drawn.
    if (t.competitions.rounds(9).size() == 6 && w.reg_teams.count(9) && w.reg_teams[9].size() == 28 && w.reg_teams.count(1032)) {
      bool all = true, today_last = false, any = false, groups_exist = false;
      for (const Match& m : w.matches) {
        if (m.reg >= 1024 && (m.reg & 0x3FF) == 9 && has_date(m.date) && day_number(m.date) >= day_number(w.date)) groups_exist = true;
        if (m.reg >= 1024 && (m.reg & 0x3FF) == 8 && has_date(m.date) && day_number(m.date) >= day_number(make_date(w.year, 1, 1))) {
          any = true;
          all = all && (m.played || m.recorded);
          today_last = today_last || (m.played && m.date == w.date);
        }
      }
      if (any && all && today_last && !groups_exist) {
        std::vector<uint32_t> in = w.reg_teams[9], winners;
        for (int k = 1; k <= 4; ++k) {
          const Match* last = nullptr;
          for (const Match& m : w.matches) if (m.reg == ((k << 10) | 8) && (!last || m.record > last->record)) last = &m;
          if (!last) { winners.clear(); break; }
          winners.push_back(tie_winner(*last));
        }
        if (winners.size() == 4) {
          auto rank_of = [&](uint32_t h) {
            const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
            return it == w.club_ranking.end() ? 0xFFFFFFFFu : uint32_t(it - w.club_ranking.begin()) + 1;
          };
          // The pot order: clubs not from the playoff by club rank, then the playoff winners by club rank.
          std::vector<uint32_t> sorted = in;
          pes::competition::sort_by_club_rank(sorted, rank_of);
          pes::competition::sort_by_club_rank(winners, rank_of);
          sorted.insert(sorted.end(), winners.begin(), winners.end());
          std::vector<uint32_t> order;
          block(Block::KnockoutDraw, 9, [&] { order = pes::competition::place_by_association(sorted, 8, assoc_of, rng); });
          if (order.size() == 32) {
            w.reg_teams[9] = order;
            // Reg 9 holds slots (the groups' aggregate). A playoff winner's reg 9 slot follows its tie slot and precedes its group slot (probe 46
            // dump 1, clubs 1929, 2695, 1256): entered here, as the 28 direct clubs are (probe 114: no reg 9 slot on 3 January and 1 February 2024).
            enter_competition(w, 9, order);
            file_records(9, make_group_stage(w, 9, order, t.competitions.rounds(9)));
            ++R.continental_builds;
          }
        }
      }
    }
    // Club World Cup: created on the first step from 28 November while the stage does not exist yet.
    if (t.competitions.rounds(1).size() == 6 && w.reg_words.count(1) && ((month == 11 && dom >= 28) || (month == 12 && dom < 16))) {
      bool exists = false;
      for (const Match& m : w.matches) exists = exists || (m.reg == 1 && (m.date & 0xFFFF) == uint32_t(w.year) && (m.date >> 16 & 0xFF) >= 11);
      if (!exists) {
        const std::vector<uint32_t> e = club_world_cup_list(w, t.competitions);
        constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
        if (e.size() == 4) {
          drop_regs(w, {1});
          clear_competition_slots(w, {1});  // ResetRegulation's slot part
          w.reg_teams[1] = e;
          enter_competition(w, 1, e);  // probe 45 dump 6 (28 November 2021): the four clubs hold reg 1 slots
          std::vector<uint32_t> recs;
          const struct { int round; uint32_t h, a; } rows[4] = {{0x2E, e[0], e[1]}, {0x2E, e[2], e[3]}, {0x35, kInv, kInv}, {0x36, kInv, kInv}};
          for (const auto& r : rows) {
            Match m;
            m.reg = 1;
            m.round = r.round;
            for (const auto& d : t.competitions.rounds(1)) if (d.round == r.round && d.flags == 1) m.date = table_date(w, d.day);
            m.home = r.h;
            m.away = r.a;
            set_rules(w, m, 2);
            recs.push_back(add_record(w, m));
          }
          file_records(1, recs);
          ++R.cwc_created;
        }
      }
    }
    // Club World Cup final and third place: filled from the semi-finals once both are played.
    {
      std::vector<Match*> semis, fin;
      for (Match& m : w.matches) if (m.reg == 1) (m.round == 0x2E ? semis : fin).push_back(&m);
      if (semis.size() == 2 && fin.size() == 2 && semis[0]->played && semis[1]->played &&
          fin[0]->home == pes::competition::kInvalidTeamHandle) {
        uint32_t win[2], lose[2];
        for (int i = 0; i < 2; ++i) {
          win[i] = tie_winner(*semis[size_t(i)]);
          lose[i] = win[i] == semis[size_t(i)]->home ? semis[size_t(i)]->away : semis[size_t(i)]->home;
        }
        std::sort(fin.begin(), fin.end(), [](const Match* a, const Match* b) { return a->round < b->round; });
        fin[0]->home = win[0]; fin[0]->away = win[1];  // round 0x35 the final, 0x36 the third place
        fin[1]->home = lose[0]; fin[1]->away = lose[1];
      }
    }
  }
}

void day_brackets(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  DayReport& R = c.R;

  // Playoff finals (regs 83, 84): when both ties are decided, the winners fill the final; the better-placed club
  // (the source league's table) hosts the last leg, so the single-leg final's home side and the two-leg final's second leg.
  // probe 40: 83 (3rd v 5th, single) and 84 (5th v 3rd first leg). probable (two finals).
  for (auto [league, po] : {std::pair<int, int>{79, 83}, std::pair<int, int>{80, 84}}) {
    std::vector<Match*> second, fin;
    for (Match& m : w.matches)
      if (m.reg == po) (m.home == pes::competition::kInvalidTeamHandle ? fin : second).push_back(&m);
    std::vector<Match*> legs1;
    for (Match* m : second) if (m->rules.leg == 1) legs1.push_back(m);
    if (fin.empty() || legs1.size() != 2 || !legs1[0]->played || !legs1[1]->played) continue;
    std::vector<uint32_t> win;
    for (Match* m : legs1) win.push_back(tie_winner(*m));
    std::vector<uint32_t> order;  // the source league's final table, best first
    for (const auto& row : reg_table(w, league)) order.push_back(row.team);
    auto rank = [&](uint32_t h) { return std::find(order.begin(), order.end(), h) - order.begin(); };
    const uint32_t better = rank(win[0]) <= rank(win[1]) ? win[0] : win[1], worse = better == win[0] ? win[1] : win[0];
    std::sort(fin.begin(), fin.end(), [](const Match* a, const Match* b) { return a->record < b->record; });
    if (fin.size() == 1) { fin[0]->home = better; fin[0]->away = worse; }
    else { fin[0]->home = worse; fin[0]->away = better; fin[1]->home = better; fin[1]->away = worse; }
  }

  // Fixed knockout brackets (every cup round except the rounds day_knockout_draws draws, which it fills first, and the
  // playoff finals of 83 and 84): when every tie of a round is decided, its winners in tie order fill the next round's empty sides in slot
  // order (first legs and single legs; a return leg mirrors its first leg). probe 40 end of season 1: 17 cups with a
  // bye round fill in order, and every later round puts the winner of tie j at slot j (Competition_Knockout_LinkRounds
  // links entry i to i >> 1). confirmed for the slots of season 1's finished cups; the game's own fill code is not read.
  {
    std::map<int, std::map<int, std::vector<Match*>>> ko;  // reg -> round code -> records in record order
    for (Match& m : w.matches)
      if (m.round >= 0x2E && m.reg != 83 && m.reg != 84) ko[m.reg][m.round].push_back(&m);
    auto ties = [](const std::vector<Match*>& ms) {  // first record of each tie and its deciding record
      std::vector<std::pair<Match*, Match*>> t;
      for (size_t k = 0; k < ms.size(); ++k)
        if (ms[k]->rules.leg == 0 && k + 1 < ms.size() && ms[k + 1]->rules.leg == 1) { t.push_back({ms[k], ms[k + 1]}); ++k; }
        else t.push_back({ms[k], ms[k]});
      return t;
    };
    // The third-place match (round 0x36, regulations with +0x304 bit 9: the World Cup, reg 35) takes the two semi-final losers in tie order, not the
    // final's winner: probe 49, reg 35 records 6752 / 6753 (round 0x34) and 6755 (0x36: the home side of the first semi-final against the home side of the
    // second, both losers) of the 2022 tournament. confirmed on that one tournament; the Club World Cup fills the same way (above).
    for (auto& [reg, rounds] : ko) {
      const auto third = rounds.find(0x36), final_round = rounds.find(0x35);
      if (third == rounds.end() || final_round == rounds.begin() || final_round == rounds.end() || third->second.empty()) continue;
      const auto semi = ties(std::prev(final_round)->second);
      Match* tm = third->second[0];
      if (semi.size() != 2 || tm->home != pes::competition::kInvalidTeamHandle) continue;
      bool decided = true;
      for (const auto& [f, l] : semi)
        decided = decided && (l->played || l->recorded) && l->home != pes::competition::kInvalidTeamHandle && l->away != pes::competition::kInvalidTeamHandle;
      if (!decided) continue;
      uint32_t lose[2];
      for (int i = 0; i < 2; ++i) {
        const Match& l = *semi[size_t(i)].second;
        lose[i] = tie_winner(l) == l.home ? l.away : l.home;
      }
      tm->home = lose[0];
      tm->away = lose[1];
      ++R.bracket_fills;
    }
    for (auto& [reg, rounds] : ko)
      for (auto it = rounds.begin(); it != rounds.end() && std::next(it) != rounds.end(); ++it) {
        if (std::next(it)->first == 0x36) continue;  // the third place is filled above, from the semi-finals
        if (knockout_round_drawn(reg, it->first)) continue;  // day_knockout_draws fills it
        const auto cur = ties(it->second), nxt = ties(std::next(it)->second);
        bool decided = !cur.empty();
        for (const auto& [f, l] : cur)
          decided = decided && (l->played || l->recorded) && l->home != pes::competition::kInvalidTeamHandle &&
                    l->away != pes::competition::kInvalidTeamHandle;
        if (!decided) continue;
        std::vector<uint32_t*> empty;
        for (const auto& [f, l] : nxt)
          for (uint32_t* side : {&f->home, &f->away})
            if (*side == pes::competition::kInvalidTeamHandle) empty.push_back(side);
        if (empty.empty()) continue;
        for (size_t k = 0; k < cur.size() && k < empty.size(); ++k) *empty[k] = tie_winner(*cur[k].second);
        for (const auto& [f, l] : nxt)
          if (l != f) { l->home = f->away; l->away = f->home; }
        ++R.bracket_fills;
      }
  }
}

IccPicks icc_picks(const World& w, const CompetitionTables& t) {
  constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
  static const int kFixedLeagues[] = {0x11, 0x13, 0x14, 0x12};
  static const int kCand[] = {0x15, 0x16, 0x74, 0x76, 0x75, 0x73, 0x1E, 0x85, 0x8D, 0x32};
  auto has_reg = [&](int id) { for (auto [rid, n] : w.regs) if (rid == id) return true; return false; };
  int n105 = 0, n107 = 0;
  for (auto [id, n] : w.regs) { if (id == 105) n105 = n; if (id == 107) n107 = n; }
  auto assoc = [&](uint32_t h) { return association_key(w, h); };
  const size_t target = size_t(n105 + n107);
  const uint32_t cl_winner = cup_winner(w, 4);
  const int32_t cl_key = assoc(cl_winner);
  std::vector<uint32_t> out;
  auto taken = [&](uint32_t h) { return std::find(out.begin(), out.end(), h) != out.end(); };
  if (const Team* u = w.user_team()) {
    const int lr = first_league_regulation(w, u->handle);  // Competition_Team_GetLeagueRegulation mode 0
    const auto* r = lr >= 0 ? reg_of(w, lr) : nullptr;
    const bool league_won = r && (r->w304 & 0xC0000000u) == 0x40000000u && league_champion(w, lr) == u->handle;
    const uint32_t libertadores = regulation_complete(w, 10) ? cup_winner(w, 10) : last_season_champion(w, 10);
    if (icc_eligible(w, t, u->handle) && (u->handle == cl_winner || u->handle == libertadores || league_won))
      out.push_back(u->handle);
  }
  // shortcut: the game also lists an invalid reg 4 winner; reg 4's final is always played before this day, in June.
  if (cl_winner != kInv && !taken(cl_winner)) out.push_back(cl_winner);
  for (int r : kFixedLeagues) {
    if (out.size() >= target) break;
    const uint32_t h = league_champion(w, r);
    // shortcut: an invalid champion would be listed by the game when its key differs; these leagues are finished on this day in every season.
    if (h != kInv && !taken(h) && assoc(h) != cl_key) out.push_back(h);
  }
  for (uint32_t h : w.club_ranking) {
    const Team* tm = w.team_of(h);
    if (!tm || tm->kind != 0x45) continue;
    if (assoc(h) != cl_key) {
      if (taken(h)) continue;
      out.push_back(h);
    }
    break;
  }
  std::vector<uint32_t> cands;
  for (int r : kCand) {
    if (!has_reg(r)) continue;
    const uint32_t h = league_champion(w, r);
    if (std::find(cands.begin(), cands.end(), h) == cands.end() && assoc(h) != cl_key) cands.push_back(h);
  }
  return {out, cands, target};
}

bool day_icc_entrants(DayCtx& c) {
  World& w = c.w;
  const MlTables& t = c.t;
  Xorshift128& rng = c.rng;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };

  // Season build's International Champions Cup entrants on the day of calendar event 0x32 (probe 40 day 175,
  // ICC_SelectEntrants 0x141358BD0 read 2026-11-07; checked end to end by icc40.py): fixed picks (reg 4 winner, the
  // user club (see below), champions of regs 0x11, 0x13, 0x14, 0x12 outside the reg 4
  // winner's association, the first kind-0x45 club of the ranking table), then the champions of regs 0x15, 0x16,
  // 0x74, 0x76, 0x75, 0x73, 0x1E, 0x85, 0x8D, 0x32
  // go through Random_ShuffleTeams and fill, from the back, up to the reg 105 + reg 107 team count; the list is then
  // dealt (ContinentalGroups_DealByAssociation, 2 groups): reg 107 = group 0, reg 105 = group 1.
  // Order and keys as read 2026-12-03 (B5 C7, FINDINGS "B5 C7"): the user club first when Competition_Team_IccEligible
  // and it won reg 4 or reg 10, or is the champion of its own league whose row +0x304 bits 30-31 are 01; then the reg 4
  // winner; the fixed leagues only while the list is below the target; the first kind-0x45 club of the ranking table
  // ends that walk (taken when its key differs and it is not listed, skipped when listed). The association is
  // Competition_Team_AssociationKey (association_key) for every comparison and for the deal. The candidates are
  // de-duplicated among themselves only; clubs already listed stay in the shuffle and are skipped while filling.
  // Evidence: capture-verified only where probe 40 day 175 exercises them (fixed picks, key, candidates, deal); the
  // user-club branch, its order and the kind-0x45 walk stop are static-derived (decompile), not seen in any capture.
  // The lists go to World::reg_teams; the groups' fixtures are filed after the transfer area (see below).
  bool icc_new = false;
  {
    const bool ev32 = calendar_has_event(w, 0x32, w.date);
    if (ev32) {
      constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
      IccPicks p = icc_picks(w, t.competitions);
      std::vector<uint32_t>& out = p.fixed;
      std::vector<uint32_t>& cands = p.candidates;
      const size_t target = p.target;
      auto assoc = [&](uint32_t h) { return association_key(w, h); };
      auto taken = [&](uint32_t h) { return std::find(out.begin(), out.end(), h) != out.end(); };
      if (!cands.empty() && target > 0)
        block(Block::KnockoutDraw, 105, [&] {
          pes::competition::shuffle_teams(cands, rng);
          // shortcut: the game would list an invalid champion too; all ten leagues are finished on this day (captures of 2021, 2022 and 2023).
          for (size_t i = cands.size(); i-- > 0 && out.size() < target;)
            if (cands[i] != kInv && !taken(cands[i])) out.push_back(cands[i]);
          const auto dealt = pes::competition::deal_by_association(out, 2, assoc, rng);
          const size_t half = (dealt.size() + 1) / 2;
          // stored reversed (FINDINGS 2026-11-06: reg 107 = group 0 reversed, reg 105 = group 1 reversed; the fixtures of
          // probe 40 day 175 confirm the order)
          w.reg_teams[107].assign(dealt.rbegin() + long(dealt.size() - half), dealt.rend());
          w.reg_teams[105].assign(dealt.rbegin(), dealt.rbegin() + long(dealt.size() - half));
        });
      icc_new = !cands.empty() && target > 0;
    }
  }
  return icc_new;
}

void day_season_end_draw(DayCtx& c) {
  World& w = c.w;
  Xorshift128& rng = c.rng;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };

  // Next season's European lists (Competition_Season_EventDispatcher 0x14135EE70): on the day of reg 83's last round, once it has a
  // leader or winner, BuildEuropeanNext derives regs 3, 2 and 5, draws reg 2 (one Random_ShuffleTeams, probe 40 day 174: 16 clubs right
  // after the morale pass) and stores the three (row +0x234; probe 40 dump 14). The July build draws reg 2 again from this order.
  int64_t last83 = -1;
  for (const Match& m : w.matches) if (m.reg == 83) last83 = std::max(last83, day_number(m.date));
  // unverified: a season where reg 83 never has a winner (no stored lists; the July build then derives them itself).
  if (last83 >= 0 && last83 == day_number(w.date) && leader_or_winner(w, 83) != pes::competition::kInvalidTeamHandle) {
    auto lists = european_next_lists(w, c.t);
    if (auto it = lists.find(2); it != lists.end() && !it->second.empty())
      block(Block::KnockoutDraw, 2, [&] { pes::competition::shuffle_teams(it->second, rng); });
    for (auto& [r, l] : lists) w.next_entrants[r] = std::move(l);
    ++c.R.euro_lists_stored;
  }
}

void day_world_cup(DayCtx& c, bool found, uint32_t next_date, int64_t today) {
  World& w = c.w;
  const MlTables& t = c.t;
  Xorshift128& rng = c.rng;
  const MlOptions& opt = c.opt;
  auto block = [&](Block k, uint32_t item, auto&& body) { c.block(k, item, body); };

  // The national tournaments of 5 August (event day 216, build_include_keys): the World Cup qualifiers (key 11, regs 36 to 40: 2020, 2024, 2028
  // ...), key 12 (regs 0x2C, 0x2E, 0x68 and their groups: 2023, 2027 ...) and key 13 (reg 0x29, six groups: 2020, then 2023, 2027 ...,
  // include_key_event_year), in event-table order, after key 9: the friendlies of the manager's national team, every year. The entrants come from the entry keys by national ranking.
  {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d5 = day_number(make_date(ny, 8, 5));
    std::vector<int> due;
    if (day_number(w.date) < d5 && day_number(nd) >= d5) {
      if (w.reg_words.count(kNationalFriendlies) && (w.team_of(w.national_job) || w.reg_teams.count(kNationalFriendlies))) due.push_back(9);
      if ((ny & 3) == 0 && !t.competitions.rounds(36).empty() && t.competitions.include_regs.count(11) && w.reg_words.count(36)) due.push_back(11);
      for (const int key : {12, 13})
        if (const int ey = include_key_event_year(t.competitions, key, ny); ey >= 0 && ((ny ^ ey) & 3) == 0 && t.competitions.include_regs.count(key) && w.reg_words.count(key == 13 ? 41 : 44)) due.push_back(key);
    }
    const auto first = [](int key) { return key == 9 ? uint32_t(kNationalFriendlies) : key == 11 ? 36u : key == 12 ? 44u : 41u; };
    if (!due.empty()) block(Block::Filing, first(due.front()), [&] { build_include_keys(w, t, due, ny, rng); });
  }

  // World Cup group stage (reg 34, children (k << 10) | 34): season event 10 (day 216 = 5 August, year low bits 1: 2021, 2025 ...)
  // runs FUN_14135D830 (0x14135D830, read): the first N of every child group of regs 36 to 40 (N = child +0x304 bits 20-23)
  // goes to DrawByRegulation(0x22) = Competition_WorldCup_Draw 0x14155B160 (ported: pes::competition::draw_world_cup) and
  // is stored as reg 34's entrants. Probe 43 dump 3 -> 4 (4 -> 5 August 2021): the 32 entrants equal the top N of the
  // qualifier tables in 32 of 32, the 8 groups hold 4, and 48 records (6 per group, three league rounds on the dates of
  // 0x14298E288, in 2022) fill the lowest free slots. probable (set and records); the pots and the one-per-pot group shape equal
  // probes 43 and 44; the shuffled order is random in both (own generator copy).
  if (t.competitions.rounds(34).size() == 3) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d5 = day_number(make_date(ny, 8, 5));
    const bool wc_day = (ny & 3) == 1 && day_number(w.date) < d5 && day_number(nd) >= d5 && w.reg_words.count(34);
    // The previous tournament's records and lists go first: FillEntrantLists runs ResetRegulation on every regulation of include key 10 (regs 34, its
    // eight children and 35; probable, the same mechanism as the 1 January purge; no capture has an earlier tournament on 5 August, probe 43/44 had none).
    if (wc_day) free_include_key(w, t.competitions, 10);
    bool done = false;
    for (const Match& m : w.matches) done = done || m.reg == 34 || (m.reg >= 1024 && (m.reg & 0x3FF) == 34);
    if (wc_day && !done && group_format_supported(c, 34, 8)) {
      std::vector<uint32_t> in;
      for (int parent = 36; parent <= 40; ++parent)
        for (const auto& [id, rw] : w.reg_words) {
          if (rw.w76 != parent) continue;
          const auto table = reg_table(w, id);
          for (size_t k = 0; k < table.size() && k < (rw.w304 >> 20 & 0xF); ++k) in.push_back(table[k].team);
        }
      if (in.size() == 32) {
        // Own copy of the generator: the game's draws here are not modelled in the stream, and the free-run tests are sensitive to it.
        Xorshift128 wc_rng = rng;
        if (opt.world_cup_state) wc_rng.s = *opt.world_cup_state;
        block(Block::KnockoutDraw, 34, [&] {
          // Competition_WorldCup_Draw: confederation lists = the child groups of regs 36, 39, 40, 37, 38.
          std::array<std::vector<uint32_t>, 5> confed;
          static constexpr int kParents[5] = {36, 39, 40, 37, 38};
          for (size_t c = 0; c < 5; ++c)
            for (const auto& [id, rw] : w.reg_words)
              if (rw.w76 == kParents[c])
                if (const auto lt = w.reg_teams.find(id); lt != w.reg_teams.end()) confed[c].insert(confed[c].end(), lt->second.begin(), lt->second.end());
          const auto key = [&](uint32_t h) -> uint32_t {
            for (const auto& [th, r] : w.nation_ranking) if (th == h) return r;
            return 0xFFFFFFFFu;
          };
          in = pes::competition::draw_world_cup(in, confed, key, wc_rng);
        });
        w.reg_teams[34] = in;
        std::vector<uint32_t> recs;
        // Group matches: BuildLeague's World Cup table (legs 1: 0x1413F42C0), equal to the 8 groups of probe 43 dump 4.
        for (int k = 1; k <= 8; ++k) {
          const int id = (k << 10) | 34;
          const std::vector<uint32_t> grp(in.begin() + 4 * (k - 1), in.begin() + 4 * k);
          w.reg_teams[id] = grp;
          enter_competition(w, id, grp);  // the group children hold slots (probe 43 dump 9: 4 per group)
          for (const auto& lm : group_matches(w, id, grp)) {
            Match m;
            m.reg = id;
            m.round = int(lm.round);
            for (const auto& d : t.competitions.rounds(34)) if (d.round == m.round) m.date = date_from_day_number(day_number(make_date(ny + 1, 1, 1)) + d.day);
            m.home = lm.slot14;
            m.away = lm.slot18;
            m.rules.leg = 2;
            recs.push_back(add_record(w, m));
          }
        }
        block(Block::Filing, 34, [&] {
          for (uint32_t r : recs)
            for (auto it = w.matches.rbegin(); it != w.matches.rend(); ++it)
              if (it->record == r) { file_match(w, t.competitions, *it, wc_rng); break; }
        });
      }
    }
  }
}

namespace {
// One match between two clubs as the whole competition: the old record is freed (ResetRegulation's slot part included) and the new one filed.
void file_single_match(DayCtx& c, int reg, uint32_t home, uint32_t away, const pes::competition::RoundDate& row, int year) {
  World& w = c.w;
  drop_regs(w, {reg});
  clear_competition_slots(w, {reg});
  w.reg_teams[reg] = {home, away};
  enter_competition(w, reg, {home, away});
  Match m;
  m.reg = reg;
  m.round = row.round;
  m.date = date_from_day_number(day_number(make_date(year, 1, 1)) + row.day);
  m.home = home;
  m.away = away;
  detail::set_rules(w, m, 2);
  c.file_records(reg, {add_record(w, m)});
}
}  // namespace

void day_reg103(DayCtx& c, bool found, uint32_t next_date, int64_t today) {
  World& w = c.w;
  const MlTables& t = c.t;
  // Competition_Season_FillSpecialEntrants (0x14135FEF0, read) on the day of calendar event 0x13: [the user's club, the club with team id 4971]. Its
  // date (0x141584290, read) is 29 June for a club of the August-to-May zone and 23 December for the others. All 147 captures between 7 March and
  // 30 June hold this one record (round 0, leg 2), the two of 6 March before the day step hold none; the July build frees it.
  // shortcut: the game kinds with several managers (all their clubs of one division, or the shared list) are not modelled.
  if (t.competitions.rounds(103).empty() || !w.reg_words.count(103)) return;
  // The event is asked for per day (Calendar_DayHasEvent): the day's row still holds last year's slot when the new one is filled in.
  const int64_t reached = found ? day_number(next_date) : today + 1;
  uint32_t event = kDateInvalid;
  for (int64_t d = day_number(w.date) + 1; d <= reached; ++d)
    if (const uint32_t date = date_from_day_number(d); calendar_has_event(w, 0x13, date)) event = date;
  if (event == kDateInvalid) return;
  const Team* user = w.user_team();
  const auto other = std::find_if(w.teams.begin(), w.teams.end(), [](const Team& x) { return (x.handle >> 14) == 4971; });
  if (!user || other == w.teams.end()) return;
  file_single_match(c, 103, user->handle, other->handle, t.competitions.rounds(103, icc_eligible(w, t.competitions, user->handle) ? 0 : 1).front(), int(event & 0xFFFF));
}

void day_reg108(DayCtx& c, bool found, uint32_t next_date, int64_t today) {
  World& w = c.w;
  const MlTables& t = c.t;

  // Reg 108 (one match, round 53, 27 June; season event 8, day 114 = 25 April): step 8 of RunMLSteps = FUN_141361880 (0x141361880,
  // read) runs when calendar event type 0x36 is on the day. In the Master League mode (0x13) it needs the winner X of the Club
  // World Cup final (reg 1, round 53: FUN_14151B3E0 case "cup") to be the user's club; FUN_141361970 (read) then stores
  // [X, the club with team id 5129 (0x5024000)] as reg 108's entrants and FillEntrantLists files the match: the old record is
  // freed, the new one takes the lowest free slot. Probe 42 dump 3 -> 4 (18 March -> 27 June 2021): list [103, 5129], record
  // 10239 (slots 10209 to 10238 were taken by regs 135 and 136 on 12 April), round 53, 27 June, leg 2. probable.
  // shortcut: the mode-0x14 branch (any X) and a cup final that is not recorded are not modelled.
  if (t.competitions.rounds(108).size() == 1 && w.reg_words.count(108)) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d114 = day_number(make_date(ny, 1, 1)) + 114;
    if (day_number(w.date) < d114 && day_number(nd) >= d114 && calendar_has_event(w, 54, date_from_day_number(d114))) {
      uint32_t x = pes::competition::kInvalidTeamHandle, other = pes::competition::kInvalidTeamHandle;
      for (const Match& m : w.matches) if (m.reg == 1 && m.round == 53 && (m.played || m.recorded)) x = tie_winner(m);
      for (const Team& tm : w.teams) if ((tm.handle >> 14) == 5129) other = tm.handle;
      const Team* xt = x != pes::competition::kInvalidTeamHandle ? w.team_of(x) : nullptr;
      if (xt && xt->user && other != pes::competition::kInvalidTeamHandle) file_single_match(c, 108, x, other, t.competitions.rounds(108)[0], ny);
    }
  }
}

void day_reg106(DayCtx& c, bool found, uint32_t next_date, int64_t today) {
  World& w = c.w;
  const MlTables& t = c.t;
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // Reg 106 (4 clubs, one round robin; 6 records): season event 7 (day 360 = 27 December) runs FUN_141357AD0 (0x141357AD0,
  // read) for it: ResetRegulation frees its records and FillEntrantLists files the next edition's fixtures, so the lowest-free
  // allocation lands in the same slots. Probe 45 dump 16 -> 17: records 7011 to 7016 were the 2 / 5 / 8 January 2021 matches
  // (played) and are now unplayed 2 / 5 / 8 January 2022 matches in the same slots, same regulation words, list rewritten.
  // The date rows are the three at 0x14298E788. probable (slots, dates, rounds). The new club list is picked by pick_reg106
  // (FUN_1413598c0 on the event type 0x34 day, 26 December; 0x141357AD0 only stores it): probe 45 gives the game's four clubs
  // in order. Event 0x34 makes 26 December a stop day in every year's table, so this step starts on it and the pick sees that day's state.
  // A tournament never held in the career (the first December of a career that began in July) takes the creation list instead of the ranked pick.
  const bool never_held = w.last_results && !w.last_results->count(106);
  if (t.competitions.rounds(106).size() == 3 && w.reg_words.count(106) && (never_held || (w.reg_teams.count(106) && w.reg_teams[106].size() == 4))) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int64_t d27 = day_number(make_date(int(nd & 0xFFFF), 12, 27));
    if (day_number(w.date) < d27 && day_number(nd) >= d27) {
      drop_regs(w, {106});
      clear_competition_slots(w, {106});  // ResetRegulation's slot part
      if (never_held) {
        auto first = creation_detail::reg106_first_list(w, t, w.user_team(), c.rng);
        if (first.size() != 4) return;
        w.reg_teams[106] = std::move(first);
      } else {
        // The new club list: FUN_1413598c0 at the event type 0x34 day (26 December), see pick_reg106.
        pes::competition::Reg106Input in;
        if (const Team* u = w.user_team()) in.user = u->handle;
        const Match* final10 = nullptr;
        for (const Match& m : w.matches) if (m.reg == 10 && (!final10 || m.round > final10->round)) final10 = &m;
        if (final10 && (final10->played || final10->recorded)) in.cup_winner = tie_winner(*final10);
        for (int lg : {29, 67, 161, 120, 162, 167, 52}) in.champions.push_back(league_champion(w, lg));
        in.association = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm ? int32_t(tm->country) : -1; };
        in.rank = [&](uint32_t h) {
          const auto it = std::find_if(w.club_ranking.begin(), w.club_ranking.end(), [&](uint32_t x) { return x >> 14 == h >> 14; });
          return uint32_t(it - w.club_ranking.begin());
        };
        in.eligible = [&](uint32_t h) { return creation_detail::reg106_eligible(w, t.competitions, h); };
        if (const World::RegWords* r106 = reg_of(w, 106)) in.count = r106->w30c & 0x7F;  // FUN_1413598C0: +0x30C & 0x7F
        // The user club's champion test (Competition_Reg106_PickRanked 0x141359A60, read 2026-12-02): its league regulation
        // (Competition_Team_GetLeagueRegulation mode 0 = first_league_regulation) of type 5 -> the leaders of the country's
        // period-9/10 regulations, or of its period-7/8 ones when it has no period-9/10 one; any other type -> its own leader
        // when the row's +0x304 bits 30-31 are 01. probable: no capture has the user club in reg 106.
        if (in.user != pes::competition::kInvalidTeamHandle) {
          const int lg = first_league_regulation(w, in.user);
          if (const World::RegWords* lr = lg >= 0 ? reg_of(w, lg) : nullptr) {
            if (lr->type == 5) {
              std::vector<int> late, early;
              for (const auto& [id, n] : w.regs)
                if (const World::RegWords* r = reg_of(w, id); r && area_of(*r) == area_of(*lr)) {
                  const int p = period_of(*r);
                  if (p == 9 || p == 10) late.push_back(id);
                  else if (p == 7 || p == 8) early.push_back(id);
                }
              for (int id : late.empty() ? early : late) in.user_is_league_champion = in.user_is_league_champion || leader_or_winner(w, id) == in.user;
            } else {
              in.user_is_league_champion = (lr->w304 >> 30) == 1 && leader_or_winner(w, lg) == in.user;
            }
          }
        }
        auto picked = pes::competition::pick_reg106(in);
        // Competition_Season_FillShortList (mode 0) when short; still short, the game stores nothing (the old list stays).
        if (picked.size() < in.count) fill_short_list(w, t.competitions, picked, in.count, 0);
        if (picked.size() == in.count) w.reg_teams[106] = picked;
      }
      std::vector<uint32_t> recs;
      const auto table = pes::competition::league_round_table(4, w.reg_words[106].w308 >> 29, false);
      for (const auto& lm : pes::competition::league_matches(table, w.reg_teams[106])) {
        Match m;
        m.reg = 106;
        m.round = int(lm.round);
        for (const auto& d : t.competitions.rounds(106)) if (d.round == m.round) m.date = date_from_day_number(day_number(make_date(int(nd & 0xFFFF) + 1, 1, 1)) + d.day);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.rules.leg = 2;
        recs.push_back(add_record(w, m));
      }
      enter_competition(w, 106, w.reg_teams[106]);
      file_records(106, recs);
    }
  }
}

void day_icc_fixtures(DayCtx& c, bool icc_new) {
  World& w = c.w;
  const MlTables& t = c.t;
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { c.file_records(item, recs); };

  // The ICC groups' fixtures (regs 105 and 107, 4 clubs, one round robin on date case 34), filed right after the
  // transfer area on the day of event 0x32 (probe 40 day 175: records 6011-6022, 3 draws each). Same builder as the
  // setup-time leagues (league_round_table / league_matches), lowest free record indices.
  if (icc_new && t.competitions.rounds(105).size() == 3) {
    // The previous season's fixtures of both regulations are replaced: their record slots are free again (probe 40:
    // the dump before holds 2020 records 6011-6022, the dump after the new ones in the same slots).
    for (const Match& m : w.matches)
      if (m.reg == 105 || m.reg == 107)
        for (auto& day : w.day_matches) day.erase(std::remove(day.begin(), day.end(), int(m.record)), day.end());
    w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [](const Match& m) { return m.reg == 105 || m.reg == 107; }), w.matches.end());
    clear_competition_slots(w, {105, 107});  // ResetRegulation's slot part
    std::set<uint32_t> used;
    for (const Match& m : w.matches) used.insert(m.record);
    uint32_t next_rec = 0;
    std::vector<uint32_t> recs;
    for (int id : {105, 107}) {
      const auto rw = w.reg_words.find(id);
      const auto tl = w.reg_teams.find(id);
      if (rw == w.reg_words.end() || tl == w.reg_teams.end() || tl->second.size() < 2) continue;
      const auto table = pes::competition::league_round_table(uint32_t(tl->second.size()), rw->second.w308 >> 29, false);
      enter_competition(w, id, tl->second);
      for (const auto& lm : pes::competition::league_matches(table, tl->second)) {
        while (used.count(next_rec)) ++next_rec;
        used.insert(next_rec);
        Match m;
        m.record = next_rec;
        m.reg = id;
        m.round = int(lm.round);
        if (const int day = pes::competition::match_day(t.competitions.rounds(105), lm.round); day >= 0)
          m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && day < 180), 1, 1)) + day);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.rules.leg = 2;
        w.matches.push_back(m);
        recs.push_back(m.record);
        file_on_day(w, m);
      }
    }
    std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    if (!recs.empty()) file_records(105, recs);
  }
}

}  // namespace detail
}  // namespace pes::ml
