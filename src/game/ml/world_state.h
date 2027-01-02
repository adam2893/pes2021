// Canonical serialisation of a pes::ml::World for regression protection (engineering audit 2026-11-18): every field of the world, written in a
// fixed order, hashed per component (FNV-1a 64). Two runs whose snapshots hash equal hold identical state; a differing component says where to
// look. Also the state fingerprint of a constructed career (fingerprint below). Portable: no platform types; the hashes depend on this
// toolchain's integer widths only through the fixed int64 writes.
//
// Completeness guards, both partial: the static_asserts below pin the sizes of the serialised structs on this toolchain (Apple clang, arm64),
// so a field added to one of them stops the build here until it is serialised; and each put function states the field count it covers. Neither
// is a complete guarantee: a field replaced by another of the same size, padding that absorbs a new small field, a field written twice or in
// the wrong component, or a changed meaning all pass both checks. Review this file whenever a serialised struct changes.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace world_state {

#if defined(__APPLE__) && defined(__aarch64__)
// T7d-1: Player::stored_wage / stored_value, Team::search are loaded record fields, deliberately not
// serialised (World::agents: the "agents" component, agents on only, session 88) (the C6 state compare is unchanged); Player::stored_age / stored_rating are (component player_stored_bytes, 2026-12-05);
// the sizes below include them. B7a step 6 (C8): the full objective records and
// World::objective_latch (process state) form the "objectives" component; World::club_job (+0x1798AB0) and World::scene_active
// (EditData +0x178947C), saved management fields, form "management"; B7a streaks: World::streaks (manager record +0x2B0/+0x2B4) joins it.
// UI-4, UI-9: Player::shirt, shirt_wanted, nation_shirt and nation_shirt_wanted are in no component: no rule but their own reads them (ml/shirt_numbers.h). shirt_numbers_test compares them with the game's.
static_assert(sizeof(pes::ml::Player) == 112, "Player changed: serialise the new field in put(Player) and update this size");
// S1E-4: of Team::tactics and Coach::tactics only the positions are written here, as before, so that the reference careers stay comparable; places, settings and
// set-piece takers belong in a component of their own at the next migration of the references. A save holds them, and career_formations_test compares them.
static_assert(sizeof(pes::ml::Team) == 1008, "Team changed: serialise the new field in put(Team) and update this size");
// S1d D: Match::result / has_result (the lineup entries' goals, assists and ratings) form "match_results"; World::awards, monthly_eleven and players_of_year form "awards".
static_assert(sizeof(pes::ml::Match) == 960, "Match changed: serialise the new field in put(Match) and update this size");
// S1d E/F: World::scenes, followers and job form "scenes", Player::joined "player_joined".  S1e E: the rows of his posts join "scenes" once he has changed a post; World::manager_offers and national_job form "manager_offers".
// T7 (session 88): World::agents (layers and the player-search index) forms the "agents" component, written only once the index is built
// (agents on), so agents-off hashes are unchanged.
// UI-3, UI-4: World::mailbox, signing_explained and explained are in no component: no rule reads them and an automatic career sends no mail (ml/mailbox.h).
// UI-5: of the game plan's new parts only the setting for the eleven is written, with the team, and only when he has set it; World::stored_plans and simple_plan are read by no rule.
// UI-6: World::transfer_news, season_managers, auto_save and Job::figure are in no component: only their pages read them.
// UI-9: World::training_news, talks_news, UserDeals::changed and unseen, ManagerOffers::club_unseen and nation_unseen and TrainingEntry::month_rating are in no component: only the mails and the marks of something new read them.
// UI-9: World::squad_use neither: only the sports director's comments read it.
// UI-11: World::mode is in no component: a career has the default, and the reference careers are careers.
// UI-9b: World::news, news_told, news_moves, user_club_old_rank, group_races and SceneRecord::second_answer neither: only the news report reads them.
// UI-6: TrainingEntry::ratings and SquadMeter::Row::loan neither, for the same reason; rating_course_probe_test compares the first with the game's.
// UI-4: World::history is in no component: no rule reads it. manager_history_test compares it with the game's own.
// B10: World::training (the user player table) and training_hold_key form "training" (the D2b pass reads and writes them).
// A7 path E: World::Finance last_fee, wage_commit and ledger form the "user_ledger" component (present only once set); UI-4: the severances follow in it once there is one.
// UI-4: Finance fan_income, merchandise, notice, settled and first_month_told are in no component: only the pages about the club's money read them, and
// so the reference careers stay comparable. A save holds them; ml_finance_test compares them with the game's own.
// A7 path U2a: UserDeals::agent_lists and first_unsupported form "user_agent_lists" (present only once set).
static_assert(sizeof(pes::ml::World) == 15544, "World changed: serialise the new field in snapshot() and update this size");
static_assert(sizeof(pes::ml::World::Finance) == 368, "Finance changed: serialise the new field in put(Finance) and update this size");
static_assert(sizeof(pes::ml::OwnerObjective) == 48, "OwnerObjective changed: serialise the new field (B7a step 6: the full record) and update this size");
static_assert(sizeof(pes::team::DevSamplePlayer) == 540, "DevSamplePlayer changed: serialise the new field and update this size");
static_assert(sizeof(pes::ml::World::RegWords) == 44, "RegWords changed: serialise the new field and update this size");
#endif

struct Writer {
  std::string b;
  template <class T> void pod(const T& v) { b.append(reinterpret_cast<const char*>(&v), sizeof v); }
  void i(int64_t v) { pod(v); }
  template <class T> void vec_i(const std::vector<T>& v) { i(int64_t(v.size())); for (const T& x : v) i(int64_t(x)); }
  template <class T, size_t N> void arr_i(const std::array<T, N>& a) { for (const T& x : a) i(int64_t(x)); }
};

inline uint64_t fnv(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  return h;
}

// Player fields, 28 in all (keep this count in step with ml::Player): 24 here, w13c in put_13c, team0 in put_team0, id30 in put_id30, home_club in
// put_home_club. The packed word, the club slot and the home club are separate components so a fix of one shows up alone.
inline void put(Writer& w, const pes::ml::Player& p) {
  w.i(p.age); w.i(p.cond); w.i(p.stamina); w.i(p.days_out); w.i(p.morale);
  w.i(p.wage); w.i(p.contract_year); w.i(p.contract_month); w.i(p.f13c);
  w.i(p.age_adj); w.i(p.growth); w.i(p.f149); w.i(p.f14a); w.i(p.loan_end); w.i(p.loan_owner); w.i(p.club164); w.i(p.f144); w.i(p.f148);
}
inline void put_13c(Writer& w, const pes::ml::Player& p) { w.i(p.w13c); }
inline void put_id30(Writer& w, const pes::ml::Player& p) { w.i(p.id30); }
inline void put_team0(Writer& w, const pes::ml::Player& p) { w.i(p.team0); }
inline void put_home_club(Writer& w, const pes::ml::Player& p) { w.i(p.home_club); }
// +0x178/+0x179 (T7 process 23, user decision 2026-12-05): they set Finance_Player_Value, so they change later simulation.
inline void put_stored_bytes(Writer& w, const pes::ml::Player& p) { w.i(p.stored_age); w.i(p.stored_rating); }
// +0x147 bits 3..7 (A7 path U1, save v20): loaded, gate the offer value; their own component so the addition shows up alone.
inline void put_147(Writer& w, const pes::ml::Player& p) { w.i(p.f147); }
// DevSamplePlayer fields, 9 in all: 7 here, pairs and phase_mark in put_dev_bytes (their own component, dev_bytes).
inline void put(Writer& w, const pes::team::DevSamplePlayer& d) {
  w.i(d.present); w.i(d.state); w.i(d.phase); w.i(d.bucket); w.i(d.progress); w.arr_i(d.f);
}
inline void put_dev_bytes(Writer& w, const pes::team::DevSamplePlayer& d) { w.arr_i(d.pairs); w.i(d.phase_mark); }
// Team fields, 20 in all: 14 here, coach with the coaches (their own component), captain in put_captain (its own component, team_captain), the squad mix's three in put_mix (team_mix),
// the competition slots in put_competitions (competition_slots). team_squad is the squad refs formed from the roster (squad_ref, the compact form the loader used to keep).
inline void put(Writer& w, const pes::ml::Team& t) {
  w.i(t.handle); w.i(t.kind); w.i(t.user); w.i(t.roll_skipped); w.i(t.national); w.i(t.non_club); w.i(t.country); w.i(t.parent); w.i(t.tier);
  w.i(t.stadium); w.i(t.cpu_budget); w.vec_i(t.roster); w.arr_i(t.tactics.positions()); w.arr_i(t.slots);
  if (t.tactics.support.lineup) w.i(t.tactics.support.lineup);  // UI-5: a rule reads it; 0 in every automatic career
}
inline void put_captain(Writer& w, const pes::ml::Team& t) { w.i(t.captain); }
inline void put_competitions(Writer& w, const pes::ml::Team& t) {
  for (const auto& c : t.competitions) {
    w.i(c.reg); w.i(c.points); w.i(c.played); w.i(c.wins); w.i(c.draws); w.i(c.losses); w.i(c.away_wins); w.i(c.goals_for);
    w.i(c.goals_against); w.i(c.away_goals);
  }
}
inline void put_mix(Writer& w, const pes::ml::Team& t) { w.arr_i(t.mix_region); w.arr_i(t.mix_region_share); w.arr_i(t.mix_age_share); }
inline void put_squad(Writer& w, const pes::ml::World& W, const pes::ml::Team& t) { w.i(int64_t(t.roster.size())); for (uint32_t i : t.roster) w.i(int64_t(pes::ml::squad_ref(W, i))); }
inline void put(Writer& w, const pes::ml::Match& m) {
  w.i(m.record); w.i(m.reg); w.i(m.round); w.i(m.date); w.i(m.home); w.i(m.away);
  w.i(m.rules.leg); w.i(m.rules.extra_time); w.i(m.rules.penalties); w.i(m.rules.away_goals); w.i(m.rules.first_home); w.i(m.rules.first_away);
  w.i(m.home_goals); w.i(m.away_goals);
  w.i(m.goals.home); w.i(m.goals.away); w.i(m.goals.et_home); w.i(m.goals.et_away); w.i(m.goals.pen_home); w.i(m.goals.pen_away);
  w.i(m.hour); w.i(m.minute); w.i(m.venue); w.i(m.night); w.i(m.played); w.i(m.recorded); w.vec_i(m.lineup[0]); w.vec_i(m.lineup[1]); w.i(m.fin_done);
}
inline void put(Writer& w, const pes::ml::World::Finance& f) {
  w.i(f.loaded); w.i(f.transfer); w.i(f.wage); w.i(f.transfer_snapshot); w.i(f.headroom); w.i(f.fans); w.i(f.has_rank); w.i(f.rank_byte); w.i(f.level);
  w.arr_i(f.items); w.arr_i(f.dest); w.i(f.expense); w.i(f.expense_dest);
  w.i(int64_t(f.entries.size()));
  for (const auto& e : f.entries) { w.i(e.reg); w.i(e.stage); w.i(e.prize); w.i(e.bonus); w.i(e.gate); w.i(e.done); }
  w.i(f.attendance); w.i(f.season_a); w.i(f.season_b); w.i(f.rank_pos); w.i(f.season_date);
  w.i(f.step_add); w.i(f.month_settled); w.i(f.month_income); w.i(f.month_wages);
  w.i(int64_t(f.pending.size()));
  for (const auto& e : f.pending) { w.i(e.ref); w.i(e.amount); }
}
template <class K, class V> void put_map_vec(Writer& w, const std::map<K, std::vector<V>>& m) {
  w.i(int64_t(m.size()));
  for (const auto& [k, v] : m) { w.i(int64_t(k)); w.vec_i(v); }
}

// Component name -> hash, plus "all" (the hash of the components' hashes in order) and "rng" (the generator state as hex).
inline std::vector<std::pair<std::string, std::string>> snapshot(const pes::ml::World& W, const pes::competition::Xorshift128& rng) {
  std::vector<std::pair<std::string, Writer>> c;
  auto comp = [&](const char* n) -> Writer& { c.push_back({n, Writer{}}); return c.back().second; };
  { Writer& w = comp("players"); w.i(int64_t(W.players.size())); for (const auto& p : W.players) put(w, p); }
  { Writer& w = comp("player_13c"); for (const auto& p : W.players) put_13c(w, p); }
  { Writer& w = comp("player_team0"); for (const auto& p : W.players) put_team0(w, p); }
  { Writer& w = comp("player_id30"); for (const auto& p : W.players) put_id30(w, p); }
  { Writer& w = comp("player_home_club"); for (const auto& p : W.players) put_home_club(w, p); }
  { Writer& w = comp("player_stored_bytes"); for (const auto& p : W.players) put_stored_bytes(w, p); }
  { Writer& w = comp("player_147"); for (const auto& p : W.players) put_147(w, p); }
  { Writer& w = comp("dev"); w.i(int64_t(W.dev.size())); for (const auto& d : W.dev) put(w, d); }
  { Writer& w = comp("dev_bytes"); for (const auto& d : W.dev) put_dev_bytes(w, d); }
  { Writer& w = comp("teams"); w.i(int64_t(W.teams.size())); for (const auto& t : W.teams) put(w, t); }
  { Writer& w = comp("team_squad"); for (const auto& t : W.teams) put_squad(w, W, t); }
  { Writer& w = comp("team_captain"); for (const auto& t : W.teams) put_captain(w, t); }
  { Writer& w = comp("team_mix"); for (const auto& t : W.teams) put_mix(w, t); }
  { Writer& w = comp("competition_slots"); for (const auto& t : W.teams) put_competitions(w, t); }
  { Writer& w = comp("matches"); w.i(int64_t(W.matches.size())); for (const auto& m : W.matches) put(w, m); }
  { Writer& w = comp("finance"); put(w, W.finance); }
  {
    Writer& w = comp("training");
    w.i(int64_t(W.training.size()));
    for (const auto& t : W.training) {
      w.i(int64_t(t.ref)); w.i(t.kind); w.arr_i(t.weights); w.i(t.b103); w.i(t.b104); w.i(t.appearances); w.i(t.since_phase); w.arr_i(t.acc);
      w.i(t.style); w.i(t.style_progress); w.i(t.style_progress0); w.i(t.skill);
      if (t.top_ratings) w.i(t.top_ratings);  // only a career whose matches are played has them
    }
    w.i(int64_t(W.training_hold_key));
  }
  {
    Writer& w = comp("messages");
    w.i(int64_t(W.messages.size())); w.i(W.treble_noted);
    for (const auto& m : W.messages) {
      w.i(m.id); w.i(int64_t(m.a)); w.i(int64_t(m.b)); w.i(int64_t(m.c)); w.i(m.team); w.i(m.w20); w.arr_i(m.pad22); w.i(m.w24);
      w.i(m.w28); w.i(m.w2a); w.i(m.w2c); w.i(m.w30); w.arr_i(m.pad32); w.i(m.date);
    }
  }
  {
    Writer& w = comp("objectives");
    for (const auto& r : W.objectives) {
      w.i(r.state); w.i(r.started); w.i(r.decided); w.i(r.reg); w.i(r.team); w.i(int64_t(r.squad_ref)); w.i(r.id_bits); w.i(r.news);
      w.i(r.flag); w.i(r.bits);
    }
    for (uint8_t l : W.objective_latch) w.i(l);
  }
  {
    Writer& w = comp("management");
    w.i(W.club_job); w.i(W.scene_active);
    w.i(W.streaks.league_wins); w.i(W.streaks.wins); w.i(W.streaks.league_losses); w.i(W.streaks.losses);
  }
  {
    Writer& w = comp("competitions");
    w.i(W.reg2_teams);
    w.i(int64_t(W.regs.size())); for (const auto& [a, b] : W.regs) { w.i(a); w.i(b); }
    w.i(int64_t(W.reg_words.size()));
    for (const auto& [id, r] : W.reg_words) { w.i(id); w.i(r.w300); w.i(r.w304); w.i(r.w30c); w.i(r.w308); w.i(r.w76); w.i(r.kind); w.i(r.type); w.i(r.below); w.i(r.w230); w.i(r.w2f8); w.i(r.next); }
    put_map_vec(w, W.reg_teams);
    w.i(int64_t(W.league_keys.size())); for (const auto& k : W.league_keys) { w.i(k.key); w.vec_i(k.teams); }
    put_map_vec(w, W.entry_keys);
    put_map_vec(w, W.next_entrants);
  }
  {
    Writer& w = comp("calendar");
    w.i(W.date); w.i(W.year); w.i(W.day);
    w.i(int64_t(W.calendar.size()));
    for (const auto& row : W.calendar) for (const auto& s : row) { w.i(s.type); w.i(s.param); w.i(s.date); }
    w.i(W.own_fake_slots);
    w.i(int64_t(W.day_matches.size())); for (const auto& d : W.day_matches) w.vec_i(d);
  }
  { Writer& w = comp("duty"); w.i(W.duty_from); w.i(W.august_start); }  // EditData +0x1789474, +0x1795D25
  // settings audit S131-2: EditData +0x1789480 (World::transfer_stops), present only when non-zero so default runs keep their hashes
  if (W.transfer_stops != 0) { Writer& w = comp("settings_stops"); w.i(W.transfer_stops); }
  {
    Writer& w = comp("match_results");
    for (const auto& m : W.matches) {
      w.i(m.has_result);
      if (m.has_result) for (const auto& side : m.result) for (const auto& e : side) { w.i(int64_t(e.ref)); w.i(e.minutes); w.i(e.rating); w.i(e.played); w.i(e.goals); w.i(e.assists); w.i(e.role); }
    }
  }
  {
    Writer& w = comp("awards");
    const auto entry = [&](const pes::ml::World::Award& a) { w.i(a.kind); w.i(a.player); w.i(a.team); w.i(a.year); w.i(a.value); };
    for (const auto& [reg, table] : W.awards) { w.i(reg); w.i(int64_t(table.size())); for (const auto& a : table) entry(a); }
    w.i(W.monthly_eleven.reg); w.i(W.monthly_eleven.date);
    for (const auto& a : W.monthly_eleven.entries) entry(a);
    for (const auto& y : W.players_of_year) {
      w.i(y.year);
      for (const auto* l : {&y.published, &y.decided}) for (const auto& q : *l) { w.i(q.player); w.i(q.team); w.i(q.votes); }
      w.i(int64_t(y.noted.size()));
      for (const auto& c : y.noted) { w.i(c.player); w.i(c.points); w.i(c.reg); }
    }
  }
  {
    Writer& w = comp("scenes");
    w.i(int64_t(W.scenes.size())); w.i(W.scenes_day);
    for (const auto& r : W.scenes) {
      w.i(r.state); w.i(r.answer); w.i(int64_t(r.player)); w.i(r.team); w.i(r.reg); w.i(r.date); w.i(r.last_outcome); w.i(r.objective_changed);
      w.arr_i(r.places); w.arr_i(r.players); w.arr_i(r.teams); w.arr_i(r.regs); w.arr_i(r.values); w.arr_i(r.dates);
    }
    for (const auto& r : W.title_races) { w.i(r.reg); w.i(r.club); w.i(r.state); w.i(r.previous); }
    const auto& x = W.followers;
    w.i(x.total); w.i(x.previous); w.i(x.date); w.i(int64_t(x.player)); w.i(x.team); w.i(x.point_factor);
    w.i(W.job.since()); w.i(W.job.previous_club);
    if (const auto& j = W.job; j.clubs[1].team != 0xFFFFFFFFu || j.nations[0].team != 0xFFFFFFFFu || j.dismissed) {  // only once he has changed or lost his post
      for (const auto* posts : {&j.clubs, &j.nations})
        for (const auto& p : *posts) { w.i(p.team); w.i(p.from); w.i(p.until); w.i(p.played); w.i(p.won); w.i(p.lost); }
      w.i(j.club_left); w.i(j.squad_nation); w.i(j.took_over); w.i(j.season_club); w.i(j.dismissed); w.i(j.last_match);
    }
    if (W.scene_wait != pes::ml::SceneWait{}) { w.i(W.scene_wait.passes_left); for (int id : W.scene_wait.open) w.i(id); }  // only while a scene is open
  }
  if (const auto& o = W.manager_offers; o != pes::ml::ManagerOffers{} || W.national_job != 0xFFFFFFFFu) {
    Writer& w = comp("manager_offers");
    w.i(W.national_job);
    for (const auto* list : {&o.clubs, &o.nations}) { w.i(int64_t(list->size())); for (const auto& x : *list) { w.i(x.team); w.i(x.made); w.i(x.answer_by); } }
    if (o.request) { w.i(o.request->club); w.i(o.request->answer_on); }
    if (o.chosen_club != 0xFFFFFFFFu || o.chosen_nation != 0xFFFFFFFFu) { w.i(o.chosen_club); w.i(o.chosen_nation); }
  }
  if (!W.coaches.empty()) {
    Writer& w = comp("coaches");
    for (const auto& t : W.teams) w.i(t.coach);
    for (const auto& x : W.coaches) { w.i(x.id); w.i(x.favoured); w.arr_i(x.tactics.positions()); w.arr_i(x.slots); w.i(x.captain); }
    w.vec_i(W.recent_coaches);
    for (const auto& m : W.coach_moves) { w.i(m.coach); w.i(m.to); w.i(m.from); w.i(m.date); }
    const auto& y = W.coach_of_year;
    for (const auto* p : {&y.published, &y.decided}) { w.i(p->coach); w.i(p->club); w.i(p->national); }
    w.i(y.year);
    for (const auto& c : y.winners) { w.i(c.coach); w.i(c.by_user); }
  }
  { Writer& w = comp("player_joined"); for (const auto& p : W.players) w.i(p.joined); }
  // World::season_month (EditData +0x1789470) and manager_club: setup constants, not in the state baseline
  {
    Writer& w = comp("misc");
    w.i(W.cpu_club_budgets);
    w.vec_i(W.venue.stadiums);
    w.i(int64_t(W.venue.pairs.size())); for (const auto& p : W.venue.pairs) { w.i(p.stadium); w.i(p.kind); w.i(p.weight); }
    w.i(int64_t(W.nation_ranking.size())); for (const auto& [a, b] : W.nation_ranking) { w.i(a); w.i(b); }
    w.vec_i(W.club_ranking);
    for (const auto& p : W.club_rank_points) { w.i(p.base); w.i(p.current); w.i(p.bonus); }
    if (W.last_results) for (const auto& [reg, clubs] : *W.last_results) { w.i(reg); w.i(clubs[0]); w.i(clubs[1]); }
    for (const auto& r : W.squad_meter.rows) { w.i(r.player); w.i(r.value); }
    w.i(int64_t(W.club_rank_byte.size())); for (const auto& [a, b] : W.club_rank_byte) { w.i(a); w.i(b); }
    w.arr_i(W.renew_thr); w.i(W.renew_thr_set);
  }
  // The CPU agents' process-lifetime state (layers and the player-search index with its marks; session 88): it steers later passes, so a
  // run with the agents on hashes it. Present only once an agent pass has built the index, so an agents-off run (MlOptions::agent_transfers
  // off: the index is never built) keeps its component list and its "all" hash.
  if (W.agents.index.built) {
    Writer& w = comp("agents");
    w.i(W.agents.layers_built);
    for (const auto& L : W.agents.layers) { w.i(L.layer); w.vec_i(L.clubs); w.i(L.cursor); w.i(L.set); }
    for (const auto& b : W.agents.index.buckets) {
      w.i(int64_t(b.size()));
      for (const auto& e : b) { w.i(e.player); w.i(e.team); w.i(e.league_value); w.i(e.flags); w.i(e.mask); }
    }
    w.i(int64_t(W.agents.plans.size()));
    for (const auto& [h, p] : W.agents.plans) {
      w.i(h); w.i(p.tier); w.i(p.average); w.i(p.id_sum);
      for (const auto& e : p.squad) { w.i(e.player); w.i(e.slot); w.i(e.rating); w.i(e.slot_pos); w.i(e.age); w.i(e.flags); }
    }
  }
  // B3 (session 90): the scout component with the gate and date fields the scout day reads or writes. Present only when the host seeded
  // World::scout (MlOptions::scout_day), so a run without it keeps its component list and its "all" hash.
  if (W.scout) {
    Writer& w = comp("scout");
    const auto entry = [&](const pes::scout::ScoutEntry& e) {
      w.i(int64_t(e.ref)); w.i(e.code); w.i(e.grade); w.i(e.date); w.i(e.club); w.i(e.flag);
      for (uint8_t x : e.pad) w.i(x);
    };
    for (const auto& r : W.scout->records) {
      w.i(int64_t(r.ref)); w.i(r.w8); w.i(r.position); w.i(r.kind); w.i(r.flags); w.i(r.mode); w.i(r.w1c);
      for (const auto& e : r.slots) entry(e);
      w.i(r.last_day);
    }
    for (const auto& e : W.scout->tracked) entry(e);
    w.i(int64_t(W.scout->found.size()));
    for (const auto& e : W.scout->found) entry(e);
    for (uint32_t x : W.scout->ratings) w.i(x);
    w.i(W.contract_gate); w.i(W.season_start); w.i(W.user_wake_date);
  }
  // A7 stage 1: the user club's contract station, its deferred unregistrations and the tracker. Present only once any of it is non-empty
  // (no producer exists yet), so a run that never fills it keeps its component list and its "all" hash.
  if (!W.deals.empty()) {
    {
      Writer& w = comp("user_station");
      w.i(W.deals.station.max_id); w.vec_i(W.deals.station.free_ids);
      w.i(int64_t(W.deals.station.contracts.size()));
      for (const auto& c : W.deals.station.contracts) {
        w.i(c.id); w.i(c.kind); w.i(c.status); w.i(c.status_date); w.i(int64_t(c.subject)); w.vec_i(c.members);
        w.i(c.end); w.i(c.wage); for (int32_t o : c.options) w.i(o);
      }
    }
    {
      Writer& w = comp("user_deferred");
      w.i(int64_t(W.deals.station.deferred.size()));
      for (const auto& d : W.deals.station.deferred) { w.i(d.date); w.vec_i(d.ids); }
    }
    {
      Writer& w = comp("user_tracker");
      for (const auto& list : W.deals.lists) {
        w.i(int64_t(list.size()));
        for (const auto& s : list) {
          w.i(int64_t(s.negotiations.size()));
          for (const auto& n : s.negotiations) {
            w.i(int64_t(n.rounds.size()));
            for (const auto& r : n.rounds) { w.i(r.contract); w.i(r.kind); w.i(r.date_a); w.i(r.date_b); }
          }
        }
      }
      w.i(int64_t(W.deals.entry_state.size()));
      for (const auto& [p, st] : W.deals.entry_state) { w.i(p); w.i(st); }
      for (const uint32_t p : W.deals.asked_better) w.i(p);
      for (const auto& [p, policy] : W.deals.offer_policy) { w.i(p); w.i(policy); }
      w.i(W.deadline_hours); w.i(W.deadline_started); w.i(W.renewal_setting);
    }
    // A7 path U1: the offer terms of the station's contracts and the five-entry offer table. Each present only once non-default, so runs
    // without a user offer keep their component lists.
    const bool terms = std::any_of(W.deals.station.contracts.begin(), W.deals.station.contracts.end(), [](const pes::ml::Contract& c) {
      return c.offer_value != 0 || c.fee_first != 0 || c.resell || c.buyout;
    });
    if (terms) {
      Writer& w = comp("user_offer_terms");
      for (const auto& c : W.deals.station.contracts) {
        w.i(c.id); w.i(c.offer_value); w.i(c.fee_first); w.i(c.resell.has_value()); w.i(c.buyout.has_value());
        if (c.resell) { w.i(c.resell->value); w.i(c.resell->byte_c); w.i(c.resell->buyer); w.i(c.resell->seller); }
        if (c.buyout) { w.i(c.buyout->value); w.i(c.buyout->end); w.i(c.buyout->wage); w.i(c.buyout->offer_value); w.i(c.buyout->byte_10); w.i(c.buyout->held); }
      }
    }
    // A7 path U2e: the bonus options' fixed flags (payload byte +12), present only once any is set (no idle or renewal producer).
    const bool fixed = std::any_of(W.deals.station.contracts.begin(), W.deals.station.contracts.end(), [](const pes::ml::Contract& c) {
      return std::any_of(c.option_fixed.begin(), c.option_fixed.end(), [](bool b) { return b; });
    });
    if (fixed) {
      Writer& w = comp("user_option_fixed");
      for (const auto& c : W.deals.station.contracts) { w.i(c.id); for (bool b : c.option_fixed) w.i(b); }
    }
    if (!W.deals.offers_empty()) {
      Writer& w = comp("user_offers");
      for (const auto& e : W.deals.offers) { w.i(int64_t(e.ref)); w.i(e.cap); w.i(e.scouted); }
    }
    // A7 I2a-0: the tracker's held-contract references (entries, loaned-in, loaned-out) and the registration serials they name. Present
    // once the entries are known (a created career), so runs on a World loaded from a dump keep their component lists.
    if (W.deals.entries_known || !W.deals.entries.empty() || !W.deals.loaned_in.empty() || !W.deals.loaned_out.empty()) {
      Writer& w = comp("user_entries");
      w.i(W.deals.entries_known); w.i(W.deals.station.next_serial);
      for (const auto& c : W.deals.station.contracts) { w.i(c.id); w.i(c.serial); }
      for (const auto* v : {&W.deals.entries, &W.deals.loaned_in, &W.deals.loaned_out}) {
        w.i(int64_t(v->size()));
        for (const auto& r : *v) { w.i(r.id); w.i(r.serial); }
      }
    }
  }
  // A7 path U2a: the CPU agent's negotiation lists and the first unsupported boundary, present only once set (idle hashes unchanged).
  {
    bool any = W.deals.first_unsupported.set();
    for (const auto& l : W.deals.agent_lists) any = any || !l.empty();
    if (any) {
      Writer& w = comp("user_agent_lists");
      for (const auto& l : W.deals.agent_lists) {
        w.i(int64_t(l.size()));
        for (const auto& n : l) {
          w.i(int64_t(n.rounds.size()));
          for (const auto& r : n.rounds) { w.i(r.contract); w.i(r.kind); w.i(r.date_a); w.i(r.date_b); }
        }
      }
      w.i(W.deals.first_unsupported.date); w.i(W.deals.first_unsupported.contract);
    }
  }
  // A7 I3: the CPU agent's list 4, present only once used (the generator and T7 are off by default: existing hashes unchanged).
  if (!W.deals.agent_posted.empty()) {
    Writer& w = comp("agent_posted");
    for (const auto& p : W.deals.agent_posted) {
      w.i(int64_t(p.negotiation.rounds.size()));
      for (const auto& r : p.negotiation.rounds) { w.i(r.contract); w.i(r.kind); w.i(r.date_a); w.i(r.date_b); }
      w.i(p.group.id); w.i(p.group.serial); w.i(p.user_club);
    }
  }
  // A7 path E: the contracts' buyer / player / fee / loan date and TransferManager's mode-0 queue, a component of their own that is present
  // only once any is set, so the renewal runs of the gates (contracts without them) keep their user_station hash.
  {
    bool any = !W.deals.queued.empty() || !W.deals.queued_b.empty();
    for (const auto& c : W.deals.station.contracts)
      any = any || c.buyer != 0xFFFFFFFFu || c.player != 0xFFFFFFFFu || c.fee != 0 || c.loan_date != pes::ml::kDateInvalid;
    if (any) {
      Writer& w = comp("user_deal_terms");
      for (const auto& c : W.deals.station.contracts) { w.i(c.id); w.i(c.buyer); w.i(c.player); w.i(c.fee); w.i(c.loan_date); }
      w.i(int64_t(W.deals.queued.size()));
      for (const auto& q : W.deals.queued) w.vec_i(q);
      if (!W.deals.queued_b.empty()) {  // A7 path L: the mode-1 queue, only once used (existing hashes unchanged)
        w.i(int64_t(W.deals.queued_b.size()));
        for (const auto& q : W.deals.queued_b) w.vec_i(q);
      }
    }
  }
  // Integrated audit IA1: the pending-event vector, present only once non-empty (the gates never run the roll, so their hashes are unchanged).
  if (!W.player_events.pending.empty()) {
    Writer& w = comp("player_events");
    w.i(int64_t(W.player_events.pending.size()));
    for (const auto& e : W.player_events.pending) { w.i(e.player); w.i(e.type); w.i(e.param); w.i(e.date); w.i(e.matured); for (uint32_t k : e.clubs) w.i(k); w.i(e.value); }
  }
  if (!W.agents.deal_queue.empty()) {  // A7 I2b: the agent deal queue (empty between days in every port run; hashed only when not)
    Writer& w = comp("agent_queue");
    w.i(int64_t(W.agents.deal_queue.size()));
    for (const auto& d : W.agents.deal_queue) {
      w.i(d.player); w.i(d.buyer); w.i(d.seller); w.i(d.loan); w.i(d.loan_end); w.i(d.contract_end); w.i(d.wage); w.i(d.offer_value);
      w.i(d.fee); w.i(d.plan_kind); w.i(d.transfer);
    }
  }
  // A7 path E: the finance display fields and the ledger. Present only once any is set (no gate run makes a user deal, and they are not
  // loaded from the dump yet), so the existing components and the "all" hash of a run without user deals are unchanged.
  if (const auto& f = W.finance; f.last_fee || f.wage_commit || !f.ledger.empty() || f.severance_total) {
    Writer& w = comp("user_ledger");
    w.i(f.last_fee); w.i(f.wage_commit);
    w.i(int64_t(f.ledger.size()));
    for (const auto& e : f.ledger) { w.i(e.ref); w.i(e.amount); w.i(e.kind); }
    if (f.severance_total) {
      w.i(f.last_severance); w.i(f.severance_total); w.i(f.severance_rest);
      for (const auto& e : f.severances) { w.i(e.ref); w.i(e.amount); }
    }
  }
  std::vector<std::pair<std::string, std::string>> out;
  std::string all;
  char buf[40];
  for (const auto& [n, w] : c) {
    const uint64_t h = fnv(w.b);
    std::snprintf(buf, sizeof buf, "%016llx", (unsigned long long)h);
    out.push_back({n, buf});
    all += buf;
  }
  std::snprintf(buf, sizeof buf, "%016llx", (unsigned long long)fnv(all));
  out.push_back({"all", buf});
  std::snprintf(buf, sizeof buf, "%08x%08x%08x%08x", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
  out.push_back({"rng", buf});
  return out;
}

// One line for a whole world and generator: the "all" hash and the generator state, "<all>:<rng>". Two careers built from the same files
// and seed must give the same fingerprint.
inline std::string fingerprint(const pes::ml::World& W, const pes::competition::Xorshift128& rng) {
  std::string all, r;
  for (const auto& [k, v] : snapshot(W, rng)) {
    if (k == "all") all = v;
    else if (k == "rng") r = v;
  }
  return all + ":" + r;
}

}  // namespace world_state
