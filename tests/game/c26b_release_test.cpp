// C26b: the complete leave operation and Retirement_YouthPath's countdown, per record against the game's 2022 switch (probe 47 dump 11,
// 30 June 2022, -> dump 12, 1 July 2022). Acceptance criteria, written before the code (session 96, user approval 2026-12-07):
//  1. The game's released set: records present and flagged (+0x13C bit 26) in dump 11 whose flag is gone in dump 12: 815, of which
//     792 are reset to regens (age fell) and 23 are not (free state-4 records).
//  2. Run from dump 11 (agents off: run_season_switch; agents on: the pre part with agent_transfers, then the post part), our end state of
//     every one of the 815 records: regen or not as in the game (815 of 815); every regen with countdown bits 29-30 = 0; every
//     unreplaced record in state 4 with the game's countdown (bits 29-30), f149, days out, contract (cleared), loan bit (clear) and
//     development phase byte equal to dump 12.
//  3. Regens outside the set (earlier free state-4 records, overage youth) are reported against the game's. Added after the first
//     run as a regression check (the loop-1-then-loop-2 order fixed): ours equal the game's set (24 of 24).
// End state only: probe 47 is a post-switch snapshot, not the intermediate effects.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const pes::ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.development.regen.complete() || !t.development.season_dev.complete() || !t.development.rating.complete()) { std::printf("tables not loaded\n"); return 1; }
  const auto r11 = slurp(std::string(priv) + "/probe47/edit47_11.bin"), r12 = slurp(std::string(priv) + "/probe47/edit47_12.bin");
  if (r11.empty() || r12.empty()) { std::printf("probe 47 dumps 11 / 12 missing\n"); return 1; }
  const pes::ml::World a = pes::platform::load_ml_world(r11), g = pes::platform::load_ml_world(r12);

  // 1.
  std::vector<uint32_t> set;
  size_t game_regens = 0;
  for (uint32_t i = 0; i < a.players.size() && i < g.players.size(); ++i)
    if (a.dev[i].present && (a.players[i].w13c >> 26 & 1) && !(g.players[i].w13c >> 26 & 1)) {
      set.push_back(i);
      game_regens += g.players[i].age < a.players[i].age;
    }
  std::printf("game: %zu released, %zu regens, %zu unreplaced\n", set.size(), game_regens, set.size() - game_regens);
  CHECK(set.size() == 815 && game_regens == 792);

  // 2.
  for (const bool agents : {false, true}) {
    pes::ml::World w = a;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    if (agents) {
      pes::ml::SwitchReport rep = pes::ml::run_season_switch_pre(w, t, rng, true);
      pes::ml::run_season_switch_post(w, t, rng, rep);
    } else {
      (void)pes::ml::run_season_switch(w, t, rng);
    }
    size_t regen_eq = 0, our_regen = 0, regen_count0 = 0, unrep = 0, unrep_eq = 0;
    size_t f_state = 0, f_count = 0, f_f149 = 0, f_out = 0, f_contract = 0, f_loan = 0, f_phase = 0;
    for (uint32_t i : set) {
      const bool game_regen = g.players[i].age < a.players[i].age;
      const bool ours = w.players[i].age < a.players[i].age;
      regen_eq += ours == game_regen;
      our_regen += ours;
      if (ours) regen_count0 += (w.players[i].w13c & 0x60000000u) == 0;
      if (game_regen || ours) continue;
      ++unrep;
      const auto &p = w.players[i], &q = g.players[i];
      const bool st = (p.w13c & 0xF) == 4 && (q.w13c & 0xF) == 4, cn = (p.w13c >> 29 & 3) == (q.w13c >> 29 & 3), f9 = p.f149 == q.f149,
                 out = p.days_out == q.days_out, ct = p.contract_year == 0 && q.contract_year == 0, ln = !(p.f14a & 1) && !(q.f14a & 1),
                 ph = w.dev[i].phase == g.dev[i].phase;
      f_state += st; f_count += cn; f_f149 += f9; f_out += out; f_contract += ct; f_loan += ln; f_phase += ph;
      unrep_eq += st && cn && f9 && out && ct && ln && ph;
      if (!(st && cn && f9 && out && ct && ln && ph) && unrep - unrep_eq <= 5)
        std::printf("  %s record %u: ours state %u count %u f149 %d out %d contract %d f14a %x phase %d; game state %u count %u f149 %d out %d contract %d f14a %x phase %d\n",
                    agents ? "on" : "off", i, p.w13c & 0xF, p.w13c >> 29 & 3, p.f149, p.days_out, p.contract_year, p.f14a, w.dev[i].phase,
                    q.w13c & 0xF, q.w13c >> 29 & 3, q.f149, q.days_out, q.contract_year, q.f14a, g.dev[i].phase);
    }
    // 3.
    size_t out_ours = 0, out_game = 0, out_both = 0;
    for (uint32_t i = 0; i < a.players.size() && i < g.players.size(); ++i) {
      if (!a.dev[i].present || ((a.players[i].w13c >> 26 & 1) && !(g.players[i].w13c >> 26 & 1))) continue;
      const bool gr = g.players[i].age < a.players[i].age, our = w.players[i].age < a.players[i].age;
      out_ours += our; out_game += gr; out_both += our && gr;
    }
    std::printf("agents %s: regen status equal %zu / %zu (ours %zu regens, %zu with count 0); unreplaced %zu, all fields equal %zu "
                "(state %zu, count %zu, f149 %zu, days out %zu, contract %zu, loan bit %zu, phase %zu); regens outside the set: ours %zu, game %zu, both %zu\n",
                agents ? "on" : "off", regen_eq, set.size(), our_regen, regen_count0, unrep, unrep_eq, f_state, f_count, f_f149, f_out, f_contract,
                f_loan, f_phase, out_ours, out_game, out_both);
    CHECK(regen_eq == set.size());
    CHECK(regen_count0 == our_regen);
    CHECK(unrep == set.size() - game_regens && unrep_eq == unrep);
    CHECK(out_ours == out_game && out_both == out_game);
  }
  std::printf("%s\n", fails ? "FAILED" : "c26b_release ok");
  return fails ? 1 : 0;
}
