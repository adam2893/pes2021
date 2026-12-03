#include "ml/user_dev_pass.h"

#include <algorithm>

#include "competition/club_ranking.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/user_training.h"
#include "team/rating.h"

namespace pes::ml {
namespace {

World::TrainingEntry* entry_of(World& w, uint32_t idx) { return const_cast<World::TrainingEntry*>(find_training_entry(w, idx)); }

// FUN_14150D990's result in 1..2 on `date`: a user-club match on the day (FUN_14151CC70; with flag 1 any match dated that day, with flag
// 0 one not yet played) or the day's events (ml::event_day_status; the August-start flag only turns 2 into 1, so it does not matter here).
bool window_status(const World& w, uint32_t date, bool flag, std::vector<std::string>* issues) {
  for (const Match& m : w.matches) {
    if (m.date != date || (!flag && m.played)) continue;
    const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    if (h && a && (h->user || a->user)) return true;
  }
  const int s = event_day_status(w, day_of_year(date), date, w.duty_from, w.august_start, issues);
  return s == 1 || s == 2;
}

bool is_in_phase_elsewhere(const World& w, uint32_t idx, int phase) {
  const Team* team = w.team_of(w.players[idx].team0);
  if (!team) return true;
  for (uint32_t m : team->roster)
    if (m != idx && w.dev[m].phase == phase) return true;
  return false;
}

}  // namespace

bool window_month_turn(const World& w, std::vector<std::string>* issues) {
  if (!window_status(w, w.date, true, issues)) return false;
  uint32_t d = w.date;
  for (int k = 0; k < 0x16D; ++k) {
    d = date_from_day_number(day_number(d) + 1);
    if (window_status(w, d, false, issues)) break;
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
  if (r.hold && (r.gate_a = window_month_turn(w, &r.issues))) {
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
      if (e) e->since_phase = 0;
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
