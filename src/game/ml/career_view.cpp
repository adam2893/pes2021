#include "ml/career_view.h"

#include <algorithm>
#include <map>
#include <utility>

#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/objectives_cycle.h"
#include "ml/played_match.h"
#include "ml/player_actions.h"
#include "ml/standings_world.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/regulation_queries.h"
#include "ml/user_tracker.h"
#include "scout/day_calendar.h"

namespace pes::ml::view {
namespace {

Position position_of(int code) { return code >= 0 && code <= int(Position::CF) ? Position(code) : Position::GK; }
bool over(const Match& m) { return m.played || m.recorded; }

// The last round of each negotiation of a talk, with its contract.
struct Term { const Contract* contract; const Round* round; const Contract* before; };
std::vector<Term> last_terms(const World& w, const TrackerSlot& s) {
  std::vector<Term> out;
  for (const Negotiation& n : s.negotiations) {
    if (n.rounds.empty()) continue;
    const Contract* before = n.rounds.size() > 1 ? find_contract(w.deals.station, n.rounds[n.rounds.size() - 2].contract) : nullptr;
    if (const Contract* c = find_contract(w.deals.station, n.rounds.back().contract)) out.push_back({c, &n.rounds.back(), before});
  }
  return out;
}

}  // namespace

Day day_of(uint32_t date) { return is_invalid_date(date) || !has_date(date) ? Day{} : Day{date_year(date), date_month(date), date_day(date)}; }

uint32_t team_id(uint32_t team) { return team >> 14; }

uint32_t team_with_id(const World& w, uint32_t id) {
  for (const Team& t : w.teams) if (team_id(t.handle) == id) return t.handle;
  return kNoTeam;
}

bool exists(const World& w, uint32_t player) { return player < w.players.size() && w.players[player].id30 != 0 && w.dev[player].present; }

PlayerView player_view(const World& w, const DevelopmentTables& t, uint32_t player) {
  const Player& p = w.players.at(player);
  PlayerView v;
  v.player = player;
  v.id = p.id30;
  v.age = p.age & 0xFF;
  v.position = position_of(w.dev[player].f[0]);
  v.rating = offer_rating13(w, t, player);
  v.condition = p.cond;
  v.stamina = p.stamina;
  v.morale = p.morale;
  v.days_injured = p.days_out;
  v.team = p.team0;
  if (on_loan(p)) v.loan = PlayerView::Loan{p.loan_owner, day_of(p.loan_end)};
  v.contract_until = day_of(contract_date(p));
  v.salary = p.wage;
  v.value = record_value(w, t.rating, player);
  v.on_transfer_list = transfer_listed(p);
  v.on_loan_list = loan_listed(p);
  v.ends_career = ml::ends_career(p);
  std::copy_n(w.dev[player].f.begin(), v.fields.size(), v.fields.begin());
  if (const auto fixed = t.fixed_fields.find(v.id); fixed != t.fixed_fields.end())
    for (size_t k = 0; k < t.kFixedFields.size(); ++k) v.fields[t.kFixedFields[k]] = fixed->second[k];
  return v;
}

TeamView team_view(const World& w, uint32_t team) {
  TeamView v;
  const Team* t = w.team_of(team);
  if (!t) return v;
  v.team = t->handle;
  v.id = team_id(t->handle);
  v.national = t->national;
  v.managed = t->handle == w.manager_club || t->handle == w.national_job;
  v.country = t->country;
  v.stadium = t->stadium;
  v.squad = t->roster;
  for (size_t k = 0; k < v.formation.size(); ++k) v.formation[k] = position_of(t->tactics.blocks[0].position(0, k));
  for (size_t k = 0; k < v.places.size(); ++k) v.places[k] = t->slots[k] < t->roster.size() ? t->slots[k] : -1;
  v.captain = t->captain < t->roster.size() ? t->captain : -1;
  return v;
}

std::vector<PlayerView> squad_view(const World& w, const DevelopmentTables& t, uint32_t team) {
  std::vector<PlayerView> out;
  if (const Team* x = w.team_of(team)) for (const uint32_t p : x->roster) out.push_back(player_view(w, t, p));
  std::stable_sort(out.begin(), out.end(), [](const PlayerView& a, const PlayerView& b) { return a.position < b.position; });
  return out;
}

MatchView match_view(const Match& m) {
  MatchView v;
  v.match = m.record;
  v.competition = m.reg;
  v.day = day_of(m.date);
  v.hour = m.hour;
  v.minute = m.minute;
  v.home = m.home;
  v.away = m.away;
  v.over = over(m);
  if (v.over && m.home_goals >= 0) {
    v.goals = m.goals;
    v.goals->home = m.home_goals;
    v.goals->away = m.away_goals;
  }
  v.extra_time = m.rules.extra_time;
  v.stadium = m.venue;
  v.night = m.night;
  return v;
}

std::vector<MatchView> manager_matches(const World& w, bool past) {
  std::vector<const Match*> found;
  for (const Match& m : w.matches)
    for (const uint32_t team : {w.manager_club, w.national_job})
      if (team != kNoTeam && (m.home == team || m.away == team) && over(m) == past) { found.push_back(&m); break; }
  std::stable_sort(found.begin(), found.end(), [](const Match* a, const Match* b) { return day_number(a->date) < day_number(b->date); });
  std::vector<MatchView> out;
  for (const Match* m : found) out.push_back(match_view(*m));
  return out;
}

std::vector<int> club_competitions(const World& w) {
  std::map<int, int> n;
  if (w.manager_club != kNoTeam)
    for (const Match& m : w.matches) if (m.home == w.manager_club || m.away == w.manager_club) ++n[m.reg];
  std::vector<int> out;
  for (const auto& [reg, _] : n) out.push_back(reg);
  std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return n[a] > n[b]; });
  return out;
}

TableView table_view(const World& w, int competition) {
  TableView v;
  const auto rows = held_standings_table(w, competition);
  const bool begun = std::any_of(rows.begin(), rows.end(), [](const auto& r) { return r.stats.played != 0; });
  for (const auto& r : rows) {
    const auto& s = r.stats;
    v.rows.push_back({r.team, begun ? std::max(r.position, 0) : 0, int(s.played), int(s.wins), int(s.draws), int(s.losses), int(s.goals_for), int(s.goals_against), int(s.points)});
  }
  return v;
}

GroupStageView group_stage(const World& w, int competition) {
  GroupStageView out;
  const World::RegWords* words = reg_of(w, competition);
  const int stage = words ? competition_stage(w, words->kind, 2) : -1;
  if (stage < 0) return out;
  const int whole = regulation_parent_or_self(w, stage);
  for (const int group : regulation_children(w, whole)) out.groups.push_back(table_view(w, group));
  out.letters = reg_of(w, whole)->group_naming() == 1;
  const ManagerView m = manager_view(w);
  const auto own = std::find_if(out.groups.begin(), out.groups.end(), [&](const TableView& g) {
    return std::any_of(g.rows.begin(), g.rows.end(), [&](const auto& r) { return r.team == m.club || r.team == m.nation; });
  });
  if (own != out.groups.end()) out.own = size_t(own - out.groups.begin());
  return out;
}

bool TieView::known() const { return teams[0] != kNoTeam && teams[1] != kNoTeam; }

TieView::Goals TieView::total() const {
  Goals sum{};
  for (const Goals& leg : legs) for (size_t i = 0; i < 2; ++i) sum[i] += leg[i];
  return sum;
}

TieView tie_view(const World& w, const Match& m) {
  const auto other = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return legs_of_one_tie(m, x); });
  TieView t;
  t.two_legs = other != w.matches.end();
  const Match& last = t.two_legs && m.rules.leg == 0 ? *other : m;
  const Match& first = t.two_legs && m.rules.leg == 1 ? *other : m;
  t.teams = {first.home, first.away};
  const auto goals = [](const Match& x) { return TieView::Goals{x.goals.home + x.goals.et_home, x.goals.away + x.goals.et_away}; };
  if (t.two_legs && over(first)) t.legs.push_back(goals(first));
  if (!over(last)) return t;
  const auto sides = [&](TieView::Goals g) { return t.two_legs ? TieView::Goals{g[1], g[0]} : g; };   // of the last leg, as the tie names them
  t.legs.push_back(sides(goals(last)));
  t.extra = sides({last.goals.et_home, last.goals.et_away});
  t.penalties = sides({last.goals.pen_home, last.goals.pen_away});
  const TieView::Goals sum = t.total();
  const bool level = t.two_legs && sum[0] == sum[1];
  if (t.penalties != TieView::Goals{}) t.end = TieView::End::penalties;
  else if (t.extra != TieView::Goals{}) t.end = level && detail::extra_time_away_goals(w, last) ? TieView::End::extra_time_away_goals : TieView::End::extra_time;
  else t.end = level && last.rules.away_goals ? TieView::End::away_goals : TieView::End::normal;
  const auto outcome = team_match_outcome(w, int(last.record), t.teams[0]);
  if (outcome == 0 || outcome == 1) t.winner = *outcome;
  return t;
}

RoundView round_view(const World& w, uint32_t match) {
  const auto own = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.record == match; });
  if (own == w.matches.end()) throw std::invalid_argument("round_view: no such match");
  using pes::competition::CompetitionSlot;
  World then = w, since = w;   // as that evening left it, and what later results have added to the clubs' sums
  const World::RegWords* own_words = reg_of(w, own->reg);
  const int stage = own_words ? regulation_parent_or_self(w, competition_stage(w, own_words->kind, 2)) : -1;
  std::vector<int> counted{own->reg};   // and the groups beside its own
  if (stage >= 0 && own_words->w76 == stage) counted = regulation_children(w, stage);
  const auto counts = [&](int reg) { return std::find(counted.begin(), counted.end(), reg) != counted.end(); };
  for (const int reg : counted)
    for (Team& t : since.teams)
      if (CompetitionSlot* sum = competition_slot(t, reg)) *sum = {.reg = sum->reg};
  for (Match& m : then.matches) {
    if (!counts(m.reg) || !over(m) || day_number(m.date) <= day_number(own->date)) continue;
    update_competition_slots(since, m, SlotUpdateSource::Record);
    m.played = m.recorded = false;
    m.home_goals = m.away_goals = -1;
  }
  for (size_t i = 0; i < w.teams.size(); ++i) for (const int reg : counted) {
    CompetitionSlot* sum = competition_slot(then.teams[i], reg);
    const CompetitionSlot* more = competition_slot(std::as_const(since.teams[i]), reg);
    if (!sum || !more) continue;
    for (uint8_t CompetitionSlot::* n : {&CompetitionSlot::points, &CompetitionSlot::played, &CompetitionSlot::wins, &CompetitionSlot::draws, &CompetitionSlot::losses, &CompetitionSlot::away_wins})
      sum->*n = uint8_t(sum->*n - more->*n);
    for (int32_t CompetitionSlot::* n : {&CompetitionSlot::goals_for, &CompetitionSlot::goals_against, &CompetitionSlot::away_goals}) sum->*n -= more->*n;
  }
  RoundView v{own->reg, over(*own), round_text(w, *own), {tie_view(then, *own)}, {}, {}};
  for (const Match& m : then.matches)
    if (m.reg == own->reg && m.round == own->round && m.rules.leg == own->rules.leg && m.record != match) v.ties.push_back(tie_view(then, m));
  const auto words = w.reg_words.find(own->reg);
  if (words != w.reg_words.end() && words->second.type != 3) v.table = table_view(then, own->reg);
  if (stage >= 0 && own_words->w76 == stage) v.groups = group_stage(then, own->reg);
  return v;
}

std::optional<RoundView> drawn_today(const World& w) {
  constexpr int kAsianChampions = 8, kAsianKnockout = 16, kQuarterFinals = 51, kDrawDay = 40;   // a competition, its regulation, a round, a calendar event
  if (w.mode.kind == World::Mode::Kind::career) return std::nullopt;
  const auto first_leg = [](const Match& m) { return m.reg == kAsianKnockout && m.round == kQuarterFinals && m.rules.leg == 0; };
  const auto his = [&](const Match& m) { return first_leg(m) && (m.home == w.manager_club || m.away == w.manager_club); };
  const Match* match = nullptr;
  if (w.mode.kind == World::Mode::Kind::cup) {
    const Match* const today = match_of_today(w);
    if (w.mode.competition == kAsianChampions && today && his(*today)) match = today;
  } else if (const auto events = calendar_day_events(w, w.date); std::find(events.begin(), events.end(), kDrawDay) != events.end()) {
    const auto at = std::find_if(w.matches.begin(), w.matches.end(), his);
    if (at != w.matches.end()) match = &*at;
  }
  if (!match) return std::nullopt;
  RoundView v{match->reg, false, round_text(w, *match, false), {}, {}, {}};
  for (const Match& m : w.matches) if (first_leg(m)) v.ties.push_back(tie_view(w, m));
  return v;
}

CalendarView calendar_view(const World& w) {
  CalendarView v;
  v.today = day_of(w.date);
  std::vector<std::string> issues;
  v.transfer_window = pes::scout::DayCalendar(w, false, issues).window_open(w.date);
  v.window_ends = calendar_has_event(w, 5, w.date) || calendar_has_event(w, 8, w.date);
  v.deadline_hours = w.deadline_hours;
  if (!w.job.dismissed)
    for (const MatchView& m : manager_matches(w, false)) if (m.day == v.today) { v.match = m; break; }
  return v;
}

TalkView talk_view(const World& w, TalkKind kind, size_t slot) {
  const uint8_t own_round = kind == TalkKind::Sale ? 2 : 1;
  const TrackerSlot& talk = w.deals.lists[size_t(kind)].at(slot);
  TalkView v;
  v.kind = kind;
  v.slot = slot;
  v.player = slot_subject(w.deals.station, talk);
  const auto all = last_terms(w, talk);
  bool refused = false, agreed = true, settled = true, own = false, theirs = false;
  v.can_accept = !all.empty();
  for (const auto& [c, round, before] : all) {
    settled = settled && c->status >= 4;
    if (!is_invalid_date(c->status_date)) v.from = day_of(c->status_date);
    refused = refused || c->status == 2;
    agreed = agreed && c->status >= 3;
    if (c->status == 1) (round->kind != own_round ? theirs : own) = true, v.until = day_of(round->date_b);
    v.can_accept = v.can_accept && (c->status == 3 || (c->status == 1 && round->kind != own_round));
    TalkView::Terms x;
    using Says = TalkView::Terms::Says;
    x.says = c->status == 2 ? Says::Refuses : c->status >= 3 ? Says::Agrees : round->kind == own_round ? Says::Own : Says::Offers;
    x.contract = c->id;
    x.mark = uint64_t(c->serial) << 32 | uint32_t(c->id) << 8 | c->status;
    x.in_force = c->status == 5;
    x.personal = c->kind != kContractTeam;
    x.other = kind == TalkKind::Sale ? c->buyer : x.personal ? kNoTeam : uint32_t(c->subject);
    if (x.personal) {
      x.contract_until = day_of(c->end);
      x.salary = c->wage;
      x.release_fee = c->offer_value;
      std::copy(c->options.begin(), c->options.end(), x.bonuses.begin());
    } else {
      x.fee = c->fee;
      x.loan_until = day_of(c->loan_date);
      for (const uint64_t m : c->members) x.exchange.push_back(uint32_t(m & 0xFFFF));
      if (c->buyout) x.option_to_buy = c->buyout->value;
      if (c->resell) x.resale_share = c->resell->byte_c;
    }
    if (before) x.before = x.personal ? before->wage : before->fee;
    v.terms.push_back(std::move(x));
  }
  v.state = all.empty() ? TalkState::Over : settled ? TalkState::Settled : refused ? TalkState::Refused : agreed ? TalkState::Agreed
            : own ? TalkState::WaitsForAnswer : theirs ? TalkState::WaitsForManager : TalkState::Open;
  return v;
}

std::vector<TalkView> talks(const World& w, TalkKind kind) {
  std::vector<TalkView> out;
  for (size_t slot = 0; slot < w.deals.lists[size_t(kind)].size(); ++slot) out.push_back(talk_view(w, kind, slot));
  return out;
}

Unanswered unanswered_talks(const World& w) {
  Unanswered left = Unanswered::nothing;
  for (const TalkKind kind : {TalkKind::Purchase, TalkKind::Sale, TalkKind::Renewal})
    for (const TalkView& t : talks(w, kind)) {
      if (t.state != TalkState::Agreed && t.state != TalkState::WaitsForManager) continue;
      if (kind != TalkKind::Renewal) return Unanswered::transfers;
      if (t.player && !player_not_loan_bound(w, *t.player)) left = Unanswered::renewals;
    }
  return left;
}

ManagerView manager_view(const World& w) {
  ManagerView v{w.manager_club, w.national_job, w.job.dismissed != 0, {}, {}};
  if (const auto own = club_competitions(w); !own.empty()) {
    v.league = own[0];
    if (const int place = competition_place(w, own[0], w.manager_club) - 12; place >= 1 && place <= 0x1C) v.place = place;  // 12 + position in a league
  }
  return v;
}

PostsView posts_view(const World& w) {
  const ManagerOffers& o = w.manager_offers;
  PostsView v;
  for (const auto* list : {&o.clubs, &o.nations})
    for (const PostOffer& p : *list) v.offers.push_back({p.team, day_of(p.answer_by), list == &o.nations, p.team == o.chosen_club || p.team == o.chosen_nation});
  if (o.request) v.request = {o.request->club, day_of(o.request->answer_on)};
  return v;
}

FinanceView finance_view(const World& w) {
  FinanceView v{w.finance.transfer, w.finance.wage, wage_headroom(w), w.followers.total, {}, {}};
  for (const auto& e : w.finance.entries) if (e.reg >= 0) v.competitions.push_back({e.reg, e.prize, e.bonus, e.gate});
  for (const auto& e : w.finance.ledger) if (const auto p = player_of(e.ref)) v.transfers.push_back({*p, e.amount});
  return v;
}

std::vector<ObjectiveView> objectives_view(const World& w) {
  std::vector<ObjectiveView> out;
  for (size_t id = 0; id < objective_classes().judge.size(); ++id) {
    const OwnerObjective& o = w.objectives[id];
    if (o.state < OwnerObjective::Active || o.state > OwnerObjective::Failed) continue;
    out.push_back({ObjectiveView::State(o.state), int(id), o.reg != 0xFFFF ? std::optional<int>(o.reg) : std::nullopt, int(o.news >> 6 & 0x3F)});
  }
  return out;
}

Unseen unseen(const World& w) {
  Unseen u;
  const auto marked = [&](NegotiationList list) {
    return w.manager_club != kNoTeam && std::ranges::any_of(negotiation_players(w, list), [&](uint32_t p) { return std::ranges::find(w.deals.unseen, p) != w.deals.unseen.end(); });
  };
  u.first_day = w.date == w.season_start;
  u.messages = std::ranges::any_of(w.mailbox, &MailboxItem::unread);
  u.talks = !w.deals.unseen.empty();
  if (u.talks) u.my_team = marked(NegotiationList::my_team), u.other_teams = marked(NegotiationList::other_teams), u.youth = marked(NegotiationList::youth);
  u.scouting = std::ranges::any_of(scouts_view(w), &ScoutView::news);
  u.titles = std::ranges::any_of(w.history.titles, &ManagerHistory::Title::fresh);
  u.favourites = std::ranges::any_of(w.history.diaries, &ManagerHistory::Diary::fresh);
  const ManagerOffers& o = w.manager_offers;
  u.offers = (o.club_unseen && (!o.clubs.empty() || !o.nations.empty())) || o.nation_unseen ||
             (w.manager_club == kNoTeam && (calendar_has_event(w, 24, w.date) || calendar_has_event(w, 25, w.date)));   // the last days to take a post
  return u;
}

std::vector<ScoutView> scouts_view(const World& w) {
  std::vector<ScoutView> out;
  if (w.scout)
    for (const pes::scout::ScoutRecord& r : w.scout->records) {
      ScoutView v{.active = uint8_t(r.w1c) != 0, .keeps_limits = (r.flags & 0x300) != 0, .group = r.kind, .position = r.position, .region = r.flags & 0xFF, .mode = r.mode, .found = {}};
      v.nobody = r.flags & 0x400;
      v.news = r.flags & 0x800;
      for (const auto& e : r.slots)
        if (const auto p = player_of(e.ref)) {
          v.found.push_back({*p, day_of(e.date)});
          v.news = v.news || e.flag == 1;
        }
      out.push_back(std::move(v));
    }
  return out;
}

std::vector<LentView> lent_view(const World& w) {
  std::vector<LentView> out;
  for (const ContractRef& r : w.deals.loaned_out)
    if (const Contract* c = find_contract(w.deals.station, r.id); c && c->serial == r.serial) out.push_back({c->player, c->buyer, day_of(c->loan_date), c->buyout ? std::optional<int64_t>(c->buyout->value) : std::nullopt});
  return out;
}

std::optional<uint32_t> player_of(uint64_t ref) {
  return ref >> 32 ? std::optional<uint32_t>(uint32_t(ref & 0xFFFF)) : std::nullopt;
}

}  // namespace pes::ml::view
