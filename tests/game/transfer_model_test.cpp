// Approximate model vs probe 42 fixture: argv[1] = fixture path, optional argv[2] = seed word (default fixed).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include "transfer/transfer_model.h"

using namespace pes::transfer;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

struct Row { std::string kind; int rating, buyer, seller; int listed; };

static double decile(std::vector<int> v, int k) {  // k = 1..9
  std::sort(v.begin(), v.end());
  return v.empty() ? 0 : v[size_t(std::lround(k / 10.0 * double(v.size() - 1)))];
}
static const char* name(DealKind k) {
  return k == DealKind::Perm ? "perm" : k == DealKind::Loan ? "loan" : k == DealKind::Free ? "free" : "regen";
}

int main(int argc, char** argv) {
  std::ifstream f(argc > 1 ? argv[1] : "");
  if (!f.good()) { std::printf("FAIL cannot open fixture\n"); return 1; }
  std::vector<Row> fx;
  std::string line;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream is(line);
    std::string seller, kind;
    int day, age, rank, listed, cy, le, rating, buyer;
    is >> day >> kind >> rating >> age >> buyer >> seller >> rank >> listed >> cy >> le;
    fx.push_back({kind, rating, buyer, seller == "-" ? 0 : std::stoi(seller), listed});
  }
  // synthetic league
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  if (argc > 2) rng.s[0] = uint32_t(std::stoul(argv[2]));
  World w;
  auto mkplayer = [&](int team_rating) {
    Player p;
    p.id = w.next_player_id++;
    double g = 0;
    for (int i = 0; i < 6; ++i) g += rng.below(1000) / 1000.0 - 0.5;  // ~N(0, 0.7)
    p.rating = team_rating - 5 + int(std::lround(g * 8));
    p.age = 17 + int(rng.below(18));
    p.listed = (rng.below(100) < 26 ? kTransferListed : 0) | (rng.below(100) < 16 ? kLoanListed : 0);
    p.contract_end_year = 2022 + int(rng.below(4));
    return p;
  };
  for (uint32_t c = 0; c < 400; ++c) {
    Club cl;
    cl.id = c;
    cl.rating = 60 + int(rng.below(26));
    cl.tier = 1 + int(c % 10);
    static const int kSize[11] = {26, 34, 33, 35, 33, 32, 32, 30, 28, 27, 29};  // the game's median squad by tier (docs/transfer-model-metrics.md)
    for (int i = 0; i < kSize[cl.tier]; ++i) { cl.squad.push_back(mkplayer(cl.rating)); cl.squad.back().group = i < 3 ? 0 : i < 12 ? 1 : i < 21 ? 2 : 3; }
    w.clubs.push_back(cl);
  }
  for (int i = 0; i < 1200; ++i) {  // the free pool: 1 in 4 under 25, ratings 50 to 80
    Player p = mkplayer(60 + int(rng.below(16)));
    p.age = i % 4 == 0 ? 16 + int(rng.below(9)) : 25 + int(rng.below(12));
    p.group = i % 14 < 2 ? 0 : i % 14 < 6 ? 1 : i % 14 < 10 ? 2 : 3;
    w.pool.push_back(p);
  }
  const size_t pool0 = w.pool.size();
  size_t fx_regen = 0;
  for (auto& r : fx) fx_regen += r.kind == "regen";
  for (size_t i = 0; i < fx_regen; ++i) { Player p = mkplayer(68); p.age = 33; w.regens.push_back(p); }

  std::vector<Deal> deals = run_switch_day(w, rng);
  for (int d = 181; d <= 211; ++d) { auto v = run_preseason_day(w, d, rng); deals.insert(deals.end(), v.begin(), v.end()); }

  // free signings come from the pool: each signed record leaves it, none is made up, and the young are taken first (game: 150 of 159 under 21)
  {
    size_t free_deals = 0, young = 0;
    std::unordered_map<uint32_t, int> pool_age;
    for (auto& c : w.clubs) for (auto& p : c.squad) pool_age[p.id] = p.age;
    for (auto& d : deals) if (d.kind == DealKind::Free) { ++free_deals; young += pool_age.count(d.player) && pool_age[d.player] < 25; CHECK(d.from == -1, "free signing with a seller"); }
    CHECK(w.pool.size() + free_deals == pool0, "pool %zu + free deals %zu != %zu", w.pool.size(), free_deals, pool0);
    CHECK(young * 10 >= free_deals * 8, "young free signings %zu of %zu", young, free_deals);
    std::printf("free signings %zu from a pool of %zu, %zu aged under 25\n", free_deals, pool0, young);
  }
  std::unordered_map<uint32_t, int> rating_of;
  for (auto& c : w.clubs) rating_of[c.id] = c.rating;
  for (auto& c : w.clubs) CHECK(c.squad.size() >= 22 && c.squad.size() <= 40, "squad %zu", c.squad.size());

  // players keep their rating, so look it up in the final world.
  std::unordered_map<uint32_t, int> prating;
  for (auto& c : w.clubs) for (auto& p : c.squad) prating[p.id] = p.rating;

  for (DealKind k : {DealKind::Regen, DealKind::Perm, DealKind::Loan, DealKind::Free}) {
    std::vector<int> md, ms, fd, fs;
    size_t mc = 0, mlisted = 0, mlower = 0, fc = 0, flisted = 0, flower = 0;
    int flag = k == DealKind::Perm ? kTransferListed : kLoanListed;
    for (auto& r : fx) if (r.kind == name(k)) {
      ++fc; fd.push_back(r.rating - r.buyer);
      if (r.seller) { fs.push_back(r.buyer - r.seller); flower += r.seller > r.buyer; }
      flisted += (r.listed & flag) != 0;
    }
    for (auto& d : deals) if (d.kind == k) {
      ++mc; mlisted += (d.listed_before & flag) != 0;
      auto it = prating.find(d.player);
      if (it == prating.end()) continue;  // player moved again later; rare
      md.push_back(it->second - rating_of[d.to]);
      if (d.from >= 0) { ms.push_back(rating_of[d.to] - rating_of[uint32_t(d.from)]); mlower += rating_of[uint32_t(d.from)] > rating_of[d.to]; }
    }
    std::printf("%s count model %zu fixture %zu\n", name(k), mc, fc);
    CHECK(std::fabs(double(mc) - double(fc)) <= 0.15 * double(fc), "%s count", name(k));
    for (int q = 1; q <= 9; ++q) {
      double a = decile(md, q), b = decile(fd, q);
      std::printf("  d%d diff model %.0f fixture %.0f", q, a, b);
      if (k == DealKind::Perm) {
        double sa = decile(ms, q), sb = decile(fs, q);
        std::printf("  | seller-gap model %.0f fixture %.0f", sa, sb);
        CHECK(std::fabs(sa - sb) <= 2, "perm seller decile %d", q);
      }
      std::printf("\n");
      if (k != DealKind::Regen) CHECK(std::fabs(a - b) <= 2, "%s decile %d", name(k), q);
    }
    if (k == DealKind::Loan) {
      double m = ms.empty() ? 0 : 100.0 * double(mlower) / double(ms.size()), x = 100.0 * double(flower) / double(fs.size());
      std::printf("  loan to lower-rated team model %.1f%% fixture %.1f%%\n", m, x);
      CHECK(std::fabs(m - x) <= 10, "lower share");
    }
    if (k == DealKind::Perm || k == DealKind::Loan) {
      double m = 100.0 * double(mlisted) / double(mc), x = 100.0 * double(flisted) / double(fc);
      std::printf("  listed share model %.1f%% fixture %.1f%%\n", m, x);
      CHECK(std::fabs(m - x) <= 8, "%s listed share", name(k));
    }
  }
  // The contract and loan end years count from the world's season (a later season must not get 2021 constants).
  {
    World w2;
    w2.season_year = 2026;
    for (uint32_t c = 0; c < 60; ++c) {
      Club cl;
      cl.id = c;
      cl.rating = 70;
      for (int i = 0; i < 30; ++i) { Player p; p.id = w2.next_player_id++; p.rating = 70; p.age = 25; p.listed = kTransferListed | kLoanListed; p.group = i < 3 ? 0 : i < 12 ? 1 : i < 21 ? 2 : 3; cl.squad.push_back(p); }
      w2.clubs.push_back(cl);
    }
    for (int i = 0; i < 20; ++i) { Player p; p.id = w2.next_player_id++; p.age = 33; p.rating = 68; w2.regens.push_back(p); }
    std::vector<Deal> d2 = run_switch_day(w2, rng);
    for (int d = 181; d <= 211; ++d) { auto v = run_preseason_day(w2, d, rng); d2.insert(d2.end(), v.begin(), v.end()); }
    size_t loans = 0, new_contracts = 0;
    for (const Deal& d : d2) {
      CHECK(d.contract_end_year >= 2027 && d.contract_end_year <= 2032, "contract end %d", d.contract_end_year);
      new_contracts += d.contract_end_year != 0;
      if (d.kind == DealKind::Loan) { ++loans; CHECK(d.loan_end_yyyymm == 202612 || d.loan_end_yyyymm == 202706, "loan end %d", d.loan_end_yyyymm); }
      else CHECK(d.loan_end_yyyymm == 0, "non-loan with loan end");
    }
    CHECK(loans > 0 && new_contracts > 0, "no loans or contracts drawn");
    std::printf("season_year 2026: %zu deals, %zu loans\n", d2.size(), loans);
  }
  // The 40-player limit counts the players a club has on loan elsewhere (Club::loaned_out; game dumps: roster plus loaned out never above 40, 2026-11-19).
  // Clubs A (39 + 1 on loan), B (40, none out) and C (39, none out) each lack a second goalkeeper, so the window's top-up wants to sign one for each:
  // C signs, A and B sign nobody. Over all deals the clubs' squads plus loaned out grow by exactly the loans, free signings and regens (a loanee counts
  // once at the club holding him and once as loaned out at his owner, never twice at one club).
  {
    World w3;
    w3.season_year = 2026;
    auto mk = [&](int group) { Player p; p.id = w3.next_player_id++; p.rating = 70; p.age = 25; p.listed = kTransferListed | kLoanListed; p.group = group; return p; };
    for (uint32_t c = 0; c < 40; ++c) {
      Club cl;
      cl.id = c;
      cl.rating = 70;
      cl.tier = 3;
      const int n = c == 0 ? 39 : c == 1 ? 40 : c == 2 ? 39 : 34;
      const int keepers = c < 3 ? 1 : 3;
      for (int i = 0; i < n; ++i) cl.squad.push_back(mk(i < keepers ? 0 : i < 14 ? 1 : i < 26 ? 2 : 3));
      if (c == 0) cl.loaned_out = 1;
      w3.clubs.push_back(cl);
    }
    for (int i = 0; i < 300; ++i) { Player p = mk(0); p.age = 18; p.listed = 0; w3.pool.push_back(p); }
    auto total = [&] { long t = 0; for (const Club& c : w3.clubs) t += long(c.squad.size()) + c.loaned_out; return t; };
    const long t0 = total();
    std::vector<long> live(w3.clubs.size());
    for (const Club& c : w3.clubs) live[c.id] = long(c.squad.size()) + c.loaned_out;
    size_t at_limit = 0, to_a = 0, to_b = 0, to_c = 0, adds = 0;
    for (int d = 181; d <= 242; ++d)
      for (const Deal& x : run_preseason_day(w3, d, rng)) {  // in the order the day made them: a deal never lands on a club at the limit
        if (d == 181) { to_a += x.to == 0; to_b += x.to == 1; to_c += x.to == 2; }
        at_limit += live[x.to] >= 40;
        ++live[x.to];
        if (x.from >= 0 && x.kind == DealKind::Perm) --live[size_t(x.from)];  // a loan leaves the seller's count as it was
        adds += x.kind != DealKind::Perm;
      }
    std::printf("cap with loanees, 1 July: deals to A (39 + 1 out) %zu, to B (40) %zu, to C (39) %zu; deals onto a club at 40 over the window %zu\n", to_a, to_b, to_c, at_limit);
    CHECK(to_c >= 1, "the control club at 39 with nobody out signed nobody on 1 July");
    CHECK(at_limit == 0 && to_a == 0 && to_b == 0, "deals onto a club at the limit: %zu (A %zu, B %zu on 1 July)", at_limit, to_a, to_b);
    for (const Club& c : w3.clubs) CHECK(long(c.squad.size()) + c.loaned_out == live[c.id] && live[c.id] <= 40, "club %u at %zu + %d", c.id, c.squad.size(), c.loaned_out);
    CHECK(total() == t0 + long(adds), "squads plus loaned out %ld, expected %ld + %zu", total(), t0, adds);
  }
  std::printf(fails ? "FAILED\n" : "OK\n");
  return fails ? 1 : 0;
}
