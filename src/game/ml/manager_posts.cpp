#include "ml/manager_posts.h"

#include <algorithm>
#include <utility>

#include "ml/calendar.h"
#include "ml/career_contracts.h"
#include "ml/career_values.h"
#include "ml/coaches.h"
#include "ml/date.h"
#include "ml/initial_budgets.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/objectives_cycle.h"
#include "ml/rating_course.h"
#include "ml/regulation_queries.h"
#include "ml/scenes.h"
#include "ml/squad_meter.h"
#include "ml/user_entries.h"
#include "ml/user_tracker.h"
#include "ml/user_training.h"
#include "scout/player_search.h"
#include "scout/search_layers.h"

namespace pes::ml {
namespace {
using pes::competition::Xorshift128;
using Post = World::Job::Post;
constexpr uint32_t kNoTeam = pes::competition::kInvalidTeamHandle;

// The rows of his posts (0x140FAD160, 0x140FACDB0): the last one ends when it names that team; a new one takes the first free place, and is not kept
// when all ten are taken.
Post* last_post(std::array<Post, 10>& posts) {
  const auto it = std::find_if(posts.rbegin(), posts.rend(), [](const Post& p) { return p.team != kNoTeam; });
  return it == posts.rend() ? nullptr : &*it;
}
void end_post(std::array<Post, 10>& posts, uint32_t team, uint32_t date) {
  if (Post* p = last_post(posts); p && p->team == team) p->until = date;
}
void begin_post(std::array<Post, 10>& posts, uint32_t team, uint32_t date) {
  const auto it = std::find_if(posts.begin(), posts.end(), [](const Post& p) { return p.team == kNoTeam; });
  if (it != posts.end()) it->team = team, it->from = date;
}

void clear_finance(World::Finance& f, uint32_t date) {  // 0x140EF6AF0; the last settlement's snapshot, headroom and wage commitment stay as they were
  f.last_fee = 0;
  f.items = {};
  f.expense = 0;
  f.entries.assign(300, {});
  f.ledger.clear();
  f.clear_severances();
  f.merchandise.clear();
  f.settled.items = {};
  f.settled.expense = 0;
  for (auto& p : f.pending) p = {};
  f.season_date = date;
  f.attendance = 0, f.step_add = 0, f.month_settled = false, f.month_income = f.month_wages = 0;  // the port's own notes on the last step
}

// His talks end with him: every slot whose last round is open is closed today, then the held contracts go. What was agreed (status 4 or 5) stays in
// the transfer manager's queue and is carried out for the clubs it names.
void end_talks(World& w, uint32_t club, uint32_t date) {
  UserDeals& d = w.deals;
  for (size_t list = 0; list < d.lists.size(); ++list)
    for (size_t i = 0; i < d.lists[list].size(); ++i) {
      const auto& ns = d.lists[list][i].negotiations;
      const bool open = std::any_of(ns.begin(), ns.end(), [&](const Negotiation& n) {
        const Contract* c = n.rounds.empty() ? nullptr : find_contract(d.station, n.rounds.back().contract);
        return c && c->status != 4 && c->status != 5;
      });
      if (open) close_slot(d, list, i, true, date);
    }
  std::vector<uint16_t> ended;
  for (const ContractRef& r : d.entries) if (live(d.station, r)) ended.push_back(r.id);
  for (const ContractRef& r : d.loaned_in) if (const Contract* c = live(d.station, r); c && c->subject != club) ended.push_back(r.id);
  for (const ContractRef& r : d.loaned_out) if (const Contract* c = live(d.station, r); c && c->buyer != club) ended.push_back(r.id);
  for (uint16_t id : ended) release_contract(d, id);
  // 0x140F02CA0
  for (auto& l : d.lists) l.clear();
  d.entry_state.clear();
  d.asked_better.clear();
  d.offer_policy.clear();
  d.offers = {};
  d.entries.clear(), d.loaned_in.clear(), d.loaned_out.clear();
}

// Finance_UserClubSetup (0x140EF9580), then the scouts (0x140F1C450), the youth list (0x140FABF10) and the computer agents (0x140F281C0).
void set_up_club(World& w, const MlTables& t, Team& club, uint32_t date, Xorshift128& rng, std::vector<std::string>* issues) {
  World::Finance& f = w.finance;
  const auto note = [&](const std::string& s) { if (issues && std::find(issues->begin(), issues->end(), s) == issues->end()) issues->push_back(s); };
  std::vector<uint32_t> fame;
  for (uint32_t p : club.roster) fame.push_back(w.players[p].f13c);
  const auto rank_byte = w.club_rank_byte.find(club.handle);
  const auto rank = std::find(w.club_ranking.begin(), w.club_ranking.end(), club.handle);
  f.has_rank = rank_byte != w.club_rank_byte.end();
  f.rank_byte = f.has_rank ? rank_byte->second : 0;
  f.rank_pos = rank == w.club_ranking.end() ? -1 : int(rank - w.club_ranking.begin()) + 1;
  f.fans = fan_counter(f.has_rank, f.rank_byte, std::move(fame));
  f.season_b = season_b(f.fans, f.rank_pos);  // the other season figure stays the old club's until the season ends
  clear_finance(f, date);

  std::vector<uint32_t> squad = club.roster;  // with his players out on loan, in record order
  for (uint32_t i = 0; i < w.players.size(); ++i) if (on_loan(w.players[i]) && w.players[i].loan_owner == club.handle) squad.push_back(i);
  for (uint32_t p : squad) w.players[p].f14a &= ~6u;
  w.training.assign(w.training.size(), {});
  for (uint32_t p : squad) {
    std::string issue;
    training_init(w, p, t.development.season_dev, t.development.training, rng, &issue);
    start_ratings(w, t.development, p);
    if (!issue.empty()) note(issue);
  }
  std::vector<uint32_t> values, wages;
  for (uint32_t p : squad)
    if (!on_loan(w.players[p]) || w.players[p].loan_owner == club.handle) {
      values.push_back(uint32_t(record_value(w, t.development.rating, p)));
      wages.push_back(uint32_t(w.players[p].wage));
    }
  const InitialBudgets b = initial_budgets(std::move(values), std::move(wages), club.search.preset_transfer, uint32_t(club.tier), t.finance.budget_level[size_t(std::clamp(f.level, 0, 4))]);
  f.transfer = b.transfer;
  f.wage = b.wage;

  end_talks(w, club.handle, date);
  std::vector<uint32_t> status_dates;
  for (const Player& p : w.players) status_dates.push_back(p.joined);
  create_setup_entries(w, t, status_dates, issues);
  std::vector<bool> icon;
  for (const auto& d : w.dev) icon.push_back(d.phase == 0x12);
  w.squad_meter = creation_squad_meter(w, t, icon, club.tactics.positions());

  if (w.scout) {  // no scout is at work until he sends one
    *w.scout = {};
    for (auto& r : w.scout->records) r.flags = 0x100, r.mode = 5, r.last_day = kDateInvalid;
  }

  // The youth list: everyone leaves, and those who wait with a count of 0 come in as at the season switch. In a career's first season these are
  // 56 players who are there from its creation; from the first 1 January on nobody waits between the switches.
  std::vector<uint32_t> waiting;
  for (uint32_t i = 0; i < w.players.size(); ++i)
    if (w.dev[i].present && (w.players[i].w13c & 0x6000000F) == 4) waiting.push_back(i);
  for (uint32_t i = 0; i < w.players.size(); ++i)
    if ((w.players[i].w13c & 0xF) == 3 && !queued_deal_of(w.deals, i)) player_leaves(w, i, SIZE_MAX, t.development.rating);
  std::vector<std::string> unsupported;
  detail::youth_list_intake(w, t.development, club, {}, waiting, rng, unsupported);
  for (const std::string& s : unsupported) note(s);

  if (w.agents.layers_built) {
    pes::scout::Searcher(w, t, rng).rebuild_index();
    w.agents.layers = pes::scout::build_search_layers(w, t.transfers.search, rng);
  }
}

// OwnerObjectives of the old club are forgotten (0x140FACEC0): what each record is stays, what became of it goes.
void clear_objectives(OwnerObjectives& objectives) {
  for (OwnerObjective& o : objectives) {
    OwnerObjective n;
    n.id_bits = o.id_bits & ~0x201u;
    n.news = o.news & 0xFFFFC03Fu;
    n.flag = o.flag;
    n.bits = o.bits & 0xFFFFFC01u;
    o = n;
  }
}

void join_club(World& w, const MlTables& t, Team& club, uint32_t from, uint32_t date, Xorshift128& rng, std::vector<std::string>* issues) {
  World::Message m = new_message(msg::kManagerJoinedClub);
  m.date = date;
  post_message(w, m);
  scenes_reset_season(w, t.scenes);
  const int type = calendar_type(w, t.competitions, first_league_regulation(w, club.handle));
  w.season_month = type == 0 || type == 3 ? 7 : 1;
  for (Player& p : w.players) p.w13c &= 0xE7FFFFFFu;

  w.manager_club = w.club_job = club.handle;
  set_up_club(w, t, club, date, rng, issues);

  // ClubUserCoachComponent (0x140FACF60)
  w.job.club_left = from;
  w.job.dismissed = false;
  w.job.last_match = 0xFFFF;
  end_post(w.job.clubs, from, date);
  begin_post(w.job.clubs, club.handle, date);
  w.streaks = {};
  clear_objectives(w.objectives);
  followers_setup(w, t);
}

void join_nation(World& w, uint16_t coach, uint32_t to, uint32_t from, uint32_t date) {  // 0x140FAD5F0; without a new team 0x140FAD850
  if (to != from) {
    end_post(w.job.nations, from, date);
    if (to != kNoTeam) begin_post(w.job.nations, to, date);
    w.job.squad_nation = from;
  }
  w.national_job = to;
  if (to == kNoTeam) return;
  World::Message m = new_message(msg::kManagerJoinedNation);
  m.team = to;
  m.w20 = coach;
  m.w24 = w.coaches[coach].id;
  m.w28 = uint16_t(calendar_row(date));
  m.date = date;
  post_message(w, m);
}
}  // namespace

bool is_manager(const World& w, uint16_t coach) { return coach < w.coaches.size() && w.coaches[coach].id == kManagerCoachId; }
bool is_national_manager(const World& w, uint16_t coach) { return is_manager(w, coach) && coach > 0 && is_manager(w, uint16_t(coach - 1)); }

void manager_moved(World& w, const MlTables& t, uint16_t coach, uint32_t to, uint32_t from, uint32_t date, Xorshift128& rng, std::vector<std::string>* issues) {
  if (!is_manager(w, coach)) return;
  Team *club = w.team_of(to), *old = w.team_of(from);
  const bool nation = is_national_manager(w, coach);
  if (!club && !nation) {
    if (issues) issues->push_back("the manager leaves his club without another one");
    return;
  }
  w.job.took_over = true;
  if (old) old->user = false;
  if (club) club->user = true;
  if (nation) join_nation(w, coach, to, from, date);
  else join_club(w, t, *club, from, date, rng, issues);
}

void dismiss_manager(World& w, const DevelopmentTables& t, Xorshift128& rng) {
  w.job.dismissed = true;
  clear_objectives(w.objectives);
  constexpr uint32_t kObjectiveReplaced = 0x55;  // guess: no rule posts it in the port
  for (World::Message& m : w.messages)
    if (m.id == msg::kObjectiveMet || m.id == msg::kObjectiveFailed || m.id == kObjectiveReplaced || m.id == msg::kObjectiveGiven) message_clear(m);
  World::Message m = new_message(msg::kDismissed);
  m.w2c = m.date = w.date;
  post_message(w, m);

  if (w.national_job == kNoTeam) return;
  const uint32_t nation = std::exchange(w.national_job, kNoTeam);
  if (Team* team = w.team_of(nation)) team->user = false;
  end_post(w.job.nations, nation, w.date);
  const uint16_t next = draw_free_coach(w, rng);
  if (next == kNoCoach) return;
  seat_coach(w, t, nation, next);
  m = new_message(msg::kCoachChanged);
  m.w20 = next;
  m.w24 = w.coaches[next].id;
  m.w2c = m.date = w.date;
  post_message(w, m);
}

bool must_choose_club(const World& w) {
  constexpr uint16_t kLastDays[] = {24, 25};
  return w.job.dismissed && w.manager_offers.chosen_club == kNoTeam &&
         std::any_of(std::begin(kLastDays), std::end(kLastDays), [&](uint16_t e) { return calendar_has_event(w, e, w.date); });
}

void manager_match_played(World& w, bool count) {
  const auto his = [&](uint32_t team) { const Team* t = w.team_of(team); return t && t->user; };
  const auto it = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.date == w.date && m.reg != 0xFFFF && (his(m.home) || his(m.away)); });
  if (it == w.matches.end() || w.job.dismissed) return;
  w.job.last_match = uint16_t(it->record);
  if (!count) return;
  for (int side = 0; side < 2; ++side) {
    const Team* team = w.team_of(side == 0 ? it->home : it->away);
    if (!team || !team->user) continue;
    Post* post = last_post(team->national ? w.job.nations : w.job.clubs);
    if (!post || (post->team != it->home && post->team != it->away)) return;
    ++post->played;
    const int own = post->team == it->home ? 0 : 1, outcome = match_record_outcome(*it, own);
    if (outcome == 0) ++post->won;
    else if (outcome == 1) ++post->lost;
    return;
  }
}

void manager_step_begins(World& w) { w.job.took_over = false; }

void manager_goes_on(World& w) {
  if (stops_for_manager(w, w.date)) w.job.last_match = 0xFFFF;
}

void manager_day_reached(World& w) {
  const bool new_season = calendar_has_event(w, 1, w.date);
  if (new_season || w.manager_club != w.job.season_club) w.job.previous_club = std::exchange(w.job.season_club, w.manager_club);
  if (new_season) w.job.last_match = 0xFFFF;
}

void manager_stop_reached(World& w) {
  if (!calendar_has_event(w, 1, w.date)) w.job.took_over = false;
}

}  // namespace pes::ml
