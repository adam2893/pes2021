#include "ml/rating_metrics.h"

#include <algorithm>
#include <cstdio>
#include <map>

#include "match/match_day.h"
#include "team/rating.h"

namespace pes::ml::rating_metrics {
namespace {

int rating_of(const World& w, uint32_t idx, const DevelopmentTables& t) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::player_rating(g, t.rating);
}

struct Acc {
  std::vector<double> v;
  void add(double x) { v.push_back(x); }
  double mean() const { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / double(v.size()); }
  double p50() const {
    if (v.empty()) return 0;
    std::vector<double> c = v;
    std::sort(c.begin(), c.end());
    return c.size() % 2 ? c[c.size() / 2] : (c[c.size() / 2 - 1] + c[c.size() / 2]) / 2;
  }
};

void put(Rows& out, const std::string& p, const Acc& a, const char* mean = "rating_mean", const char* p50 = "rating_p50") {
  out.push_back({p + ".n", double(a.v.size())});
  out.push_back({p + "." + mean, a.mean()});
  out.push_back({p + "." + p50, a.p50()});
}

const char* band_of(int age) {
  return age <= 18 ? "16_18" : age <= 21 ? "19_21" : age <= 24 ? "22_24" : age <= 28 ? "25_28" : age <= 31 ? "29_31" : "32p";
}

bool usable(const World& w, uint32_t idx) { return idx < w.players.size() && idx < w.dev.size() && w.dev[idx].present; }

}  // namespace

int rating(const World& w, uint32_t idx, const DevelopmentTables& t) { return rating_of(w, idx, t); }

double get(const Rows& rows, const std::string& key, double missing) {
  for (const auto& [k, v] : rows) if (k == key) return v;
  return missing;
}

std::vector<uint32_t> club_players(const World& w, const std::set<uint32_t>* active) {
  std::vector<uint8_t> seen(w.players.size(), 0);
  std::vector<uint32_t> out;
  for (const Team& tm : w.teams) {
    if (!is_club_team(tm) || tm.roster.empty() || (active && !active->count(tm.handle))) continue;
    for (uint32_t idx : tm.roster)
      if (usable(w, idx) && !seen[idx]) { seen[idx] = 1; out.push_back(idx); }
  }
  std::sort(out.begin(), out.end());
  return out;
}

Rows population(const World& w, const DevelopmentTables& t, const std::set<uint32_t>* active) {
  Rows out;
  Acc all, age22, xi, xi_age, ages;
  std::map<std::string, Acc> bands;
  for (uint32_t idx : club_players(w, active)) {
    const int r = rating_of(w, idx, t), a = w.players[idx].age;
    all.add(r);
    ages.add(a);
    bands[band_of(a)].add(r);
    if (a >= 22 && a <= 28) age22.add(r);
  }
  for (const Team& tm : w.teams) {
    if (!is_club_team(tm) || tm.roster.empty() || (active && !active->count(tm.handle))) continue;
    pes::match::SimTeam s;
    for (uint32_t idx : tm.roster) {
      pes::match::SimPlayer sp;
      if (usable(w, idx)) std::copy_n(w.dev[idx].f.begin(), pes::team::kGetters, sp.g.begin());
      sp.cond = 2;  // every player fit and at the neutral condition, so the lineup depends on the abilities only
      s.roster.push_back(sp);
    }
    s.pos = tm.tactics.positions();
    s.cpu = true;
    s.post_count = tm.roster.size();
    for (int k : pes::match::auto_lineup(s, t.rating)) {
      if (k < 0 || size_t(k) >= tm.roster.size() || !usable(w, tm.roster[size_t(k)])) continue;
      xi.add(rating_of(w, tm.roster[size_t(k)], t));
      xi_age.add(w.players[tm.roster[size_t(k)]].age);
    }
  }
  put(out, "pop", all);
  out.push_back({"pop.age_mean", ages.mean()});
  for (const char* b : {"16_18", "19_21", "22_24", "25_28", "29_31", "32p"}) put(out, std::string("band.") + b, bands[b]);
  put(out, "age22_28", age22);
  put(out, "xi", xi);
  out.push_back({"xi.age_mean", xi_age.mean()});
  return out;
}

std::vector<uint32_t> reset_records(const World& before, const World& after) {
  std::vector<uint32_t> out;
  for (uint32_t i = 0; i < before.players.size() && i < after.players.size(); ++i)
    if (usable(before, i) && usable(after, i) && after.players[i].age == 16 && before.players[i].age >= 17) out.push_back(i);
  return out;
}

namespace {
std::vector<int32_t> club_index(const World& w) {
  std::vector<int32_t> c(w.players.size(), -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (idx < c.size() && c[idx] < 0) c[idx] = int32_t(k);
  return c;
}
}  // namespace

Rows switch_flow(const World& before, const World& after, const DevelopmentTables& t) {
  Rows out;
  const auto resets = reset_records(before, after);
  std::vector<uint8_t> is_reset(before.players.size(), 0);
  for (uint32_t i : resets) is_reset[i] = 1;
  const auto cb = club_index(before), ca = club_index(after);
  Acc rt_all, rt_club, rt_free, rt_age, rg_all, rg_club, rg_free;
  for (uint32_t i : resets) {
    const int rb = rating_of(before, i, t), ra = rating_of(after, i, t);
    rt_all.add(rb); rt_age.add(before.players[i].age); (cb[i] >= 0 ? rt_club : rt_free).add(rb);
    rg_all.add(ra); (ca[i] >= 0 ? rg_club : rg_free).add(ra);
  }
  put(out, "retire", rt_all);
  out.push_back({"retire.age_mean", rt_age.mean()});
  put(out, "retire.club", rt_club);
  put(out, "retire.free", rt_free);
  put(out, "regen", rg_all);
  put(out, "regen.club", rg_club);
  put(out, "regen.free", rg_free);
  std::map<int, Acc> by_age;
  Acc dev;
  size_t flagged = 0;
  for (uint32_t i = 0; i < before.players.size() && i < after.players.size(); ++i) {
    if (!usable(before, i) || cb[i] < 0) continue;
    flagged += before.players[i].w13c >> 26 & 1;
    if (is_reset[i] || !usable(after, i)) continue;
    const double d = rating_of(after, i, t) - rating_of(before, i, t);
    by_age[std::min(before.players[i].age, 40)].add(d);
    dev.add(d);
  }
  for (const auto& [age, a] : by_age) put(out, "dev.a" + std::to_string(age), a, "mean_delta", "p50_delta");
  put(out, "dev.all", dev, "mean_delta", "p50_delta");
  out.push_back({"flagged.n", double(flagged)});
  return out;
}

Rows cohort_change(const World& a, const World& b, const std::vector<uint32_t>& idx, const DevelopmentTables& t, bool by_age) {
  Rows out;
  Acc ra, rb, d;
  std::map<int, Acc> ages;
  for (uint32_t i : idx) {
    if (!usable(a, i) || !usable(b, i) || b.players[i].age < a.players[i].age) continue;  // reset (age fell) in between: a new player
    const int x = rating_of(a, i, t), y = rating_of(b, i, t);
    ra.add(x); rb.add(y); d.add(y - x);
    ages[std::min(a.players[i].age, 40)].add(y - x);
  }
  out.push_back({"n", double(d.v.size())});
  out.push_back({"rating_a_mean", ra.mean()});
  out.push_back({"rating_b_mean", rb.mean()});
  out.push_back({"delta_mean", d.mean()});
  out.push_back({"delta_p50", d.p50()});
  if (by_age) for (const auto& [age, acc] : ages) put(out, "a" + std::to_string(age), acc, "mean_delta", "p50_delta");
  return out;
}

void print(const std::string& label, const Rows& rows) {
  for (const auto& [k, v] : rows) std::printf("%s\t%s\t%g\n", label.c_str(), k.c_str(), v);
}

}  // namespace pes::ml::rating_metrics
