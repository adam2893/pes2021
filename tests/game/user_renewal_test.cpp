// A7 stage 2b, game vectors (docs/a7-renewals-criteria-2026-12-08.md section 5, "Game vectors first"). Needs PES_DATA and PES_PRIVATE
// (skips with 77 otherwise; the gates must report the skip).
//   V1 creator draws [game]: probe 95 dump edit95_create.bin (1 January 2023) with the xorshift states of run95.log (B95_RNG_CREATE /
//      B95_RNG_COMMIT, four requests in log order p296 p302 p303 p14051): the creator takes 5, 4, 4, 4 draws and ends on each COMMIT state.
//   V2 score and selection [game]: the 7 candidates of probe 95 give requested p296 p302 p303 p14051 and not p17200 p960 p12430, counts
//      (4, 3); probe 51 dump 2 (edit51_2.bin): 5 candidates, requested p302 p14051, counts (2, 3). Six independent selection checks.
//   V3 end dates [game]: p302 2028-08-31, p14051 2024-08-31 (probe 51), p296 2025-08-31 (probe 97; same anchor in the probe 95 dump).
//   V4 run_day wiring: the step from 31 December to 1 January with MlOptions::user_renewals makes the same four requests. The dump was taken
//      inside that step, after the players had become a year older (17,289 of 17,289 against probe 51's dump of 19 December).
// The scores are printed (FINDINGS).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "ml/user_renewal.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "scout/club_plan.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static std::vector<std::array<uint32_t, 4>> states(const std::string& log, const std::string& tag) {
  std::vector<std::array<uint32_t, 4>> out;
  std::ifstream f(log);
  for (std::string l; std::getline(f, l);) {
    if (l.rfind(tag, 0) != 0) continue;
    std::istringstream is(l.substr(tag.size()));
    std::array<uint32_t, 4> s{};
    for (auto& x : s) { std::string h; is >> h; x = uint32_t(std::stoul(h, nullptr, 16)); }
    out.push_back(s);
  }
  return out;
}

static void print_date(const char* what, uint32_t d) { std::printf("%s %04d-%02d-%02d\n", what, date_year(d), date_month(d), date_day(d)); }

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string p95 = std::string(priv) + "/probe95/", p51 = std::string(priv) + "/probe51/";
  const auto d95 = slurp(p95 + "edit95_create.bin"), d51 = slurp(p51 + "edit51_2.bin");
  if (d95.empty() || d51.empty()) { std::printf("probe 95 / 51 files missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.development.rating.complete());
  const World w95 = platform::load_ml_world(d95), w51 = platform::load_ml_world(d51);
  CHECK(w95.date == make_date(2023, 1, 1) && w51.date == make_date(2023, 1, 1));
  print_date("probe 95 dump date", w95.date);
  CHECK(w95.user_team() && w51.user_team());
  std::printf("probe 95: roster %zu, gates %u/%u, setting %u; probe 51: roster %zu, gates %u/%u, setting %u\n", w95.user_team()->roster.size(),
              w95.deadline_hours, w95.deadline_started, w95.renewal_setting, w51.user_team()->roster.size(), w51.deadline_hours,
              w51.deadline_started, w51.renewal_setting);
  CHECK(w95.deadline_hours == 0 && w95.deadline_started == 0 && w95.renewal_setting == 2);
  {  // settings audit: every negotiation level reaches the renewal score (UserClub_RenewalScore 0x140F7F230: imul -0x14 by the byte)
    World s = w95;
    const Team& u = *s.user_team();
    const auto plan = pes::scout::build_club_plan(s, t, size_t(&u - s.teams.data()));
    const uint32_t p = u.roster.front();
    std::array<int, 5> sc{};
    for (uint8_t v = 0; v < 5; ++v) { s.renewal_setting = v; sc[v] = renewal_score(s, t, plan, p, u); }
    for (int v = 1; v < 5; ++v) CHECK(sc[size_t(v - 1)] - sc[size_t(v)] == 20);
  }

  // V1. The creator's draws.
  const auto creates = states(p95 + "run95.log", "B95_RNG_CREATE"), commits = states(p95 + "run95.log", "B95_RNG_COMMIT");
  CHECK(creates.size() == 4 && commits.size() == 4);
  const uint32_t order95[4] = {296, 302, 303, 14051};
  const size_t draws95[4] = {5, 4, 4, 4};
  if (creates.size() == 4 && commits.size() == 4)
    for (size_t k = 0; k < 4; ++k) {
      competition::Xorshift128 rng;
      rng.s = creates[k];
      std::vector<uint32_t> trace;
      rng.trace = &trace;
      const auto offer = create_renewal(w95, t.development, *w95.user_team(), order95[k], w95.date, nullptr, rng);
      CHECK(offer.has_value());
      std::printf("V1 p%u: %zu draws (game %zu), state %s, wage %d, options %d %d %d %d\n", order95[k], trace.size(), draws95[k],
                  rng.s == commits[k] ? "equal to COMMIT" : "DIFFERS", offer ? offer->wage : 0, offer ? offer->options[0] : 0,
                  offer ? offer->options[1] : 0, offer ? offer->options[2] : 0, offer ? offer->options[3] : 0);
      CHECK(trace.size() == draws95[k]);
      CHECK(rng.s == commits[k]);
    }

  // V1b. Probe 97 (the same requests on the same date in another run; dump of 30 January, before the acceptance): the states at the creator's
  // entry (the first B97_RNG line after each "B97 CREATE") and the draw counts 4, 4, 4, 5; each request ends on the next one's entry state.
  {
    std::vector<std::array<uint32_t, 4>> entry;
    std::ifstream f(priv + std::string("/probe97/run97.log"));
    bool want = false;
    for (std::string l; std::getline(f, l);) {
      if (l.rfind("B97 CREATE", 0) == 0) { want = true; continue; }
      if (want && l.rfind("B97_RNG", 0) == 0) {
        std::istringstream is(l.substr(7));
        std::array<uint32_t, 4> s{};
        for (auto& x : s) { std::string h; is >> h; x = uint32_t(std::stoul(h, nullptr, 16)); }
        entry.push_back(s);
        want = false;
      }
    }
    const auto d97 = slurp(priv + std::string("/probe97/edit97_jan30.bin"));
    if (!d97.empty() && entry.size() >= 4) {
      const World w97 = platform::load_ml_world(d97);
      const size_t draws97[4] = {4, 4, 4, 5};
      for (size_t k = 0; k < 4; ++k) {
        competition::Xorshift128 rng;
        rng.s = entry[k];
        std::vector<uint32_t> trace;
        rng.trace = &trace;
        create_renewal(w97, t.development, *w97.user_team(), order95[k], make_date(2023, 1, 1), nullptr, rng);
        const bool end_ok = k == 3 || rng.s == entry[k + 1];
        std::printf("V1b p%u: %zu draws (game %zu), end state %s\n", order95[k], trace.size(), draws97[k], end_ok ? "equal to the next entry" : "DIFFERS");
        CHECK(trace.size() == draws97[k]);
        CHECK(end_ok);
      }
    } else {
      std::printf("V1b: probe 97 files missing, not checked\n");
    }
  }

  // V2. Score and selection on both dumps.
  struct Case { const char* name; const World& w; std::array<uint32_t, 4> req; size_t nreq; int a, b; size_t cands; std::vector<uint32_t> not_req; };
  const Case cases[2] = {{"probe 95", w95, {296, 302, 303, 14051}, 4, 4, 3, 7, {17200, 960, 12430}},
                         {"probe 51", w51, {302, 14051, 0, 0}, 2, 2, 3, 5, {960, 12430, 17200}}};
  for (const Case& c : cases) {
    World w = c.w;
    competition::Xorshift128 rng;
    rng.s = creates.empty() ? std::array<uint32_t, 4>{1, 2, 3, 4} : creates[0];
    DealsReport rep;
    std::vector<std::string> issues;
    RenewalStats st;
    w.deals.unseen.clear();
    renewal_daily_first(w, t, w.date, rng, &rep, &issues, &st);
    const auto& marked = c.w.deals.unseen;   // the game's list of players whose talks have news
    const auto also = std::ranges::count_if(w.deals.unseen, [&](uint32_t p) { return std::ranges::find(marked, p) != marked.end(); });
    std::printf("V2 %s: %zu players with news, the game's list of %zu has %td of them\n", c.name, w.deals.unseen.size(), marked.size(), also);
    CHECK(w.deals.unseen.size() == c.cands && (&c.w != &w51 || also == std::ptrdiff_t(c.cands)));   // probe 95's dump stands at the first request
    std::printf("V2 %s: candidates %zu, requests %zu, marked %zu, counts", c.name, st.candidates, st.requests, st.marked);
    for (auto& a : rep.renewal_counts) std::printf(" (%d, %d)", a[0], a[1]);
    std::printf(", issues %zu\n", issues.size());
    for (auto& [p, s] : st.scores) std::printf("V2 %s score p%u = %d\n", c.name, p, s);
    CHECK(issues.empty());
    CHECK(st.candidates == c.cands);
    CHECK(st.requests == c.nreq);
    CHECK(rep.renewal_counts.size() == 1 && rep.renewal_counts[0][0] == c.a && rep.renewal_counts[0][1] == c.b);
    CHECK(st.requested.size() == c.nreq);
    for (size_t k = 0; k < c.nreq && k < st.requested.size(); ++k) CHECK(st.requested[k] == c.req[k]);
    for (uint32_t p : c.not_req) CHECK(w.deals.entry_state.count(p) && w.deals.entry_state.at(p) == kEntryRefused);
    CHECK(w.deals.lists[2].size() == c.nreq);
    for (size_t k = 0; k < c.nreq; ++k) {
      const auto& n = w.deals.lists[2][k].negotiations[0];
      const Contract* ct = find_contract(w.deals.station, n.rounds[0].contract);
      CHECK(n.rounds.size() == 2 && ct && ct->status == 3);
      CHECK(n.rounds[0].kind == 1 && n.rounds[0].date_a == w.date && n.rounds[0].date_b == w.date);
      CHECK(n.rounds[1].kind == 2 && n.rounds[1].date_a == w.date && n.rounds[1].date_b == make_date(2023, 1, 31));
    }
  }

  // V3. End dates.
  {
    competition::Xorshift128 rng;
    rng.s = creates.empty() ? std::array<uint32_t, 4>{1, 2, 3, 4} : creates[0];
    const auto e302 = renewal_end_date(w51, 302, w51.date), e14051 = renewal_end_date(w51, 14051, w51.date), e296 = renewal_end_date(w95, 296, w95.date);
    CHECK(e302 && *e302 == make_date(2028, 8, 31));
    CHECK(e14051 && *e14051 == make_date(2024, 8, 31));
    CHECK(e296 && *e296 == make_date(2025, 8, 31));
    if (e302) print_date("V3 p302 (probe 51)", *e302);
    if (e14051) print_date("V3 p14051 (probe 51)", *e14051);
    if (e296) print_date("V3 p296 (probe 95)", *e296);
  }

  // V4. run_day wiring: the step that reaches the date of the probe 95 dump, from its state with the New Year's ageing taken back.
  {
    World w = w95;
    w.date = make_date(2022, 12, 31);
    w.deals.unseen.clear();
    for (size_t i = 0; i < w.players.size(); ++i) w.players[i].age -= w.dev[i].present;
    competition::Xorshift128 rng;
    rng.s = creates.empty() ? std::array<uint32_t, 4>{1, 2, 3, 4} : creates[0];
    MlOptions opt;
    opt.user_renewals = true;
    opt.stop_date = make_date(2023, 1, 1);
    DayReport rep;
    run_day(w, t, rng, &rep, opt);
    std::printf("V4 run_day: date %04d-%02d-%02d, list 2 slots %zu, counts", date_year(w.date), date_month(w.date), date_day(w.date), w.deals.lists[2].size());
    for (auto& a : rep.deals.renewal_counts) std::printf(" (%d, %d)", a[0], a[1]);
    std::printf(", unsupported %zu\n", rep.unsupported.size());
    CHECK(w.deals.lists[2].size() == 4 && rep.deals.renewal_counts.size() == 1 && rep.deals.renewal_counts[0][0] == 4);
    CHECK(rep.deals.handle_set_adds.size() == 7);
    CHECK(w.deals.unseen.size() == 7 && w95.deals.unseen == std::vector<uint32_t>{w.deals.unseen.front()});  // the dump stands at the first request
  }

  std::printf(fails ? "user_renewal_test: FAILED (%d)\n" : "user_renewal_test: ok\n", fails);
  return fails ? 1 : 0;
}
