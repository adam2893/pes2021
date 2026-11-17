// Approximate model vs probe 42 fixture: argv[1] = fixture path.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "team/development.h"

using namespace pes::team;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

struct Stay { int age, regpos; std::array<int, 25> d; };
struct Ret { int age, regpos; std::array<int, 25> ab; };

struct Stats { double mean = 0, sd = 0; size_t n = 0; };
static Stats stats(const std::vector<double>& v) {
  Stats s; s.n = v.size();
  for (double x : v) s.mean += x;
  if (s.n) s.mean /= double(s.n);
  for (double x : v) s.sd += (x - s.mean) * (x - s.mean);
  if (s.n) s.sd = std::sqrt(s.sd / double(s.n));
  return s;
}

int main(int argc, char** argv) {
  std::ifstream f(argc > 1 ? argv[1] : "");
  if (!f.good()) { std::printf("FAIL cannot open fixture\n"); return 1; }
  std::vector<Stay> D; std::vector<Ret> R;
  std::string line;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream is(line);
    char k; is >> k;
    if (k == 'D') { Stay s; is >> s.age >> s.regpos; for (auto& x : s.d) is >> x; D.push_back(s); }
    else { Ret r; int na, np; is >> r.age >> r.regpos >> na >> np; for (auto& x : r.ab) is >> x; R.push_back(r); }
  }
  CHECK(D.size() > 16000 && R.size() == 693, "rows %zu %zu", D.size(), R.size());

  std::map<int, std::vector<double>> fxSum;
  double fxHist[3] = {0, 0, 0}, fxTot = 0;
  for (auto& s : D) {
    int t = 0;
    bool recycled = false;  // a record that was replaced by a new player (one row at age 21: sum -79) is not development
    for (int x : s.d) { t += x; ++fxTot; ++fxHist[x == 0 ? 0 : std::abs(x) == 1 ? 1 : 2]; recycled = recycled || std::abs(x) > 5; }
    if (!recycled) fxSum[s.age].push_back(t);
  }
  std::map<int, int> fxRetAge, fxAll;
  for (auto& r : R) { ++fxRetAge[r.age]; ++fxAll[r.age]; }
  for (auto& s : D) ++fxAll[s.age];
  auto share = [](const std::map<int, int>& ret, const std::map<int, int>& all, int lo, int hi) {
    double a = 0, b = 0;
    for (int g = lo; g <= hi; ++g) { if (ret.count(g)) a += ret.at(g); if (all.count(g)) b += all.at(g); }
    return b ? 100 * a / b : 0.0;
  };
  double fxMean = 0; std::array<double, 13> fxPos{};
  for (auto& r : R) { double m = 0; for (int x : r.ab) m += x; fxMean += m / 25 / double(R.size()); fxPos[size_t(r.regpos)] += 100.0 / double(R.size()); }

  const uint32_t seeds[] = {0, 1, 2, 3, 4, 5};  // 0 = fixed seed
  for (uint32_t sd : seeds) {
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    rng.s[0] += sd * 7919u;
    for (int i = 0; i < 50; ++i) rng.next();
    std::map<int, std::vector<double>> sum;
    double hist[3] = {0, 0, 0}, tot = 0;
    for (auto& s : D) {
      DevPlayer p; p.age = s.age; p.regpos = s.regpos;
      for (int i = 0; i < 25; ++i) p.ability[size_t(i)] = (p.regpos != 0 && (i == 2 || (i >= 14 && i <= 17))) ? 40 : 60 + int(rng.below(16));
      auto before = p.ability;
      apply_season_development(p, rng);
      int t = 0;
      for (int i = 0; i < 25; ++i) {
        int x = p.ability[size_t(i)] - before[size_t(i)]; t += x; ++tot;
        ++hist[x == 0 ? 0 : std::abs(x) == 1 ? 1 : 2];
        CHECK(p.ability[size_t(i)] >= 40 && p.ability[size_t(i)] <= 99, "range");
      }
      sum[s.age].push_back(t);
    }
    int checked = 0;
    for (auto& [age, v] : fxSum) {
      if (v.size() < 300) continue;
      Stats a = stats(v), b = stats(sum[age]); ++checked;
      CHECK(std::fabs(a.mean - b.mean) <= 1.0, "seed %u age %d mean fx %.2f model %.2f", sd, age, a.mean, b.mean);
      CHECK(std::fabs(a.sd - b.sd) <= 1.0, "seed %u age %d sd fx %.2f model %.2f", sd, age, a.sd, b.sd);
    }
    CHECK(checked >= 10, "ages checked %d", checked);
    for (int h = 0; h < 3; ++h)
      CHECK(std::fabs(100 * hist[h] / tot - 100 * fxHist[h] / fxTot) <= 5.0, "seed %u delta class %d fx %.1f model %.1f", sd, h, 100 * fxHist[h] / fxTot, 100 * hist[h] / tot);

    std::map<int, int> ret, all;
    for (auto& s : D) { ++all[s.age]; if (retires(s.age, rng)) ++ret[s.age]; }
    for (auto& r : R) { ++all[r.age]; if (retires(r.age, rng)) ++ret[r.age]; }
    const int bands[3][2] = {{27, 30}, {31, 34}, {35, 38}};
    for (auto& b : bands) {
      double m = share(ret, all, b[0], b[1]), x = share(fxRetAge, fxAll, b[0], b[1]);
      CHECK(std::fabs(m - x) <= 4.0, "seed %u retire %d-%d fx %.1f model %.1f", sd, b[0], b[1], x, m);
      if (sd == 0) std::printf("retire %d-%d fx %.1f model %.1f\n", b[0], b[1], x, m);
    }
    double mean = 0; std::array<double, 13> pos{};
    const int N = 5000;
    for (int i = 0; i < N; ++i) {
      DevPlayer g = make_regen(rng);
      CHECK(g.age == 16 && g.regpos >= 0 && g.regpos <= 12, "regen");
      double m = 0; for (int x : g.ability) m += x;
      mean += m / 25 / N; pos[size_t(g.regpos)] += 100.0 / N;
    }
    CHECK(std::fabs(mean - fxMean) <= 2.0, "seed %u regen mean fx %.2f model %.2f", sd, fxMean, mean);
    for (size_t i = 0; i < 13; ++i) CHECK(std::fabs(pos[i] - fxPos[i]) <= 5.0, "seed %u regpos %zu fx %.1f model %.1f", sd, i, fxPos[i], pos[i]);
    if (sd == 0) std::printf("delta share 0/1/2+ fx %.1f/%.1f/%.1f model %.1f/%.1f/%.1f; regen mean fx %.2f model %.2f\n",
        100 * fxHist[0] / fxTot, 100 * fxHist[1] / fxTot, 100 * fxHist[2] / fxTot, 100 * hist[0] / tot, 100 * hist[1] / tot, 100 * hist[2] / tot, fxMean, mean);
  }
  {  // RetireScale: the scale averages 1 over the candidates of an age (the number retiring stays the age model's) and falls with the rating
    RetireScale rs;
    const int ratings[] = {60, 64, 68, 70, 72, 74, 76, 80};
    for (int r : ratings) rs.add(30, r);
    double mean = 0;
    for (int r : ratings) mean += rs.of(30, r) / 8;
    CHECK(std::fabs(mean - 1.0) < 1e-9, "scale mean %.6f", mean);
    CHECK(rs.of(30, 60) == rs.of(30, 64) && rs.of(30, 64) > rs.of(30, 72) && rs.of(30, 72) > rs.of(30, 76), "scale not monotone");
    CHECK(rs.of(41, 70) == 1.0, "no candidates: scale 1");
    CHECK(RetireScale::weight(28, 75) < RetireScale::weight(34, 75), "the weight falls less with age");
  }
  return fails ? 1 : 0;
}
