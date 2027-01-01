#include "ml/deadline_day.h"

#include <algorithm>
#include <array>

#include "ml/agent_queue.h"
#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/negotiation_news.h"
#include "ml/ml_day_internal.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"
#include "scout/club_pass.h"
#include "scout/day_calendar.h"
#include "scout/scout_day.h"

namespace pes::ml {
namespace {

struct CommandHours { int command; uint32_t hours; };
// The game's table 0x14298A7B0 (23 rows {command, hours}), in its order.
constexpr std::array<CommandHours, 23> kCommandHours{{{0, 1}, {1, 0}, {2, 2}, {3, 2}, {4, 0}, {5, 1}, {6, 0}, {7, 0}, {9, 0}, {10, 3}, {11, 2}, {14, 2},
                                                      {12, 2}, {13, 2}, {15, 3}, {16, 3}, {17, 1}, {18, 1}, {19, 2}, {20, 2}, {21, 1}, {22, 2}, {25, 0}}};
constexpr uint32_t kLeavesLastHour = 0x59FD00;  // commands 8, 10 to 16, 19, 20, 22

}  // namespace

bool is_deadline_day(const World& w, uint32_t date) {
  return day_has_event(w, date, kEventSummerWindowEnd) || day_has_event(w, date, kEventWinterWindowEnd);
}

void begin_deadline_day(World& w) {
  if (w.deadline_started || !is_deadline_day(w, w.date)) return;
  w.deadline_started = 1;
  w.deadline_hours = kDeadlineDayHours;
}

uint32_t deadline_command_hours(uint32_t hours_left, int command) {
  if (hours_left == 0) return 0;
  const auto row = std::find_if(kCommandHours.begin(), kCommandHours.end(), [&](const CommandHours& c) { return c.command == command; });
  const uint32_t hours = row == kCommandHours.end() ? 0xFFFFFFFFu : row->hours;
  if (hours_left == 1) return command == kCmdAcceptOffer || command == kCmdAcceptPurchase ? 1 : hours;
  if (command < 0 || command > 0x16 || !(kLeavesLastHour >> command & 1)) return hours;
  return std::min(hours, hours_left - 1);
}

uint32_t spend_deadline_hours(World& w, int command) {
  const uint32_t cost = deadline_command_hours(w.deadline_hours, command);
  w.deadline_hours = w.deadline_hours <= cost ? 0 : w.deadline_hours - cost;
  if (w.deadline_hours == 0) w.deadline_started = 0;
  return w.deadline_hours;
}

void end_deadline_day(World& w) {
  w.deadline_hours = 0;
  w.deadline_started = 0;
}

bool run_deadline_pass(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DayReport* report, const MlOptions& opt) {
  DayReport local;
  DayReport& R = report ? *report : local;
  R = {};
  R.day_before = w.day;
  R.date_before = w.date;
  if (w.deadline_hours == 0) return false;
  career_loaded(w, t, opt);
  detail::DayCtx ctx{w, t, rng, opt, R};
  const uint32_t today = w.date;
  auto add_agents = [&](const pes::scout::AgentDayReport& a) {
    R.agent_deals += a.deals.size();
    R.offers_posted += a.posted_incoming;
    R.agent_plans.insert(R.agent_plans.end(), a.plans.begin(), a.plans.end());
    for (const std::string& s : a.issues)
      if (std::find(R.agent_issues.begin(), R.agent_issues.end(), s) == R.agent_issues.end()) R.agent_issues.push_back(s);
  };

  messages_keep_only(w, kStopPurgeKeep);  // MLScene_MatchDayPrep_StoreStatusDate, before ML_DayDriver as in run_day
  // ML_DayDriver: MLDay_TrackerComponentsStep. The automatic acceptance of renewals needs the deadline day over (UserClubTracker_AcceptRenewals).
  {
    std::vector<std::string> issues;
    const pes::scout::DayCalendar cal(w, false, issues);
    sweep_wake_date(w, cal, &R.unsupported);
    for (std::string& s : issues) R.unsupported.push_back("wake date: " + s);
  }
  if (opt.scout_day) ctx.block(Block::Scout, 0, [&] {
    const auto sd = pes::scout::scout_day(w, t, true, rng);  // the deadline day is a stop (status 2)
    R.scout_steps += sd.steps;
    R.unsupported.insert(R.unsupported.end(), sd.issues.begin(), sd.issues.end());
  });
  if (opt.agent_transfers) ctx.block(Block::Agents, 0, [&] { add_agents(pes::scout::run_agents_driver_step(w, t, rng)); });
  w.duty_from = today;

  // ML_DayStep_Outer on the same date: MLMode_DailyComponentsStep, then the contract station.
  if (opt.user_renewals) renewal_prune_entries(w);
  user_tracker_day(w, t, today, R.deals);
  if (opt.scout_day) pes::scout::scout_post_day(w, t, today, R.unsupported);
  if (!agent_lists_empty(w.deals)) send_due_negotiations(w, t, today, rng, &R.deals, &R.unsupported);
  ctx.block(Block::Transfer, 0, [&] { detail::day_player_events(ctx, today, int(w.deadline_hours)); });
  if (opt.agent_transfers) {
    ctx.block(Block::Agents, 1, [&] { add_agents(pes::scout::run_agents_day(w, t, rng, today)); });
  } else if (!w.agents.deal_queue.empty()) {
    const FlushReport f = flush_agent_deals(w, t, today, &rng, &R.deals);
    R.offers_posted += f.posted_incoming;
    for (const std::string& s : f.issues) R.unsupported.push_back("agent queue: " + s);
  }
  if (opt.person_plays) negotiation_news_day(w, t, today, rng, R.unsupported);
  w.deals.changed.clear();
  if (!w.deals.queued.empty() || !w.deals.queued_b.empty()) run_due_user_deals(w, t, today, &R.deals, &R.unsupported, &rng);
  if (!w.deals.empty()) station_daily_step(w.deals, today, detail::station_window_end, &w, &R.deals);
  return true;
}

}  // namespace pes::ml
