// See world_save.h. One field list per struct (the io functions below) serves both directions, so writer and reader cannot drift apart.
#include "ml/manager_history.h"
#include "ml/manager_offers.h"
#include "ml/world_save.h"

#include <array>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace pes::ml {

// Explicit serialisation: each field is written byte by byte, little-endian, at its declared width (no struct images, padding or host byte
// order). The widths are fixed-width types except int, pinned here; a platform with another int fails to build rather than change the format.
static_assert(sizeof(int) == 4, "the save writes int fields as 4 bytes");
#if defined(__APPLE__) && defined(__aarch64__)
// Completeness guards (as world_state.h's): a field added to a saved struct changes its size and stops the build here until the field is in
// its io function below and kWorldSaveVersion is raised. Partial: a same-size replacement or padding that absorbs a small field passes.
static_assert(sizeof(Player) == 112, "Player changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(Team) == 1008, "Team changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(TeamSearchFields) == 84, "TeamSearchFields changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(Match) == 960, "Match changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::competition::TieRules) == 16, "TieRules changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::competition::MatchGoals) == 24, "MatchGoals changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::team::DevSamplePlayer) == 540, "DevSamplePlayer changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(PassDeal) == 44, "PassDeal changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(CalendarSlot) == 8, "CalendarSlot changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(PendingEvent) == 44, "PendingEvent changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(ManagerLineupSlot) == 16, "ManagerLineupSlot changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::Mode) == 88, "World::Mode changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World) == 15568, "World changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(Coach) == 544, "Coach changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(CoachMove) == 16, "CoachMove changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(CoachOfYear) == 40, "CoachOfYear changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::Finance) == 368, "Finance changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::Finance::Entry) == 24, "Finance::Entry changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(OwnerObjective) == 48, "OwnerObjective changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::RegWords) == 44, "RegWords changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::LeagueKey) == 32, "LeagueKey changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::ManagerStreaks) == 8, "ManagerStreaks changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(World::AgentState) == 1912, "AgentState changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(SearchLayer) == 40, "SearchLayer changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::scout::ClubPlan) == 424, "ClubPlan changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::scout::PlanEntry) == 24, "PlanEntry changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(SearchIndexEntry) == 20, "SearchIndexEntry changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::scout::ScoutEntry) == 32, "ScoutEntry changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::scout::ScoutRecord) == 552, "ScoutRecord changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::scout::ScoutBlock) == 2768, "ScoutBlock changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(SearchIndex) == 1688, "SearchIndex changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::competition::VenuePair) == 12, "VenuePair changed: save the new field and raise kWorldSaveVersion");
static_assert(sizeof(pes::competition::VenueData) == 48, "VenueData changed: save the new field and raise kWorldSaveVersion");
#endif

namespace {

constexpr char kMagic[8] = {'P', 'E', 'S', 'M', 'L', 'S', 'A', 'V'};

[[noreturn]] void fail(const char* why) { throw std::runtime_error(std::string("world save: ") + why); }

uint64_t fnv(const uint8_t* p, size_t n) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
  return h;
}

struct Out {
  static constexpr bool reading = false;
  bool session = false;  // SaveKind::SessionSnapshot: the process-lifetime state too
  std::vector<uint8_t> b;
  template <class T> void prim(T& x) {
    if constexpr (std::is_same_v<T, bool>) b.push_back(x ? 1 : 0);
    else {
      const auto u = static_cast<std::make_unsigned_t<T>>(x);
      for (size_t i = 0; i < sizeof(T); ++i) b.push_back(uint8_t(u >> (8 * i)));
    }
  }
  void size(uint64_t n) { prim(n); }
};

struct In {
  static constexpr bool reading = true;
  const uint8_t* p;
  const uint8_t* e;
  bool session = false;
  uint32_t version = kWorldSaveVersion;  // of the save being read
  void need(uint64_t n) const { if (n > uint64_t(e - p)) fail("truncated"); }
  template <class T> void prim(T& x) {
    need(sizeof(T));
    if constexpr (std::is_same_v<T, bool>) {
      if (*p > 1) fail("bool other than 0 or 1");
      x = *p++ != 0;
    } else {
      using U = std::make_unsigned_t<T>;
      U u = 0;
      for (size_t i = 0; i < sizeof(T); ++i) u = U(u | U(U(p[i]) << (8 * i)));
      p += sizeof(T);
      x = static_cast<T>(u);
    }
  }
  uint64_t size() { uint64_t n = 0; prim(n); need(n); return n; }  // every element takes at least one byte
};

template <class A, class T> void f(A& a, T& x) {
  static_assert(std::is_integral_v<T> || std::is_enum_v<T>, "a saved field without an io function");
  a.prim(x);
}
// A field that the format has had since version N: an older save leaves it as it is.
template <uint32_t N, class A, class T> void since(A& a, T& x) {
  if constexpr (A::reading) { if (a.version < N) return; }
  f(a, x);
}
template <class A, class T, size_t N> void f(A& a, std::array<T, N>& v) { for (T& x : v) f(a, x); }
template <class A, class K, class V> void f(A& a, std::pair<K, V>& v) { f(a, v.first); f(a, v.second); }
template <class A, class T> void f(A& a, std::vector<T>& v) {
  if constexpr (A::reading) v.assign(a.size(), T{});
  else a.size(v.size());
  for (T& x : v) f(a, x);
}
template <class A, class K, class V> void f(A& a, std::map<K, V>& m) {
  if constexpr (A::reading) {
    m.clear();
    for (uint64_t n = a.size(); n; --n) {
      K k{};
      V v{};
      f(a, k);
      f(a, v);
      if (!m.emplace(std::move(k), std::move(v)).second) fail("duplicate map key");
    }
  } else {
    a.size(m.size());
    for (auto& [k, v] : m) { K key = k; f(a, key); f(a, v); }
  }
}
template <class A, class K> void f(A& a, std::set<K>& v) {
  if constexpr (A::reading) {
    v.clear();
    for (uint64_t n = a.size(); n; --n) {
      K k{};
      f(a, k);
      if (!v.insert(k).second) fail("duplicate set key");
    }
  } else {
    a.size(v.size());
    for (K k : v) f(a, k);
  }
}
template <class A, class... T> void fields(A& a, T&... x) { (f(a, x), ...); }

// Every field of each struct, in declaration order.
template <class A> void f(A& a, Player& p) {
  fields(a, p.age, p.cond, p.stamina, p.days_out, p.morale, p.wage,
         p.contract_year, p.contract_month, p.f13c, p.team0, p.w13c, p.age_adj, p.growth, p.f149, p.f14a, p.loan_end, p.loan_owner, p.club164,
         p.f144, p.f148, p.home_club, p.stored_wage, p.stored_value, p.stored_age, p.stored_rating, p.f147, p.id30, p.joined);
  since<45>(a, p.shirt);
  since<50>(a, p.nation_shirt);
  if (a.session) { f(a, p.shirt_wanted); since<50>(a, p.nation_shirt_wanted); }
}
template <class A> void f(A& a, TeamSearchFields& s) {
  fields(a, s.w63c, s.region3, s.league_slot, s.league_value, s.link_a, s.link_b, s.w598, s.w648, s.preset_transfer, s.related);
}
template <class A> void f(A& a, pes::competition::CompetitionSlot& c) {
  fields(a, c.reg, c.points, c.played, c.wins, c.draws, c.losses, c.away_wins, c.goals_for, c.goals_against, c.away_goals);
}
template <class A> void f(A& a, pes::team::TacticBlock& b) { f(a, b.bytes); }
template <class A> void f(A& a, pes::team::SupportSettings& s) {
  fields(a, s.substitutions, s.offside_trap, s.change_preset, s.switch_preset, s.attack_level, s.lineup);
}
// Before version 40 only the first formation's positions were saved; ml::complete_tactics fills in the rest.
template <class A> void f(A& a, pes::team::Tactics& t) {
  if constexpr (A::reading)
    if (a.version < 40) {
      std::array<uint8_t, 11> positions{};
      f(a, positions);
      t.set_positions(positions);
      return;
    }
  fields(a, t.blocks, t.takers);
  since<48>(a, t.joins);
  since<48>(a, t.support);
}
template <class A> void f(A& a, Team& t) {
  fields(a, t.handle, t.kind, t.user, t.roll_skipped, t.national, t.non_club, t.pool_first, t.country, t.parent, t.tier, t.stadium, t.coach, t.cpu_budget,
         t.roster, t.tactics, t.slots, t.captain, t.mix_region, t.mix_region_share, t.mix_age_share, t.search, t.competitions);
}
template <class A> void f(A& a, pes::competition::TieRules& r) { fields(a, r.leg, r.extra_time, r.penalties, r.away_goals, r.first_home, r.first_away); }
template <class A> void f(A& a, pes::competition::MatchGoals& g) { fields(a, g.home, g.away, g.et_home, g.et_away, g.pen_home, g.pen_away); }
template <class A> void f(A& a, Match::ResultEntry& e) { fields(a, e.ref, e.minutes, e.rating, e.played, e.goals, e.assists, e.role); }
template <class A> void f(A& a, World::Award& e) { fields(a, e.kind, e.player, e.team, e.year, e.value); }
template <class A> void f(A& a, World::PlayerOfYear::Place& e) { fields(a, e.player, e.team, e.votes); }
template <class A> void f(A& a, World::PlayerOfYear::Candidate& e) { fields(a, e.player, e.points, e.reg); }
template <class A> void f(A& a, World::PlayerOfYear& e) { fields(a, e.year, e.published, e.decided, e.noted); }
template <class A> void f(A& a, World::Mode& m) {
  fields(a, m.kind, m.competition, m.people, m.presets, m.injuries, m.fatigue, m.format, m.teams, m.two_legs, m.cards, m.standings, m.third_place, m.further);
}
template <class A> void f(A& a, World::MatchWeather& m) { fields(a, m.sky, m.strength, m.winter); }
template <class A> void f(A& a, World::OwnGround& g) { fields(a, g.grass, g.pitch); }
template <class A> void f(A& a, World::Preferences& p) { fields(a, p.currency, p.weekly_salaries, p.match_level, p.match_minutes, p.attire); }
template <class A> void f(A& a, World::SeasonManager& m) { fields(a, m.coach, m.team); }
template <class A> void f(A& a, World::TransferNews& n) { fields(a, n.player, n.from, n.to, n.fee, n.date, n.state_before, n.loan); }
template <class A> void f(A& a, World::StoredPlan& p) { fields(a, p.used, p.team, p.blocks, p.players, p.named, p.takers, p.joins, p.captain, p.support); }
template <class A> void f(A& a, Coach& c) { fields(a, c.id, c.favoured, c.tactics, c.slots, c.captain); }
template <class A> void f(A& a, SquadMeter::Row& r) { fields(a, r.player, r.value); since<49>(a, r.loan); }
template <class A> void f(A& a, SquadMeter& m) { f(a, m.rows); }
template <class A> void f(A& a, CoachMove& m) { fields(a, m.coach, m.to, m.from, m.date); }
template <class A> void f(A& a, CoachOfYear::Prize& p) { fields(a, p.coach, p.club, p.national); }
template <class A> void f(A& a, CoachOfYear::Winner& c) { fields(a, c.coach, c.by_user); }
template <class A> void f(A& a, CoachOfYear& y) { fields(a, y.published, y.decided, y.year, y.winners); }
template <class A> void f(A& a, World::MonthlyEleven& e) { fields(a, e.reg, e.date, e.entries); }
template <class A> void f(A& a, SceneRecord& r) {
  fields(a, r.state, r.answer, r.player, r.team, r.reg, r.date, r.last_outcome, r.objective_changed, r.places, r.players, r.teams, r.regs, r.values, r.dates);
  since<51>(a, r.second_answer);
}
template <class A> void f(A& a, TitleRace& r) { fields(a, r.reg, r.club, r.state, r.previous); }
template <class A> void f(A& a, World::Followers& x) { fields(a, x.total, x.previous, x.date, x.player, x.team, x.point_factor); }
template <class A> void f(A& a, World::Job::Post& p) { fields(a, p.team, p.from, p.until, p.played, p.won, p.lost); }
template <class A> void f(A& a, World::Job& j) {
  fields(a, j.clubs, j.nations, j.club_left, j.squad_nation, j.took_over, j.dismissed, j.last_match, j.season_club, j.previous_club, j.country);
  since<49>(a, j.figure);
}
template <class A> void f(A& a, PostOffer& o) { fields(a, o.team, o.made, o.answer_by); }
template <class A> void f(A& a, ManagerOffers::Request& r) { fields(a, r.club, r.answer_on); }
template <class A> void f(A& a, ManagerOffers& o) { fields(a, o.clubs, o.nations, o.request, o.chosen_club, o.chosen_nation); since<50>(a, o.club_unseen); since<50>(a, o.nation_unseen); }
template <class A> void f(A& a, Match& m) {
  fields(a, m.record, m.reg, m.round, m.date, m.home, m.away, m.rules, m.home_goals, m.away_goals, m.goals, m.hour, m.minute, m.venue, m.night,
         m.played, m.recorded, m.lineup[0], m.lineup[1], m.result, m.has_result, m.fin_done);
}
template <class A> void f(A& a, pes::team::DevSamplePlayer& d) {
  fields(a, d.present, d.state, d.phase, d.bucket, d.progress, d.f, d.pairs, d.phase_mark);
}
template <class A> void f(A& a, ManagerLineupSlot& s) { fields(a, s.ref, s.rating); }
template <class A> void f(A& a, CalendarSlot& s) { fields(a, s.type, s.param, s.date); }
template <class A> void f(A& a, PendingEvent& e) { fields(a, e.player, e.type, e.param, e.date, e.matured, e.clubs, e.value); }
template <class A> void f(A& a, PlayerEventState& s) { f(a, s.pending); }
template <class A> void f(A& a, PassDeal& d) {
  fields(a, d.player, d.buyer, d.seller, d.loan, d.loan_end, d.contract_end, d.wage, d.offer_value, d.fee, d.plan_kind, d.transfer);
}
template <class A> void f(A& a, World::RegWords& r) { fields(a, r.w300, r.w304, r.w30c, r.w308, r.w76, r.kind, r.type, r.below, r.w230, r.w2f8, r.next); }
template <class A> void f(A& a, pes::competition::VenuePair& p) { fields(a, p.stadium, p.kind, p.weight); }
template <class A> void f(A& a, pes::competition::VenueData& v) { fields(a, v.stadiums, v.pairs); }
template <class A> void f(A& a, World::ClubRankPoints& p) { fields(a, p.base, p.current, p.bonus); }
template <class A> void f(A& a, World::LeagueKey& k) { fields(a, k.key, k.teams); }
template <class A> void f(A& a, World::TrainingEntry& t) { fields(a, t.ref, t.kind, t.weights, t.b103, t.b104, t.appearances, t.since_phase, t.acc, t.skill, t.style, t.style_progress,
                                                                      t.style_progress0); since<39>(a, t.top_ratings); since<46>(a, t.from_youth); since<49>(a, t.ratings); since<50>(a, t.month_rating); }
template <class A> void f(A& a, World::Message& m) {
  fields(a, m.id, m.a, m.b, m.c, m.team, m.w20, m.pad22, m.w24, m.w28, m.w2a, m.w2c, m.w30, m.pad32, m.date);
}
template <class A> void f(A& a, World::Finance::Pending& e) { fields(a, e.ref, e.amount); }
template <class A> void f(A& a, World::Finance::LedgerEntry& e) { fields(a, e.ref, e.amount, e.kind); }
template <class A> void f(A& a, World::Finance::Notice& n) {
  using Kind = World::Finance::Notice::Kind;
  uint8_t kind = uint8_t(n.kind);
  fields(a, kind, n.value);
  if (kind > uint8_t(Kind::gate_raised)) fail("unknown kind of notice");
  n.kind = Kind(kind);
}
template <class A> void f(A& a, World::Finance::Settled& s) { fields(a, s.items, s.dest, s.expense, s.expense_dest, s.notice); }
template <class A> void f(A& a, World::Finance::Entry& e) { fields(a, e.reg, e.stage, e.prize, e.bonus, e.gate, e.done); }
template <class A> void f(A& a, World::Finance& x) {
  fields(a, x.loaded, x.transfer, x.wage, x.transfer_snapshot, x.headroom, x.fans, x.has_rank, x.rank_byte, x.level, x.items, x.dest, x.expense,
         x.expense_dest, x.entries, x.attendance, x.season_a, x.season_b, x.rank_pos, x.season_date, x.step_add, x.month_settled, x.month_income,
         x.month_wages, x.pending, x.last_fee, x.wage_commit, x.ledger);
  since<42>(a, x.last_severance);
  since<42>(a, x.severance_total);
  since<42>(a, x.severances);
  since<42>(a, x.severance_rest);
  since<43>(a, x.fan_income);
  since<43>(a, x.merchandise);
  since<43>(a, x.notice);
  since<43>(a, x.settled);
  since<43>(a, x.first_month_told);
}
template <class A> void f(A& a, OwnerObjective& o) {
  fields(a, o.state, o.started, o.decided, o.reg, o.team, o.squad_ref, o.id_bits, o.news, o.flag, o.bits);
}
template <class A> void f(A& a, Contract::Resell& o) { fields(a, o.value, o.byte_c, o.buyer, o.seller); }
template <class A> void f(A& a, Contract::BuyOut& o) { fields(a, o.value, o.end, o.wage, o.offer_value, o.byte_10, o.held); }
template <class A> void f(A& a, OfferEntry& e) { fields(a, e.ref, e.cap, e.scouted); }
template <class A, class T> void f(A& a, std::optional<T>& o);
template <class A> void f(A& a, Contract& c) { fields(a, c.id, c.kind, c.status, c.status_date, c.subject, c.members, c.end, c.wage, c.options, c.option_fixed, c.buyer, c.player, c.fee,
                                                       c.loan_date, c.offer_value, c.fee_first, c.resell, c.buyout, c.serial); }
template <class A> void f(A& a, ContractRef& r) { fields(a, r.id, r.serial); }
template <class A> void f(A& a, ContractStation::Deferred& d) { fields(a, d.date, d.ids); }
template <class A> void f(A& a, ContractStation& s) { fields(a, s.contracts, s.free_ids, s.max_id, s.deferred, s.next_serial); }
template <class A> void f(A& a, Round& r) { fields(a, r.contract, r.kind, r.date_a, r.date_b); }
template <class A> void f(A& a, Negotiation& n) { f(a, n.rounds); }
template <class A> void f(A& a, TrackerSlot& s) { f(a, s.negotiations); }
template <class A> void f(A& a, UnsupportedBoundary& b) { fields(a, b.date, b.contract); }
template <class A> void f(A& a, UserDeals::Posted& p) { fields(a, p.negotiation, p.group, p.user_club); }
template <class A> void f(A& a, UserDeals& d) {
  fields(a, d.station, d.lists, d.entry_state, d.asked_better, d.offer_policy, d.queued, d.queued_b, d.offers, d.agent_lists, d.first_unsupported, d.entries, d.loaned_in, d.loaned_out,
         d.entries_known, d.agent_posted);
  since<50>(a, d.unseen);
}
template <class A> void f(A& a, World::ManagerStreaks& s) { fields(a, s.league_wins, s.wins, s.league_losses, s.losses); }
template <class A> void f(A& a, SearchLayer& l) { fields(a, l.layer, l.clubs, l.cursor, l.set); }
template <class A> void f(A& a, pes::scout::PlanEntry& e) { fields(a, e.player, e.slot, e.rating, e.reg_pos, e.slot_pos, e.age, e.flags); }
template <class A> void f(A& a, pes::scout::ClubPlan& p) { fields(a, p.team, p.tier, p.starters_at, p.low, p.average, p.squad, p.starters, p.by_rating, p.by_pos, p.id_sum); }
template <class A> void f(A& a, SearchIndexEntry& e) { fields(a, e.player, e.team, e.league_value, e.flags, e.mask); }
template <class A> void f(A& a, SearchIndex& x) { fields(a, x.buckets, x.built); }
template <class A> void f(A& a, pes::scout::ScoutEntry& e) { fields(a, e.ref, e.code, e.grade, e.date, e.club, e.flag, e.pad); }
template <class A> void f(A& a, pes::scout::ScoutRecord& r) {
  fields(a, r.ref, r.w8, r.position, r.kind, r.flags, r.mode, r.w1c, r.slots, r.last_day);
}
// The +0xE8 ratings are runtime state (zero after a game load, probe 81 leg A): a session snapshot only. guess: the +0xA68 list is kept
// with the records (no capture shows it across a load; it was empty in leg A).
template <class A> void f(A& a, pes::scout::ScoutBlock& b) {
  fields(a, b.records, b.tracked, b.found);
  if (a.session) f(a, b.ratings);
}
template <class A, class T> void f(A& a, std::optional<T>& o) {
  bool has = o.has_value();
  f(a, has);
  if constexpr (A::reading) { if (has) o.emplace(); else o.reset(); }
  if (has) f(a, *o);
}
template <class A> void f(A& a, Mail& m) { fields(a, m.mail, m.variant, m.team, m.players, m.number, m.money, m.code, m.reg, m.date); since<50>(a, m.coach); since<50>(a, m.talks); }
template <class A> void f(A& a, MonthEntry& e) { fields(a, e.kind, e.date, e.match, e.reg, e.round, e.leg, e.opponent, e.event); }
template <class A> void f(A& a, ManagerHistory::Result& r) { fields(a, r.competition, r.wins, r.place); }
template <class A> void f(A& a, ManagerHistory::Member& m) { fields(a, m.player, m.fate, m.prize, m.best_player, m.top_scorer, m.top_assists, m.best_eleven); }
template <class A> void f(A& a, ManagerHistory::Season& s) { fields(a, s.began, s.ends, s.club, s.in_a_row, s.results, s.squad); }
template <class A> void f(A& a, ManagerHistory::Title& t) { fields(a, t.competition, t.team, t.date); since<50>(a, t.fresh); }
template <class A> void f(A& a, ManagerHistory::Note& n) { fields(a, n.what, n.date, n.competition, n.team, n.number, n.rank); }
template <class A> void f(A& a, ManagerHistory::Diary& d) { fields(a, d.player, d.ticked, d.registered, d.notes); since<50>(a, d.fresh); }
template <class A> void f(A& a, ManagerHistory& h) { fields(a, h.seasons, h.titles, h.squad_club, h.diaries); }
template <class A> void f(A& a, TrainingNews& n) { fields(a, n.kind, n.player, n.what, n.old, n.by); }
template <class A> void f(A& a, World::SquadUse& u) { fields(a, u.player, u.matches, u.played); since<51>(a, u.rated); since<51>(a, u.marks); }
template <class A> void f(A& a, MailboxItem& i) { fields(a, i.mail, i.sent, i.unread, i.hours, i.month); since<50>(a, i.report); }
template <class A> void f(A& a, TextValue& v) { fields(a, v.kind, v.value); }
template <class A> void f(A& a, TextLine& l) { fields(a, l.text, l.values); }
template <class A> void f(A& a, NewsItem& n) { fields(a, n.story, n.variant, n.picture, n.title, n.body, n.quote, n.team, n.other_team, n.player, n.other_player, n.reg); }
// Every World field in declaration order, except scene_wait (save refuses while a scene is open) and the process-lifetime state (world_save.h), which follows in a session snapshot only.
template <class A> void f(A& a, World& w) {
  fields(a, w.teams, w.players, w.club_team_lineup, w.cpu_club_budgets, w.manager_club, w.club_job, w.national_job, w.dev, w.matches, w.calendar, w.own_fake_slots,
         w.day_matches, w.reg2_teams, w.regs, w.reg_words, w.venue, w.nation_ranking, w.club_ranking, w.club_rank_points, w.last_results, w.awards, w.monthly_eleven, w.players_of_year, w.coaches, w.recent_coaches, w.coach_moves, w.coach_of_year, w.squad_meter, w.reg_teams,
         w.league_keys, w.finance, w.training, w.training_hold_key, w.messages, w.treble_noted, w.scenes, w.scenes_day, w.title_races, w.followers, w.job, w.manager_offers, w.objectives, w.scene_active, w.streaks, w.entry_keys, w.next_entrants, w.club_rank_byte, w.date, w.duty_from,
         w.august_start, w.season_month, w.year, w.day, w.agents.difficulty, w.scout, w.contract_gate, w.season_start, w.user_wake_date, w.deals, w.deadline_hours, w.deadline_started, w.renewal_setting, w.transfer_stops, w.player_events, w.agents.deal_queue,
         w.agents.layers, w.agents.layers_built);
  since<41>(a, w.mailbox);
  since<41>(a, w.signing_explained);
  since<44>(a, w.history);
  since<47>(a, w.explained);
  since<48>(a, w.stored_plans);
  since<48>(a, w.simple_plan);
  since<49>(a, w.preferences);
  since<49>(a, w.auto_save);
  since<49>(a, w.transfer_news);
  since<49>(a, w.season_managers);
  since<50>(a, w.last_scene);
  since<50>(a, w.squad_use);
  since<51>(a, w.news);
  since<51>(a, w.news_told);
  since<51>(a, w.news_moves);
  since<51>(a, w.user_club_old_rank);
  since<51>(a, w.group_races);
  since<52>(a, w.match_weather);
  since<52>(a, w.own_ground);
  since<53>(a, w.mode);
  if (a.session) fields(a, w.objective_latch, w.renew_thr, w.renew_thr_set, w.agents.index, w.agents.plans);
}
template <class A> void f(A& a, WorldSave& s) {
  f(a, s.world);
  if (!a.session) return;
  if constexpr (A::reading) s.rng.emplace();
  f(a, s.rng->s);
  bool has_alt = s.alt.has_value();
  f(a, has_alt);
  if constexpr (A::reading) { if (has_alt) s.alt.emplace(); }
  if (has_alt) f(a, s.alt->s);
}

std::vector<uint8_t> save(const WorldSave& src, SaveKind kind) {
  if (scenes_waiting(src.world)) throw std::logic_error("world save: a story scene waits for the manager");  // World::scene_wait is not saved
  WorldSave& s = const_cast<WorldSave&>(src);  // Out only reads
  Out o;
  o.session = kind == SaveKind::SessionSnapshot;
  o.b.assign(kMagic, kMagic + sizeof kMagic);
  uint32_t version = kWorldSaveVersion;
  o.prim(version);
  const size_t payload = o.b.size();
  uint8_t k = uint8_t(kind);
  o.prim(k);
  f(o, s);
  uint64_t sum = fnv(o.b.data() + payload, o.b.size() - payload);
  o.prim(sum);
  return std::move(o.b);
}

}  // namespace

std::vector<uint8_t> save_career(const World& w) { return save(WorldSave{w, {}, {}, SaveKind::Career}, SaveKind::Career); }

std::vector<uint8_t> save_session(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt* alt) {
  WorldSave s{w, pes::competition::Xorshift128{}, {}, SaveKind::SessionSnapshot};
  s.rng->s = rng.s;
  if (alt) s.alt = *alt;
  return save(s, SaveKind::SessionSnapshot);
}

uint64_t session_fingerprint(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt) {
  // What he has looked at is left out: pages take the marks of something new away and the typed program has no pages, yet both play the same career.
  World x = w;
  x.deals.unseen.clear();
  offers_seen(x, false);
  offers_seen(x, true);
  titles_seen(x);
  favourites_seen(x);
  const std::vector<uint8_t> b = save_session(x, rng, &alt);
  uint64_t h = 0;
  for (size_t i = 1; i <= 8; ++i) h = h << 8 | b[b.size() - i];
  return h;
}

WorldSave load_world(const std::vector<uint8_t>& bytes) {
  constexpr size_t head = sizeof kMagic + 4, tail = 8;
  if (bytes.size() < head + tail || std::memcmp(bytes.data(), kMagic, sizeof kMagic) != 0) fail("not a world save");
  In in{bytes.data() + sizeof kMagic, bytes.data() + head};
  uint32_t version = 0;
  in.prim(version);
  if (version < kOldestWorldSave || version > kWorldSaveVersion) fail("unsupported version");
  const uint8_t* payload = bytes.data() + head;
  const size_t n = bytes.size() - head - tail;
  In sum_in{payload + n, payload + n + tail};
  uint64_t sum = 0;
  sum_in.prim(sum);
  if (sum != fnv(payload, n)) fail("checksum mismatch");
  WorldSave s;
  In body{payload, payload + n};
  body.version = version;
  uint8_t k = 0;
  body.prim(k);
  if (k != uint8_t(SaveKind::Career) && k != uint8_t(SaveKind::SessionSnapshot)) fail("unknown save kind");
  s.kind = SaveKind(k);
  body.session = s.kind == SaveKind::SessionSnapshot;
  f(body, s);
  if (body.p != body.e) fail("trailing bytes");
  for (const Player& p : s.world.players) {  // days out, +0x149 and +0x14A each have one store (days_out, f149, f14a): f148's bytes 0..2 are never set
    if (p.f148 & 0x00FF0000u) fail("player f148 holds the +0x14A byte");
    if (p.f148 & 0xFFu) fail("player f148 holds the days-out byte");
    if (p.f148 & 0xFF00u) fail("player f148 holds the +0x149 byte");
  }
  return s;
}

void keep_process_state(const World& running, World& loaded) {
  loaded.objective_latch = running.objective_latch;
  loaded.renew_thr = running.renew_thr;
  loaded.renew_thr_set = running.renew_thr_set;
  // The game's unpacker takes these bits from the record it overwrites (PlayerRecord_Unpack 0x1412E4C60).
  for (size_t i = 0; i < loaded.players.size() && i < running.players.size(); ++i) {
    loaded.players[i].shirt_wanted = running.players[i].shirt_wanted;
    loaded.players[i].nation_shirt_wanted = running.players[i].nation_shirt_wanted;
  }
}

}  // namespace pes::ml
