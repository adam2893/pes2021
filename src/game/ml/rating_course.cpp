#include "ml/rating_course.h"

#include <algorithm>
#include <array>

#include "ml/date.h"
#include "ml/user_growth.h"
#include "ml/user_training.h"
#include "team/rating.h"

// One rounding per float operation, as the game's single-precision code (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

constexpr int kFirstAge = 10;
constexpr int kSummer = 7;                       // the second half year begins in July
constexpr size_t kGoalkeeper = 0xD, kAge = 0x2D;  // fields of a player

int month_of(int half) { return half ? kSummer : 1; }

// Until the first season of an August league has begun, its month counts and not today's (0x141532D10, 0x1415336B0).
uint32_t today(const World& w) { return w.august_start ? make_date(date_year(w.date), 8, date_day(w.date)) : w.date; }

int rating(const pes::team::DevSamplePlayer& d, const DevelopmentTables& t) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(d.f.begin(), g.size(), g.begin());
  return pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF;
}

bool to_come(const World& w, const Player& p, int age, int half) { return p.age < age || (p.age == age && date_month(today(w)) < month_of(half)); }

// 0x141532D10 without its last argument (never set): the abilities follow the season's age curve and his growth, a year at a time.
int by_age_curve(const World& w, const DevelopmentTables& t, uint32_t idx, int age, int half) {
  const Player& p = w.players[idx];
  const int month = month_of(half), now = date_month(today(w));
  const bool ahead = to_come(w, p, age, half);
  auto d = w.dev[idx];
  for (size_t row = 0; row < t.season_dev.ids.size(); ++row) {
    const int id = t.season_dev.ids[row];
    if ((id == 0x10 || (id >= 0x1C && id <= 0x1F)) && d.f[kGoalkeeper] == 0) continue;
    const auto year = [&](int a) {
      const int c = t.season_dev.coef[row][size_t(std::clamp(a - p.age_adj - 15, 0, 25))];
      return float(c < 0 ? p.growth >> 9 & 0xFF : p.growth & 0x1FF) / 100.0f * float(c);
    };
    float sum = 0.0f;
    if (ahead) {
      for (int a = p.age; a < age; ++a) sum = year(a) + sum;
      sum = sum + float(month - 1) * year(age) / 12.0f;
      sum = sum - float(now - 1) * year(p.age) / 12.0f;
    } else {
      for (int a = p.age; a > age; --a) sum = sum - year(a);
      sum = sum - float(12 - month) * year(age) / 12.0f;
      sum = sum + float(12 - now) * year(p.age) / 12.0f;
    }
    float point = 1000.0f;
    if (find_training_entry(w, idx)) {
      point = 10000.0f;
      sum = sum * 10.0f;
    }
    const float round = point * 0.5f;
    const float x = sum >= 0.0f ? (round + sum) / point : (sum - round) / point;
    int& v = d.f[size_t(id)];
    v = std::clamp(v + int(x), 40, 99);
  }
  d.f[kAge] = age;
  return rating(d, t);
}

// The daily growth run ahead to the half year.
int by_training(const World& w, const DevelopmentTables& t, uint32_t idx, int age, int half, const GrowthOutlook& how) {
  const Player& p = w.players[idx];
  const uint32_t now = today(w);
  const int year = date_year(now), then = year + age - p.age;
  const int days = 365 * (age - p.age) - 365 + int(days_between(make_date(year + 1, 1, 1), now)) + int(days_between(make_date(then, month_of(half), 1), make_date(then, 1, 1)));
  auto d = w.dev[idx];
  growth_outlook(w, t, idx, d, uint32_t(days), how);
  d.f[kAge] = age;
  return rating(d, t);
}

std::array<uint8_t, 90> worked_back(const World& w, const DevelopmentTables& t, uint32_t idx) {
  std::array<uint8_t, 90> r{};
  const Player& p = w.players[idx];
  for (size_t k = 0; k < r.size(); ++k) {
    const int age = kFirstAge + int(k / 2), half = int(k % 2);
    if (p.age < age || (p.age == age && half == 1 && date_month(w.date) < kSummer)) break;
    r[k] = uint8_t(by_age_curve(w, t, idx, age, half));
  }
  return r;
}

bool made(const std::array<uint8_t, 90>& ratings) { return ratings[0] != 0; }

}  // namespace

void start_ratings(World& w, const DevelopmentTables& t, uint32_t idx) {
  auto* e = const_cast<World::TrainingEntry*>(find_training_entry(w, idx));
  if (e && !made(e->ratings) && t.rating.complete() && t.season_dev.complete()) e->ratings = worked_back(w, t, idx);
}

void note_ratings(World& w, const DevelopmentTables& t) {
  if (!t.rating.complete()) return;
  for (auto& e : w.training) {
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    if (e.ref >> 32 == 0 || find_training_entry(w, idx) != &e) continue;
    start_ratings(w, t, idx);
    const int k = 2 * (w.players[idx].age - kFirstAge) + (date_month(w.date) >= kSummer);
    if (k >= 0 && k < int(e.ratings.size())) e.ratings[size_t(k)] = uint8_t(rating(w.dev[idx], t));
  }
}

RatingCourse rating_course(const World& w, const DevelopmentTables& t, uint32_t idx) {
  RatingCourse c;
  if (idx >= w.players.size() || w.players[idx].id30 == 0 || !t.rating.complete() || !t.season_dev.complete()) return c;
  const Player& p = w.players[idx];
  const World::TrainingEntry* e = find_training_entry(w, idx);
  const auto noted = !e ? std::array<uint8_t, 90>{} : made(e->ratings) ? e->ratings : worked_back(w, t, idx);
  constexpr GrowthOutlook kNoTraining{0x1E, true}, kBasic{0, false}, kHis{0x1E, false};
  const int month = date_month(w.date);
  c.first_age = p.age - 3;
  c.within = float(month - month_of(month >= kSummer)) / 6.0f;
  c.now = rating(w.dev[idx], t);
  const size_t present = month >= kSummer ? 7 : 6;
  const auto age_of = [&](size_t i) { return c.first_age + int(i / 2); };
  for (size_t i = 0; i <= present; ++i) {
    const int age = age_of(i), half = int(i % 2);
    if (age < kFirstAge) c.actual.push_back(0);
    else if (e) c.actual.push_back(noted[size_t(std::min(2 * (age - kFirstAge) + half, 89))]);
    else c.actual.push_back(to_come(w, p, age, half) ? by_training(w, t, idx, age, half, kNoTraining) : by_age_curve(w, t, idx, age, half));
  }
  if (!e && !in_user_club(w, idx)) return c;
  const auto ahead = [&](auto value) {
    std::vector<int> v(c.kPoints, 0);
    v[present] = c.now;
    for (size_t i = present + 1; i < v.size(); ++i)
      if (age_of(i) >= kFirstAge) v[i] = value(age_of(i), int(i % 2));
    return v;
  };
  c.expected = ahead([&](int age, int half) {
    return !e ? by_training(w, t, idx, age, half, kNoTraining) : p.age < age ? by_training(w, t, idx, age, half, kBasic) : by_age_curve(w, t, idx, age, half);
  });
  if (e) c.training = ahead([&](int age, int half) { return by_training(w, t, idx, age, half, kHis); });
  return c;
}

}  // namespace pes::ml
