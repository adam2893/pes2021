// A7 path U2a acceptance tests (docs/a7-path-u2a-criteria-2026-12-11.md section 3) and U2c (docs/a7-path-u2c-criteria-2026-12-11.md
// section 3: the counter-offer). Pure rules first; then scenarios on the probe 98 run A
// dump (Davies 0x36E7 from Bayern 0x1FC1E7, 29 August 2022, the round date B = 31 August) and the probe 100 run A dump (offers 1 and 2:
// Davies and record 0xB6 from 0x2C4006). A draw's value is chosen by giving the answer an RNG whose next Below(100) is that value, so each
// branch is reached on purpose; the game's own draws are not captured. Needs PES_DATA and PES_PRIVATE (skips with 77).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/accept_chance.h"
#include "ml/career_values.h"
#include "ml/contract_offer.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "ml/world_save.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

using namespace pes;
using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static uint32_t add_days(uint32_t d, int n) { return date_from_day_number(day_number(d) + n); }

// An RNG whose next Below(100) is v (searched over the fourth word; the search itself draws on copies only).
static Xorshift128 rng_giving(uint32_t v) {
  for (uint32_t s = 1;; ++s) {
    Xorshift128 r;
    r.s = {123456789u, 362436069u, 521288629u, s};
    Xorshift128 c = r;
    if (c.below(100) == v) return r;
  }
}
static int draws(const Xorshift128& before, const Xorshift128& after) {  // number of steps between two states (small)
  Xorshift128 c = before;
  for (int n = 0; n < 64; ++n) { if (c.s == after.s) return n; c.next(); }
  return -1;
}

constexpr uint32_t kDavies = 0x36E7, kDaviesId = 0x1FBA9, kBayern = 0x1FC1E7;
constexpr uint32_t kB6 = 0xB6, kB6Club = 0x2C4006;

struct Offer { uint16_t tc = kNoContract, pc = kNoContract; };

static Offer submit(World& w, const MlTables& t, uint32_t player, uint32_t seller, Xorshift128* rng, DealsReport* r = nullptr,
                    std::optional<uint32_t> exchange = std::nullopt) {
  UserCommand cmd;
  cmd.id = kCmdOfferTransfer;
  cmd.player = player;
  cmd.player_id = w.players[player].id30;
  cmd.buyer = w.manager_club;
  cmd.seller = seller;
  cmd.exchange = exchange;
  const CommandReport rep = run_user_command(w, t, cmd, r, rng);
  if (rep.result != CommandResult::Done || rep.contracts.size() != 2) {
    for (const auto& s : rep.issues) std::printf("  submit issue: %s\n", s.c_str());
    return {};
  }
  return {rep.contracts[0], rep.contracts[1]};
}
static const Contract* C(const World& w, uint16_t id) { return find_contract(w.deals.station, id); }
static Contract* M(World& w, uint16_t id) {
  for (Contract& c : w.deals.station.contracts) if (c.id == id) return &c;
  return nullptr;
}
static std::optional<int> chance(const World& w, const MlTables& t, uint16_t id, uint32_t today) {
  std::vector<std::string> issues;
  scout::DayCalendar cal(w, false, issues);
  const ChanceContext ctx{w, t, cal, today, issues};
  const Contract* c = C(w, id);
  if (!c) return std::nullopt;
  auto p = c->kind == kContractTeam ? club_accept_chance(ctx, *c) : player_accept_chance(ctx, *c);
  if (!p) for (auto& s : issues) std::printf("  chance issue: %s\n", s.c_str());
  return p;
}
// Sends the day's due answers with a chosen draw (each entry drawing gets the same value: fine for one draw per test).
static DealsReport day(World& w, const MlTables& t, uint32_t today, Xorshift128& rng, std::vector<std::string>* issues = nullptr) {
  DealsReport r;
  std::vector<std::string> local;
  send_due_negotiations(w, t, today, rng, &r, issues ? issues : &local);
  return r;
}

int main() {
  // ---- pure rules ----
  CHECK(answer_from_chance(0, true, 70, false) == 0 && answer_from_chance(0, false, 70, false) == 1);
  CHECK(answer_from_chance(0, true, 69, false) == 1 && answer_from_chance(0, false, 69, false) == 1 && answer_from_chance(0, false, 69, true) == 2);
  CHECK(answer_from_chance(0, true, 50, true) == 1 && answer_from_chance(0, false, 50, true) == 2);
  CHECK(answer_from_chance(0, true, 49, true) == 1 && answer_from_chance(0, false, 49, false) == 2 && answer_from_chance(0, false, 0, false) == 2);
  CHECK(answer_from_chance(0, true, 100, false) == 0);
  // Kind 1 (0x140F2C301, assembly session 140): 50..69 is the counter step whatever `many` and the hit.
  CHECK(answer_from_chance(1, false, 69, true) == 1 && answer_from_chance(1, false, 50, true) == 1 && answer_from_chance(1, true, 70, true) == 0);
  CHECK(answer_from_chance(1, false, 49, true) == 2 && answer_from_chance(1, true, 49, false) == 1);
  // U2c 1. The counter's factor tables (assembly of sub_140F289E0; PS4 0x1219700 prints the same values).
  {
    auto eq = [](std::optional<CounterFactors> f, float lo, float hi, bool flag = false, float lo2 = 0, float hi2 = 0) {
      return f && f->lo == lo && f->hi == hi && f->flag == flag && f->lo2 == lo2 && f->hi2 == hi2;
    };
    for (bool many : {false, true}) {  // team, k 0
      CHECK(eq(counter_factors(true, 0, 70, false, many), 1.05f, 1.15f));
      CHECK(eq(counter_factors(true, 0, 69, true, many), 1.05f, 1.15f) && eq(counter_factors(true, 0, 50, false, many), 1.2f, 1.3f));
    }
    CHECK(eq(counter_factors(true, 0, 49, true, false), 1.2f, 1.3f) && eq(counter_factors(true, 0, 30, false, true), 1.2f, 1.4f));
    CHECK(eq(counter_factors(true, 0, 29, false, false), 1.2f, 1.3f) && eq(counter_factors(true, 0, 0, true, true), 1.5f, 2.0f));
    CHECK(eq(counter_factors(true, 1, 50, false, false), 0.85f, 0.95f) && eq(counter_factors(true, 1, 49, true, true), 0.7f, 0.8f));
    CHECK(eq(counter_factors(true, 1, 29, false, false), 0.6f, 0.7f) && !counter_factors(true, 2, 50, false, false));
    CHECK(eq(counter_factors(false, 0, 70, false, true), 1.0f, 1.0f, true, 1.05f, 1.15f));  // player, k 0
    CHECK(eq(counter_factors(false, 0, 69, true, false), 1.05f, 1.15f) && eq(counter_factors(false, 0, 50, false, true), 1.05f, 1.15f, true, 1.2f, 1.3f));
    CHECK(eq(counter_factors(false, 0, 49, false, false), 1.2f, 1.3f) && eq(counter_factors(false, 0, 30, true, true), 1.2f, 1.4f));
    CHECK(eq(counter_factors(false, 0, 29, false, true), 1.5f, 2.0f) && eq(counter_factors(false, 0, 29, false, false), 1.2f, 1.3f));
    CHECK(!counter_factors(false, 1, 50, false, false) && counter_factors(false, 2, 90, false, false));
    // U2c 2 / 3. One draw: bound trunc(hi x 100) - trunc(lo x 100), then v x (draw + lo100) / 100 truncated, all in single precision:
    // 1.05f x 100 rounds to 104.99999f (trunc 104) and 1.15f x 100 to 115.0f, so the (1.05, 1.15) draw is Below(11) + 104. lo = hi still
    // draws Below(0) once and keeps the value.
    Xorshift128 g = rng_giving(0), h = g;
    std::vector<uint32_t> bounds;
    g.trace = &bounds;
    const uint32_t d = h.below(11);
    CHECK(counter_scale(338470, 1.05f, 1.15f, g) == int32_t(338470.0f * (float(int(d) + 104) / 100.0f)) && bounds == std::vector<uint32_t>{11});
    CHECK(counter_scale(338470, 1.0f, 1.0f, g) == 338470 && bounds.size() == 2 && bounds[1] == 0);
    CHECK(counter_scale(100000, 1.5f, 2.0f, g) >= 150000 && bounds.back() == 50);
    Xorshift128 four = rng_giving(0);  // probe 100: Davies 338,470 -> 368,932 is the draw 5 of 11 (factor 1.09)
    for (uint32_t s = 1;; ++s) { four.s = {123456789u, 362436069u, 521288629u, s}; Xorshift128 c = four; if (c.below(11) == 5) break; }
    CHECK(counter_scale(338470, 1.05f, 1.15f, four) == 368932);
  }
  CHECK(scouted_floor(60, 50) == 100 && scouted_floor(100, 50) == 70 && scouted_floor(80, 50) == 80 && scouted_floor(140, 95) == 100);
  CHECK(scouted_floor(140, 30) == 50);  // r = 20 < min(30 + 20, 100)
  CHECK(pes::scout::plan_flag_weight(0xFF) == 0 + 30 + 20 + 10 - 10 + 10 - 20 - 30 && pes::scout::plan_flag_weight(2) == 30 && pes::scout::plan_flag_weight(0x80) == -30);
  // Offer-value body: each branch and divisor (C int division truncates toward zero).
  CHECK(offer_value_body(80, 0, 1000, 20, 1000) == 80 - (2 * 20 + 60));
  CHECK(offer_value_body(80, 500, 1000, 5, 1000) == (80 + 60) * (-50 - 1) * (10 - 5) / 10000);  // q = -50
  CHECK(offer_value_body(80, 1500, 1000, 5, 1000) == 50 * (130 - 80) * (14 - 5) / 1400);           // q = 50
  CHECK(offer_value_body(80, 0, 0, 5, 1000) == 0 && offer_value_body(80, 1100, 0, 5, 1000) == 80 / 7 + (150 - 80) * (10 + 30) * (15 - 5) / 3000);
  CHECK(offer_value_body(80, 100, 0, 5, 0) == 80 / 7 + (150 - 80) * 30 * 10 / 3000);  // reference 0 -> q = 0
  CHECK(offer_value_body(10, 1, 1000, 100, 1000) == 70 * (-99 - 1) * (10 - 100) / 10000);  // extreme meter; q = trunc(-99.9f) = -99

  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: pure checks only, %d failures; skipped\n", fails); return fails ? 1 : 77; }
  const auto d98 = slurp(std::string(priv) + "/probe98/edit98a_d1.bin");
  const auto d100 = slurp(std::string(priv) + "/probe100/out/edit100a_d1.bin");
  if (d98.empty() || d100.empty()) { std::printf("probe dumps missing: skipped\n"); return fails ? 1 : 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  auto world98 = [&] {
    World w = platform::load_ml_world(d98);
    w.scout.emplace();
    w.scout->records[0].slots[0].ref = uint64_t(kDavies) | uint64_t(kDaviesId) << 32;
    return w;
  };
  const uint32_t d29 = make_date(2022, 8, 29), d30 = make_date(2022, 8, 30), d31 = make_date(2022, 8, 31);

  // ---- 1. deadline day; 6. exact RNG; ordering inside one offer ----
  {
    World w = world98();
    CHECK(w.date == d29);
    Xorshift128 none = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &none);
    CHECK(o.tc != kNoContract && o.pc != kNoContract);
    CHECK(w.deals.agent_lists[0].size() == 1 && w.deals.agent_lists[1].size() == 1);  // PlayerContract list 0, TeamContract list 1
    const Xorshift128 r0 = none;
    CHECK(day(w, t, d29, none).answers.empty() && day(w, t, d30, none).answers.empty() && draws(r0, none) == 0);
    const auto pp = chance(w, t, o.pc, d31), pt = chance(w, t, o.tc, d31);
    std::printf("Davies on 31 August: player chance %d, club chance %d\n", pp ? *pp : -1, pt ? *pt : -1);
    CHECK(pp && pt);
    const DealsReport r = day(w, t, d31, none);
    CHECK(r.answers.size() == 2 && r.answers[0].contract == o.pc && r.answers[1].contract == o.tc);  // list 0 before list 1
    int drew = 0, counters = 0;
    for (const auto& a : r.answers) { drew += a.drew; counters += a.outcome == 1; }
    CHECK(draws(r0, none) == drew + counters && drew == 2);  // U2c 4: a counter adds exactly its one draw
    CHECK(agent_lists_empty(w.deals));
    CHECK(day(w, t, add_days(d31, 1), none).answers.empty() && draws(r0, none) == drew + counters);  // nothing answered or drawn twice
  }

  // ---- 3. several offers on one deadline: every PlayerContract before every TeamContract, submit order inside a list ----
  {
    World w = platform::load_ml_world(d100);
    w.scout.emplace();
    w.scout->records[0].slots[0].ref = uint64_t(kDavies) | uint64_t(kDaviesId) << 32;
    Xorshift128 rng = rng_giving(0);
    const Offer a = submit(w, t, kDavies, kBayern, &rng), b = submit(w, t, kB6, kB6Club, &rng);
    CHECK(a.pc != kNoContract && b.pc != kNoContract);
    const auto pa = chance(w, t, a.pc, d31), pb = chance(w, t, b.pc, d31), ta = chance(w, t, a.tc, d31), tb = chance(w, t, b.tc, d31);
    std::printf("probe 100 on 31 August: Davies player %d club %d; 0xB6 player %d club %d\n", pa ? *pa : -1, ta ? *ta : -1, pb ? *pb : -1,
                tb ? *tb : -1);
    for (uint16_t id : {a.pc, b.pc}) {  // diagnostic: the player terms behind the chances
      const Contract* pc = C(w, id);
      std::vector<std::string> is;
      scout::DayCalendar cal(w, false, is);
      const ChanceContext ctx{w, t, cal, d31, is};
      const uint32_t p = uint32_t(pc->subject);
      const auto base = player_accept_base(ctx, p, pc->buyer);
      const int bv = base ? *base : 0;
      {  // settings audit: every negotiation level reaches ComAgent_ClubBaseBySetting (70 / 60 / 50 / 40 / 30) in both bases
        const uint8_t keep = w.renewal_setting;
        std::optional<int> prev_c, prev_p;
        for (uint8_t s = 0; s < 5; ++s) {
          w.renewal_setting = s;
          const auto cb = club_accept_base(ctx, p, pc->buyer, false), pb2 = player_accept_base(ctx, p, pc->buyer);
          CHECK(cb && pb2);
          // the table's step is 10; the clamp to 0..100 and the scouted floor (both after the table term) can only shorten it
          if (cb && prev_c) CHECK(*prev_c - *cb >= 0 && *prev_c - *cb <= 10);
          if (pb2 && prev_p) CHECK(*prev_p - *pb2 >= 0 && *prev_p - *pb2 <= 10);
          std::printf("  negotiation level %u: club base %d, player base %d\n", unsigned(s), cb ? *cb : -1, pb2 ? *pb2 : -1);
          prev_c = cb; prev_p = pb2;
        }
        w.renewal_setting = 5;
        CHECK(!club_accept_base(ctx, p, pc->buyer, false) && !player_accept_base(ctx, p, pc->buyer));  // outside the table: refused
        w.renewal_setting = keep;
      }
      const auto wb = wage_bonus_term(ctx, *pc);
      const auto ov = offer_value_term(ctx, bv, *pc);
      const auto tr = squad_trait12_term(w, t.development, p);
      std::printf("  player %#x: base %d W %d years %d options %d+%d+%d+%d value %d (offer value %d) trait12 %d; age %d end %04d-%02d\n", p, bv,
                  wb ? *wb : -1, contract_years_term(w, p, pc->end, d31), option_term(w, bv, *pc, 0), option_term(w, bv, *pc, 1),
                  option_term(w, bv, *pc, 2), option_term(w, bv, *pc, 3), ov ? *ov : -1, pc->offer_value, tr ? *tr : -1,
                  w.players[p].age & 0xFF, date_year(pc->end), date_month(pc->end));
    }
    // 12. Outcome compatibility only, not an RNG or probability replay (the game's draws were not captured): the computed chances admit
    // the outcomes probe 100 observed. Probe 100's outcomes: Davies PlayerContract 3 needs p >= 70 (only a hit at p >= 70 answers yes); 0xB6's 2 needs p < 50; both
    // TeamContracts became counters, so 0 < p < 100 (0 refuses, 100 always answers yes).
    CHECK(pa && *pa >= 70);
    CHECK(pb && *pb < 50);
    CHECK(ta && *ta > 0 && *ta < 100);
    CHECK(tb && *tb > 0 && *tb < 100);
    const DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 4);
    if (r.answers.size() == 4)
      CHECK(r.answers[0].contract == a.pc && r.answers[1].contract == b.pc && r.answers[2].contract == a.tc && r.answers[3].contract == b.tc);
    // U2c 6. Outcome compatibility only (the draws were not captured): the counter fees probe 100 logged are reachable values of the
    // counter rule from the offers (Davies chance 65, 0xB6 chance 71: both (1.05, 1.15) = Below(11) + 104, capped by the offer table).
    auto reachable = [&](uint16_t tc, uint32_t player, uint32_t seller, int32_t seen) {
      const Contract* o = C(w, tc);
      const std::optional<int32_t> cap = offer_fee_cap(w, t, player, seller);
      if (!o || !cap) return false;
      for (int k = 104; k < 115; ++k) {
        int32_t f = int32_t(float(o->fee_first) * (float(k) / 100.0f));
        if (*cap > 0 && f > *cap) f = *cap;
        if (f == seen) return true;
      }
      return false;
    };
    CHECK(reachable(a.tc, kDavies, kBayern, 368932) && reachable(b.tc, kB6, kB6Club, 115114));
    int counters = 0;
    for (const auto& x : r.answers) counters += x.outcome == 1;
    CHECK(counters >= 1);  // the club chances 65 and 71 give a counter on any draw for 65, on a miss for 71
  }

  // ---- 4. eligibility failures: no draw ----
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    const Xorshift128 r0 = rng;
    w.players[kDavies].w13c = (w.players[kDavies].w13c & ~0xFu) | 4;  // unsignable (state nibble 4)
    DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 2 && draws(r0, rng) == 0);
    for (const auto& a : r.answers) CHECK(a.outcome == 2 && !a.drew);
    CHECK(C(w, o.pc)->status == 2 && C(w, o.tc)->status == 2);
  }
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    const Xorshift128 r0 = rng;
    w.players[kDavies].w13c = (w.players[kDavies].w13c & ~0xFu) | 3;  // AnswerAgreesNibble3
    DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 2 && draws(r0, rng) == 0);
    for (const auto& a : r.answers) CHECK(a.outcome == 3 && !a.drew);
    (void)o;
  }
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    // AnswerGuard: a list-1 slot whose TeamContract lists Davies among its exchange players.
    Contract x;
    x.kind = kContractTeam;
    x.buyer = kBayern;
    x.subject = w.manager_club;
    x.player = 0;
    x.members = {kDavies};
    const uint16_t xid = register_contract(w.deals.station, x, 1);
    w.deals.lists[1].push_back(TrackerSlot{{Negotiation{{Round{xid, 1, d29, d31}}}}});
    const Xorshift128 r0 = rng;
    w.deals.agent_lists[1].clear();  // answer the PlayerContract alone
    DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 1 && r.answers[0].contract == o.pc && r.answers[0].outcome == 3 && draws(r0, rng) == 0);
  }
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    Negotiation n = w.deals.agent_lists[0][0];
    while (n.rounds.size() < 9) n.rounds.insert(n.rounds.begin(), n.rounds.front());  // rounds index (9 - 1) >> 1 = 4 > 3
    w.deals.agent_lists[0][0] = n;
    w.deals.agent_lists[1].clear();
    const Xorshift128 r0 = rng;
    DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 1 && r.answers[0].outcome == 2 && draws(r0, rng) == 0);
    (void)o;
  }

  // ---- 5. probability boundaries; 8. mixed answers; 10. no premature execution ----
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    M(w, o.pc)->end = make_date(2045, 8, 31);  // years far above ContractYearsLong: -100000, p = 0
    M(w, o.tc)->fee = 99999900;                // at or above the seller's cap: 10000, p = 100
    const auto pp = chance(w, t, o.pc, d31), pt = chance(w, t, o.tc, d31);
    CHECK(pp && *pp == 0);
    CHECK(pt && *pt == 100);
    const Xorshift128 r0 = rng;
    const uint32_t team_before = w.players[kDavies].team0;
    DealsReport r = day(w, t, d31, rng);
    CHECK(r.answers.size() == 2 && draws(r0, rng) == 2);
    if (r.answers.size() == 2) {
      CHECK(r.answers[0].outcome == 2 && r.answers[0].chance == 0 && r.answers[0].drew);  // p = 0: the draw is taken, never a hit
      CHECK(r.answers[1].outcome == 3 && r.answers[1].chance == 100);
    }
    const uint32_t b = *answer_round_deadline(w, d31);
    CHECK(b == d31);  // 31 August has event 5: the posted round's date is today
    for (uint16_t id : {o.pc, o.tc}) {
      bool found = false;
      for (const TrackerSlot& s : w.deals.lists[0])
        for (const Negotiation& n : s.negotiations)
          if (n.rounds.front().contract == id) {
            found = true;
            CHECK(n.rounds.size() == 2 && n.rounds[1].kind == 2 && n.rounds[1].date_a == d31 && n.rounds[1].date_b == b);
          }
      CHECK(found);
    }
    CHECK(C(w, o.pc)->status == 2 && C(w, o.tc)->status == 3);
    CHECK(w.players[kDavies].team0 == team_before && w.deals.queued.empty());  // nothing executed
    DealsReport rr;
    tracker_daily_step(w.deals, add_days(d31, 1), false, &rr);  // a refusal closes the slot the next day
    CHECK(w.deals.lists[0].empty());
  }
  {
    // Controlled fixture, no skip: both chances are 100 and the draw is 99 (the highest Below(100)), so both answers are 3 whatever the
    // RNG. Club p = 100 from the fee at the seller's cap; player p = 100 from this dump (Davies' base is 100, every other term 0); the
    // precondition is checked so a change in either fails here instead of silently skipping the path.
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    M(w, o.tc)->fee = 99999900;
    const auto pp = chance(w, t, o.pc, d31), pt = chance(w, t, o.tc, d31);
    CHECK(pp && *pp == 100);
    CHECK(pt && *pt == 100);
    Xorshift128 hit = rng_giving(99);
    const Xorshift128 r0 = hit;
    DealsReport r = day(w, t, d31, hit);
    CHECK(r.answers.size() == 2 && draws(r0, hit) == 2);
    for (const auto& a : r.answers) CHECK(a.outcome == 3 && a.chance == 100 && a.drew);
    CHECK(C(w, o.pc)->status == 3 && C(w, o.tc)->status == 3 && w.players[kDavies].team0 == kBayern && w.deals.queued.empty());
    for (uint16_t id : {o.pc, o.tc}) {  // the answer's round {kind 2, today, B} appended in the user tracker
      int found = 0;
      for (const TrackerSlot& s : w.deals.lists[0])
        for (const Negotiation& n : s.negotiations)
          if (n.rounds.front().contract == id) {
            ++found;
            CHECK(n.rounds.size() == 2 && n.rounds[1].contract == id && n.rounds[1].kind == 2 && n.rounds[1].date_a == d31 && n.rounds[1].date_b == d31);
          }
      CHECK(found == 1);
    }
    // Path E: the user's acceptance on 31 August (event 5: D = today) executes the agreed purchase at once (status 4, move, finance).
    w.date = d31;
    const int32_t fee = C(w, o.tc)->fee, wage = C(w, o.pc)->wage;
    const int64_t transfer0 = w.finance.transfer;
    const size_t ledger0 = w.finance.ledger.size();
    UserCommand acc;
    acc.id = kCmdAcceptPurchase;
    acc.contract_a = o.pc;
    acc.contract_b = o.tc;
    acc.slot = 0;
    Xorshift128 erng = rng_giving(0);
    DealsReport er;
    const CommandReport cr = run_user_command(w, t, acc, &er, &erng);
    for (const auto& s : cr.issues) std::printf("  path E issue: %s\n", s.c_str());
    CHECK(cr.result == CommandResult::Done && cr.executed && cr.activation == d31);
    CHECK(C(w, o.pc) && C(w, o.pc)->status == 4 && C(w, o.tc) && C(w, o.tc)->status == 4);
    CHECK(w.finance.last_fee == -fee && w.finance.transfer == transfer0 - fee);
    CHECK(w.finance.ledger.size() == ledger0 + 1 && w.finance.ledger.back().amount == -fee && w.finance.ledger.back().kind == 1);
    const Player& dv = w.players[kDavies];
    CHECK(dv.team0 == w.manager_club && dv.wage == wage);
    bool in_user = false, in_seller = false;
    for (const Team& tm : w.teams) {
      const bool has = std::find(tm.roster.begin(), tm.roster.end(), kDavies) != tm.roster.end();
      in_user = in_user || (has && tm.handle == w.manager_club);
      in_seller = in_seller || (has && tm.handle == kBayern);
    }
    CHECK(in_user && !in_seller);
  }

  // ---- U2c 4-8. The counter-offer: two draws in all, a new registered contract with the drawn fee, the round, no boundary, save / reload ----
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    w.deals.agent_lists[0].clear();  // the TeamContract alone
    const auto pt = chance(w, t, o.tc, d31);
    CHECK(pt && *pt >= 50 && *pt < 70);  // Davies' club chance is 65: a counter whatever the draw (hit -> (1.05, 1.15))
    if (pt) {
      Xorshift128 c = rng_giving(0);  // a hit
      const Xorshift128 r0 = c;
      Xorshift128 expect = c;
      std::vector<uint32_t> bounds;
      c.trace = &bounds;
      expect.below(100);
      const Contract offer = *C(w, o.tc);
      const int32_t fee = counter_scale(offer.fee_first, 1.05f, 1.15f, expect);
      const std::optional<int32_t> cap = offer_fee_cap(w, t, kDavies, kBayern);
      const int32_t want = cap && *cap > 0 && fee > *cap ? *cap : fee;
      std::vector<std::string> issues;
      const uint16_t next = w.deals.station.max_id + 1;
      DealsReport r = day(w, t, d31, c, &issues);
      c.trace = nullptr;
      CHECK(r.answers.size() == 1 && r.answers[0].outcome == 1 && r.answers[0].drew && draws(r0, c) == 2);
      CHECK((bounds == std::vector<uint32_t>{100, 11}));
      CHECK(!w.deals.first_unsupported.set() && issues.empty());
      CHECK(C(w, o.tc)->status == 1 && C(w, o.tc)->fee == offer.fee);  // the offer is untouched
      const Contract* k = nullptr;
      for (const TrackerSlot& s : w.deals.lists[0])
        for (const Negotiation& n : s.negotiations)
          if (n.rounds.front().contract == o.tc) {
            CHECK(n.rounds.size() == 2 && n.rounds[1].kind == 2 && n.rounds[1].date_a == d31 && n.rounds[1].date_b == d31);
            if (n.rounds.size() == 2) k = C(w, n.rounds[1].contract);
          }
      CHECK(k && k->id != o.tc && k->status == 1 && k->kind == kContractTeam);
      if (k) {
        CHECK(k->fee == want && k->fee_first == want);
        CHECK(k->buyer == offer.buyer && k->subject == offer.subject && k->player == offer.player && k->loan_date == offer.loan_date);
        CHECK(bool(k->resell) == bool(offer.resell) && bool(k->buyout) == bool(offer.buyout));
        std::printf("counter: offer %d -> %d (cap %d); id %u (next free %u)\n", offer.fee_first, k->fee, cap ? *cap : -1, k->id, next);
      }
      CHECK(day(w, t, add_days(d31, 1), c).answers.empty() && draws(r0, c) == 2);  // the counter is the user's to answer
      const WorldSave ws = load_world(save_career(w));  // U2c 8: no new state, the save holds it
      CHECK(save_career(ws.world) == save_career(w));
    }
  }

  // ---- 11 (Option A, user decision 2026-12-11). Unsupported boundaries across save / reload. U2c: a counter is no longer a boundary, and
  // the counter's own fail-closed branches (answer kind other than 0, the fee cap's tracker-entry branch) cannot be reached by the port's
  // offers (k is 0 for a first round; the chance needs the same cap before the draw), so only the unevaluable
  // negotiation remains: (a) the entry is not re-queued or evaluated again; (b) no further answer draws; (c) no duplicate answer records or posted
  // rounds and no deal; (d) first_unsupported survives the reload and a later unsupported event does not overwrite it; (e) the ordinary
  // tracker expiry still runs (slot closed after B, status 2, manager message 118). These effects lie beyond the recorded equivalence
  // boundary: they are not claimed to be the game's handling of that negotiation. ----
  {
    const bool counter = false;
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, &rng);
    w.deals.agent_lists[0].clear();  // the TeamContract alone
    const auto pt = chance(w, t, o.tc, d31);
    CHECK(pt && *pt > 0 && *pt < 100);
    // Unevaluable: a previous round whose contract is no longer registered (session 146: exchange players, the input before, are answered
    // now; an intended change of the fixture, not of the expectations).
    auto lose_previous = [&](Negotiation& n) { n.rounds.insert(n.rounds.begin(), Round{9999, 1, d29, d31}); };
    if (!counter) lose_previous(w.deals.agent_lists[1].front());
    Xorshift128 c = (pt && *pt >= 70) ? rng_giving(uint32_t(*pt)) : rng_giving(0);  // a counter (p >= 70 and a miss, or 50..69)
    const Xorshift128 r0 = c;
    std::vector<std::string> issues;
    const DealsReport r31 = day(w, t, d31, c, &issues);
    CHECK(r31.answers.size() == (counter ? 1u : 0u) && draws(r0, c) == (counter ? 1 : 0));
    if (counter) CHECK(r31.answers.size() == 1 && r31.answers[0].outcome == 1);
    CHECK(agent_lists_empty(w.deals) && C(w, o.tc)->status == 1);
    CHECK(w.deals.first_unsupported.contract == o.tc && w.deals.first_unsupported.date == d31);
    const auto rounds_of = [&](const World& x, uint16_t id) {
      size_t n = 0;
      for (const TrackerSlot& s : x.deals.lists[0])
        for (const Negotiation& g : s.negotiations)
          if (g.rounds.front().contract == id) n = g.rounds.size();
      return n;
    };
    CHECK(rounds_of(w, o.tc) == 1);  // nothing posted

    World v = load_world(save_career(w)).world;
    CHECK(save_career(v) == save_career(w));
    CHECK(v.deals.first_unsupported.contract == o.tc && v.deals.first_unsupported.date == d31);  // (d)
    CHECK(agent_lists_empty(v.deals));                                                          // (a)
    const Xorshift128 r1 = c;
    const uint32_t team_before = v.players[kDavies].team0;
    const uint32_t s1 = add_days(d31, 1);
    DealsReport tr;
    tracker_daily_step(v.deals, s1, false, &tr);  // (e) the ordinary expiry: B = 31 August has passed
    bool m118 = false;
    for (auto [m, a] : tr.manager_messages) m118 = m118 || (m == kManagerMsgSlotClosed && a == 0);
    CHECK(m118 && v.deals.lists[0].empty());
    CHECK(C(v, o.tc) == nullptr || C(v, o.tc)->status == 2);
    for (int i = 1; i <= 3; ++i) CHECK(day(v, t, add_days(d31, i), c).answers.empty());  // (a) (b) (c)
    CHECK(draws(r1, c) == 0);
    CHECK(v.deals.queued.empty() && v.players[kDavies].team0 == team_before);  // (c) no deal
    for (const Contract& x : v.deals.station.contracts) CHECK(x.status != 4 && x.status != 5);
    // (d) A later unsupported event (a crafted unevaluable entry on 2 September) is reported but does not move the boundary.
    Contract later;
    later.kind = kContractTeam;
    later.buyer = v.manager_club;
    later.subject = kB6Club;
    later.player = kB6;
    later.status = 1;
    const uint16_t lid = register_contract(v.deals.station, later, 1);
    const uint32_t s2 = add_days(d31, 2);
    v.deals.agent_lists[1].push_back(Negotiation{{Round{lid, 1, s2, s2}}});
    lose_previous(v.deals.agent_lists[1].back());
    std::vector<std::string> later_issues;
    CHECK(day(v, t, s2, c, &later_issues).answers.empty() && draws(r1, c) == 0 && !later_issues.empty());
    CHECK(v.deals.first_unsupported.contract == o.tc && v.deals.first_unsupported.date == d31);
  }

  // ---- U2d (docs/a7-path-u2d-criteria-2026-12-11.md section 3). The first answers on 31 August: Davies' player chance is 100 (yes on any
  // draw) and the club chance 65 (a counter on any draw), so the slot holds {offer, counter} and {PlayerContract, its yes round}. ----
  auto negotiation_of = [](const World& x, uint16_t first) -> const Negotiation* {
    for (const TrackerSlot& s : x.deals.lists[0])
      for (const Negotiation& g : s.negotiations)
        if (g.rounds.front().contract == first) return &g;
    return nullptr;
  };
  auto countered = [&](World& w, Offer& o, Xorshift128& rng) -> const Contract* {
    w = world98();
    o = submit(w, t, kDavies, kBayern, &rng);
    const auto pp = chance(w, t, o.pc, d31), pt = chance(w, t, o.tc, d31);
    CHECK(pp && *pp == 100 && pt && *pt >= 50 && *pt < 70);  // preconditions of the fixture (fails here, no silent skip)
    day(w, t, d31, rng);
    w.date = d31;
    const Negotiation* n = negotiation_of(w, o.tc);
    CHECK(n && n->rounds.size() == 2 && C(w, o.pc)->status == 3);
    return n && n->rounds.size() == 2 ? C(w, n->rounds[1].contract) : nullptr;
  };
  // 1. Accepting the counter: the confirm names the original ids; the answer works on each negotiation's last-round contract.
  {
    World w;
    Offer o;
    Xorshift128 rng = rng_giving(0);
    const Contract* k = countered(w, o, rng);
    CHECK(k && k->id != o.tc && k->status == 1);
    if (k) {
      const uint16_t kid = k->id;
      const int32_t kfee = k->fee, ofee = C(w, o.tc)->fee;
      const int64_t transfer0 = w.finance.transfer;
      UserCommand acc;
      acc.id = kCmdAcceptPurchase;
      acc.contract_a = o.tc;
      acc.contract_b = o.pc;
      acc.slot = 0;
      Xorshift128 erng = rng_giving(0);
      const CommandReport cr = run_user_command(w, t, acc, nullptr, &erng);
      for (const auto& s : cr.issues) std::printf("  accept-counter issue: %s\n", s.c_str());
      CHECK(cr.result == CommandResult::Done && cr.executed && cr.activation == d31);
      CHECK(C(w, kid) && C(w, kid)->status == 4 && C(w, o.pc)->status == 4);
      // The original offer is not charged (below) and its contract is unregistered with the deal (ContractStation_PostDeal_C 0x140F54DF0).
      CHECK(!C(w, o.tc) && kfee != ofee);
      CHECK(w.finance.transfer == transfer0 - kfee && w.finance.last_fee == -kfee && w.finance.ledger.back().amount == -kfee);
      CHECK(w.players[kDavies].team0 == w.manager_club);
      std::printf("accept counter: offer %d, counter %d charged\n", ofee, kfee);
    }
  }
  // 2-4, 7. The user's next offer between the offer and the counter: copies registered with status 1, rounds appended, answered at once
  // (31 August: B = today); the club misses (draw 99) at p >= 70 -> a second counter, capped by the first counter's fee; the player says
  // yes again; then the user accepts the second counter. Save / reload at each step.
  {
    World w;
    Offer o;
    Xorshift128 rng = rng_giving(0);
    const Contract* k1p = countered(w, o, rng);
    CHECK(k1p != nullptr);
    if (k1p) {
      const Contract k1 = *k1p, offer = *C(w, o.tc), pc1 = *C(w, o.pc);
      const int32_t fee2 = k1.fee_first - 1;
      // 6. fail closed: an unknown slot, and nothing changes.
      const auto bytes0 = save_career(w);
      ReOffer bad;
      bad.slot = 5;
      CHECK(run_user_reoffer(w, t, bad, nullptr, &rng).result == OfferReport::Result::Invalid && save_career(w) == bytes0);
      ReOffer ro;
      ro.slot = 0;
      ro.fee = fee2;
      Xorshift128 g = rng_giving(99);  // the TeamContract is answered first (draft order); its draw 99 misses any p < 100
      const Xorshift128 g0 = g;
      std::vector<uint32_t> bounds;
      g.trace = &bounds;
      DealsReport rr;
      const OfferReport rep = run_user_reoffer(w, t, ro, &rr, &g);
      g.trace = nullptr;
      for (const auto& s : rep.issues) std::printf("  re-offer issue: %s\n", s.c_str());
      CHECK(rep.result == OfferReport::Result::Done && rep.contracts.size() == 2 && rep.deadline == d31);
      CHECK(!w.deals.first_unsupported.set());
      if (rep.contracts.size() == 2) {
        const uint16_t t2 = rep.contracts[0], p2 = rep.contracts[1];
        const Contract *ct2 = C(w, t2), *cp2 = C(w, p2);
        CHECK(ct2 && ct2->kind == kContractTeam && ct2->fee == fee2 && ct2->fee_first == fee2 && ct2->subject == offer.subject &&
              ct2->player == offer.player && ct2->buyer == offer.buyer && !ct2->resell);  // U2e: the re-offer's new ResellOption is pruned
        CHECK(cp2 && cp2->kind == kContractPlayer && cp2->wage == pc1.wage && cp2->end == pc1.end && cp2->options == pc1.options &&
              cp2->status == 3);  // answered yes at once (p = 100)
        // Answers: TeamContract then PlayerContract, one Below(100) each, plus the counter's Below(11).
        CHECK(rr.answers.size() == 2 && rr.answers[0].contract == t2 && rr.answers[1].contract == p2);
        CHECK((bounds == std::vector<uint32_t>{100, 11, 100}) && draws(g0, g) == 3);
        const Negotiation* nt = negotiation_of(w, o.tc);
        const Negotiation* np = negotiation_of(w, o.pc);
        CHECK(nt && nt->rounds.size() == 4 && nt->rounds[2].contract == t2 && nt->rounds[2].kind == 1 && nt->rounds[2].date_a == d31 &&
              nt->rounds[3].kind == 2);
        CHECK(np && np->rounds.size() == 4 && np->rounds[2].contract == p2 && np->rounds[3].contract == p2 && np->rounds[3].kind == 2);
        if (rr.answers.size() == 2 && nt && nt->rounds.size() == 4) {
          // 3. The club chance is the first-round formula on the new fee (no previous-contract term); many: three rounds.
          std::vector<std::string> is;
          scout::DayCalendar cal(w, false, is);
          const ChanceContext ctx{w, t, cal, d31, is};
          const auto pt2 = club_accept_chance(ctx, *ct2);
          CHECK(pt2 && rr.answers[0].chance == *pt2 && *pt2 >= 70 && rr.answers[0].outcome == 1);
          // 4. The second counter: the draw on fee2, the offer-table cap, then the previous counter's terms when fee2 < k1 < draw.
          Xorshift128 e = g0;
          e.below(100);
          int32_t want = counter_scale(fee2, 1.05f, 1.15f, e);
          const auto cap = offer_fee_cap(w, t, kDavies, kBayern);
          if (cap && *cap > 0 && want > *cap) want = *cap;
          const bool capped = fee2 < k1.fee_first && k1.fee_first < want;
          if (capped) want = k1.fee_first;
          const Contract* k2 = C(w, nt->rounds[3].contract);
          CHECK(k2 && k2->id != t2 && k2->status == 1 && k2->fee_first == want && k2->fee == (capped ? k1.fee : want));
          CHECK(capped || (cap && *cap == k1.fee_first));  // fee2 x 1.04.. exceeds k1 unless k1 is the cap itself
          std::printf("second counter: offer %d, counter %d, re-offer %d -> %d (cap %d)\n", offer.fee_first, k1.fee_first, fee2,
                      k2 ? k2->fee : -1, cap ? *cap : -1);
          // 7. Save / reload holds every round and contract.
          const auto bytes = save_career(w);
          CHECK(save_career(load_world(bytes).world) == bytes);
          // The user accepts the second counter (path E on the last rounds): its fee is charged, the deal executes.
          const int64_t transfer0 = w.finance.transfer;
          const int32_t k2fee = k2 ? k2->fee : 0;
          const uint16_t k2id = k2 ? k2->id : kNoContract;
          UserCommand acc;
          acc.id = kCmdAcceptPurchase;
          acc.contract_a = o.tc;
          acc.contract_b = o.pc;
          acc.slot = 0;
          Xorshift128 erng = rng_giving(0);
          const CommandReport cr = run_user_command(w, t, acc, nullptr, &erng);
          CHECK(cr.result == CommandResult::Done && cr.executed && w.finance.transfer == transfer0 - k2fee);
          // Both negotiations keep only their last round's contract (ContractStation_PostDeal_C 0x140F54DF0).
          CHECK(!C(w, o.tc) && !C(w, k1.id) && !C(w, t2) && C(w, k2id) && C(w, k2id)->status == 4);
          CHECK(!C(w, o.pc) && C(w, p2) && C(w, p2)->status == 4);
          CHECK(w.players[kDavies].team0 == w.manager_club);
        }
      }
    }
  }
  // Probe 101 (session 115, outcome compatibility plus the exact draws at the re-offer): after the counter, the user re-offered fee
  // 405,826 with an appearance bonus of 40; the game answered inside the submit, TeamContract (draw 26) then PlayerContract (draw 67),
  // both 3, from the logged generator state c72248d4 000a367d 85ff3f8a 16051316. The world is the port's (the dump loader holds no
  // tracker), so the chances are the port's own: they must admit those outcomes.
  {
    World w;
    Offer o;
    Xorshift128 rng = rng_giving(0);
    if (countered(w, o, rng)) {
      Xorshift128 g;
      g.s = {0xc72248d4u, 0x000a367du, 0x85ff3f8au, 0x16051316u};
      Xorshift128 e = g;
      CHECK(e.below(100) == 26 && e.below(100) == 67);  // the generator model gives the game's two draws
      ReOffer ro;
      ro.slot = 0;
      ro.fee = 405826;
      ro.options = std::array<int32_t, 4>{40, 0, 0, 0};
      DealsReport rr;
      const OfferReport rep = run_user_reoffer(w, t, ro, &rr, &g);
      for (const auto& s : rep.issues) std::printf("  probe 101 re-offer issue: %s\n", s.c_str());
      CHECK(rep.result == OfferReport::Result::Done && rr.answers.size() == 2);
      if (rr.answers.size() == 2) {
        std::printf("probe 101 re-offer: club chance %d outcome %d, player chance %d outcome %d\n", rr.answers[0].chance,
                    rr.answers[0].outcome, rr.answers[1].chance, rr.answers[1].outcome);
        CHECK(C(w, rr.answers[0].contract)->kind == kContractTeam && C(w, rr.answers[1].contract)->kind == kContractPlayer);
        CHECK(rr.answers[0].outcome == 3 && rr.answers[1].outcome == 3 && draws(e, g) == 0);  // exactly the two draws, both yes
      }
    }
  }
  // 6. A re-offer while a round waits for the CPU (just submitted) changes nothing.
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    submit(w, t, kDavies, kBayern, &rng);
    const auto bytes0 = save_career(w);
    ReOffer ro;
    ro.fee = 1;
    const OfferReport rep = run_user_reoffer(w, t, ro, nullptr, &rng);
    CHECK(rep.result == OfferReport::Result::Unsupported && rep.contracts.empty() && save_career(w) == bytes0);
  }
  // 3. The option terms against the previous PlayerContract (ComAgent_PlayerOptionTerm): added -> f x (base + 10) / 10, kept -> 0,
  // removed -> -10, none before -> as the first round.
  {
    World w = world98();
    Contract pc, prev;
    pc.kind = prev.kind = kContractPlayer;
    pc.subject = prev.subject = kDavies;
    pc.options = {100, 0, 50, 0};
    prev.options = {0, 0, 50, 70};
    CHECK(option_term(w, 60, pc, 0, &prev) == 70 / 10 && option_term(w, 60, pc, 0) == 7);
    CHECK(option_term(w, 60, pc, 2, &prev) == 0 && option_term(w, 60, pc, 3, &prev) == -10 && option_term(w, 60, pc, 1, &prev) == 0);
  }

  // ---- 2. an answer due today is given inside the delivery, in post order (TeamContract, then PlayerContract) ----
  {
    World w = world98();
    Xorshift128 rng = rng_giving(0);
    const Offer o = submit(w, t, kDavies, kBayern, nullptr);
    w.deals.agent_lists = {};
    std::vector<Negotiation> posted;
    for (const TrackerSlot& s : w.deals.lists[0])
      for (Negotiation n : s.negotiations) { n.rounds.back().date_b = d29; posted.push_back(n); }
    const Xorshift128 r0 = rng;
    DealsReport r;
    std::vector<std::string> issues;
    for (const Negotiation& n : posted) deliver_negotiation(w, t, n, d29, &rng, &r, &issues);
    CHECK(r.answers.size() == 2 && r.answers[0].contract == o.tc && r.answers[1].contract == o.pc);
    int drew = 0;
    for (const auto& a : r.answers) drew += a.drew;
    CHECK(draws(r0, rng) == drew && agent_lists_empty(w.deals));
  }

  // ---- 11. save / resume: a save after the submit and on B - 1 gives the same answers and RNG as an uninterrupted run ----
  {
    World a = world98();
    Xorshift128 ra = rng_giving(37);
    submit(a, t, kDavies, kBayern, &ra);
    World b = load_world(save_career(a)).world;
    Xorshift128 rb = ra;
    CHECK(b.deals.agent_lists[0].size() == 1 && b.deals.agent_lists[1].size() == 1);
    day(a, t, d30, ra);
    World c = load_world(save_career(a)).world;  // B - 1
    Xorshift128 rc = ra;
    day(b, t, d30, rb);
    const DealsReport xa = day(a, t, d31, ra), xb = day(b, t, d31, rb), xc = day(c, t, d31, rc);
    CHECK(xa.answers.size() == 2 && xb.answers.size() == 2 && xc.answers.size() == 2);
    for (size_t i = 0; i < 2 && i < xa.answers.size() && i < xb.answers.size() && i < xc.answers.size(); ++i) {
      CHECK(xa.answers[i].outcome == xb.answers[i].outcome && xa.answers[i].outcome == xc.answers[i].outcome);
      CHECK(xa.answers[i].chance == xb.answers[i].chance && xa.answers[i].chance == xc.answers[i].chance);
    }
    CHECK(ra.s == rb.s && ra.s == rc.s);
    CHECK(save_career(a) == save_career(b) && save_career(a) == save_career(c));
    // A save after a mixed day: the next day's tracker closure is the same.
    World d = load_world(save_career(a)).world;
    DealsReport r1, r2;
    tracker_daily_step(a.deals, add_days(d31, 1), false, &r1);
    tracker_daily_step(d.deals, add_days(d31, 1), false, &r2);
    CHECK(save_career(a) == save_career(d));
  }

  // ---- U2e (docs/a7-path-u2e-criteria-2026-12-12.md): option presence and the counter's bonus option ----
  // 3.4: an offer without option k against a previous contract whose option k is fixed (the counter's added option) -> refusal; a non-fixed
  // one -> -10.
  {
    World w = world98();
    Contract pc, prev;
    pc.kind = prev.kind = kContractPlayer;
    pc.subject = prev.subject = kDavies;
    pc.options = {0, 0, 50, 0};
    prev.options = {40, 0, 50, 30};
    prev.option_fixed = {true, false, false, false};
    CHECK(option_term(w, 60, pc, 0, &prev) == kRefusalTerm && option_term(w, 60, pc, 3, &prev) == -10 && option_term(w, 60, pc, 2, &prev) == 0);
  }
  // 3.2: re-offer presence. A bonus given (40, kind 0) is registered alone; the next re-offer without option terms keeps it (copied with its
  // flag); a re-offer that sets it to 0 has none.
  {
    World w;
    Offer o;
    Xorshift128 rng = rng_giving(0);
    if (countered(w, o, rng)) {
      auto reoffer = [&](std::optional<std::array<int32_t, 4>> opts) -> const Contract* {
        ReOffer ro;
        ro.slot = 0;
        ro.options = opts;
        Xorshift128 g = rng_giving(0);  // every answer hits
        const OfferReport rep = run_user_reoffer(w, t, ro, nullptr, &g);
        for (const auto& s : rep.issues) std::printf("  u2e re-offer issue: %s\n", s.c_str());
        CHECK(rep.result == OfferReport::Result::Done && rep.contracts.size() == 2);
        return rep.contracts.size() == 2 ? C(w, rep.contracts[1]) : nullptr;
      };
      const Contract* a = reoffer(std::array<int32_t, 4>{40, 0, 0, 0});
      CHECK(a && a->options == (std::array<int32_t, 4>{40, 0, 0, 0}) && a->option_fixed == (std::array<bool, 4>{}));
      const Contract* b = reoffer(std::nullopt);
      CHECK(b && b->options == (std::array<int32_t, 4>{40, 0, 0, 0}));
      const Contract* c = reoffer(std::array<int32_t, 4>{0, 0, 0, 0});
      CHECK(c && c->options == (std::array<int32_t, 4>{}));
      CHECK(save_career(load_world(save_career(w)).world) == save_career(w));
    }
  }
  // 3.3: the counter's bonus option (sub_140F31280, flag != 0: a third round and a miss). The re-offer lowers the wage to 70 % (player
  // chance 90 < 100); the seed is searched on copies so that the player's draw (after the club's draw and counter draw) misses.
  {
    World base;
    Offer o;
    Xorshift128 r0 = rng_giving(0);
    if (countered(base, o, r0)) {
      const Contract pc1 = *C(base, o.pc);
      ReOffer ro;
      ro.slot = 0;
      ro.wage = int32_t(int64_t(pc1.wage) * 70 / 100);
      // The player's last-round contract after a re-offer from `w` with generator `g`, and the player's answer.
      auto run = [&](World& w, Xorshift128 g, const ReOffer& cmd, int& outcome, int& ch) -> const Contract* {
        DealsReport rr;
        const OfferReport rep = run_user_reoffer(w, t, cmd, &rr, &g);
        outcome = ch = -1;
        for (const auto& an : rr.answers)
          if (const Contract* x = C(w, an.contract); x && x->kind == kContractPlayer) { outcome = an.outcome; ch = an.chance; }
        const Negotiation* n = negotiation_of(w, o.pc);
        return rep.result == OfferReport::Result::Done && n ? C(w, n->rounds.back().contract) : nullptr;
      };
      Xorshift128 seed;
      bool found = false;
      for (uint32_t s4 = 1; s4 < 5000 && !found; ++s4) {
        World w = base;
        seed.s = {123456789u, 362436069u, 521288629u, s4};
        int out, ch;
        run(w, seed, ro, out, ch);
        found = out == 1;
      }
      CHECK(found);
      if (found) {
        // Added: the first lowest-chance candidate kind (0, 1, then 3 for registered position <= 3 else 2), value max(5, cvtt(wage x c)),
        // fixed; the draw range is (lo, hi) = (1.0, 1.0) for chance >= 70: the wage is unchanged.
        const Team* club = base.user_team();
        const int last = base.dev[kDavies].f[0] <= 3 ? 3 : 2;
        int kind = 0, low = renewal_option_chance(base, t.development, *club, kDavies, 0);
        for (int k : {1, last}) if (const int c = renewal_option_chance(base, t.development, *club, kDavies, k); low > c) { low = c; kind = k; }
        const std::array<float, 4> factor = {0.002f, 0.003f, 0.004f, 0.004f};
        const int32_t value = std::max<int32_t>(5, int32_t(float(*ro.wage) * factor[size_t(kind)]));
        World w = base;
        int out, ch;
        const Contract* k = run(w, seed, ro, out, ch);
        std::array<int32_t, 4> opts{};
        opts[size_t(kind)] = value;
        std::array<bool, 4> fixed{};
        fixed[size_t(kind)] = true;
        CHECK(out == 1 && ch == 90 && k && k->options == opts && k->option_fixed == fixed && k->wage == *ro.wage);
        std::printf("u2e counter: kind %d value %d (wage %d, chance %d)\n", kind, value, *ro.wage, low);
        CHECK(save_career(load_world(save_career(w)).world) == save_career(w));  // option_fixed survives save / load
        // Present on the offer: nothing added, the draw range is (lo2, hi2) = (1.05, 1.15).
        World w2 = base;
        ReOffer with = ro;
        with.wage = int32_t(int64_t(pc1.wage) * 60 / 100);  // the option raises the chance: 60 % gives 98, still a miss-able p >= 70
        std::array<int32_t, 4> given{};
        given[size_t(kind)] = 100;
        with.options = given;
        int out2 = -1, ch2 = -1;
        const Contract* k2 = nullptr;
        for (uint32_t s4 = 1; s4 < 5000 && out2 != 1; ++s4) {
          w2 = base;
          Xorshift128 g;
          g.s = {123456789u, 362436069u, 521288629u, s4};
          k2 = run(w2, g, with, out2, ch2);
        }
        CHECK(out2 == 1 && ch2 == 98 && k2 && k2->options == given && k2->option_fixed == (std::array<bool, 4>{}) &&
              k2->wage >= int32_t(float(*with.wage) * 1.05f) && k2->wage <= int32_t(float(*with.wage) * 1.15f));
        // 3.4 end to end: the user's next re-offer drops the fixed option -> the player's term is -100000: chance 0, refused.
        ReOffer drop;
        drop.slot = 0;
        drop.options = std::array<int32_t, 4>{};
        int out3 = -1, ch3 = -1;
        run(w, rng_giving(0), drop, out3, ch3);
        CHECK(out3 == 2 && ch3 == 0);
      }
    }
  }

  // ---- 11. An exchange player (session 146): the fee, the answer, the seller's contract for him, the user's yes, withdrawal, the end of the talks.
  {
    const World start = world98();
    const Team& own = *start.user_team();
    uint32_t ex = 0;
    int32_t ex_value = -1;
    uint32_t cheap = 0;  // the squad's least valued player: the offer is worth the same as one in cash
    int32_t cheap_value = INT32_MAX;
    for (uint32_t p : own.roster) {
      if (on_loan(start.players[p]) || (start.players[p].w13c & 0xF) >= 2) continue;
      const int32_t v = record_value(start, t.development.rating, p);
      if (v > ex_value) { ex = p; ex_value = v; }
      if (v < cheap_value) { cheap = p; cheap_value = v; }
    }
    CHECK(ex_value > 0 && cheap_value < 338470);
    const int32_t ex_wage = start.players[ex].wage;
    auto exchange_contract = [&](const World& w) -> const Contract* {
      const Negotiation* n = exchange_negotiation(w.deals, ex, kBayern);
      return n ? C(w, n->rounds.back().contract) : nullptr;
    };
    auto agreed = [&](World& w, Xorshift128& rng) {  // offered on 29 August, answered yes on 31 August
      const Offer o = submit(w, t, kDavies, kBayern, &rng, nullptr, ex);
      day(w, t, d31, rng);
      w.date = d31;
      return o;
    };
    {
      World w = start;
      Xorshift128 rng = rng_giving(0);
      const Offer o = submit(w, t, kDavies, kBayern, &rng, nullptr, ex);
      const Contract* tc = C(w, o.tc);
      CHECK(tc && tc->members == std::vector<uint64_t>{ex} && tc->fee_first == 338470 && tc->fee == std::max(0, 338470 - ex_value));
      const auto with = chance(w, t, o.tc, d31);
      M(w, o.tc)->members.clear();
      const auto without = chance(w, t, o.tc, d31);
      M(w, o.tc)->members = {ex};
      std::printf("exchange player %u: value %d, wage %d; club chance %d, at the same cash fee without him %d\n", ex, ex_value, ex_wage, with.value_or(-1), without.value_or(-1));
      CHECK(with && without && *with > *without);
      const Xorshift128 r0 = rng;
      const DealsReport r = day(w, t, d31, rng);
      CHECK(r.answers.size() == 2 && r.answers[0].outcome == 3 && r.answers[1].outcome == 3);
      CHECK(draws(r0, rng) == 3);  // two answers and the length of his contract
      const Contract* xc = exchange_contract(w);
      CHECK(xc && xc->status == 3 && xc->buyer == kBayern && xc->end != kDateInvalid && xc->wage == setup_player_wage(w, t.development, ex, kBayern));
      CHECK(w.deals.lists[0].size() == 1 && w.deals.lists[0][0].negotiations.size() == 2);  // not in the user's slot yet

      // The user's yes on 31 August (a window end: executed at once): both players move, his wage by the contract, the ledger's kind 8.
      w.date = d31;
      const int32_t budget = w.finance.transfer, end_year = xc ? date_year(xc->end) : 0, wage = xc ? xc->wage : 0;
      UserCommand yes;
      yes.id = kCmdAcceptPurchase;
      yes.contract_a = o.pc;
      yes.contract_b = o.tc;
      const ValidatedCommand v = run_validated_command(w, t, yes, nullptr, &rng);
      for (const auto& s : v.report.issues) std::printf("  accept: %s\n", s.c_str());
      CHECK(v.kind == ValidatedCommand::Kind::Validated && v.report.result == CommandResult::Done && v.report.executed);
      CHECK(w.players[kDavies].team0 == w.manager_club && w.players[ex].team0 == kBayern);
      CHECK(w.players[ex].contract_year == end_year && w.players[ex].wage == wage);
      CHECK(w.finance.transfer == budget - std::max(0, 338470 - ex_value) && !w.finance.ledger.empty() && w.finance.ledger.back().kind == 8);
      CHECK(std::none_of(w.finance.pending.begin(), w.finance.pending.end(), [&](const auto& e) { return uint32_t(e.ref) == ex && e.ref >> 32; }));
      const auto& roster = w.user_team()->roster;
      CHECK(roster.size() == own.roster.size() && std::find(roster.begin(), roster.end(), ex) == roster.end());
    }
    {  // a club that is not convinced refuses: no counter to an offer with an exchange player
      World w = start;
      Xorshift128 rng = rng_giving(99);
      const Offer o = submit(w, t, kDavies, kBayern, &rng, nullptr, cheap), cash = submit(w, t, kDavies, kBayern, &rng);
      CHECK(C(w, o.tc)->fee == 338470 - cheap_value && chance(w, t, o.tc, d31) == chance(w, t, cash.tc, d31));
      w.deals.agent_lists[0].clear();  // the two TeamContracts, both a miss at 50 or more
      const DealsReport r = day(w, t, d31, rng);
      CHECK(r.answers.size() == 2 && r.answers[0].chance >= 50 && r.answers[0].chance < 100);
      CHECK(r.answers.size() == 2 && r.answers[0].outcome == 2 && r.answers[1].outcome == 1);
      CHECK(!exchange_negotiation(w.deals, cheap, kBayern));
    }
    {  // taken out of the next offer: his contract with the seller ends; kept: it stays
      for (const bool keep : {true, false}) {
        World w = start;
        Xorshift128 rng = rng_giving(0);
        agreed(w, rng);
        CHECK(exchange_contract(w));
        ReOffer again;
        if (!keep) again.exchange = kNoExchange;
        again.fee = 338470;
        rng = rng_giving(0);
        const OfferReport rep = run_user_reoffer(w, t, again, nullptr, &rng);
        CHECK(rep.result == OfferReport::Result::Done && rep.contracts.size() == 2);
        const Contract* tc = rep.contracts.empty() ? nullptr : C(w, rep.contracts[0]);
        CHECK(tc && tc->fee == (keep ? std::max(0, 338470 - ex_value) : 338470) && tc->members.size() == (keep ? 1u : 0u));
        CHECK(tc && tc->status == (keep ? 3 : 1));  // yes; without him the club counters
        const auto& cs = w.deals.station.contracts;
        const bool registered = std::any_of(cs.begin(), cs.end(), [&](const Contract& c) { return c.kind == kContractPlayer && c.subject == ex; });
        CHECK(registered == keep && (exchange_contract(w) != nullptr) == keep);
      }
    }
    {  // a fee above the release fee (657,599): the first fee as typed, the fee to pay is the release fee (0x140BA07B0)
      World w = start;
      Xorshift128 rng = rng_giving(0);
      submit(w, t, kDavies, kBayern, &rng);
      day(w, t, d31, rng);
      w.date = d31;
      ReOffer more;
      more.fee = 900000;
      const OfferReport rep = run_user_reoffer(w, t, more, nullptr, &rng);
      const Contract* tc = rep.contracts.empty() ? nullptr : C(w, rep.contracts[0]);
      CHECK(tc && tc->fee_first == 900000 && tc->fee == 657599);
    }
    {  // the talks end: his contract goes with the TeamContract
      World w = start;
      Xorshift128 rng = rng_giving(0);
      agreed(w, rng);
      CHECK(exchange_contract(w));
      close_slot(w.deals, 0, 0, true, d31);
      CHECK(!exchange_contract(w) && w.deals.station.contracts.empty() && w.deals.agent_posted.empty());
    }
    {  // not a player of the user club; an exchange player on a loan offer (the game's offer menu, UI_OfferEditor_BuildItems, has no such item)
      World w = start;
      UserCommand c;
      c.id = kCmdOfferTransfer; c.player = kDavies; c.player_id = kDaviesId; c.buyer = w.manager_club; c.seller = kBayern; c.exchange = kB6;
      CHECK(run_user_command(w, t, c).result == CommandResult::Invalid);
      c.id = kCmdOfferLoan; c.exchange = ex;
      CHECK(run_user_command(w, t, c).result == CommandResult::Invalid && w.deals.station.contracts.empty());
      // what the list of the offer screen says: nothing against him, no words for a stranger, and the game's own for the rest
      const auto texts = [&](uint32_t player) { return exchange_refusal(w, player).texts; };
      CHECK(!exchange_refusal(w, uint32_t(ex)).why && exchange_refusal(w, kB6).why && texts(kB6).empty());
      w.deals.entry_state[uint32_t(ex)] = 2;
      CHECK((texts(uint32_t(ex)) == std::vector<uint32_t>{2031698, 17891615}));
      w.deals.entry_state[uint32_t(ex)] = 3;
      CHECK(texts(uint32_t(ex)) == std::vector<uint32_t>{18154045});
      w.deals.entry_state.erase(uint32_t(ex));
      w.players[ex].w13c |= 0x30;
      CHECK(texts(uint32_t(ex)) == std::vector<uint32_t>{17891422});
    }
  }

  std::printf("%s (%d failures)\n", fails ? "FAILED" : "ok", fails);
  return fails ? 1 : 0;
}
