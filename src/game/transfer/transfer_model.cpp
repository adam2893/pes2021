// Behavioural model; all constants below come from probe 42 (see header). Not game code.
#include "transfer/transfer_model.h"
#include <algorithm>
#include <cmath>

namespace pes::transfer {
namespace {

constexpr size_t kMinSquad = 26, kMaxSquad = 34;
constexpr int kCandidates = 150, kPoolCandidates = 80;

// Quantiles p0,p10,...,p100 of (player rating - buyer team rating) and (buyer - seller team rating).
constexpr int kRegenDiff[11] = {-22, -14, -12, -11, -10, -9, -8, -7, -6, -4, 1};
constexpr int kPermDiff[11] = {-18, -12, -10, -9, -8, -7, -6, -5, -4, -2, 8};
constexpr int kLoanDiff[11] = {-20, -10, -9, -8, -7, -7, -5, -4, -3, -2, 9};
constexpr int kFreeDiff[11] = {-23, -16, -14, -13, -11, -10, -9, -9, -8, -7, 6};
constexpr int kPermSeller[11] = {-16, -5, -3, -1, 0, 0, 1, 2, 3, 4, 10};
constexpr int kLoanSeller[11] = {-11, -6, -5, -4, -3, -2, -2, -1, 0, 1, 7};
// Contract length (years after the season's start year; 2021 in probe 42) weights for lengths 1..6.
constexpr int kPermLen[6] = {86, 132, 159, 73, 49, 16};
constexpr int kLoanLen[6] = {26, 112, 76, 16, 14, 0};
constexpr int kFreeLen[6] = {26, 57, 55, 20, 1, 0};
constexpr int kRegenLen[6] = {139, 153, 175, 5, 2, 0};
// Listed share of movers 75.7 % / 80.3 %; base rates 26 % / 16 %. The chance of insisting on a listed player is
// (share - base) / (1 - base), since an unrestricted pick is listed at the base rate anyway.
constexpr double kPermListedShare = (0.757 - 0.26) / 0.74, kLoanListedShare = (0.803 - 0.16) / 0.84;
// Mean deals per day for days 181..211.
constexpr int kPermPerDay[31] = {6,8,11,13,7,5,9,6,5,9,14,8,9,3,12,26,17,17,15,13,16,20,15,21,18,19,33,26,40,33,33};
constexpr int kLoanPerDay[31] = {12,9,9,8,3,2,5,2,5,1,4,4,6,5,5,8,4,8,6,9,12,7,9,10,17,9,8,17,15,7,12};
constexpr int kFreePerDay[31] = {0,0,0,0,0,0,0,0,1,0,0,1,0,1,0,2,6,9,4,7,13,5,10,13,11,8,5,19,15,17,12};

double unit(competition::Xorshift128& r) { return (r.next() >> 8) / 16777216.0; }
int below(competition::Xorshift128& r, int n) { return n <= 0 ? 0 : int(r.next() % uint32_t(n)); }

int quantile(const int (&q)[11], competition::Xorshift128& r) {
  double x = unit(r) * 10;
  int i = std::min(9, int(x));
  // the outer segments are clamped: single outliers in the fixture would otherwise fatten the tails
  double lo = i == 0 ? std::max(q[0], q[1] - 4) : q[i], hi = i == 9 ? std::min(q[10], q[9] + 3) : q[i + 1];
  return int(std::lround(lo + (hi - lo) * (x - i)));
}

int pick_len(const int (&wt)[6], competition::Xorshift128& r) {
  int tot = 0;
  for (int v : wt) tot += v;
  int x = below(r, tot);
  for (int i = 0; i < 6; ++i) { if (x < wt[i]) return i + 1; x -= wt[i]; }
  return 3;
}

int jitter(int mean, competition::Xorshift128& r) { return int(std::lround(mean * (0.85 + 0.3 * unit(r)))); }

// Random club that can take one more player.
Club* pick_buyer(World& w, competition::Xorshift128& r) {
  for (int t = 0; t < 1000; ++t) {
    Club& c = w.clubs[below(r, int(w.clubs.size()))];
    if (c.squad.size() < kMaxSquad) return &c;
  }
  return nullptr;
}

struct Pick { Club* club = nullptr; size_t idx = 0; };

// Sample candidates (listed ones with prob `share`), keep the one closest to the target rating gaps.
Pick pick_seller(World& w, const Club& buyer, int flag, double share, int want_d, int want_s, competition::Xorshift128& r) {
  Pick best;
  int best_score = 1 << 30, found = 0;
  const bool want_listed = unit(r) < share;  // decided once per deal
  for (int tries = 0; tries < 20000 && found < kCandidates; ++tries) {
    Club& c = w.clubs[below(r, int(w.clubs.size()))];
    if (&c == &buyer || c.squad.size() <= kMinSquad) continue;
    size_t i = size_t(below(r, int(c.squad.size())));
    const Player& p = c.squad[i];
    if (want_listed && !(p.listed & flag)) continue;
    ++found;
    int score = std::abs(p.rating - buyer.rating - want_d) + 2 * std::abs(buyer.rating - c.rating - want_s);
    if (score < best_score) { best_score = score; best = {&c, i}; }
  }
  return best;
}

void move(World& w, DealKind kind, int flag, double share, const int (&dq)[11], const int (&sq)[11],
          const int (&len)[6], competition::Xorshift128& r, std::vector<Deal>& out, bool winter) {
  Club* b = pick_buyer(w, r);
  if (!b) return;
  Pick s = pick_seller(w, *b, flag, share, quantile(dq, r), quantile(sq, r), r);
  if (!s.club) return;
  Player p = s.club->squad[s.idx];
  Deal d{p.id, s.club->id, b->id, kind, p.contract_end_year, 0, p.listed};
  s.club->squad.erase(s.club->squad.begin() + long(s.idx));
  p.listed = 0;
  p.contract_end_year = d.contract_end_year = w.season_year + pick_len(len, r);
  // probe 42 (summer): a loan ends in December of the season's year or in June of the next (122 / 122 of 244).
  // Winter: June or December of the new year (probe 45 to 46, 1 January to 21 February 2022: the 192 new loans end 108 in June, 94 in December).
  if (kind == DealKind::Loan) {
    const bool first = below(r, 2) != 0;
    d.loan_end_yyyymm = first ? (winter ? (w.season_year + 1) * 100 + 6 : w.season_year * 100 + 12) : winter ? (w.season_year + 1) * 100 + 12 : (w.season_year + 1) * 100 + 6;
  }
  b->squad.push_back(p);
  out.push_back(d);
}

void sign_new(const World& w, DealKind kind, const int (&len)[6], Player p, Club* b, competition::Xorshift128& r,
              std::vector<Deal>& out) {
  p.contract_end_year = w.season_year + pick_len(len, r);
  p.listed = 0;
  Deal d{p.id, -1, b->id, kind, p.contract_end_year, 0, 0};
  b->squad.push_back(p);
  out.push_back(d);
}

// A free agent from the pool. Ours (calibrated): of kPoolCandidates sampled records the one nearest to the wanted rating wins, with a penalty by age,
// because the game's free signings are the young (probe 42, July 2021: 150 of 159 under 21; 3 aged 25 or more) while the pool is mostly 25 plus
// (about 1,000 of 1,200). An empty pool or no candidate means no signing: nothing is made up.
void sign_free(World& w, competition::Xorshift128& r, std::vector<Deal>& out) {
  Club* b = pick_buyer(w, r);
  if (!b || w.pool.empty()) return;
  const int want = b->rating + quantile(kFreeDiff, r);
  size_t best = w.pool.size();
  int best_score = 1 << 30;
  for (int k = 0; k < kPoolCandidates; ++k) {
    const size_t i = size_t(below(r, int(w.pool.size())));
    const Player& p = w.pool[i];
    const int score = std::abs(p.rating - want) + (p.age < 21 ? 0 : p.age < 25 ? 3 : p.age < 30 ? 10 : 20);
    if (score < best_score) { best_score = score; best = i; }
  }
  if (best == w.pool.size()) return;
  const Player p = w.pool[best];
  w.pool[best] = w.pool.back();
  w.pool.pop_back();
  sign_new(w, DealKind::Free, kFreeLen, p, b, r, out);
}

void place_regen(World& w, const Player& p, competition::Xorshift128& r, std::vector<Deal>& out) {
  int want = p.rating - quantile(kRegenDiff, r);  // wanted buyer team rating
  Club* best = nullptr;
  for (int t = 0; t < 60; ++t) {
    Club* c = pick_buyer(w, r);
    if (c && (!best || std::abs(c->rating - want) < std::abs(best->rating - want))) best = c;
  }
  if (!best) return;
  sign_new(w, DealKind::Regen, kRegenLen, p, best, r, out);
}

void day_deals(World& w, int perm, int loan, int freec, competition::Xorshift128& r, std::vector<Deal>& out, bool winter = false) {
  for (int i = 0; i < perm; ++i)
    move(w, DealKind::Perm, kTransferListed, kPermListedShare, kPermDiff, kPermSeller, kPermLen, r, out, winter);
  for (int i = 0; i < loan; ++i)
    move(w, DealKind::Loan, kLoanListed, kLoanListedShare, kLoanDiff, kLoanSeller, kLoanLen, r, out, winter);
  for (int i = 0; i < freec; ++i) sign_free(w, r, out);
}

}  // namespace

std::vector<Deal> run_switch_day(World& w, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  for (const Player& p : w.regens) place_regen(w, p, rng, out);
  w.regens.clear();
  day_deals(w, jitter(28, rng), jitter(6, rng), 0, rng, out);
  return out;
}

std::vector<Deal> run_winter_day(World& w, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  day_deals(w, jitter(16, rng), jitter(7, rng), 0, rng, out, true);  // probe 45, 30 Dec to 1 Jan: 16 permanent moves and 7 loans (the other 500 changes are 477 loan returns and releases, done by ml_day.cpp)
  return out;
}

std::vector<Deal> run_preseason_day(World& w, int day_index, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  int i = day_index - 181;
  if (i < 0 || i > 30) return out;
  day_deals(w, jitter(kPermPerDay[i], rng), jitter(kLoanPerDay[i], rng), jitter(kFreePerDay[i], rng), rng, out);
  // Listing refresh: the game lists ~5-84 players a day (more early), sold players leave the lists.
  int add_t = i < 5 ? 60 : 15, add_l = 3;
  for (int k = 0; k < add_t + add_l; ++k) {
    Club& c = w.clubs[below(rng, int(w.clubs.size()))];
    if (c.squad.empty()) continue;
    c.squad[size_t(below(rng, int(c.squad.size())))].listed |= k < add_t ? kTransferListed : kLoanListed;
  }
  return out;
}

}  // namespace pes::transfer
