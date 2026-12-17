// Behavioural model; the counts and rating gaps come from probes 42 and 43, the squad rules from the search's thresholds (squad_need.h). Not game code.
#include "transfer/transfer_model.h"
#include <algorithm>
#include <cmath>
#include "transfer/club_money.h"
#include "transfer/squad_need.h"

namespace pes::transfer {
namespace {

constexpr int kCandidates = 150, kPoolCandidates = 80, kHardCap = 40;
constexpr int kTiers = 11;

// Median squad size by club tier, 30 June 2021 (docs/transfer-model-metrics.md). Ours (calibrated): a club buys while it is under this, sells only
// while it stays above it minus kSellSlack.
constexpr int kTierTarget[kTiers] = {26, 34, 33, 35, 33, 32, 32, 30, 28, 27, 29};
constexpr int kSellSlack = 5, kSellFloor = 20, kTopUpSlack = 6;
// A club with this many goalkeepers buys no further one by a deal. Ours: the dumps hold 8 to 15 clubs with 6 or more keepers (docs/transfer-model-metrics.md); sellers
// keep 3, and with nothing stopping buyers the stock of 6-keeper clubs grew from 10 to 40-53 in 20 seasons.
constexpr int kMaxKeepersToBuy = 5;
// Buyer weight by tier = deals per club in July 2021 (x10): permanent, loan, free. Ours (calibrated).
constexpr int kPermBuyW[kTiers] = {7, 15, 18, 21, 12, 18, 13, 10, 8, 6, 5};
constexpr int kLoanBuyW[kTiers] = {1, 1, 2, 7, 2, 6, 3, 5, 5, 7, 4};
constexpr int kFreeBuyW[kTiers] = {3, 1, 1, 1, 1, 4, 3, 3, 4, 2, 4};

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
// Mean deals per day: days 181..211 (July) from probe 42, days 212..242 (August) from probe 43 (daily dumps; the 31st has none, the game's window closes).
constexpr int kPermPerDay[62] = {6,8,11,13,7,5,9,6,5,9,14,8,9,3,12,26,17,17,15,13,16,20,15,21,18,19,33,26,40,33,33,
                                 17,17,16,26,18,22,30,18,25,23,32,18,22,23,19,19,25,32,17,11,8,16,12,20,11,17,11,9,11,14,0};
constexpr int kLoanPerDay[62] = {12,9,9,8,3,2,5,2,5,1,4,4,6,5,5,8,4,8,6,9,12,7,9,10,17,9,8,17,15,7,12,
                                 12,12,26,12,16,9,15,17,10,16,17,9,21,18,8,13,8,17,8,15,9,12,10,10,7,5,11,4,5,5,0};
constexpr int kFreePerDay[62] = {0,0,0,0,0,0,0,0,1,0,0,1,0,1,0,2,6,9,4,7,13,5,10,13,11,8,5,19,15,17,12,
                                 0,24,7,7,2,0,3,2,5,2,4,3,6,5,1,2,2,4,3,0,0,0,0,0,0,0,0,1,1,1,0};

// Deals per day of the winter window, 2 to 31 January 2023 (probe 51, src/tools/analysis/winter51.py): 244 permanent, 205 loans, 72 free signings (none on 2 to 6 January and 30, 31 January).
constexpr int kWinterPermPerDay[30] = {8,9,4,3,7,6,8,7,11,13,11,11,5,12,4,8,10,11,10,6,7,15,10,5,5,10,4,2,9,13};
constexpr int kWinterLoanPerDay[30] = {9,6,11,7,9,6,6,8,11,6,17,8,9,7,6,6,3,10,9,6,4,2,3,6,5,2,5,3,4,11};
constexpr int kWinterFreePerDay[30] = {0,0,0,0,0,3,2,3,4,5,4,4,3,2,2,5,2,4,3,3,1,3,2,3,5,4,2,3,0,0};

double unit(competition::Xorshift128& r) { return (r.next() >> 8) / 16777216.0; }
int below(competition::Xorshift128& r, int n) { return n <= 0 ? 0 : int(r.next() % uint32_t(n)); }

int tier_of(const Club& c) { return std::clamp(c.tier, 0, kTiers - 1); }
// The players that count against kHardCap: the squad and the club's players on loan elsewhere, who come back when their loan ends (the team record holds
// 40 squad references, +0x14C to +0x28C; game dumps of probes 42, 43, 47, 49 and 51: 435 club-days at a roster of 36 to 39 with roster plus loaned out
// at 40 signed nobody, against 65 of 4,023 below it). observed, the counting code itself is not read.
int cap_count(const Club& c) { return int(c.squad.size()) + c.loaned_out; }
int target_of(const Club& c) { return kTierTarget[tier_of(c)]; }
int count_group(const Club& c, int g) { return int(std::count_if(c.squad.begin(), c.squad.end(), [&](const Player& p) { return p.group == g; })); }
// Goalkeepers (ours, calibrated; docs/transfer-model-metrics.md): the game's dumps show clubs with 1 keeper 24 -> 2, with 2 keepers 78 -> 64, with 3 keepers
// 186 -> 261 over July 2021 (probe 42), and 60 to 100 clubs at 2 all year, so a club with two keepers does not buy a third (no TopUp quota for it: the decompile's
// GoalkeeperMin3 is a guess the dumps do not bear out) but one with a single keeper does, and a club does not sell its third. A seller keeps at least kMinGoalkeepers.
int group_min(int g, bool selling) {
  return g == int(PosGroup::GK) ? (selling ? kMinGoalkeepers : 2) : g == int(PosGroup::DF) ? kMinDefenders : g == int(PosGroup::MF) ? kMinMidfielders : kMinForwards;
}
// The first position group under its minimum (the search's TopUpPositions rule; the goalkeeper minimum 2 is ours), -1 when none.
int need_group(const Club& c) {
  for (int g = 0; g < 4; ++g) if (count_group(c, g) < group_min(g, false)) return g;
  return -1;
}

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

// A club that can take one more player, by tier weight and need: under the floor first, under its target next, near it normally, well over it rarely.
Club* pick_buyer(World& w, const int (&tier_w)[kTiers], competition::Xorshift128& r) {
  std::vector<double> wt(w.clubs.size());
  double total = 0;
  for (size_t i = 0; i < w.clubs.size(); ++i) {
    const Club& c = w.clubs[i];
    const int n = int(c.squad.size()), target = target_of(c);
    const double need = cap_count(c) >= kHardCap ? 0 : n < kSquadFloor ? 10 : n < target - 1 ? 3 : n <= target + 2 ? 1 : 0.2;
    total += wt[i] = tier_w[tier_of(c)] * need;
  }
  if (total <= 0) return nullptr;
  double x = unit(r) * total;
  for (size_t i = 0; i < wt.size(); ++i) { if (x < wt[i]) return &w.clubs[i]; x -= wt[i]; }
  return &w.clubs.back();
}

bool can_sell(const Club& c, const Player& p) {
  const int n = int(c.squad.size());
  return n > std::max(kSellFloor, target_of(c) - kSellSlack) && count_group(c, p.group) > group_min(p.group, true);
}

struct Pick { Club* club = nullptr; size_t idx = 0; };

// Sample candidates (listed ones with prob `share`; of the group the buyer lacks, if any), keep the one closest to the target rating gaps.
// `priced`: the deal has a fee (club_money.h) and the buyer can only take a player he can afford.
Pick pick_seller(World& w, const Club& buyer, int flag, double share, int want_d, int want_s, int group, bool priced, competition::Xorshift128& r) {
  Pick best;
  int best_score = 1 << 30, found = 0;
  const bool want_listed = unit(r) < share;  // decided once per deal
  for (int tries = 0; tries < 20000 && found < kCandidates; ++tries) {
    Club& c = w.clubs[size_t(below(r, int(w.clubs.size())))];
    if (&c == &buyer || c.squad.empty()) continue;
    size_t i = size_t(below(r, int(c.squad.size())));
    const Player& p = c.squad[i];
    if (priced && !can_afford(buyer, deal_fee(p, DealKind::Perm))) continue;
    if (p.on_loan || p.search_excluded || !can_sell(c, p) || (group >= 0 && p.group != group)) continue;
    if (p.group == int(PosGroup::GK) && count_group(buyer, int(PosGroup::GK)) >= kMaxKeepersToBuy) continue;  // ours, see below
    if (want_listed && !(p.listed & flag)) continue;
    ++found;
    int score = std::abs(p.rating - buyer.rating - want_d) + 2 * std::abs(buyer.rating - c.rating - want_s);
    if (score < best_score) { best_score = score; best = {&c, i}; }
  }
  return best;
}

void move(World& w, DealKind kind, int flag, double share, const int (&tier_w)[kTiers], const int (&dq)[11], const int (&sq)[11],
          const int (&len)[6], competition::Xorshift128& r, std::vector<Deal>& out, bool winter) {
  Club* b = pick_buyer(w, tier_w, r);
  if (!b) return;
  const bool priced = w.use_budgets && kind == DealKind::Perm;
  Pick s = pick_seller(w, *b, flag, share, quantile(dq, r), quantile(sq, r), need_group(*b), priced, r);
  if (!s.club) return;
  Player p = s.club->squad[s.idx];
  Deal d{p.id, s.club->id, b->id, kind, p.contract_end_year, 0, p.listed};
  if (priced) { d.fee = deal_fee(p, kind); apply_fee(*s.club, *b, d.fee); }
  s.club->squad.erase(s.club->squad.begin() + long(s.idx));
  if (kind == DealKind::Loan) ++s.club->loaned_out;  // the seller still owns him
  p.listed = 0;
  p.contract_end_year = d.contract_end_year = w.season_year + pick_len(len, r);
  // probe 42 (summer): a loan ends in December of the season's year or in June of the next (122 / 122 of 244).
  // Winter (guess: probe 45's loan end counts rise by 4 at 2022-06-30 and by 4 at 2022-12-31 over the 1 January step): June or December of the new year.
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

// A free agent from the pool for club `b`. Ours (calibrated): of kPoolCandidates sampled records the one nearest to the wanted rating wins, with a
// penalty by age, because the game's free signings are the young (probe 42, July 2021: 150 of 159 under 21; 3 aged 25 or more) while the pool is
// mostly 25 plus (about 1,000 of 1,200); a lacking position group (`group`) is a hard filter. An empty pool or no candidate means no signing.
bool sign_free_to(World& w, Club* b, int group, competition::Xorshift128& r, std::vector<Deal>& out) {
  if (w.pool.empty()) return false;
  const int want = b->rating + quantile(kFreeDiff, r);
  size_t best = w.pool.size();
  int best_score = 1 << 30;
  for (int k = 0; k < kPoolCandidates; ++k) {
    const size_t i = size_t(below(r, int(w.pool.size())));
    const Player& p = w.pool[i];
    if (p.search_excluded || (group >= 0 && p.group != group)) continue;
    const int score = std::abs(p.rating - want) + (p.age < 21 ? 0 : p.age < 25 ? 3 : p.age < 30 ? 10 : 20);
    if (score < best_score) { best_score = score; best = i; }
  }
  if (best == w.pool.size()) return false;
  const Player p = w.pool[best];
  w.pool[best] = w.pool.back();
  w.pool.pop_back();
  sign_new(w, DealKind::Free, kFreeLen, p, b, r, out);
  return true;
}

// A free signing fills a need: the game's two free-agent paths are quotas (FillSquadTo18 and TopUpPositions, squad_need.h), so a club well over its size
// target (more than 2 above: the dumps' July 2021 signings go to clubs at their median size, so the target itself is no cut-off) with every position group
// at its minimum does not sign one. The per-day counts below are what the game's needs produced in 2021 and 2022;
// run open-loop on a later state they kept signing into full squads (a 20-season run: squads and the keeper stock grew, the pool ran empty from
// season 15), so a day's count is now an upper bound: a buyer is picked among the clubs with a need, and nobody signs when no club has one.
// Ours (closed-loop on the model's own targets); the 2021 and 2022 summer counts are kept when the squads are as short as the dumps' were.
Club* pick_needy_buyer(World& w, competition::Xorshift128& r) {
  std::vector<double> wt(w.clubs.size());
  double total = 0;
  for (size_t i = 0; i < w.clubs.size(); ++i) {
    const Club& c = w.clubs[i];
    const int n = int(c.squad.size());
    const double need = cap_count(c) >= kHardCap ? 0 : n < kSquadFloor ? 10 : n < target_of(c) - 1 ? 3 : n <= target_of(c) + 2 || need_group(c) >= 0 ? 1 : 0;
    total += wt[i] = kFreeBuyW[tier_of(c)] * need;
  }
  if (total <= 0) return nullptr;
  double x = unit(r) * total;
  for (size_t i = 0; i < wt.size(); ++i) { if (x < wt[i]) return &w.clubs[i]; x -= wt[i]; }
  return &w.clubs.back();
}

// The pool is the stock the signings come from: below the level the game's dumps hold (kPoolRef, the mean of its five dumps, 1,181 to 1,358 free players
// not counting the youth pool) a day's signing finds a suitable free agent with probability pool / kPoolRef (the game's searches sample candidate pools of
// that size, FINDINGS 2026-11-15, probable; the scaling is ours). Without it the open-loop daily counts, calibrated at a pool of 1,200, drained the pool to
// about 80 in 20 seasons while the releases they depend on fell (docs/ml-audit-2026-11-16.md, 20-season stress test).
constexpr double kPoolRef = 1230;

void sign_free(World& w, competition::Xorshift128& r, std::vector<Deal>& out) {
  if (double(w.pool.size()) < kPoolRef && unit(r) * kPoolRef >= double(w.pool.size())) return;
  if (Club* b = pick_needy_buyer(w, r)) sign_free_to(w, b, need_group(*b), r, out);
}

// Squads under what the search works to (squad_need.h) or under their tier's size minus kTopUpSlack sign a free agent, up to `per_club` each: the
// refill of releases and retirements that the game does with its regens and the search's quotas. Game: FillSquadTo18 and TopUpPositions; the
// size it refills to is ours.
void top_up(World& w, int per_club, competition::Xorshift128& r, std::vector<Deal>& out) {
  for (Club& c : w.clubs)
    for (int k = 0; k < per_club; ++k) {
      const int g = need_group(c), n = int(c.squad.size());
      if (cap_count(c) >= kHardCap || (n >= std::max(kSquadFloor, target_of(c) - kTopUpSlack) && g < 0)) break;
      if (!sign_free_to(w, &c, g, r, out)) break;
    }
}

void place_regen(World& w, const Player& p, competition::Xorshift128& r, std::vector<Deal>& out) {
  int want = p.rating - quantile(kRegenDiff, r);  // wanted buyer team rating
  Club* best = nullptr;
  for (int t = 0; t < 60; ++t) {
    Club* c = pick_buyer(w, kPermBuyW, r);
    if (c && (!best || std::abs(c->rating - want) < std::abs(best->rating - want))) best = c;
  }
  if (!best) return;
  sign_new(w, DealKind::Regen, kRegenLen, p, best, r, out);
}

void day_deals(World& w, int perm, int loan, int freec, competition::Xorshift128& r, std::vector<Deal>& out, bool winter = false, bool refill = true) {
  if (refill) top_up(w, 3, r, out);
  for (int i = 0; i < perm; ++i)
    move(w, DealKind::Perm, kTransferListed, kPermListedShare, kPermBuyW, kPermDiff, kPermSeller, kPermLen, r, out, winter);
  for (int i = 0; i < loan; ++i)
    move(w, DealKind::Loan, kLoanListed, kLoanListedShare, kLoanBuyW, kLoanDiff, kLoanSeller, kLoanLen, r, out, winter);
  for (int i = 0; i < freec; ++i) sign_free(w, r, out);
}

// Listing refresh: the game lists ~5-84 players a day (more early), sold players leave the lists. The stock is kept at the game's 26 % and 16 % of the club
// players (probe 42: 4,169 to 4,561 transfer-listed, 2,358 to 2,604 loan-listed of 15,909): nothing is added above it.
void refresh_listings(World& w, int add_t, int add_l, competition::Xorshift128& rng) {
  size_t players = 0, listed_t = 0, listed_l = 0;
  for (const Club& c : w.clubs) for (const Player& p : c.squad) { ++players; listed_t += (p.listed & kTransferListed) != 0; listed_l += (p.listed & kLoanListed) != 0; }
  if (w.clubs.empty() || !players) return;
  for (int k = 0; k < add_t + add_l; ++k) {
    const bool transfer = k < add_t;
    if (transfer ? double(listed_t) >= 0.28 * double(players) : double(listed_l) >= 0.17 * double(players)) { if (transfer) { k = add_t - 1; continue; } break; }
    Club& c = w.clubs[size_t(below(rng, int(w.clubs.size())))];
    if (c.squad.empty()) continue;
    Player& p = c.squad[size_t(below(rng, int(c.squad.size())))];
    const int flag = transfer ? kTransferListed : kLoanListed;
    if (p.listed & flag) continue;
    p.listed |= flag;
    (transfer ? listed_t : listed_l)++;
  }
}

}  // namespace

std::vector<Deal> run_switch_day(World& w, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  season_refresh(w);
  for (const Player& p : w.regens) place_regen(w, p, rng, out);
  w.regens.clear();
  day_deals(w, jitter(28, rng), jitter(6, rng), 0, rng, out, false, false);  // no refill on the switch day: the regens just placed are the game's refill (probe 42: 465 of 758 at a club)
  return out;
}

std::vector<Deal> run_winter_day(World& w, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  ensure_budgets(w);
  // 1 January: probe 45 (30 Dec to 1 Jan) 16 permanent, 7 loans, 7 free; probe 51 (31 Dec to 1 Jan 2023) 14, 5 and 24 (its 443 other deals are the regens' placements, ml_day.cpp).
  day_deals(w, jitter(15, rng), jitter(6, rng), jitter(15, rng), rng, out, true);
  return out;
}

std::vector<Deal> run_winter_window_day(World& w, int january_day, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  ensure_budgets(w);
  const int i = january_day - 2;
  if (i < 0 || i > 29) return out;
  refresh_listings(w, 15, 8, rng);
  // No refill on the days the game signs nobody (2 to 6, 30 and 31 January: probe 51); the other days its free signings are the curve plus our refill of thin squads.
  day_deals(w, jitter(kWinterPermPerDay[i], rng), jitter(kWinterLoanPerDay[i], rng), jitter(kWinterFreePerDay[i], rng), rng, out, true, kWinterFreePerDay[i] > 0);
  return out;
}

std::vector<Deal> run_preseason_day(World& w, int day_index, competition::Xorshift128& rng) {
  std::vector<Deal> out;
  ensure_budgets(w);
  int i = day_index - 181;
  if (i < 0 || i > 61) return out;
  day_deals(w, jitter(kPermPerDay[i], rng), jitter(kLoanPerDay[i], rng), jitter(kFreePerDay[i], rng), rng, out);
  refresh_listings(w, i < 5 ? 60 : 15, 8, rng);  // loan listings 0 to 8 a day in the game; ours 8 so that the stock keeps up with the loans sold (calibrated)
  return out;
}

}  // namespace pes::transfer
