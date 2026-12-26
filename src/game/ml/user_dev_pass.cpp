#include "ml/user_dev_pass.h"

#include <algorithm>

#include "competition/club_ranking.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/messages.h"
#include "ml/user_training.h"
#include "team/rating.h"

namespace pes::ml {
namespace {

World::TrainingEntry* entry_of(World& w, uint32_t idx) { return const_cast<World::TrainingEntry*>(find_training_entry(w, idx)); }

// Calendar_TransferWindowStatus (0x14150D990) gives 1 or 2 on `date`: a match of any two known teams on the day (Calendar_DayMatches_Status
// 0x14151CC70: 1, and 2 when it is the manager's; with `today` any match in that day's row of the calendar, whatever its year, else one of
// the date not yet played), or the day's events
// (ml::event_day_status; the August-start flag only turns 2 into 1, so it does not matter here), or a season-event day.
bool window_status(const World& w, const MlTables& t, uint32_t date, bool today) {
  constexpr uint32_t kNone = pes::competition::kInvalidTeamHandle;
  for (const Match& m : w.matches)
    if ((today ? m.date >> 16 == date >> 16 : m.date == date && !m.played) && m.home != kNone && m.away != kNone) return true;
  return event_day_status(w, date, w.duty_from, w.august_start) != 0 || season_event_day(t, date);
}

bool is_in_phase_elsewhere(const World& w, uint32_t idx, int phase) {
  const Team* team = w.team_of(w.players[idx].team0);
  if (!team) return true;
  for (uint32_t m : team->roster)
    if (m != idx && w.dev[m].phase == phase) return true;
  return false;
}

// What the World holds is enough to say that PlayerDev_SpecialPhaseGate (0x14153D290 and its callees, read session 145) is false for `ph`.
bool special_phase_excluded(const World& w, const pes::team::DevTables& t, uint32_t idx, int ph) {
  const World::TrainingEntry* e = find_training_entry(w, idx);
  const int apps = e ? e->appearances : 0, age = w.players[idx].age, mark = w.dev[idx].phase_mark;
  switch (ph) {
    case 1: return apps == 0;                                   // wants +0x10C != 0 (and +0x13C == 3)
    case 2: return apps < 10;                                   // +0x138 == 10: the user matches in which he had the top rating
    case 18: case 19:                                           // the phase-change stamp wants a category-6 phase, no stamp the mark and age 30
      return phase_category(t, w.dev[idx].phase) != 6 && (mark != ph || age < 30);
    case 20: return apps < 50 || age > 21;
    case 21: return !e || age > 23;                             // the top three of +0x16C, at least 10
    default: return false;
  }
}

}  // namespace

bool window_month_turn(const World& w, const MlTables& t) {
  if (!window_status(w, t, w.date, true)) return false;
  uint32_t d = w.date;
  for (int k = 0; k < 0x16D; ++k) {
    d = date_from_day_number(day_number(d) + 1);
    if (window_status(w, t, d, false)) break;
  }
  return date_month(d) != date_month(w.date);
}

void add_progress(World& w, uint32_t idx, int delta) {
  auto& d = w.dev[idx];
  const int8_t dl = int8_t(delta);
  if (dl < 1 || d.progress < 0xFF - dl) {
    d.progress = dl < 0 && d.progress < -dl ? 0 : uint8_t(d.progress + dl);
    return;
  }
  if (d.progress == 0xFF) return;
  const Team* club = w.team_of(w.club_job);
  if (!club || w.players[idx].team0 != w.club_job) { d.progress = 0xFF; return; }
  const World::TrainingEntry* own = find_training_entry(w, idx);
  if (!own || uint32_t(own->appearances) < 100) { d.progress = 0xFE; return; }
  uint32_t top = 0;
  for (uint32_t m : club->roster) {
    const World::TrainingEntry* e = find_training_entry(w, m);
    const uint32_t apps = m == idx ? uint32_t(own->appearances) : e ? uint32_t(e->appearances) : 0;
    const int p = w.dev[m].progress;
    if (p >= 0x80 && p <= 0xFE && top < apps) top = apps;
  }
  d.progress = uint32_t(own->appearances) == top ? 0xFF : 0xFE;
}

UserDevPassReport user_dev_pass(World& w, const MlTables& t) {
  UserDevPassReport r;
  const Team* user = w.user_team();
  if (!user) return r;
  r.ran = true;
  const std::vector<uint32_t> roster = user->roster;  // the loop reads the squad as it stands; nothing here changes it
  r.hold = w.training_hold_key >> 32 == 0;  // shortcut: the invalid ref is taken as id 0 (SquadRef_Invalid's id word is 0 in every dump)
  if (r.hold && (r.gate_a = window_month_turn(w, t))) {
    struct Item { uint32_t idx; uint32_t v; };
    std::vector<Item> fame, rating;
    for (uint32_t idx : roster) {
      fame.push_back({idx, w.players[idx].f13c});  // Player::f13c holds +0x13C >> 6 & 0xFFF
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      rating.push_back({idx, uint32_t(pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF)});
    }
    auto greater = [](const Item& a, const Item& b) { return a.v > b.v; };
    pes::competition::msvc_sort(fame, greater);
    pes::competition::msvc_sort(rating, greater);
    const uint32_t captain = user->captain < roster.size() ? roster[user->captain] : UINT32_MAX;
    for (uint32_t idx : roster) {
      bool top = idx == captain;
      for (size_t k = 0; k < 4 && k < fame.size(); ++k) top = top || fame[k].idx == idx;
      for (size_t k = 0; k < 4 && k < rating.size(); ++k) top = top || rating[k].idx == idx;
      if (top) { add_progress(w, idx, 1); ++r.progress_awards; }
    }
  }
  for (uint32_t idx : roster) {
    auto& d = w.dev[idx];
    if (r.hold) {
      training_cap_pairs(d, t.dev, t.training);
      training_apply(d, find_training_entry(w, idx), t.dev, t.training);
    }
    const int old = d.phase;
    const DevBytes b{d.phase, d.pairs, uint8_t(d.progress)};
    const int n = next_phase(b, t.dev, [&](int ph) {
      if (ph >= 14 && ph <= 17) return !is_in_phase_elsewhere(w, idx, ph);
      if (special_phase_excluded(w, t.dev, idx, ph)) return false;
      ++r.unsupported_gate[size_t(ph)];
      r.issues.push_back("user_dev_pass: special-phase gate " + std::to_string(ph) + " not ported (player " + std::to_string(idx) +
                         "); taken as false");
      return false;
    });
    World::TrainingEntry* e = entry_of(w, idx);
    if (old != 0 && e && e->since_phase <= 14) continue;  // locked
    if (n >= 1 && n <= 0x16) {
      d.phase = n;
      d.bucket = phase_bucket_flag(t.dev, n) ? 1 : 0;
      if (e) {
        e->since_phase = 0;
        World::Message m = player_message(w, msg::kRoleChanged, idx);
        m.w28 = uint16_t(n);
        post_message(w, m);
      }
      ++r.phase_changes;
    } else if (old >= 1 && old <= 0x16) {
      const int nb = dev_bucket(DevBytes{d.phase, d.pairs, uint8_t(d.progress)}, t.dev);
      if (d.bucket < nb) {
        d.bucket = nb;
        if (e) e->since_phase = 0;
        ++r.bucket_raises;
      }
    }
  }
  return r;
}

}  // namespace pes::ml
