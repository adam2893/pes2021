// The place of the user's due deals in the day (S1D-12; MLMode_DailyComponentsStep 0x140F67630): in the step that reaches their date, after the clubs' agents,
// before the user's stop (probe 99c: a purchase due on 5 July is executed in the step from 4 to 5 July, after that day's 44 deals of the computer clubs).
// On 1 January the player events come before the renewals and the agents (static order).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "ml/user_commands.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> read(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
static bool in_club(const World& w, uint32_t p) {
  const auto& r = w.user_team()->roster;
  return std::find(r.begin(), r.end(), p) != r.end();
}
// The purchase of an outfield player of another club, agreed for `date`.
static uint32_t buy(World& w, uint32_t date) {
  const Team* seller = nullptr;
  for (const Team& t : w.teams)
    if (is_club_team(t) && !t.user && t.roster.size() > 28) { seller = &t; break; }
  const uint32_t p = *std::find_if(seller->roster.begin(), seller->roster.end(), [&](uint32_t i) { return !on_loan(w.players[i]) && w.dev[i].f[0] != 0; });
  Contract tc, pc;
  tc.kind = kContractTeam; tc.buyer = w.manager_club; tc.subject = seller->handle; tc.player = p; tc.fee = tc.fee_first = 1000; tc.status_date = date;
  pc.kind = kContractPlayer; pc.buyer = w.manager_club; pc.subject = p; pc.wage = 1000; pc.end = make_date(2026, 8, 31); pc.status_date = date;
  w.deals.queued.push_back({register_contract(w.deals.station, tc, 4), register_contract(w.deals.station, pc, 4)});
  return p;
}
struct Step { World w; DayReport day; std::vector<uint32_t> draws; uint32_t player = 0; };
static Step step(const World& from, const MlTables& t, uint32_t due) {
  Step s{from, {}, {}, 0};
  s.player = buy(s.w, due);
  competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  rng.trace = &s.draws;
  MlOptions opt = career_options(s.w);
  opt.scene_answer = first_answer();
  run_until(s.w, t, rng, date_from_day_number(day_number(from.date) + 1), opt, [&](const RunEvent& e, const World&, const competition::Xorshift128&) {
    if (e.stage == RunStage::AfterStep) s.day = *e.day;
  });
  return s;
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto august = read(std::string(priv) + "/probe98/edit98a_d1.bin"), december = read(std::string(priv) + "/probe114/out/edit114_20231231.bin");
  if (august.empty() || december.empty()) { std::printf("dumps missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");

  {  // 29 to 30 August 2022, a window day: the deal is the last thing of the step that draws (23 draws, the joiner's training)
    const World w = platform::load_ml_world(august);
    CHECK(w.date == make_date(2022, 8, 29));
    const Step due = step(w, t, make_date(2022, 8, 30)), later = step(w, t, make_date(2022, 9, 30));
    CHECK(due.w.date == make_date(2022, 8, 30) && in_club(due.w, due.player) && !in_club(later.w, later.player));
    CHECK(due.w.players[due.player].joined == make_date(2022, 8, 30) && due.w.deals.queued.empty() && later.w.deals.queued.size() == 1);
    CHECK(!later.draws.empty() && due.draws.size() == later.draws.size() + 23 && std::equal(later.draws.begin(), later.draws.end(), due.draws.begin()));
    std::printf("30 August 2022: %zu draws, then the deal's %zu\n", later.draws.size(), due.draws.size() - later.draws.size());
  }
  {  // the step into 2024
    const World w = platform::load_ml_world(december);
    CHECK(w.date == make_date(2023, 12, 31));
    const Step s = step(w, t, make_date(2024, 1, 1));
    CHECK(s.w.date == make_date(2024, 1, 1) && in_club(s.w, s.player) && s.w.players[s.player].joined == make_date(2024, 1, 1));
    const auto at = [&](Block kind, uint32_t item) {
      return std::find_if(s.day.blocks.begin(), s.day.blocks.end(), [&](const BlockReport& b) { return b.kind == kind && b.item == item; });
    };
    const auto turn = at(Block::WinterSwitch, 0), events = at(Block::Transfer, 0), agents = at(Block::WinterSwitch, 1), youth = at(Block::WinterSwitch, 2);
    CHECK(turn < events && events < agents && agents < youth && youth != s.day.blocks.end());
    if (youth == s.day.blocks.end()) return 1;
    CHECK(turn->draws == 0 && events->draws > 0 && !agents->bounds.empty() && agents->bounds.front() == 3);  // Below(3): a renewal
    std::printf("1 January 2024: events %u draws, then renewals and agents %u\n", events->draws, agents->draws);
  }
  std::printf(fails ? "day_order_test: %d failed\n" : "day_order_test: ok\n", fails);
  return fails ? 1 : 0;
}
