// The transfer deadline day's hours (ml/deadline_day.h).
//   1. The hours of each command, the last-hour rule, the end of the day; the pre-check's codes 19 and 21. From the game's assembly.
//   2. Captures of 31 August 2022 (runtime): 12 hours when the user makes the re-offer of probe 101, 9 after it, 7 after the purchase accepted
//      next; 10 after the purchase of probe 105. The user wake date has moved on a year after each: the day driver's tracker step ran.
//   3. The pass from probe 105's third dump (10 hours left): same date, hours kept, clubs trade; five passes in the range of the game's five on
//      31 August 2022 of another career (probe 51: 23, 14, 8, 11 and 15 deals). The next run_day moves to 1 September with the clock off.
//   4. The same day with a purchase and a re-offer between the passes, saved and loaded: a session snapshot after every command and every pass
//      ends the day in the same state, byte for byte, as without; a career save after any of them, loaded in the running program, keeps the
//      hours and goes on as the running career does when its agents' index is built again and their plans are dropped.
// Parts 2 to 4 need PES_DATA and PES_PRIVATE (77 without them, after part 1).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/deadline_day.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/world_save.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> dump((std::istreambuf_iterator<char>(f)), {});
  return dump.empty() ? World{} : platform::load_ml_world(dump);
}

static void rules() {
  CHECK(deadline_command_hours(0, kCmdOfferTransfer) == 0);
  CHECK(deadline_command_hours(12, kCmdOfferTransfer) == 2 && deadline_command_hours(12, kCmdReOffer) == 3 && deadline_command_hours(12, kCmdRenewalReOffer) == 3);
  CHECK(deadline_command_hours(12, kCmdAcceptOffer) == 2 && deadline_command_hours(12, kCmdAcceptRenewal) == 0 && deadline_command_hours(12, kCmdExerciseBuyOut) == 1);
  CHECK(deadline_command_hours(3, kCmdReOffer) == 2 && deadline_command_hours(2, kCmdReOffer) == 1);          // an offer leaves the last hour
  CHECK(deadline_command_hours(1, kCmdReOffer) == 3 && deadline_command_hours(1, kCmdOfferTransfer) == 2);    // and is too dear in it
  CHECK(deadline_command_hours(1, kCmdAcceptOffer) == 1 && deadline_command_hours(1, kCmdAcceptPurchase) == 1);
  CHECK(deadline_command_hours(5, 8) == 4 && deadline_command_hours(5, 23) == 0xFFFFFFFFu);                    // ids without a row

  World w;
  w.date = make_date(2022, 8, 31);
  w.day = day_of_year(w.date);
  w.calendar.assign(kCalendarRows, CalendarRow{});
  begin_deadline_day(w);
  CHECK(w.deadline_hours == 0 && !w.deadline_started);  // no event 5 or 8 today
  w.calendar[size_t(calendar_row(w.date))][0] = CalendarSlot{5, 0, w.date};
  begin_deadline_day(w);
  CHECK(w.deadline_hours == 12 && w.deadline_started);
  CHECK(spend_deadline_hours(w, kCmdAcceptPurchase) == 10);
  begin_deadline_day(w);
  CHECK(w.deadline_hours == 10);  // once a day
  CHECK(spend_deadline_hours(w, kCmdAcceptRenewal) == 10);
  w.deadline_hours = 1;
  CHECK(spend_deadline_hours(w, kCmdAcceptOffer) == 0 && !w.deadline_started);
  competition::Xorshift128 rng;
  const auto before = rng.s;
  CHECK(!run_deadline_pass(w, MlTables{}, rng) && rng.s == before);
}

static void precheck() {
  const uint32_t user = 5u << 14, seller = 9u << 14 | 1;
  World w;
  w.date = make_date(2022, 8, 31);
  w.day = day_of_year(w.date);
  w.calendar.assign(kCalendarRows, CalendarRow{});
  for (uint32_t h : {user, seller}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = h == user;
    w.teams.push_back(t);
  }
  w.players.resize(40);
  w.dev.resize(40);
  for (uint32_t i = 0; i < 40; ++i) {
    w.players[i].id30 = 1000 + i;
    w.players[i].contract_year = 2025;
    w.players[i].contract_month = 6;
    w.players[i].team0 = i < 20 ? user : seller;
    w.teams[i < 20 ? 0 : 1].roster.push_back(i);
  }
  w.manager_club = user;
  w.deals.entries_known = true;
  const MlTables t;
  const auto code = [&](int command) { return offer_precheck(w, t, command, 25, {}).code; };
  w.deadline_hours = 2;
  CHECK(code(kCmdOfferTransfer) == 1);  // costs one of the two
  w.deadline_hours = 1;
  CHECK(code(kCmdOfferTransfer) == 19);
  w.deadline_hours = 12;
  // An open offer at the release fee for one of the user's players has to be answered first.
  Contract tc;
  tc.kind = kContractTeam; tc.subject = user; tc.player = 3; tc.buyer = seller; tc.fee = 0x7FFFFFFF;
  const uint16_t id = register_contract(w.deals.station, tc, 1);
  w.deals.lists[1].push_back(TrackerSlot{{Negotiation{{Round{id, 1}}}}});
  const std::optional<int32_t> cap = offer_fee_cap(w, t, 3, user);
  CHECK(cap.has_value());
  CHECK(code(kCmdOfferTransfer) == (cap.value_or(0) > 0 ? 21 : 1));
  for (Contract& c : w.deals.station.contracts) c.status = 2;
  CHECK(code(kCmdOfferTransfer) == 1);
}

static void saved_between_hours(const World& start, const MlTables& t, const MlOptions& opt) {
  using Rng = competition::Xorshift128;
  const auto step = [&](World& w, Rng& rng, int k) {  // command, pass, command, pass, "proceed"
    if (k == 0) spend_deadline_hours(w, kCmdAcceptPurchase);
    else if (k == 2) spend_deadline_hours(w, kCmdReOffer);
    else if (k == 4) run_day(w, t, rng, nullptr, opt);
    else CHECK(run_deadline_pass(w, t, rng, nullptr, opt));
  };
  constexpr int kSteps = 5;
  World plain = start, saved = start;
  Rng a, b;
  a.s = b.s = {123456789u, 362436069u, 521288629u, 9u};
  for (int k = 0; k < kSteps; ++k) {
    step(plain, a, k);
    step(saved, b, k);
    WorldSave s = load_world(save_session(saved, b, nullptr));
    CHECK(s.world.deadline_hours == plain.deadline_hours && s.world.deadline_started == plain.deadline_started);
    saved = std::move(s.world);
    b = *s.rng;
    if (k + 1 == kSteps) break;
    World loaded = load_world(save_career(plain)).world, rebuilt = plain;
    keep_process_state(plain, loaded);
    rebuilt.agents.index = {};
    rebuilt.agents.plans.clear();
    Rng c = a, d = a;
    CHECK(loaded.deadline_hours == plain.deadline_hours && loaded.deadline_hours > 0);
    for (World* w : {&loaded, &rebuilt}) career_loaded(*w, t, opt);
    for (int j = k + 1; j < kSteps; ++j) step(loaded, c, j), step(rebuilt, d, j);
    CHECK(save_session(loaded, c, nullptr) == save_session(rebuilt, d, nullptr));
  }
  CHECK(save_session(plain, a, nullptr) == save_session(saved, b, nullptr) && plain.deadline_hours == 0);
}

int main() {
  rules();
  precheck();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) {
    std::printf(fails ? "deadline_day: %d failures\n" : "deadline_day: rules ok; PES_DATA or PES_PRIVATE unset: captures skipped\n", fails);
    return fails ? 1 : 77;
  }
  const std::string p = priv;
  const uint32_t today = make_date(2022, 8, 31);
  const auto hours = [&](const char* dump, uint32_t want, uint32_t wake) {
    const World w = load(p + dump);
    std::printf("%s: %u hours, wake date %08x\n", dump, w.deadline_hours, w.user_wake_date);
    CHECK(w.date == today && w.deadline_started == 1 && w.deadline_hours == want && w.user_wake_date == wake);
    return w;
  };
  World w = hours("/probe101/out/edit101_s1.bin", 12, today);
  spend_deadline_hours(w, kCmdReOffer);
  CHECK(w.deadline_hours == hours("/probe101/out/edit101_a1.bin", 9, make_date(2023, 8, 31)).deadline_hours);
  spend_deadline_hours(w, kCmdAcceptPurchase);
  CHECK(w.deadline_hours == hours("/probe101/out/edit101_d1.bin", 7, make_date(2023, 8, 31)).deadline_hours);
  hours("/probe105/out/edit105_d3.bin", 10, make_date(2023, 8, 31));

  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  MlOptions opt;
  opt.agent_transfers = true;
  size_t least = SIZE_MAX, most = 0, sum = 0;
  constexpr int kCourses = 4;
  for (uint32_t course = 1; course <= kCourses; ++course) {
    World c = load(p + "/probe105/out/edit105_d3.bin");
    begin_deadline_day(c);
    competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, course};
    std::printf("course %u:", course);
    for (int pass = 0; pass < 5; ++pass) {
      DayReport r;
      CHECK(run_deadline_pass(c, t, rng, &r, opt));
      CHECK(c.date == today && c.deadline_hours == 10 && c.user_wake_date == make_date(2023, 8, 31));
      std::printf(" %zu", r.agent_deals);
      least = std::min(least, r.agent_deals);
      most = std::max(most, r.agent_deals);
      sum += r.agent_deals;
      if (course == 1 && pass == 0) for (const std::string& s : r.agent_issues) std::printf(" [%s]", s.c_str());
    }
    std::printf("\n");
    if (course == 1) {
      run_day(c, t, rng, nullptr, opt);
      CHECK(date_before(today, c.date) && c.deadline_hours == 0 && !c.deadline_started);
    }
  }
  std::printf("deals in a pass: %zu to %zu, mean %.1f (game, probe 51: 8 to 23, mean 14.2)\n", least, most, double(sum) / (5 * kCourses));
  CHECK(least > 0);
  saved_between_hours(load(p + "/probe105/out/edit105_d3.bin"), t, opt);
  std::printf(fails ? "deadline_day: %d failures\n" : "deadline_day: ok\n", fails);
  return fails ? 1 : 0;
}
