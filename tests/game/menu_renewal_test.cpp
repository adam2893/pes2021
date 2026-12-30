// The user's menu renewal (docs/a7-menu-renewal-criteria-2026-12-21.md; FINDINGS "Session 142" / "Session 143"). Pure rules first: answer
// kind 2 and its counter factors (assembly session 143). Then the runtime comparison: on the EditData dumps taken at the player's answer
// (probe 110 dump 1, probe 111 dump 3, both 29 June 2022), a renewal contract with the logged terms gets the logged chance and score.
// Then the command flow on the probe 110 dump (submit 0x14, the answer, accept 4, refusal and its lockout) and on the probe 111 dump (the
// counter, the re-offer after it, the accept). Needs PES_DATA and PES_PRIVATE for the dumps (skips with 77).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/messages.h"
#include "ml/offer_sheet.h"
#include "ml/career_values.h"
#include "ml/accept_chance.h"
#include "ml/date.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/day_calendar.h"

#include "season_awards_of.h"

using namespace pes;
using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
// An RNG whose next Below(100) is v.
static Xorshift128 rng_giving(uint32_t v) {
  for (uint32_t s = 1;; ++s) {
    Xorshift128 r;
    r.s = {123456789u, 362436069u, 521288629u, s};
    Xorshift128 c = r;
    if (c.below(100) == v) return r;
  }
}
static bool eq(std::optional<CounterFactors> f, float lo, float hi, float lo2, float hi2) {
  return f && f->lo == lo && f->hi == hi && f->flag && f->lo2 == lo2 && f->hi2 == hi2;
}

// Probe terms (run110.log / run111.log: payload +0 player, +8 end, +0xC wage, +0x10 release fee).
// `entry`: the current contract's release fee (the tracker entry's payload +0x10, the asking price the offer-value term caps with): the
// user's screen before the renewal (12,500 yen a unit; probe 111: Van Dijk 13.3bn, Salah 16.65bn). Gomez's was not noted: 0.
struct Logged { uint32_t player; int32_t wage, value; int chance, score; int32_t entry; };
constexpr uint32_t kEnd2027 = 0x1F0807EBu;  // 31/8/2027
constexpr Logged kGomez{0x127, 0x967C, 0x82D4C, 0, 79, 0}, kVanDijk{0x128, 0x30F80, 0x153D80, 80, 131, 1064000},
                 kSalah{0x12E, 0x1D19B, 0x1CEE3F, 70, 126, 1332000};

static void add_entry(World& w, uint32_t player, int32_t value);
static uint16_t register_logged(World& w, const Logged& l) {
  add_entry(w, l.player, l.entry);
  Contract c;
  c.kind = kContractPlayer;
  c.subject = l.player;
  c.buyer = w.manager_club;
  c.end = kEnd2027;
  c.wage = l.wage;
  c.offer_value = l.value;
  return register_contract(w.deals.station, c, 1);
}
static void compare(const World& w, const MlTables& t, uint16_t id, const Logged& l, const char* name) {
  const Contract* c = find_contract(w.deals.station, id);
  std::vector<std::string> issues;
  scout::DayCalendar cal(w, false, issues);
  const ChanceContext ctx{w, t, cal, w.date, issues};
  const std::optional<int> p = c ? player_accept_chance(ctx, *c) : std::nullopt;
  const std::optional<int> s = c ? negotiation_renewal_score(w, t, *c) : std::nullopt;
  std::printf("%s: chance %d (game %d), score %d (game %d)\n", name, p ? *p : -1, l.chance, s ? *s : -9999, l.score);
  if (c) {
    const auto b = renewal_accept_base(ctx, *c, nullptr);
    const auto wt = renewal_wage_term(ctx, *c);
    const auto ov = b ? offer_value_term(ctx, *b, *c) : std::nullopt;
    std::printf("  base %d wage %d years %d offer-value %d\n", b ? *b : -1, wt ? *wt : -1, renewal_years_term(w, l.player, c->end, w.date), ov ? *ov : -1);
  }
  for (const auto& i : issues) std::printf("  issue: %s\n", i.c_str());
  CHECK(c && is_user_renewal(w, *c));
  CHECK(s && *s == l.score);
  CHECK(p && *p == l.chance);
}
// The tracker entry the creator needs (a dump does not hold the tracker): the player's current contract.
static void add_entry(World& w, uint32_t player, int32_t value) {
  Contract cur;
  cur.kind = kContractPlayer;
  cur.subject = player;
  cur.buyer = w.manager_club;
  cur.end = contract_date(w.players[player]);
  cur.wage = w.players[player].wage;
  cur.offer_value = value;
  const uint16_t id = register_contract(w.deals.station, cur, 5);
  w.deals.entries.push_back(reference(*find_contract(w.deals.station, id)));
  w.deals.entries_known = true;
}
static CommandReport offer(World& w, const MlTables& t, uint32_t player, int32_t wage, Xorshift128& rng, DealsReport* r = nullptr) {
  UserCommand cmd;
  cmd.id = kCmdRenewalOffer;
  cmd.player = player;
  cmd.wage = wage;
  return run_user_command(w, t, cmd, r, &rng);
}
static size_t slot_of(const World& w, uint16_t id) {
  for (size_t i = 0; i < w.deals.lists[2].size(); ++i)
    for (const Negotiation& n : w.deals.lists[2][i].negotiations)
      for (const Round& rd : n.rounds) if (rd.contract == id) return i;
  return size_t(-1);
}
static const Negotiation* renewal_of(const World& w, uint16_t id) {
  for (const TrackerSlot& s : w.deals.lists[2])
    for (const Negotiation& n : s.negotiations)
      for (const Round& rd : n.rounds) if (rd.contract == id) return &n;
  return nullptr;
}

int main() {
  // ---- pure rules: AnswerFromChance kind 2 (threshold 80, 70 below score -20) ----
  CHECK(answer_from_chance(2, false, 0, false, 79) == 2);    // Gomez: chance 0, miss -> refused
  CHECK(answer_from_chance(2, true, 80, false, 131) == 0);   // Van Dijk: 80, hit -> yes
  CHECK(answer_from_chance(2, true, 70, false, 126) == 1);   // Salah: 70, hit -> counter
  CHECK(answer_from_chance(2, false, 80, false, 0) == 1);    // a miss at 80 -> the counter step
  CHECK(answer_from_chance(2, true, 79, false, -20) == 1 && answer_from_chance(2, true, 70, false, -21) == 0);
  CHECK(answer_from_chance(2, false, 69, true, -21) == 2);
  // ---- the counter's factors for answer kind 2 (assembly 0x140F296D2..0x140F297B2) ----
  CHECK(eq(counter_factors(false, 2, 80, true, false, 21), 1.0f, 1.0f, 1.05f, 1.15f));
  CHECK(eq(counter_factors(false, 2, 79, true, false, 21), 1.3f, 1.7f, 1.15f, 1.4f));
  CHECK(eq(counter_factors(false, 2, 70, true, false, 126), 1.3f, 1.7f, 1.15f, 1.4f));  // Salah's row
  CHECK(eq(counter_factors(false, 2, 80, false, true, 20), 1.0f, 1.0f, 1.05f, 1.15f));
  CHECK(eq(counter_factors(false, 2, 79, false, true, -20), 1.3f, 1.7f, 1.3f, 2.0f));
  CHECK(eq(counter_factors(false, 2, 70, false, false, -21), 1.0f, 1.0f, 1.15f, 1.4f));
  CHECK(eq(counter_factors(false, 2, 69, false, false, -21), 1.3f, 1.7f, 1.3f, 2.0f));
  CHECK(!counter_factors(true, 2, 50, false, false, 0));  // team kind 2 stays uncovered

  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: pure checks only, %d failures; skipped\n", fails); return fails ? 1 : 77; }
  const auto d110 = slurp(std::string(priv) + "/probe110/out/edit110_1.bin");
  const auto d111 = slurp(std::string(priv) + "/probe111/out/edit111_3.bin");
  if (d110.empty() || d111.empty()) { std::printf("probe 110 / 111 dumps missing: skipped\n"); return fails ? 1 : 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const uint32_t d29 = make_date(2022, 6, 29);

  // ---- runtime comparison: the chance and score at the answer (29/6) ----
  {
    World w = platform::load_ml_world(d110);
    CHECK(w.date == d29);
    add_season_awards(w, t.competitions);  // Van Dijk is the English league's best player of 2021/22: 0.10 more in the wage factor
    compare(w, t, register_logged(w, kGomez), kGomez, "probe 110 Gomez");
    compare(w, t, register_logged(w, kVanDijk), kVanDijk, "probe 110 Van Dijk");
  }
  {
    World w = platform::load_ml_world(d111);
    CHECK(w.date == d29);
    add_season_awards(w, t.competitions);
    compare(w, t, register_logged(w, kSalah), kSalah, "probe 111 Salah");
  }

  // ---- the command flow (behavioural: offers made on the dump's day, so answered three days later) ----
  {
    World w = platform::load_ml_world(d110);
    Xorshift128 rng = rng_giving(0);
    {  // no tracker entries known: fails closed, nothing registered
      const size_t before = w.deals.station.contracts.size();
      const CommandReport rep = offer(w, t, kVanDijk.player, kVanDijk.wage, rng);
      CHECK(rep.result == CommandResult::Unsupported && w.deals.station.contracts.size() == before && w.deals.lists[2].empty());
    }
    add_entry(w, kVanDijk.player, kVanDijk.entry);
    add_entry(w, kGomez.player, kGomez.entry);
    {  // the offer screen as it opens stands for the offer without any terms
      World x = w, y = w;
      UserCommand c;
      c.id = kCmdRenewalOffer;
      c.player = kVanDijk.player;
      Xorshift128 rx = rng, ry = rng;
      const CommandReport plain = run_user_command(x, t, c, nullptr, &rx);
      std::string why;
      const std::optional<OfferSheet> s = open_offer(y, t, c, why);
      CHECK(s && s->rows.size() == 6 && s->mode == OfferSheet::Mode::renew && !s->draft.club && s->row(OfferItem::clean_sheet) && !s->row(OfferItem::goal));
      if (s) static_cast<OfferTerms&>(c) = offer_terms(y, t, *s);
      const CommandReport sent = run_user_command(y, t, c, nullptr, &ry);
      CHECK(plain.result == CommandResult::Done && sent.result == CommandResult::Done && plain.contracts.size() == 1 && sent.contracts.size() == 1);
      const Contract *a = find_contract(x.deals.station, plain.contracts.at(0)), *b = find_contract(y.deals.station, sent.contracts.at(0));
      CHECK(a && b && a->wage == b->wage && a->end == b->end && a->offer_value == b->offer_value && a->options == b->options);
    }
    const CommandReport a = offer(w, t, kVanDijk.player, kVanDijk.wage, rng);
    CHECK(a.result == CommandResult::Done && a.contracts.size() == 1);
    const uint16_t dj = a.contracts.empty() ? kNoContract : a.contracts[0];
    const Negotiation* n = renewal_of(w, dj);
    CHECK(n && n->rounds.size() == 1 && n->rounds[0].kind == 1 && n->rounds[0].date_a == d29);
    const uint32_t due = n ? n->rounds[0].date_b : kDateInvalid;
    CHECK(due == make_date(2022, 7, 2));  // offer day + 3 (probes 109-111)
    const CommandReport g = offer(w, t, kGomez.player, kGomez.wage, rng);
    CHECK(g.result == CommandResult::Done);
    const uint16_t gm = g.contracts.empty() ? kNoContract : g.contracts[0];
    // The answers on the due day: Van Dijk drawn 0 (a hit), Gomez drawn 0 too (p = 0: a miss).
    w.date = due;
    DealsReport r;
    std::vector<std::string> issues;
    send_due_negotiations(w, t, due, rng, &r, &issues);
    for (const auto& i : issues) std::printf("  answer issue: %s\n", i.c_str());
    CHECK(r.answers.size() == 2);
    for (const auto& ans : r.answers) std::printf("answer: contract %u outcome %u chance %d drew %d\n", ans.contract, ans.outcome, ans.chance, ans.drew);
    const Contract* cd = find_contract(w.deals.station, dj);
    const Contract* cg = find_contract(w.deals.station, gm);
    CHECK(cg && cg->status == 2);  // refused
    n = renewal_of(w, dj);
    if (cd && cd->status == 3) {   // agreed: a kind-2 round to the next contract window end, then the accept
      CHECK(n && n->rounds.size() == 2 && n->rounds[1].kind == 2 && n->rounds[1].date_b == make_date(2022, 8, 31));
      {  // Another offer although he agreed, on a copy: a third round; the terms he agreed to are the previous ones, so the base is 100.
        World w2 = w;
        Xorshift128 rng2 = rng;
        ReOffer less;
        less.list = 2;
        less.slot = slot_of(w2, dj);
        less.wage = kVanDijk.wage + 100;
        const OfferReport rr = run_user_reoffer(w2, t, less, nullptr, &rng2);
        CHECK(rr.result == OfferReport::Result::Done && rr.contracts.size() == 1);
        const uint16_t rid = rr.contracts.empty() ? kNoContract : rr.contracts[0];
        const Negotiation* n2 = renewal_of(w2, rid);
        const Contract* rc = find_contract(w2.deals.station, rid);
        CHECK(n2 && n2->rounds.size() == 3 && n2->rounds[1].contract == dj && n2->rounds[2].kind == 1 && rc && rc->status == 1 && rc->wage == less.wage);
        CHECK(run_user_reoffer(w2, t, less, nullptr, &rng2).result == OfferReport::Result::Unsupported);   // while it waits, no further one
        w2.date = n2 ? n2->rounds[2].date_b : w2.date;
        DealsReport r2;
        std::vector<std::string> is2;
        send_due_negotiations(w2, t, w2.date, rng2, &r2, &is2);
        CHECK(is2.empty() && r2.answers.size() == 1 && r2.answers[0].drew);
      }
      UserCommand acc;
      acc.id = kCmdAcceptRenewal;
      acc.contract_a = dj;
      w.messages.assign(4, new_message(0xFF));
      const CommandReport ar = run_user_command(w, t, acc, nullptr, &rng);
      CHECK(ar.result == CommandResult::Done);
      CHECK(w.messages[0].id == msg::kRenewalAccepted && uint32_t(w.messages[0].a) == kVanDijk.player && w.messages[0].w28 == 0);
      CHECK(w.messages[1].id == msg::kRenewalSigned && w.messages[2].id == 0xFF);
      CHECK(cd->status == 4 && w.players[kVanDijk.player].wage == kVanDijk.wage && w.players[kVanDijk.player].contract_year == 2027);
    } else {
      std::printf("Van Dijk not agreed (status %d): the accept step is not exercised\n", cd ? int(cd->status) : -1);
      CHECK(false);
    }
    // A second renewal for the refused player: the menu offers none (probe 110): invalid, nothing changed, as a first offer or a re-offer.
    const size_t before = w.deals.station.contracts.size();
    CHECK(offer(w, t, kGomez.player, kGomez.wage, rng).result == CommandResult::Invalid && w.deals.station.contracts.size() == before);
    ReOffer ro;
    ro.list = 2;
    ro.slot = slot_of(w, gm);
    ro.wage = kGomez.wage * 2;
    CHECK(run_user_reoffer(w, t, ro, nullptr, &rng).result == OfferReport::Result::Invalid && w.deals.station.contracts.size() == before);
    // An accept of a refused contract is invalid.
    UserCommand bad;
    bad.id = kCmdAcceptRenewal;
    bad.contract_a = gm;
    CHECK(run_user_command(w, t, bad, nullptr, &rng).result == CommandResult::Invalid);
  }

  // ---- the counter (probe 111's Salah terms) and its accept ----
  {
    World w = platform::load_ml_world(d111);
    add_entry(w, kSalah.player, kSalah.entry);
    Xorshift128 rng = rng_giving(0);
    const CommandReport s = offer(w, t, kSalah.player, kSalah.wage, rng);
    CHECK(s.result == CommandResult::Done);
    const uint16_t id = s.contracts.empty() ? kNoContract : s.contracts[0];
    const uint32_t due = make_date(2022, 7, 2);
    w.date = due;
    DealsReport r;
    std::vector<std::string> issues;
    send_due_negotiations(w, t, due, rng, &r, &issues);
    for (const auto& i : issues) std::printf("  answer issue: %s\n", i.c_str());
    CHECK(r.answers.size() == 1);
    if (!r.answers.empty()) std::printf("Salah: outcome %u chance %d\n", r.answers[0].outcome, r.answers[0].chance);
    const Negotiation* n = renewal_of(w, id);
    if (!r.answers.empty() && r.answers[0].outcome == 1 && n && n->rounds.size() == 2) {
      const Round& cr = n->rounds[1];
      const Contract* ctr = find_contract(w.deals.station, cr.contract);
      CHECK(cr.kind == 2 && cr.date_b == make_date(2022, 8, 31) && ctr && ctr->status == 1 && ctr->id != id);
      if (ctr) {
        std::printf("Salah counter: wage %d options %d %d %d %d\n", ctr->wage, ctr->options[0], ctr->options[1], ctr->options[2], ctr->options[3]);
        // The bonus option is added (none in the offer), so the wage draw uses (lo, hi) = (1.3, 1.7) (probe 111: x1.3, the draw 0 of 40;
        // this generator's second value is not controlled).
        CHECK(ctr->wage >= int32_t(float(kSalah.wage) * 1.3f) && ctr->wage <= int32_t(float(kSalah.wage) * 1.69f));
        CHECK(ctr->options[0] == int32_t(float(kSalah.wage) * 0.002f));  // 238, the Appearance Bonus the user saw
        {  // The re-offer after the counter (session 144; SubmitReOffer's list-2 case: round kind 1), on a copy of the World.
          World w2 = w;
          Xorshift128 rng2 = rng;
          ReOffer ro;
          ro.list = 2;
          ro.slot = slot_of(w2, ctr->id);
          ro.wage = kSalah.wage;
          const OfferReport rr = run_user_reoffer(w2, t, ro, nullptr, &rng2);
          for (const auto& i : rr.issues) std::printf("  re-offer issue: %s\n", i.c_str());
          CHECK(rr.result == OfferReport::Result::Done && rr.contracts.size() == 1);
          const uint16_t rid = rr.contracts.empty() ? kNoContract : rr.contracts[0];
          const Negotiation* n2 = renewal_of(w2, rid);
          const Contract* rc = find_contract(w2.deals.station, rid);
          CHECK(n2 && n2->rounds.size() == 3 && n2->rounds[2].kind == 1 && n2->rounds[2].date_a == due && n2->rounds[2].date_b == make_date(2022, 7, 5));
          CHECK(rc && rc->status == 1 && rc->wage == kSalah.wage && rc->options[0] == ctr->options[0]);  // the counter's option is copied
          // While the user's round waits, no further re-offer.
          CHECK(run_user_reoffer(w2, t, ro, nullptr, &rng2).result == OfferReport::Result::Unsupported);
          // Its answer: the previous round's contract (the counter) is registered with another id -> base 100 (ComAgent_RenewalAcceptBase).
          w2.date = make_date(2022, 7, 5);
          DealsReport r2;
          std::vector<std::string> is2;
          send_due_negotiations(w2, t, w2.date, rng2, &r2, &is2);
          for (const auto& i : is2) std::printf("  re-offer answer issue: %s\n", i.c_str());
          CHECK(r2.answers.size() == 1);
          if (!r2.answers.empty()) std::printf("Salah re-offer: outcome %u chance %d\n", r2.answers[0].outcome, r2.answers[0].chance);
        }
        UserCommand acc;
        acc.id = kCmdAcceptRenewal;
        acc.contract_a = ctr->id;
        const int32_t counter_wage = ctr->wage;
        CHECK(run_user_command(w, t, acc, nullptr, &rng).result == CommandResult::Done);
        CHECK(w.players[kSalah.player].wage == counter_wage);
      }
    } else {
      std::printf("Salah: no counter at this World's chance (the offer is answered on 2/7, not the probe's 29/6)\n");
    }
  }
  std::printf("%d failures\n", fails);
  return fails ? 1 : 0;
}
