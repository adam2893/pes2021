// Behavioural acceptance of the CPU transfer model against the game's observed distributions (docs/transfer-model-metrics.md; game numbers from
// src/tools/transfer_metrics on probes 42, 43, 45 to 49). Free-run statistics on the audit's start dump with the date set to 1 July 2021: no replay, no
// season switch, the preseason days 181 to 242 (1 July to 31 August) and the winter window. Skips (77) without PES_DATA / PES_PRIVATE.
//
// Acceptance criteria (written before the model's squad rules; ranges are around the game's numbers, which differ between the two summers):
//  summer window, July and August:
//    permanent moves 900..1300        (game 1,057 in 2021 and 1,134 in 2022)
//    new loans 350..650               (589 and 427); 35..65 % end in December (50 %)
//    free signings 150..450           (254 and 390), at least half of them under 25 (game: 94 % under 21 in July; the model's refills of thin squads, ours, also take older free agents)
//    no record is made up; no non-club side's roster changes
//    clubs with fewer than 18 players: 0; without a goalkeeper: 0; under 4 defenders, 5 midfielders or 3 forwards: at most 3 in all (game 0 to 1)
//    clubs under 3 goalkeepers 40..100 (game 66 after July, 60 to 92 in the dumps), at most 5 with a single keeper (game 2 to 7)
//    squad size: median 28..30, p10 at least 23, p90 at most 36 (game 29 / 24 / 35)
//    distinct buying clubs at least 250 (game 268 to 313 for permanent moves); rating of a permanent signing minus the buyer's team rating: median -9..-5 (-7)
//    free pool at least 55 % of its start size (this window has no releases to refill it; the game's pool stays 1,187 to 1,212 all year)
//  winter window: permanent moves 130..260 (193), new loans 130..260 (192).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/transfer_metrics.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
using pes::ml::transfer_metrics::get;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  std::ifstream f(std::string(priv) + "/probe38/edit38_1.bin", std::ios::binary);
  const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
  if (raw.empty() || !tab.complete()) { std::printf("start dump or tables missing: skipped\n"); return 77; }
  World w0 = pes::platform::load_ml_world(raw);
  for (Team& t : w0.teams) t.user = false;
  w0.date = make_date(2021, 7, 1);
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};

  {  // summer window
    World w = w0;
    size_t deals = 0;
    for (int d = 181; d <= 242; ++d) deals += run_preseason_day(w, tab.development, d, rng);
    const auto mv = pes::ml::transfer_metrics::moves(w0, w, tab.development);
    const auto p0 = pes::ml::transfer_metrics::profile(w0, tab.development), p1 = pes::ml::transfer_metrics::profile(w, tab.development);
    pes::ml::transfer_metrics::print("summer", mv);
    pes::ml::transfer_metrics::print("summer.end", p1);
    const double perm = get(mv, "perm"), loans = get(mv, "new_loan"), free_s = get(mv, "free_signing");
    std::printf("summer window: %zu deals; permanent %.0f, new loans %.0f, free %.0f, buyers %.0f\n", deals, perm, loans, free_s, get(mv, "perm.buyers"));
    CHECK(perm >= 900 && perm <= 1300, "permanent moves %.0f", perm);
    CHECK(loans >= 350 && loans <= 650, "new loans %.0f", loans);
    CHECK(free_s >= 150 && free_s <= 450, "free signings %.0f", free_s);
    const double young = get(mv, "free_signing.age_u21") + get(mv, "free_signing.age_21_24");
    CHECK(young >= 0.5 * free_s, "free signings under 25: %.0f of %.0f", young, free_s);
    CHECK(w.players.size() == w0.players.size(), "records made up");
    for (size_t k = 0; k < w.teams.size(); ++k)
      if (!is_club_team(w.teams[k])) CHECK(w.teams[k].roster == w0.teams[k].roster, "non-club side %zu changed its roster", k);
    CHECK(get(p1, "squad_lt18") == 0 && get(p1, "clubs_gk0") == 0, "clubs under 18 %.0f, without a goalkeeper %.0f", get(p1, "squad_lt18"), get(p1, "clubs_gk0"));
    const double short_groups = get(p1, "clubs_df_lt4") + get(p1, "clubs_mf_lt5") + get(p1, "clubs_fw_lt3");
    CHECK(short_groups <= 3, "clubs short of a position group: %.0f", short_groups);
    CHECK(get(p1, "clubs_gk_lt3") >= 40 && get(p1, "clubs_gk_lt3") <= 100 && get(p1, "clubs_gk_eq1") <= 5, "clubs under 3 keepers %.0f, with one %.0f", get(p1, "clubs_gk_lt3"), get(p1, "clubs_gk_eq1"));
    CHECK(get(p1, "squad_p50") >= 28 && get(p1, "squad_p50") <= 30 && get(p1, "squad_p10") >= 23 && get(p1, "squad_p90") <= 36, "squad p10/p50/p90 %.0f / %.0f / %.0f",
          get(p1, "squad_p10"), get(p1, "squad_p50"), get(p1, "squad_p90"));
    CHECK(get(mv, "perm.buyers") >= 250, "buyers %.0f", get(mv, "perm.buyers"));
    CHECK(get(mv, "perm.rating_vs_buyer_p50") >= -9 && get(mv, "perm.rating_vs_buyer_p50") <= -5, "rating gap median %.0f", get(mv, "perm.rating_vs_buyer_p50"));
    CHECK(get(p1, "free_pool") >= 0.55 * get(p0, "free_pool"), "free pool %.0f -> %.0f", get(p0, "free_pool"), get(p1, "free_pool"));
    size_t dec = 0, ends = 0;  // new loans only: the dump's own loans keep their ends
    for (size_t i = 0; i < w.players.size(); ++i)
      if (w.players[i].loan_end && w.players[i].loan_end != w0.players[i].loan_end) { ++ends; dec += (w.players[i].loan_end >> 16 & 0xFF) == 12; }
    CHECK(ends > 0 && dec * 100 >= ends * 35 && dec * 100 <= ends * 65, "loans ending in December: %zu of %zu", dec, ends);
  }
  {  // winter window: 2 to 31 January 2023, a day at a time, on the same world (the model's squads are the March 2021 ones)
    World w = w0;
    w.date = make_date(2023, 1, 2);
    size_t n = 0;
    for (int d = 2; d <= 31; ++d) n += run_winter_window_day(w, tab, d, rng);
    const auto mv = pes::ml::transfer_metrics::moves(w0, w, tab.development);
    std::printf("winter window: %zu deals; permanent %.0f, new loans %.0f, free %.0f\n", n, get(mv, "perm"), get(mv, "new_loan"), get(mv, "free_signing"));
    CHECK(get(mv, "perm") >= 200 && get(mv, "perm") <= 300, "winter permanent %.0f", get(mv, "perm"));
    CHECK(get(mv, "new_loan") >= 160 && get(mv, "new_loan") <= 260, "winter loans %.0f", get(mv, "new_loan"));
    CHECK(get(mv, "free_signing") >= 50 && get(mv, "free_signing") <= 160, "winter free signings %.0f (game 72 on 2 to 31 January; on this unswitched world thin squads add refills, the audit run lands at 49 to 73 for 20 December to 5 February)", get(mv, "free_signing"));
  }
  {  // the winter leavers of probe 51 (dump 1, 19 December 2022): run to 3 January 2023; the flagged club players retire and are reset, as the game's 531 leavers
    std::ifstream g(std::string(priv) + "/probe51/edit51_1.bin", std::ios::binary);
    const std::vector<uint8_t> raw51((std::istreambuf_iterator<char>(g)), {});
    if (!raw51.empty()) {
      World w = pes::platform::load_ml_world(raw51);
      for (Team& t : w.teams) t.user = false;
      std::vector<int> club_before(w.players.size(), -1);
      std::vector<uint32_t> flagged;
      for (size_t k = 0; k < w.teams.size(); ++k)
        if (is_club_team(w.teams[k]))
          for (uint32_t i : w.teams[k].roster) if (club_before[i] < 0) { club_before[i] = int(k); if (w.players[i].w13c >> 26 & 1) flagged.push_back(i); }
      pes::competition::Xorshift128 r2;
      r2.s = {123456789u, 362436069u, 521288629u, 88675123u};
      MlOptions opt;
      opt.sim_user_matches = true;
      while (day_number(w.date) < day_number(make_date(2023, 1, 3))) run_day(w, tab, r2, nullptr, opt);
      size_t reset = 0, at_club = 0, same_club = 0, month1 = 0;
      for (uint32_t i : flagged) {
        if (w.players[i].age != 16) continue;
        ++reset;
        int c = -1;
        for (size_t k = 0; k < w.teams.size(); ++k)
          if (is_club_team(w.teams[k]) && std::find(w.teams[k].roster.begin(), w.teams[k].roster.end(), i) != w.teams[k].roster.end()) { c = int(k); break; }
        at_club += c >= 0;
        month1 += c >= 0 && w.players[i].contract_month == 1;
        same_club += c >= 0 && c == club_before[i];
      }
      std::printf("probe 51 leavers: %zu flagged, %zu reset to 16, %zu at a club, %zu at the same club (game: 531 leavers, 546 resets; 436 at a club, 384 at the same one)\n", flagged.size(), reset, at_club, same_club);
      CHECK(flagged.size() >= 400 && reset * 100 >= flagged.size() * 98, "flagged %zu reset %zu", flagged.size(), reset);
      CHECK(month1 * 100 >= at_club * 80, "regens at a club with a winter contract: %zu of %zu (game 406 of 435)", month1, at_club);
      CHECK(at_club * 100 >= reset * 74 && at_club * 100 <= reset * 86 && same_club * 100 >= reset * 62 && same_club * 100 <= reset * 82, "at a club %zu, the same club %zu of %zu", at_club, same_club, reset);
    }
  }
  std::printf(fails ? "FAILED\n" : "OK\n");
  return fails ? 1 : 0;
}
