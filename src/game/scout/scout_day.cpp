// See scout_day.h.
#include "scout/scout_day.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/regulation_queries.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/scout_step.h"

namespace pes::scout {

uint32_t scout_list_next_day(uint32_t today) {
  int y = ml::date_year(today), m = ml::date_month(today), d = ml::date_day(today) + 1;
  if (d > ml::month_length(m)) { d = 1; ++m; }  // 0x140F1B8A0's table is month_length's (no leap day)
  if (m > 12) { m = 1; ++y; }
  return ml::make_date(y, m, d);
}

bool set_scout_order(ml::World& w, size_t scout, const ScoutOrder& o) {
  // The menu's lists of positions for the kinds 2, 3 and 4, 13 first in each.
  static constexpr uint32_t kForwards[] = {13, 12, 11, 10, 9}, kMidfielders[] = {13, 8, 5, 7, 6, 4}, kDefenders[] = {13, 1, 3, 2};
  const auto holds = [&](const auto& list) { return std::find(std::begin(list), std::end(list), o.position) != std::end(list); };
  const bool position = o.kind == 2 ? holds(kForwards) : o.kind == 3 ? holds(kMidfielders) : o.kind == 4 ? holds(kDefenders) : true;
  if (!w.scout || scout >= w.scout->records.size() || o.kind > 5 || !position || o.region > 24 || o.region == 19 || o.mode < 1 || o.mode > 5) return false;
  ScoutRecord& r = w.scout->records[scout];
  const ScoutRecord before = r;
  r.w1c = (r.w1c & ~0xFFu) | (o.active ? 1u : 0u);  // a byte
  r.kind = o.kind;
  r.position = o.kind == 5 ? 0 : o.kind < 2 ? 13 : o.position;
  r.flags = (r.flags & ~0x3FFu) | (o.within_budget ? 0x100u : 0u) | o.region;
  r.mode = o.mode;
  r.last_day = w.date;
  if (r.position != before.position || r.kind != before.kind || r.mode != before.mode || ((r.flags ^ before.flags) & 0x3FF) != 0 || uint8_t(r.w1c) != uint8_t(before.w1c))
    r.flags &= ~0x400u;  // the "nobody found" message may come again
  return true;
}

void scout_report_read(ml::World& w, size_t scout) {
  if (w.scout && scout < w.scout->records.size()) w.scout->records[scout].flags &= ~0x800u;
}

ScoutArea scout_area(const ml::World& w, const ScoutTables& t, uint32_t region) {
  ScoutArea out;
  const auto row = std::find_if(t.filter_rows.begin(), t.filter_rows.end(), [&](const auto& r) { return r[0] == region; });
  if (!t.filter_loaded || row == t.filter_rows.end()) return out;
  out.country = area_country((*row)[1]);
  for (const auto& [id, count] : w.regs)
    if (const ml::World::RegWords* r = ml::reg_of(w, id); r && r->area() == int((*row)[1]) && (r->period() == 1 || r->period() == 6 || r->period() == 11)) out.competitions.push_back(id);
  return out;
}

ScoutBlock scout_creation_block(uint32_t career_start) {
  ScoutBlock b;
  for (size_t i = 0; i < b.records.size(); ++i) {
    ScoutRecord& r = b.records[i];
    r.flags = 0x100;
    r.mode = 5;
    r.kind = i == 0 ? 0 : 1;
    r.w1c = i == 0 ? 1 : 0;
    r.last_day = career_start;
  }
  return b;
}

void scout_post_day(ml::World& w, const ml::MlTables& t, uint32_t today, std::vector<std::string>& issues) {
  if (!w.scout || !w.scene_active || w.job.dismissed || !ml::first_window_open(w, today).value_or(false)) return;  // scout_day reports a missing input
  if (w.transfer_stops == 31 && ml::calendar_has_event(w, 0x31, today)) issues.push_back("scout day: event 0x31 with stops 31 (Never): the extra step is not ported");
  const std::vector<ScoutEntry>& found = w.scout->found;
  const auto known = [&](const ScoutEntry& e) { return uint16_t(e.ref) < w.players.size() && uint16_t(e.ref) < w.dev.size(); };
  const auto special = std::find_if(found.begin(), found.end(), [&](const ScoutEntry& e) { return e.grade >= 6 && e.grade <= 8 && known(e); });
  if (special != found.end()) {
    const auto& dev = w.dev[uint16_t(special->ref)];
    ml::World::Message m = ml::new_message(ml::msg::kScoutedSpecial);
    m.a = special->ref;
    m.team = special->club;
    m.w28 = uint16_t(special->grade);
    if (special->grade == 6) m.w2a = uint16_t(dev.phase);
    if (special->grade == 7)
      for (size_t j = 0; j < 0x29; ++j)
        if (dev.f[size_t(t.development.dev.skill_ids[j]) % dev.f.size()] == 1) m.w2a = uint16_t(j);
    ml::post_message(w, m);
  } else if (!found.empty()) {
    ml::World::Message m = ml::new_message(ml::msg::kScoutedPlayers);
    if (found.size() == 1) m.a = found.front().ref;
    m.w28 = uint16_t(found.size());
    ml::post_message(w, m);
  }
  w.scout->found.clear();
}

ScoutDayReport scout_day(ml::World& w, const ml::MlTables& t, bool stop_status_2, pes::competition::Xorshift128& rng) {
  ScoutDayReport rep;
  if (!w.scout) {
    rep.issues.push_back("scout day: no scout block in the World (seed World::scout); the check did not run");
    return rep;
  }
  // ComAgent_DailyWorkGate(today, 0) and EditData +0x17B5788 >= 0.
  if (!w.scene_active || w.job.dismissed) return rep;
  const std::optional<bool> open = ml::first_window_open(w, w.date);
  if (!open) {
    rep.issues.push_back("scout day: +0x1789488 clear and events 5 / 8 missing (Calendar_NextContractWindowEnd); the check did not run");
    return rep;
  }
  if (!*open) return rep;
  rep.gated = true;
  ScoutBlock& b = *w.scout;
  if (stop_status_2)
    for (auto& rec : b.records)
      for (auto& s : rec.slots) s.flag = 0;
  std::vector<uint64_t> negotiating;
  for (const uint32_t p : ml::negotiated_players(w.deals))
    if (p < w.players.size()) negotiating.push_back(native_ref(w, p));
  scout_upkeep(w, b, negotiating);
  if (w.date == w.season_start) return rep;
  scout_update_ratings(w, t, b);
  size_t active = 0;
  for (const auto& rec : b.records) active += uint8_t(rec.w1c) != 0;
  const uint32_t bar = active ? 30 / uint32_t(active) : 0;
  const ml::Team* user = w.user_team();
  for (size_t i = 0; i < 3; ++i) {
    const ScoutRecord& rec = b.records[i];
    if (uint8_t(rec.w1c) == 0) continue;
    const uint32_t draw = rng.below(1000);
    ++rep.draws;
    uint8_t mode = 0;
    if (draw < bar && !ref_valid(rec.ref)) mode = 1;
    else if (rec.last_day == ml::kDateInvalid || ml::days_between(w.date, rec.last_day) <= 13) continue;
    if (!user) {
      rep.issues.push_back("scout day: a step is due but the World has no user club; skipped");
      continue;
    }
    const ClubPlan plan = agent_club_plan(w, t, size_t(user - w.teams.data()));  // FUN_140EE1920's copy
    ScoutStepInput in;
    in.tables = &t;
    in.scout = &t.transfers.scout;
    in.plan = &plan;
    in.mode = mode;
    const ScoutStepReport r = scout_step(w, b, i, in, rng);
    ++rep.steps;
    rep.issues.insert(rep.issues.end(), r.issues.begin(), r.issues.end());
    if (r.wake_date != ml::kDateInvalid) {  // the step's no-result branch: its message, then the date
      ml::post_message(w, ml::new_message(ml::msg::kScoutedNobody));
      w.user_wake_date = r.wake_date;
    }
  }
  if (!b.found.empty()) w.user_wake_date = scout_list_next_day(w.date);  // FUN_140F1B8A0
  return rep;
}

}  // namespace pes::scout
