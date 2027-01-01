#include "ml/world_diff.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <sstream>

namespace pes::ml {
namespace {

std::vector<int> tactics_values(const pes::team::Tactics& t) {  // without the bytes of an option that the game never sets
  std::vector<int> v;
  for (const pes::team::TacticBlock& block : t.blocks) {
    const auto b = block.without_unset();
    v.insert(v.end(), b.bytes.begin(), b.bytes.end());
  }
  return v;
}

constexpr size_t kExamples = 4;

template <class T>
std::string str(const T& v, size_t = 0) {
  std::ostringstream o;
  o << v;
  return o.str();
}
// Eight elements from the given one on.
template <class T>
std::string str(const std::vector<T>& v, size_t from = 0) {
  std::ostringstream o;
  o << "[" << v.size() << ":";
  if (from) o << " at " << from << ":";
  for (size_t i = from; i < v.size() && i < from + 8; ++i) o << " " << v[i];
  if (v.size() > from + 8) o << " ...";
  o << "]";
  return o.str();
}
template <class T>
size_t first_difference(const T&, const T&) { return 0; }
// 0 when the first eight elements already show it.
template <class T>
size_t first_difference(const std::vector<T>& a, const std::vector<T>& b) {
  const size_t i = size_t(std::mismatch(a.begin(), a.end(), b.begin(), b.end()).first - a.begin());
  return i < 8 ? 0 : i;
}

struct Builder {
  std::vector<FieldStat> fields;
  std::map<std::string, size_t> at;
  const std::set<std::string>& provisional;
  FieldStat& f(const std::string& name) {
    const auto it = at.find(name);
    if (it != at.end()) return fields[it->second];
    at[name] = fields.size();
    FieldStat s;
    s.field = name;
    s.cls = provisional.count(name) ? FieldClass::Provisional : drawn_fields().count(name) ? FieldClass::Drawn : FieldClass::Deterministic;
    fields.push_back(s);
    return fields.back();
  }
  template <class T>
  void cmp(const std::string& name, const std::string& key, const T& a, const T& b) {
    FieldStat& s = f(name);
    ++s.compared;
    if (a == b) ++s.equal;
    else if (s.examples.size() < kExamples) {
      const size_t i = first_difference(a, b);
      s.examples.push_back(key + ": " + str(a, i) + " -> " + str(b, i));
    }
  }
  void only(const std::string& name, size_t ref, size_t got) {
    FieldStat& s = f(name);
    s.only_ref += ref;
    s.only_got += got;
  }
};

// Record index -> record id (Player::id30); an index past the table gives 0.
std::vector<uint32_t> ids(const World& w, const std::vector<uint32_t>& idx) {
  std::vector<uint32_t> out;
  for (uint32_t i : idx) out.push_back(i < w.players.size() ? w.players[i].id30 : 0);
  return out;
}

template <class K, class V>
void cmp_map(Builder& b, const std::string& name, const std::map<K, V>& a, const std::map<K, V>& g) {
  size_t ra = 0, rg = 0;
  for (const auto& [k, v] : a) {
    const auto it = g.find(k);
    if (it == g.end()) ++ra;
    else b.cmp(name, str(k), v, it->second);
  }
  for (const auto& kv : g) rg += a.count(kv.first) == 0;
  b.f(name);
  b.only(name, ra, rg);
}

}  // namespace

const std::set<std::string>& drawn_fields() {
  // probe 52, Arsenal runs 1 and 2 (different clock seeds, same club and settings), the first ML_DayDriver entry on 1 July 2020.
  static const std::set<std::string> s = {
      "player.contract_year",                                                    // 5,983 players: the length drawn for an expired or empty file contract
      "player.growth", "player.age_adj",                                        // 5,535 growth words (age_adj is that word's bits 24-27)
      "match.home", "match.away", "match.hour", "match.venue", "match.night",  // sides of drawn lists and the filing draws; dates and rounds are equal
      "competition.reg_teams", "competition.league_keys",                       // 26 of 73 live lists (draws, the user-league shuffle)
      "finance.season_a",                                                       // the Below(21) variation of the season figure
      "player.f147_offer_value",                                                // 3,747 records: MLSetup_FlagPlayer's Below(100) (+0x144 bit 30)
  };
  return s;
}

size_t WorldDiff::exact() const {
  size_t n = 0;
  for (const auto& s : fields) n += s.same();
  return n;
}

std::vector<const FieldStat*> WorldDiff::differing(FieldClass c) const {
  std::vector<const FieldStat*> out;
  for (const auto& s : fields)
    if (!s.same() && s.cls == c) out.push_back(&s);
  return out;
}

WorldDiff compare_worlds(const World& ref, const World& got, const std::set<std::string>& provisional) {
  Builder b{{}, {}, provisional};

  // Players and development records, by record id.
  std::map<uint32_t, uint32_t> gi;  // id -> record index in `got`
  for (uint32_t i = 0; i < got.players.size(); ++i) if (got.players[i].id30) gi[got.players[i].id30] = i;
  size_t only_ref = 0, matched = 0;
  for (uint32_t i = 0; i < ref.players.size(); ++i) {
    const Player& a = ref.players[i];
    if (!a.id30) continue;
    const auto it = gi.find(a.id30);
    if (it == gi.end()) { ++only_ref; continue; }
    ++matched;
    const Player& g = got.players[it->second];
    const std::string k = "id " + str(a.id30);
    b.cmp("player.age", k, a.age, g.age);
    b.cmp("player.cond", k, a.cond, g.cond);
    b.cmp("player.stamina", k, a.stamina, g.stamina);
    b.cmp("player.days_out", k, a.days_out, g.days_out);
    b.cmp("player.morale", k, a.morale, g.morale);
    b.cmp("player.joined", k, a.joined, g.joined);
    b.cmp("player.wage", k, a.wage, g.wage);
    b.cmp("player.contract_year", k, a.contract_year, g.contract_year);
    b.cmp("player.contract_month", k, a.contract_month, g.contract_month);
    b.cmp("player.f13c", k, a.f13c, g.f13c);
    b.cmp("player.team0", k, a.team0, g.team0);
    b.cmp("player.w13c_other", k, a.w13c & ~(0x7Fu << 18) & ~(0xFFFu << 6), g.w13c & ~(0x7Fu << 18) & ~(0xFFFu << 6));  // morale and fame compared above
    b.cmp("player.age_adj", k, a.age_adj, g.age_adj);
    b.cmp("player.growth", k, a.growth, g.growth);
    b.cmp("player.f149", k, a.f149, g.f149);
    b.cmp("player.loan_bit", k, a.f14a & 1u, g.f14a & 1u);  // +0x14A bit 0 (was player.post_draw before C26a)
    b.cmp("player.f14a", k, a.f14a, g.f14a);
    b.cmp("player.loan_end", k, a.loan_end, g.loan_end);
    b.cmp("player.loan_owner", k, a.loan_owner, g.loan_owner);
    b.cmp("player.club164", k, a.club164, g.club164);
    b.cmp("player.f144", k, a.f144, g.f144);
    // bit 6 (+0x144 bit 30) apart: MLSetup_FlagPlayer draws it at creation, the other bits are not drawn
    b.cmp("player.f147", k, uint8_t(a.f147 & ~kF147OfferValue), uint8_t(g.f147 & ~kF147OfferValue));
    b.cmp("player.f147_offer_value", k, has_offer_value_flag(a), has_offer_value_flag(g));
    b.cmp("player.home_club", k, a.home_club, g.home_club);
    b.cmp("player.stored_age", k, a.stored_age, g.stored_age);
    b.cmp("player.stored_rating", k, a.stored_rating, g.stored_rating);
    b.cmp("player.f148", k, a.f148, g.f148);
    if (i < ref.dev.size() && it->second < got.dev.size()) {
      const auto& da = ref.dev[i];
      const auto& dg = got.dev[it->second];
      b.cmp("dev.present", k, da.present, dg.present);
      b.cmp("dev.state", k, da.state, dg.state);
      b.cmp("dev.phase", k, da.phase, dg.phase);
      b.cmp("dev.bucket", k, da.bucket, dg.bucket);
      b.cmp("dev.progress", k, da.progress, dg.progress);
      b.cmp("dev.pairs", k, std::vector<int>(da.pairs.begin(), da.pairs.end()), std::vector<int>(dg.pairs.begin(), dg.pairs.end()));
      b.cmp("dev.phase_mark", k, da.phase_mark, dg.phase_mark);
      size_t diff = 0;
      for (size_t q = 0; q < da.f.size(); ++q) diff += da.f[q] != dg.f[q];
      b.cmp("dev.fields", k, size_t(0), diff);  // the number of Player_GetField values that differ
    }
  }
  b.only("player.age", only_ref, gi.size() - matched);

  // Teams, by handle.
  std::map<uint32_t, const Team*> gt;
  for (const Team& t : got.teams) gt[t.handle] = &t;
  size_t tr = 0, tm = 0;
  for (const Team& a : ref.teams) {
    const auto it = gt.find(a.handle);
    if (it == gt.end()) { ++tr; continue; }
    ++tm;
    const Team& g = *it->second;
    const std::string k = "team " + str(a.handle);
    b.cmp("team.kind", k, a.kind, g.kind);
    b.cmp("team.user", k, a.user, g.user);
    b.cmp("team.roll_skipped", k, a.roll_skipped, g.roll_skipped);
    b.cmp("team.national", k, a.national, g.national);
    b.cmp("team.non_club", k, a.non_club, g.non_club);
    b.cmp("team.pool_first", k, a.pool_first, g.pool_first);
    b.cmp("team.country", k, a.country, g.country);
    b.cmp("team.parent", k, a.parent, g.parent);
    b.cmp("team.tier", k, a.tier, g.tier);
    b.cmp("team.stadium", k, a.stadium, g.stadium);
    b.cmp("team.cpu_budget", k, a.cpu_budget, g.cpu_budget);
    b.cmp("team.roster", k, ids(ref, a.roster), ids(got, g.roster));
    const auto pa = a.tactics.positions(), pg = g.tactics.positions();
    b.cmp("team.pos", k, std::vector<int>(pa.begin(), pa.end()), std::vector<int>(pg.begin(), pg.end()));
    b.cmp("team.tactics", k, tactics_values(a.tactics), tactics_values(g.tactics));
    const auto settings = [](const pes::team::Tactics& x) {
      const auto& s = x.support;
      return std::vector<int>{x.joins[0], x.joins[1], x.joins[2], s.substitutions, s.offside_trap, s.change_preset, s.switch_preset, s.attack_level, s.lineup};
    };
    b.cmp("team.support", k, settings(a.tactics), settings(g.tactics));
    b.cmp("team.takers", k, std::vector<int>(a.tactics.takers.begin(), a.tactics.takers.end()), std::vector<int>(g.tactics.takers.begin(), g.tactics.takers.end()));
    b.cmp("team.slots", k, std::vector<int>(a.slots.begin(), a.slots.end()), std::vector<int>(g.slots.begin(), g.slots.end()));
    auto captain_id = [](const World& w, const Team& t) -> int64_t {  // the captain as a player id (the roster indices may differ)
      return t.captain < t.roster.size() && t.roster[t.captain] < w.players.size() ? int64_t(w.players[t.roster[t.captain]].id30) : -1;
    };
    b.cmp("team.captain", k, captain_id(ref, a), captain_id(got, g));
    auto coach_id = [](const World& w, const Team& t) -> int64_t { return t.coach < w.coaches.size() ? int64_t(w.coaches[t.coach].id) : -1; };
    b.cmp("team.coach", k, coach_id(ref, a), coach_id(got, g));
  }
  b.only("team.kind", tr, gt.size() - tm);
  {
    std::vector<uint32_t> oa, og;  // record order: handles in team-record order
    for (const Team& t : ref.teams) oa.push_back(t.handle);
    for (const Team& t : got.teams) og.push_back(t.handle);
    b.cmp("team.order", "all", oa, og);
  }

  // Match records, by record index.
  std::map<uint32_t, const Match*> gm;
  for (const Match& m : got.matches) gm[m.record] = &m;
  size_t mr = 0, mm = 0;
  for (const Match& a : ref.matches) {
    const auto it = gm.find(a.record);
    if (it == gm.end()) { ++mr; continue; }
    ++mm;
    const Match& g = *it->second;
    const std::string k = "record " + str(a.record);
    b.cmp("match.reg", k, a.reg, g.reg);
    b.cmp("match.round", k, a.round, g.round);
    b.cmp("match.date", k, a.date, g.date);
    b.cmp("match.home", k, a.home, g.home);
    b.cmp("match.away", k, a.away, g.away);
    b.cmp("match.rules", k, std::vector<int>{a.rules.leg, a.rules.extra_time, a.rules.penalties, a.rules.away_goals, a.rules.first_home, a.rules.first_away},
          std::vector<int>{g.rules.leg, g.rules.extra_time, g.rules.penalties, g.rules.away_goals, g.rules.first_home, g.rules.first_away});
    b.cmp("match.hour", k, a.hour, g.hour);
    b.cmp("match.minute", k, a.minute, g.minute);
    b.cmp("match.venue", k, a.venue, g.venue);
    b.cmp("match.night", k, a.night, g.night);
    b.cmp("match.result", k, std::vector<int>{a.played, a.recorded, a.home_goals, a.away_goals, a.goals.home, a.goals.away, a.fin_done},
          std::vector<int>{g.played, g.recorded, g.home_goals, g.away_goals, g.goals.home, g.goals.away, g.fin_done});
    b.cmp("match.lineup", k, ids(ref, a.lineup[0]), ids(got, g.lineup[0]));
  }
  b.only("match.reg", mr, gm.size() - mm);

  // Calendar.
  b.cmp("calendar.date", "world", ref.date, got.date);
  b.cmp("calendar.day", "world", ref.day, got.day);
  b.cmp("calendar.year", "world", ref.year, got.year);
  for (size_t d = 0; d < std::max(ref.calendar.size(), got.calendar.size()); ++d) {  // the dated slots, as {type, param, date} words
    auto words = [&](const World& x) {
      std::vector<uint32_t> v;
      if (d < x.calendar.size()) for (const CalendarSlot& s : x.calendar[d]) { v.push_back(s.type | uint32_t(s.param) << 16); v.push_back(s.date); }
      return v;
    };
    b.cmp("calendar.slots", "day " + str(d), words(ref), words(got));
  }
  for (size_t d = 0; d < std::max(ref.day_matches.size(), got.day_matches.size()); ++d) {
    const std::vector<int> none;
    b.cmp("calendar.day_matches", "day " + str(d), d < ref.day_matches.size() ? ref.day_matches[d] : none, d < got.day_matches.size() ? got.day_matches[d] : none);
  }

  // Competitions.
  b.cmp("competition.reg2_teams", "world", ref.reg2_teams, got.reg2_teams);
  {
    std::vector<int> ra, rg;
    for (const auto& [id, n] : ref.regs) { ra.push_back(id); ra.push_back(n); }
    for (const auto& [id, n] : got.regs) { rg.push_back(id); rg.push_back(n); }
    b.cmp("competition.regs", "table", ra, rg);
  }
  {
    auto words = [](const World::RegWords& r) {
      return std::vector<int64_t>{r.w300, r.w304, r.w30c, r.w308, r.w76, r.kind, r.type, r.below, r.w230};
    };
    std::map<int, std::vector<int64_t>> wa, wg;
    for (const auto& [id, r] : ref.reg_words) wa[id] = words(r);
    for (const auto& [id, r] : got.reg_words) wg[id] = words(r);
    cmp_map(b, "competition.reg_words", wa, wg);
  }
  cmp_map(b, "competition.reg_teams", ref.reg_teams, got.reg_teams);
  {
    std::map<size_t, std::vector<uint32_t>> la, lg;
    for (size_t i = 0; i < ref.league_keys.size(); ++i) { la[i] = ref.league_keys[i].teams; la[i].insert(la[i].begin(), uint32_t(ref.league_keys[i].key)); }
    for (size_t i = 0; i < got.league_keys.size(); ++i) { lg[i] = got.league_keys[i].teams; lg[i].insert(lg[i].begin(), uint32_t(got.league_keys[i].key)); }
    cmp_map(b, "competition.league_keys", la, lg);
  }
  cmp_map(b, "competition.entry_keys", ref.entry_keys, got.entry_keys);
  cmp_map(b, "competition.next_entrants", ref.next_entrants, got.next_entrants);

  // Rankings and tables.
  b.cmp("ranking.club", "table", ref.club_ranking, got.club_ranking);
  cmp_map(b, "ranking.club_rank_byte", ref.club_rank_byte, got.club_rank_byte);
  {
    std::vector<int> pa, pg;
    for (const auto& p : ref.club_rank_points) pa.insert(pa.end(), {p.base, p.current, p.bonus});
    for (const auto& p : got.club_rank_points) pg.insert(pg.end(), {p.base, p.current, p.bonus});
    b.cmp("ranking.club_rank_points", "table", pa, pg);
  }
  {
    std::vector<uint32_t> na, ng;
    for (const auto& [h, r] : ref.nation_ranking) { na.push_back(h); na.push_back(r); }
    for (const auto& [h, r] : got.nation_ranking) { ng.push_back(h); ng.push_back(r); }
    b.cmp("ranking.nation", "table", na, ng);
  }
  b.cmp("venue.stadiums", "table", ref.venue.stadiums, got.venue.stadiums);
  {
    std::vector<int> pa, pg;
    for (const auto& p : ref.venue.pairs) { pa.push_back(p.stadium); pa.push_back(p.kind); pa.push_back(p.weight); }
    for (const auto& p : got.venue.pairs) { pg.push_back(p.stadium); pg.push_back(p.kind); pg.push_back(p.weight); }
    b.cmp("venue.pairs", "table", pa, pg);
  }
  {
    std::map<uint32_t, int> sa, sg;  // record id -> meter
    for (const auto& r : ref.squad_meter.rows) if (r.player < ref.players.size()) sa[ref.players[r.player].id30] = r.value;
    for (const auto& r : got.squad_meter.rows) if (r.player < got.players.size()) sg[got.players[r.player].id30] = r.value;
    cmp_map(b, "squad_meter", sa, sg);
  }
  b.cmp("renewal.thresholds", "world", std::vector<int32_t>(ref.renew_thr.begin(), ref.renew_thr.end()),
        std::vector<int32_t>(got.renew_thr.begin(), got.renew_thr.end()));
  b.cmp("renewal.set", "world", ref.renew_thr_set, got.renew_thr_set);
  b.cmp("cpu_club_budgets", "world", ref.cpu_club_budgets, got.cpu_club_budgets);
  // the ML General Settings rows the simulation reads (EditData +0x1789485 / +0x1789486 / +0x1789488; settings audit, session 131)
  b.cmp("settings.transfer_frequency", "world", int(ref.agents.difficulty), int(got.agents.difficulty));
  b.cmp("settings.negotiation", "world", int(ref.renewal_setting), int(got.renewal_setting));
  b.cmp("settings.first_window", "world", ref.contract_gate, got.contract_gate);
  b.cmp("settings.stops", "world", ref.transfer_stops, got.transfer_stops);

  // Finance.
  const auto& fa = ref.finance;
  const auto& fg = got.finance;
  b.cmp("finance.loaded", "user", fa.loaded, fg.loaded);
  b.cmp("finance.transfer", "user", fa.transfer, fg.transfer);
  b.cmp("finance.wage", "user", fa.wage, fg.wage);
  b.cmp("finance.transfer_snapshot", "user", fa.transfer_snapshot, fg.transfer_snapshot);
  b.cmp("finance.headroom", "user", fa.headroom, fg.headroom);
  b.cmp("finance.fans", "user", fa.fans, fg.fans);
  b.cmp("finance.rank", "user", std::vector<int>{fa.has_rank, fa.rank_byte, fa.rank_pos}, std::vector<int>{fg.has_rank, fg.rank_byte, fg.rank_pos});
  b.cmp("finance.level", "user", fa.level, fg.level);
  b.cmp("finance.items", "user", std::vector<int32_t>(fa.items.begin(), fa.items.end()), std::vector<int32_t>(fg.items.begin(), fg.items.end()));
  b.cmp("finance.dest", "user", std::vector<int32_t>(fa.dest.begin(), fa.dest.end()), std::vector<int32_t>(fg.dest.begin(), fg.dest.end()));
  b.cmp("finance.expense", "user", std::vector<int32_t>{fa.expense, fa.expense_dest}, std::vector<int32_t>{fg.expense, fg.expense_dest});
  {
    auto ent = [](const World::Finance& f) {
      std::vector<int32_t> v;
      for (const auto& e : f.entries) { v.push_back(e.reg); v.push_back(e.stage); v.push_back(e.prize); v.push_back(e.bonus); v.push_back(e.gate); v.push_back(e.done); }
      return v;
    };
    b.cmp("finance.entries", "user", ent(fa), ent(fg));
  }
  {
    // shortcut: state and flag only; the dates, team and bit fields join when the constructor writes the definitions (B7a).
    std::vector<int32_t> sa, sg, fla, flg;
    for (const auto& r : ref.objectives) { sa.push_back(r.state); fla.push_back(r.flag); }
    for (const auto& r : got.objectives) { sg.push_back(r.state); flg.push_back(r.flag); }
    b.cmp("objectives.state", "user", sa, sg);
    b.cmp("objectives.flag", "user", fla, flg);
  }
  b.cmp("finance.season_a", "user", fa.season_a, fg.season_a);
  b.cmp("finance.season_b", "user", fa.season_b, fg.season_b);
  b.cmp("finance.season_date", "user", fa.season_date, fg.season_date);
  b.cmp("finance.attendance", "user", fa.attendance, fg.attendance);
  b.cmp("finance.step", "user", std::vector<int64_t>{fa.step_add, fa.month_settled, fa.month_income, fa.month_wages},
        std::vector<int64_t>{fg.step_add, fg.month_settled, fg.month_income, fg.month_wages});
  b.cmp("manager.followers", "user", std::vector<int64_t>{ref.followers.total, ref.followers.previous, ref.followers.point_factor},
        std::vector<int64_t>{got.followers.total, got.followers.previous, got.followers.point_factor});
  b.cmp("manager.job", "user", std::vector<int64_t>{ref.job.since(), ref.job.season_club, ref.job.previous_club, ref.job.club_left, ref.job.squad_nation, ref.job.took_over, ref.job.dismissed, ref.job.last_match},
        std::vector<int64_t>{got.job.since(), got.job.season_club, got.job.previous_club, got.job.club_left, got.job.squad_nation, got.job.took_over, got.job.dismissed, got.job.last_match});
  for (size_t i = 0; i < ref.job.clubs.size(); ++i)
    for (const auto posts : {&World::Job::clubs, &World::Job::nations}) {
      const World::Job::Post &a = (ref.job.*posts)[i], &g = (got.job.*posts)[i];
      b.cmp("manager.posts", (posts == &World::Job::clubs ? "club " : "nation ") + std::to_string(i), std::vector<int64_t>{a.team, a.from, a.until, a.played, a.won, a.lost},
            std::vector<int64_t>{g.team, g.from, g.until, g.played, g.won, g.lost});
    }
  {
    std::vector<int64_t> ta, tg;
    for (const TitleRace& r : ref.title_races) ta.insert(ta.end(), {r.reg, r.club, r.state, r.previous});
    for (const TitleRace& r : got.title_races) tg.insert(tg.end(), {r.reg, r.club, r.state, r.previous});
    b.cmp("manager.titles", "user", ta, tg);
  }

  WorldDiff out;
  out.fields = std::move(b.fields);
  return out;
}

std::string format_diff(const WorldDiff& d) {
  std::ostringstream o;
  auto line = [&](const FieldStat& s) {
    o << "  " << s.field << ": " << s.equal << " of " << s.compared << " equal";
    if (s.only_ref || s.only_got) o << ", only in ref " << s.only_ref << ", only in got " << s.only_got;
    o << "\n";
    for (const auto& e : s.examples) o << "      " << e << "\n";
  };
  o << "exact: " << d.exact() << " of " << d.fields.size() << " fields\n";
  for (const auto& s : d.fields) if (s.same()) o << "  " << s.field << " (" << s.compared << ")\n";
  const char* names[] = {"unexplained (deterministic fields that differ)", "drawn (expected between seeds)", "provisional (stand-ins)"};
  for (FieldClass c : {FieldClass::Deterministic, FieldClass::Drawn, FieldClass::Provisional}) {
    const auto v = d.differing(c);
    o << names[int(c)] << ": " << v.size() << "\n";
    for (const auto* s : v) line(*s);
  }
  return o.str();
}

}  // namespace pes::ml
