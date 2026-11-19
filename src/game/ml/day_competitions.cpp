// The day step's competition passes (moved from run_day in ml_day.cpp, 2026-11-20, engineering audit step 8 stage 5; no change). Each takes the
// step's DayCtx (ml_day_internal.h); run_day calls them in its order. So far: the season-end playoffs (day_playoffs).
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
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

namespace detail {

// The bodies keep run_day's names: w, t, rng and R are the context's, block and file_records forward to it.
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
  // shortcut: the period-12 split leagues (FUN_141343D70, regs 151 and 159 on probe 40
  // day 149) are not ported.
  for (auto [league, po] : {std::pair<int, int>{79, 83}, std::pair<int, int>{80, 84}}) {
    const auto rw = w.reg_words.find(po);
    if (rw == w.reg_words.end() || t.playoff_dates.size() != 4) continue;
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
    const auto dates = pes::competition::apply_date_mode(t.playoff_dates, rw->second.w300 >> 29);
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
    block(Block::Filing, uint32_t(po), [&] { for (Match& m : made) file_match(w, t, m, rng); });
    for (Match& m : made) {
      w.matches.push_back(m);
      const int doy = day_of_year(m.date);
      if (doy >= 0 && size_t(doy) < w.day_matches.size()) w.day_matches[size_t(doy)].push_back(int(m.record));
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
    block(Block::Filing, uint32_t(po), [&] { made = create_table_playoff(w, t, league, po, rng); });
    R.playoffs_created += made;
  }

  // Italy's second division (case 0x52 -> Competition_Playoff_BuildItaly -> reg 85): see create_italy_playoff. probe 40:
  // reg 82's table has an 11 point gap between 3rd (70) and 4th (59), so the game files nothing (no reg 85 record in
  // any dump).
  {
    std::vector<uint32_t> recs;
    if (create_italy_playoff(w, t, recs)) {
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
  // shortcut: a club that already holds a European place (set from FUN_141352fc0) is replaced in the game by the next
  // club of the period-11 table; not ported (no probe has it). Only a 2-club bracket.
  {
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches)
      if (m.reg == 4) {
        any = true;
        all = all && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    if (any && all && today_last)
      for (const auto& [reg, row_n] : w.regs) {
        const auto rw = w.reg_words.find(reg);
        const auto dt = t.euro_playoff_dates.find(reg);
        if (rw == w.reg_words.end() || dt == t.euro_playoff_dates.end() || (rw->second.w308 >> 23 & 0x3F) != 23 ||
            (rw->second.w304 >> 8 & 1))
          continue;
        bool exists = false;
        for (const Match& m : w.matches) exists = exists || m.reg == reg;
        if (exists) continue;
        std::vector<uint32_t> e;
        for (const auto& q : t.qual_slots) {
          if (q.target != reg || q.pos < 13) continue;
          bool src_any = false, src_done = true;
          for (const Match& m : w.matches)
            if (m.reg == q.reg) { src_any = true; src_done = src_done && (m.played || m.recorded); }
          if (!src_any || !src_done) continue;
          const auto tab = carried_table(w, q.reg);
          if (size_t(q.pos - 13) >= tab.size()) continue;
          const uint32_t h = tab[size_t(q.pos - 13)].team;
          if (std::find(e.begin(), e.end(), h) == e.end()) e.push_back(h);
        }
        if (e.size() != 2) continue;
        const auto dates = pes::competition::apply_date_mode(dt->second, rw->second.w300 >> 29);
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
        block(Block::Filing, uint32_t(reg), [&] { for (Match& m : made) file_match(w, t, m, rng); });
        for (const Match& m : made) {
          w.matches.push_back(m);
          const int doy = day_of_year(m.date);
          if (doy >= 0 && size_t(doy) < w.day_matches.size()) {
            auto& day = w.day_matches[size_t(doy)];
            day.insert(std::upper_bound(day.begin(), day.end(), int(m.record)), int(m.record));
          }
        }
        std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
        ++R.euro_playoffs_created;
      }
  }
}

}  // namespace detail
}  // namespace pes::ml
