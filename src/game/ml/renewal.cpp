#include "ml/renewal.h"

#include <algorithm>

#include "ml/finance.h"
#include "team/rating.h"

namespace pes::ml {
namespace {

constexpr int kCumDays[13] = {0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};

uint64_t key(uint32_t d) { return uint64_t(d & 0xFFFF) << 16 | (d >> 16 & 0xFF) << 8 | d >> 24; }
bool none(uint32_t d) { return (d & 0xFFFF) == 0xFFFF; }
int month_len(int m) { return m == 2 ? 28 : (m == 4 || m == 6 || m == 9 || m == 11) ? 30 : 31; }
int64_t ordinal(uint32_t d) {
  const int m = std::clamp(int(d >> 16 & 0xFF), 1, 12);
  return int64_t(d & 0xFFFF) * 365 + kCumDays[m] + int(d >> 24) - 1;
}

// The contract end of a record: the world keeps year and month; the game's end days are the last of the month (31 August, 31 January).
uint32_t contract_date(const Player& p) {
  if (p.contract_year == 0) return 0xFFFF;
  return make_date(p.contract_year, p.contract_month, month_len(p.contract_month));
}

int rating_at(const World& w, const MlTables& t, uint32_t idx, int raw_pos) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::position_rating(g, t.rating, raw_pos, 2) & 0xFF;
}

int32_t wage_of(const World& w, const MlTables& t, uint32_t idx, int rating, const Team& tm) {
  (void)t;
  WageInput in;
  in.rating = rating;
  in.f13c = w.players[idx].f13c;
  in.f30 = w.dev[idx].f[0x30];
  in.f149 = w.players[idx].f149;
  in.team_valid = true;
  const auto it = w.club_rank_byte.find(tm.handle);
  in.rank_byte = it != w.club_rank_byte.end() ? it->second : 0;
  in.tier = tm.tier;
  return player_value(in);
}

// The club's squad slots as player indices (kNoPlayer = empty slot): the raw squad refs while they describe the roster, else the roster itself
// (a free run moves players between rosters without touching the refs).
constexpr uint32_t kNoPlayer = 0xFFFFFFFFu;
std::vector<uint32_t> squad_slots(const World& w, const Team& tm) {
  size_t live = 0;
  for (uint64_t r : tm.squad) live += r && (r & 0xFFFF) < w.players.size();
  std::vector<uint32_t> out;
  if (live == tm.roster.size() && live) {
    for (uint64_t r : tm.squad) out.push_back(r && (r & 0xFFFF) < w.players.size() ? uint32_t(r & 0xFFFF) : kNoPlayer);
  } else {
    out = tm.roster;
  }
  return out;
}

}  // namespace

int renew_days_between(uint32_t a, uint32_t b) {
  if (none(a) || none(b) || a == b) return 0;
  const int64_t d = ordinal(a) - ordinal(b);
  return int(d < 0 ? -d : d);
}

std::array<int32_t, 24> renew_thresholds(uint32_t e3, uint32_t e5, uint32_t e6) {
  const int32_t a = renew_days_between(e5, e3);
  const int32_t b = std::max(renew_days_between(e6, e5), renew_days_between(e3, e6));
  std::array<int32_t, 24> t{};
  for (int i : {3, 4, 6, 7, 9, 10}) t[size_t(i)] = a + 730;
  for (int i : {5, 8, 11, 12, 13, 15, 18}) t[size_t(i)] = a + 365;
  t[14] = b;
  return t;
}

std::vector<uint8_t> club_plan_tiers(const World& w, const MlTables& t, size_t team, int* squad_average, int age_step) {
  const Team& tm = w.teams[team];
  const auto slots = squad_slots(w, tm);
  const size_t n = slots.size();
  struct Entry { uint32_t idx = 0; int slot = 0xFF, rating = 0, age = 0, pos = 13; bool live = false; };
  std::vector<Entry> es(n);
  std::array<int, 13> low;
  low.fill(0x6D);
  int sum = 0, count = 0;
  for (size_t s = 0; s < n; ++s) {
    if (slots[s] == kNoPlayer) continue;
    Entry& e = es[s];
    e.idx = slots[s];
    e.live = true;
    for (size_t j = 0; j < 40 && s < 40; ++j) if (tm.slots[j] == s) { e.slot = int(j); break; }
    e.rating = rating_at(w, t, e.idx, 0xD);
    e.age = (w.players[e.idx].age + age_step) & 0xFF;
    if (e.slot < 11) {
      e.pos = tm.pos[size_t(e.slot)];
      if (e.pos < 13) {
        const int r = rating_at(w, t, e.idx, e.pos);
        low[size_t(e.pos)] = std::min(low[size_t(e.pos)], r);
        sum += r;
        ++count;
      }
    }
  }
  const auto rank = w.club_rank_byte.find(tm.handle);
  const size_t fb = size_t(rank != w.club_rank_byte.end() ? rank->second : 0) * 2;
  const int avg = count == 0 || sum < 0x28 ? (fb < t.renew.avg_fallback.size() ? t.renew.avg_fallback[fb] : 0) : sum / count;
  if (squad_average) *squad_average = avg;
  std::vector<uint8_t> tiers(n, 0);
  for (size_t s = 0; s < n; ++s) {
    const Entry& e = es[s];
    if (!e.live) continue;
    uint32_t flags = 0;
    if (avg + 5 <= e.rating) flags |= 2;
    if (e.slot < 11) flags |= 4;
    else if (e.rating < avg && e.rating < avg - 5) flags |= avg - 10 <= e.rating ? 0x10 : 0x80;
    else flags |= 8;
    if (e.age < 20) flags |= e.rating > 0x40 ? 0x20 : 0x40;
    if (flags > 0x80) flags &= ~0x80u;
    uint8_t tier = 0;
    for (uint32_t b = 1; b < 8; ++b) if (flags >> b & 1) { tier = uint8_t(b); break; }
    tiers[s] = tier;
  }
  return tiers;
}

RenewReport renew_contracts(World& w, const MlTables& t, uint32_t today, bool summer, const std::vector<uint8_t>& wage_rating,
                            pes::competition::Xorshift128& rng, const RenewTierFn& tier_of, int age_step) {
  RenewReport rep;
  auto ev = [&](int k, int m, int d) { const auto it = w.event_first.find(k); return it != w.event_first.end() ? it->second : make_date(int(today & 0xFFFF), m, d); };
  const uint32_t e3 = ev(3, 7, 1), e5 = ev(5, 8, 31), e6 = ev(6, 1, 1);
  if (!w.renew_thr_set) { w.renew_thr = renew_thresholds(e3, e5, e6); w.renew_thr_set = true; }  // filled once, like the game's static table
  const auto thr = w.renew_thr;
  const Team* user = w.user_team();
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const Team& tm = w.teams[k];
    if (tm.handle == 0xFFFFFFFFu || tm.non_club || tm.user || (tm.handle >> 14) == 0x136B || (tm.handle >> 14) == 0x1409) continue;
    const auto slots = squad_slots(w, tm);
    if (slots.empty()) continue;
    const auto tiers = tier_of ? std::vector<uint8_t>() : club_plan_tiers(w, t, k, nullptr, age_step);
    for (size_t s = 0; s < slots.size(); ++s) {
      const uint32_t idx = slots[s];
      if (idx == kNoPlayer) continue;
      Player& p = w.players[idx];
      if (p.w13c >> 26 & 1) continue;  // already flagged to retire
      const uint32_t end = contract_date(p);
      const int days = renew_days_between(end, today);
      if (p.f14a & 1) {  // on loan
        if (user && p.loan_owner == user->handle) continue;
        // A loan that runs past the contract lengthens the contract by a year (the world keeps "no loan end" as 0; the game's no-date is year 0xFFFF).
        const uint32_t le = p.loan_end ? p.loan_end : 0xFFFFu;
        if (key(le) > key(end)) { ++p.contract_year; ++rep.loan_bumped; }
      }
      const int age = p.age + age_step;
      const int cls = age > 23 ? 1 + (age > 29) : 0;
      const size_t row = size_t(cls) + 3 * size_t(tier_of ? tier_of(k, s, idx) : tiers[s]);
      if (days > thr[row]) continue;
      int add = t.renew.years[row];
      if (add == 6) { add = 3 + int(rng.below(3)); ++rep.draws; }
      int base = int(today & 0xFFFF);
      if ((end >> 16 & 0xFF) < (today >> 16 & 0xFF)) ++base;
      p.contract_year = base + add;
      p.wage = wage_of(w, t, idx, idx < wage_rating.size() && wage_rating[idx] ? wage_rating[idx] : rating_at(w, t, idx, 0xD), tm);
      ++rep.renewed;
      rep.order.push_back(idx);
    }
  }
  if (summer) {
    const int month = int(e5 >> 16 & 0xFF);
    for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
      Player& p = w.players[idx];
      if ((p.w13c & 0xF) != 1 || (idx < w.dev.size() && !w.dev[idx].present)) continue;
      if (p.contract_year != 0 && renew_days_between(contract_date(p), today) > thr[5] ) continue;
      p.contract_year = int(today & 0xFFFF) + 2;
      p.contract_month = month;
      ++rep.free_signed;
    }
  }
  return rep;
}

}  // namespace pes::ml
