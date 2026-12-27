// T7a: ComAgent_DailyWork's club pass on an in-season window-open day (scout::run_daily_club_pass) against probe 48's 1 July 2022 step
// (the day-180 step of run48.log, every draw logged with its bound and return site). The step's order before the pass (FINDINGS
// 2026-11-19, docs/ml-step-order-investigation-2026-11-19.md): the daily blocks (draws 0..635), the loan returns (no draws),
// ComAgent_RenewContracts (draws 636..2247, 1,612 Below(3)), FUN_140F32960 and the index rebuild (no draws on this step), then
// ComAgent_SearchPassClubs (from draw 2248), then ComAgent_SearchPassLayers (its first draw is a CoinFlipFilter draw).
//
// Input: dump edit48_5 (30 June 2022), dated 1 July: +0x13C bits 4-5 cleared (MLDay_Players_ClearStatusBits45), loans returned, the
// renewals' contracts taken from edit48_6 (their club-plan tiers are agent runtime state, renewal.h), the ICC clubs' flagged players
// departed (ml::player_leaves), the flagged records at no club freed (the user club's gate), the age-20 youth-list records freed, the
// generator at the logged draw 2248. Asserted (2026-11-30): the pass draws exactly the logged bounds from 2248 up to the first layer draw
// (1,238 of 1,238). Diagnostics: PES_T7_DIAG=1 (populations, our draw shape, results), PES_T7_JOIN=<club handle hex> (dump-6 arrivals);
// PES_T7_DUMP=<day-180 entry dump> with PES_T7_POOLS=<probe 68 log> compares scout::search_pool with the game's logged pools on the
// same contexts (PES_T7_RENEW=1 applies the port's renewals, PES_T7_ALL=1 lists every difference).
// PES_T7_DEALS=1 lists the accepted deals.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"
#include "ml/renewal.h"
#include "ml/squad.h"
#include "pc/editdata.h"
#include "team/rating.h"
#include "pc/exe_tables.h"
#include "scout/club_pass.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string root = std::string(priv) + "/probe48/";
  const char* alt = std::getenv("PES_T7_DUMP");  // another day-180 entry dump (probe 68): pools only, the renewals not applied
  const auto d5 = slurp(alt ? std::string(alt) : root + "edit48_5.bin");
  std::ifstream log(root + "run48.log");
  if (d5.empty() || !log) { std::printf("probe 48 files missing: skipped\n"); return 77; }

  struct Draw { uint32_t bound; uint64_t site; };
  std::vector<Draw> draws;
  competition::Xorshift128 rng;
  bool in180 = false, want_state = false;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) { in180 = l.find("day=180 ") != std::string::npos; want_state = in180; continue; }
    if (!in180) continue;
    if (want_state && l.rfind("S ", 0) == 0) {
      for (size_t k = 0; k < 4; ++k) rng.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16));
      want_state = false;
    } else if (l.rfind("B ", 0) == 0 && l.size() > 10) {
      const size_t sp = l.find(' ', 2);
      draws.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)});
    } else if (l.rfind("N ", 0) == 0) {
      draws.push_back({0, std::stoull(l.substr(2), nullptr, 16)});
    }
  }
  constexpr size_t kRenew = 636, kPass = 2248;
  constexpr uint64_t kCoinFlipA = 0x140F9893B, kCoinFlipB = 0x140F98970;  // PlayerSearch_CoinFlipFilter's two Below(100) sites
  size_t layers = kPass;
  while (layers < draws.size() && draws[layers].site != kCoinFlipA && draws[layers].site != kCoinFlipB) ++layers;
  std::printf("day 180: %zu draws; the club pass is draws %zu..%zu\n", draws.size(), kPass, layers - 1);
  CHECK(draws.size() > layers && layers > kPass);

  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.development.rating.complete() && t.transfers.renew.loaded && t.transfers.search.loaded && t.transfers.search.player_loaded);
  ml::World w = platform::load_ml_world(d5);
  const uint32_t today = ml::make_date(2022, 7, 1);
  w.date = today;
  w.day = ml::day_of_year(today);
  // ML_DayStep_Outer: MLDay_Players_ClearStatusBits45 (0x14156BE90) on a day with event 3 or 6, before the components.
  for (size_t i = 0; i < w.players.size(); ++i) if (w.dev[i].present) w.players[i].w13c &= ~0x30u;
  const ml::World W0 = w;
  const size_t returned = ml::return_due_loans(w, t.development.rating);
  if (std::getenv("PES_T7_DIAG")) {
    const ml::World B6 = platform::load_ml_world(slurp(root + "edit48_6.bin"));
    size_t n = 0, eq_owner = 0, eq_ours = 0;
    for (size_t i = 0; i < w.players.size(); ++i) {
      if (!(W0.players[i].f14a & 1) || (w.players[i].f14a & 1)) continue;  // returned by us
      ++n;
      eq_owner += B6.players[i].team0 == W0.players[i].loan_owner;
      eq_ours += B6.players[i].team0 == w.players[i].team0;
    }
    std::printf("returnees %zu: dump-6 slot 0 = the owner %zu, = ours %zu\n", n, eq_owner, eq_ours);
  }
  // The renewals' tiers come from the club plans the game caches between squad changes (renewal.h), which a dump does not hold. The
  // renewals' outcome is therefore taken from the next dump (edit48_6) for every player who did not move that day (contract and wage),
  // and the pass starts from the logged generator.
  const auto d6 = alt ? d5 : slurp(root + "edit48_6.bin");
  const ml::World B = platform::load_ml_world(d6);
  size_t renewed = 0;
  for (size_t i = 0; i < w.players.size() && i < B.players.size(); ++i) {
    ml::Player& p = w.players[i];
    const ml::Player& q = B.players[i];
    if (q.team0 != p.team0 || q.age < p.age || (p.w13c >> 26 & 1) || (q.contract_year == p.contract_year && q.contract_month == p.contract_month && q.wage == p.wage)) continue;
    p.contract_year = q.contract_year;
    p.contract_month = q.contract_month;
    p.wage = q.wage;
    ++renewed;
  }
  if (alt && std::getenv("PES_T7_RENEW")) {  // no next dump: the port's renewals (the club-plan tiers are its own)
    competition::Xorshift128 r = rng;
    renewed = ml::renew_contracts(w, t, today, true, {}, r).renewed;
  }
  std::printf("loans returned %zu, contracts renewed (from dump 6) %zu\n", returned, renewed);
  if (std::getenv("PES_T7_DIAG")) {
    std::map<std::string, size_t> n;
    for (size_t i = 0; i < w.players.size(); ++i) {
      if (!w.dev[i].present) continue;
      const ml::Player& p = w.players[i];
      const bool soon = ml::days_between(ml::contract_date(p), today) < 182;
      ++n[std::string(p.team0 == ml::kNoTeamSlot ? "noteam" : "team") + " st" + std::to_string(p.w13c & 0xF) + (soon ? " soon" : "") + ((p.f14a & 1) ? " loan" : "")];
    }
    for (const auto& [k, v] : n) std::printf("  index pop: %-30s %zu\n", k.c_str(), v);
    std::vector<int32_t> club(w.players.size(), -1);
    for (size_t k = 0; k < w.teams.size(); ++k)
      if (ml::is_club_team(w.teams[k])) for (uint32_t i : w.teams[k].roster) if (club[i] < 0) club[i] = int32_t(k);
    size_t f26_free = 0, slot_other = 0, slot_none = 0;
    for (size_t i = 0; i < w.players.size(); ++i) {
      if (!w.dev[i].present) continue;
      const ml::Player& p = w.players[i];
      if ((p.w13c >> 26 & 1) && club[i] < 0) ++f26_free;
      if (club[i] >= 0 && p.team0 == ml::kNoTeamSlot) ++slot_none;
      else if (club[i] >= 0 && p.team0 != w.teams[size_t(club[i])].handle) ++slot_other;
    }
    std::printf("  bit 26 with no club %zu; at a club with slot 0 none %zu, another team %zu\n", f26_free, slot_none, slot_other);
    auto band = [&](const ml::World& x, const char* name) {  // kind-4 entries (state 1/2 or a contract within 182 days) rated 66..71
      std::map<std::string, size_t> m;
      for (size_t i = 0; i < x.players.size(); ++i) {
        if (!x.dev[i].present) continue;
        const ml::Player& p = x.players[i];
        const uint32_t st = p.w13c & 0xF;
        if ((p.f14a & 1) || st == 3 || st == 5 || st == 6) continue;
        const bool f10 = st == 1 || st == 2 || ml::days_between(ml::contract_date(p), today) < 182;
        if (!f10) continue;
        std::array<int32_t, team::kGetters> g{};
        std::copy_n(x.dev[i].f.begin(), g.size(), g.begin());
        const int r = team::position_rating(g, t.development.rating, 0xD, 2) & 0xFF;
        if (r < 66 || r >= 72) continue;
        ++m[std::string(p.team0 == ml::kNoTeamSlot ? "noteam" : "team") + " st" + std::to_string(st)];
      }
      for (const auto& [k, v] : m) std::printf("  %s kind-4 66..71: %-20s %zu\n", name, k.c_str(), v);
    };
    band(w, "ours");
    band(B, "dump6");
    band(platform::load_ml_world(d5), "dump5");

  }
  for (size_t i = 0; i < kPass; ++i) rng.next();
  if (std::getenv("PES_T7_DIAG")) {  // who left a club between the dumps
    auto clubs = [](const ml::World& x) {
      std::vector<int32_t> c(x.players.size(), -1);
      for (size_t k = 0; k < x.teams.size(); ++k)
        if (ml::is_club_team(x.teams[k])) for (uint32_t i : x.teams[k].roster) if (c[i] < 0) c[i] = int32_t(k);
      return c;
    };
    const auto ca = clubs(w), cb = clubs(B);
    std::map<std::string, size_t> n;
    for (size_t i = 0; i < ca.size(); ++i) {
      if (ca[i] < 0 || cb[i] == ca[i]) continue;
      const ml::Player& p = w.players[i];
      const bool icc = ml::icc_eligible(w, t.competitions, w.teams[size_t(ca[i])].handle);
      const bool ended = ml::date_before(ml::contract_date(p), today);
      ++n[std::string(cb[i] < 0 ? "to none" : "to club") + (p.w13c >> 26 & 1 ? " bit26" : "") + (icc ? " icc" : "") + (ended ? " ended" : "") +
          " state" + std::to_string(p.w13c & 0xF) + " B.state" + std::to_string(B.players[i].w13c & 0xF)];
    }
    for (const auto& [k, v] : n) std::printf("  left: %-40s %zu\n", k.c_str(), v);
    size_t f26 = 0, f26i = 0;
    for (size_t i = 0; i < ca.size(); ++i) if (ca[i] >= 0 && (w.players[i].w13c >> 26 & 1)) { ++f26; f26i += ml::icc_eligible(w, t.competitions, w.teams[size_t(ca[i])].handle); }
    std::printf("  at a club with bit 26: %zu (icc clubs %zu)\n", f26, f26i);
    std::map<std::string, size_t> m;
    for (size_t i = 0; i < ca.size(); ++i) {
      if (ca[i] < 0 || !(w.players[i].w13c >> 26 & 1)) continue;
      const bool icc = ml::icc_eligible(w, t.competitions, w.teams[size_t(ca[i])].handle);
      ++m[std::string(icc ? "icc" : "non-icc") + (B.players[i].age < w.players[i].age ? " reset" : " same age") + (cb[i] == ca[i] ? " same club" : " moved") +
          ((B.players[i].w13c >> 26 & 1) ? " still bit26" : "")];
    }
    for (const auto& [k, v] : m) std::printf("  bit26: %-40s %zu\n", k.c_str(), v);
  }
  // The departures of the switch (season_switch.cpp step 6): records with +0x13C bit 26 whose club is ICC-eligible leave it (the 30 June
  // Retirement_PostPlayerLeaves(1)) through TransferManager_OnPlayerLeaves (ml::player_leaves). They come before the search: without them
  // 1 club searches instead of the logged 12, and only with the record freed (state 4, contract Date_Invalid) do the pools of tries 4 and
  // 2 reach the logged sizes (105 and 419 rather than 57 and 0).
  size_t departed = 0;
  for (ml::Team& tm : w.teams) {
      if (!ml::is_club_team(tm) || !ml::icc_eligible(w, t.competitions, tm.handle)) continue;
      std::vector<uint32_t> out;
      for (uint32_t i : tm.roster) if (w.players[i].w13c >> 26 & 1) out.push_back(i);
      for (uint32_t i : out) {
        ml::player_leaves(w, i, size_t(&tm - w.teams.data()), t.development.rating);
        ++departed;
      }
    }
  {  // flagged records at no club leave too: the gate is the user club's (Retirement_PostPlayerLeaves; probe 68's pools of try 2)
    std::vector<uint8_t> at(w.players.size(), 0);
    for (const ml::Team& tm : w.teams) if (ml::is_club_team(tm)) for (uint32_t i : tm.roster) at[i] = 1;
    const ml::Team* ut = w.user_team();
    const bool user_icc = ut && ml::icc_eligible(w, t.competitions, ut->handle);
    for (uint32_t i = 0; i < w.players.size(); ++i)
      if (user_icc && w.dev[i].present && !at[i] && (w.players[i].w13c >> 26 & 1)) { ml::player_leaves(w, i, SIZE_MAX, t.development.rating); ++departed; }
  }
  std::printf("departed %zu\n", departed);
  // The youth-list records (state 3, +0x148 bit 19, no club) of age 20 are freed before the pass (probe 68: the four state-3 records in
  // the game's pools are such; the code is not read, probable). Freed here as TransferManager_OnPlayerLeaves frees a record.
    for (uint32_t i = 0; i < w.players.size(); ++i)
      if (w.dev[i].present && (w.players[i].w13c & 0xF) == 3 && (w.players[i].f14a >> 3 & 1) && w.players[i].club164 == ml::kNoTeamSlot && w.players[i].age >= 20)
        ml::player_leaves(w, i, SIZE_MAX, t.development.rating);
  if (std::getenv("PES_T7_YOUTH"))  // the youth-list records (state 3)
    for (uint32_t i = 0; i < w.players.size(); ++i)
      if (w.dev[i].present && (w.players[i].w13c & 0xF) == 3)
        std::printf("youth %u id %u age %d f148 %x club164 %08x home %08x team0 %08x\n", i, w.players[i].id30, w.players[i].age, w.players[i].f148,
                    w.players[i].club164, w.players[i].home_club, w.players[i].team0);
  if (const char* glog = std::getenv("PES_T7_POOLS")) {  // the logged game pools (probe 68 format) against search_pool on the same contexts
    std::ifstream f(glog);
    struct GP { uint32_t club = 0, kind = 0; size_t n = 0; std::array<int8_t, 13> lo{}, hi{}; std::vector<uint32_t> e; };
    std::vector<GP> gp;
    for (std::string l; std::getline(f, l);) {
      if (l.rfind("P ", 0) == 0) {
        GP g;
        char r[4][17] = {};
        unsigned c = 0, k = 0;
        size_t n = 0;
        unsigned m = 0;
        if (std::sscanf(l.c_str(), "P %*d club=%x kind=%u n=%zu m=%x r=%16s %16s %16s %16s", &c, &k, &n, &m, r[0], r[1], r[2], r[3]) != 8) continue;
        g.club = c; g.kind = k; g.n = n;
        uint8_t b[32];
        for (int q = 0; q < 4; ++q) { const uint64_t v = std::stoull(r[q], nullptr, 16); for (int i = 0; i < 8; ++i) b[8 * q + i] = uint8_t(v >> (8 * i)); }
        for (int i = 0; i < 13; ++i) { g.lo[size_t(i)] = int8_t(b[2 * i]); g.hi[size_t(i)] = int8_t(b[2 * i + 1]); }
        gp.push_back(g);
      } else if (l.rfind("E ", 0) == 0 && !gp.empty()) {
        gp.back().e.push_back(uint32_t(std::stoul(l.substr(2, 8), nullptr, 16) & 0xFFFF));
      }
    }
    const size_t upto = std::getenv("PES_T7_POOLN") ? std::stoul(std::getenv("PES_T7_POOLN")) : 14;
    for (size_t k = 0; k < gp.size() && k < upto; ++k) {
      const GP& g = gp[k];
      competition::Xorshift128 r2 = rng;
      const auto ours = scout::search_pool(w, t, r2, g.club, g.kind, g.lo, g.hi);
      std::vector<uint32_t> og, oo;
      for (uint32_t i : g.e) if (std::find(ours.begin(), ours.end(), i) == ours.end()) og.push_back(i);
      for (uint32_t i : ours) if (std::find(g.e.begin(), g.e.end(), i) == g.e.end()) oo.push_back(i);
      std::printf("pool %zu club %08x kind %u: game %zu (entries %zu) ours %zu, only game %zu, only ours %zu\n", k + 1, g.club, g.kind, g.n, g.e.size(), ours.size(), og.size(), oo.size());
      auto show = [&](const char* tag, uint32_t i) {
        const ml::Player& p = w.players[i];
        std::array<int32_t, team::kGetters> gg{};
        std::copy_n(w.dev[i].f.begin(), gg.size(), gg.begin());
        std::printf("    %s %u id %u team0 %08x state %u r %d contract %d-%d w13c %08x f14a %x f148 %x present %d\n", tag, i, p.id30, p.team0, p.w13c & 0xF,
                    team::position_rating(gg, t.development.rating, 0xD, 2) & 0xFF, p.contract_year, p.contract_month, p.w13c, p.f14a, p.f148, int(w.dev[i].present));
      };
      for (size_t j = 0; j < og.size() && j < (std::getenv("PES_T7_ALL") ? og.size() : 6); ++j) show("game-only", og[j]);
      for (size_t j = 0; j < oo.size() && j < 6; ++j) show("ours-only", oo[j]);
    }
  }
  std::vector<uint32_t> trace;
  rng.trace = &trace;

  const auto rep = scout::run_daily_club_pass(w, t, rng);
  for (const auto& s : rep.issues) std::printf("issue: %s\n", s.c_str());
  if (std::getenv("PES_T7_DIAG")) {
    std::printf("ours:");
    for (size_t i = 0; i < trace.size();) {
      size_t j = i;
      while (j < trace.size() && trace[j] == trace[i] && trace[i] > 5 && trace[i] != 100) ++j;
      if (j - i >= 2) { std::printf(" S%u x%zu", trace[i], j - i); i = j; } else { std::printf(" %u", trace[i]); ++i; }
    }
    std::printf("\n");
    for (const auto& cs : rep.searches) {
      std::printf("  club %u (%08x) results", unsigned(cs.team), w.teams[cs.team].handle);
      for (const auto& r : cs.results) std::printf(" %u", r.player);
      std::printf("\n");
    }
  }
  if (const char* club = std::getenv("PES_T7_JOIN")) {  // players at this club in dump 6 who were not in dump 5
    const uint32_t h = uint32_t(std::stoul(club, nullptr, 16));
    const ml::World A = platform::load_ml_world(d5);
    for (size_t k = 0; k < B.teams.size(); ++k)
      if (B.teams[k].handle == h)
        for (uint32_t i : B.teams[k].roster)
          if (std::find(A.teams[k].roster.begin(), A.teams[k].roster.end(), i) == A.teams[k].roster.end())
            std::printf("  joined %08x: player %u (id %u) from team %08x state %u\n", h, i, A.players[i].id30, A.players[i].team0, A.players[i].w13c & 0xF);
  }
  size_t same = 0;
  while (same < trace.size() && kPass + same < layers && trace[same] == draws[kPass + same].bound) ++same;
  std::printf("pass draws %zu (logged %zu), equal prefix %zu; %zu clubs searched, %zu planned, %zu deals\n", trace.size(), layers - kPass, same,
              rep.searches.size(), rep.planned, rep.deals.size());
  if (std::getenv("PES_T7_DEALS"))  // T7c: the accepted deals (queued until ComAgent_FlushDeals)
    for (const scout::PassDeal& d : rep.deals)
      std::printf("deal: player %u buyer %08x seller %08x %s fee %d end %08x wage %d\n", d.player, d.buyer, d.seller, d.loan ? "loan" : "perm", d.fee,
                  d.loan ? d.loan_end : d.contract_end, d.wage);
  if (same < trace.size() || same < layers - kPass)
    std::printf("first difference at draw %zu: ours %u, logged %u at %llx\n", kPass + same, same < trace.size() ? trace[same] : 0,
                draws[kPass + same].bound, (unsigned long long)draws[kPass + same].site);
  CHECK(rep.issues.empty());
  CHECK(same == trace.size() && trace.size() == layers - kPass);

  // ComAgent_DailyClubPass 0x140F2EAF0 later the same day: the queued deals execute, then the clubs still short search once more (window
  // status 2, calendar event 3). The log holds that search as draws 147,952 to 148,662, the last agent draws of the step. The layer passes
  // between are not replayed here (probe 48 has no layer state), so the players they planned are still in the third club's pools: those bounds
  // may exceed the logged ones by at most the layers' 40 plans. Every other draw is equal, and three of the four signings are in the next
  // day's dump (the third club's player depends on the pools).
  if (!alt) {
    constexpr size_t kSecond = 147952, kEnd = 148663, kThirdClub = 206, kThirdClubEnd = 606;
    CHECK(ml::event_day_status(w, w.date, w.duty_from, w.august_start) == 2);
    CHECK(scout::flush_deals(w, t, rep.deals).deals.size() == rep.deals.size());
    rng.trace = nullptr;
    for (size_t k = layers; k < kSecond; ++k) rng.next();
    trace.clear();
    rng.trace = &trace;
    const auto second = scout::run_daily_club_pass(w, t, rng);
    size_t equal = 0, close = 0;
    for (size_t k = 0; k < trace.size() && kSecond + k < kEnd; ++k) {
      const uint32_t ours = trace[k], logged = draws[kSecond + k].bound;
      if (ours == logged) ++equal;
      else if (k >= kThirdClub && k < kThirdClubEnd && ours > logged && ours - logged <= 40) ++close;
    }
    std::printf("second search: %zu draws (logged %zu), %zu equal, %zu pool bounds up to 40 larger; %zu clubs, %zu planned\n", trace.size(),
                kEnd - kSecond, equal, close, second.searches.size(), second.planned);
    CHECK(trace.size() == kEnd - kSecond && equal + close == trace.size() && equal >= trace.size() - (kThirdClubEnd - kThirdClub));
    CHECK(second.planned == 4 && second.searches.size() == 4);
    const ml::World next = platform::load_ml_world(d6);
    for (size_t c : {size_t(0), size_t(1), size_t(3)}) {
      const auto& cs = second.searches[c];
      const ml::Team* club = next.team_of(w.teams[cs.team].handle);
      CHECK(cs.results.size() == 1 && club && std::find(club->roster.begin(), club->roster.end(), cs.results[0].player) != club->roster.end());
    }
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
