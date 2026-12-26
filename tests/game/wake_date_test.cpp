// Session 130: the user wake date EditData +0x1674D94 (World::user_wake_date). Pins the static readings (probable; no game capture):
// UserClubTracker_SweepWakeDate (0x140F05840), sub_140EE9050 (player, 0) and Calendar_TransferWindowStatus's events 2 / 9 in game kind 9.
#include <cstdio>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/user_commands.h"
#include "ml/user_tracker.h"
#include "scout/day_calendar.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kOther = (9u << 14) | 1;

static World make_world(uint32_t today) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kOther, false}}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = user;
    w.teams.push_back(t);
  }
  w.players.resize(8);
  w.dev.resize(8);
  for (uint32_t i = 0; i < 8; ++i) {
    w.players[i].id30 = 1000 + i;
    w.players[i].team0 = i < 4 ? kUser : kOther;
    w.teams[i < 4 ? 0 : 1].roster.push_back(i);
  }
  w.manager_club = kUser;
  w.season_month = 7;
  w.year = 2023;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(kCalendarRows, CalendarRow{});
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2024, 1, 1));
  calendar_add(w, 8, make_date(2024, 1, 31));
  return w;
}

// One negotiation with one round on a new contract in tracker list `list`.
static uint16_t add_round(World& w, size_t list, uint8_t contract_kind, uint32_t player, uint8_t round_kind, uint32_t date_b,
                          uint8_t status = 1, uint32_t loan_date = kDateInvalid) {
  Contract c;
  c.kind = contract_kind;
  if (contract_kind == kContractPlayer) c.subject = player;
  else { c.subject = kOther; c.player = player; c.loan_date = loan_date; }
  const uint16_t id = register_contract(w.deals.station, c, status);
  Negotiation n;
  n.rounds.push_back(Round{id, round_kind, date_b, date_b});
  w.deals.lists[list].push_back(TrackerSlot{{n}});
  return id;
}

static uint32_t sweep(World& w, std::vector<std::string>* issues = nullptr) {
  std::vector<std::string> cal_issues;
  const pes::scout::DayCalendar cal(w, false, cal_issues);
  sweep_wake_date(w, cal, issues);
  return w.user_wake_date;
}

int main() {
  const uint32_t today = make_date(2023, 7, 20);
  const uint32_t far = date_from_day_number(day_number(today) + 365);

  {  // nothing pending: today + 365 days (no leap day); window closed: the field is left as it is
    World w = make_world(today);
    CHECK(sweep(w) == far);
    World c = make_world(make_date(2023, 10, 1));
    c.user_wake_date = make_date(2023, 9, 1);
    CHECK(sweep(c) == make_date(2023, 9, 1));
  }
  {  // the earliest round after today of the list's kind; today itself, other kinds and status 4 do not count
    World w = make_world(today);
    add_round(w, 0, kContractPlayer, 5, 1, make_date(2023, 7, 28));
    add_round(w, 0, kContractPlayer, 6, 1, make_date(2023, 7, 25));
    add_round(w, 0, kContractPlayer, 7, 2, make_date(2023, 7, 21));       // list 0 wants kind 1
    add_round(w, 0, kContractPlayer, 7, 1, today);                         // not after today
    add_round(w, 0, kContractPlayer, 7, 1, make_date(2023, 7, 22), 4);    // status 4
    CHECK(sweep(w) == make_date(2023, 7, 25));
    add_round(w, 1, kContractTeam, 1, 2, make_date(2023, 7, 23));         // list 1 wants kind 2
    add_round(w, 1, kContractTeam, 2, 1, make_date(2023, 7, 21));
    CHECK(sweep(w) == make_date(2023, 7, 23));
  }
  {  // a round whose contract is gone still counts in lists 0 / 1; in list 2 it is reported and not taken
    World w = make_world(today);
    const uint16_t id = add_round(w, 0, kContractPlayer, 5, 1, make_date(2023, 7, 24));
    unregister_contract(w.deals.station, id);
    CHECK(sweep(w) == make_date(2023, 7, 24));
    World x = make_world(today);
    const uint16_t id2 = add_round(x, 2, kContractPlayer, 1, 1, make_date(2023, 7, 24));
    unregister_contract(x.deals.station, id2);
    std::vector<std::string> issues;
    CHECK(sweep(x, &issues) == far);
    CHECK(issues.size() == 1);
  }
  {  // list 2 skips players sub_140EE9050 (player, 0) is true for
    World w = make_world(today);
    add_round(w, 2, kContractPlayer, 5, 1, make_date(2023, 7, 22));  // another club's player, not on loan: skipped
    CHECK(player_not_loan_bound(w, 5));
    CHECK(sweep(w) == far);
    set_loan_flag(w.players[5], true);                                  // on loan: counted
    CHECK(!player_not_loan_bound(w, 5));
    CHECK(sweep(w) == make_date(2023, 7, 22));
    // a user-club player with no queued deal: counted
    CHECK(!player_not_loan_bound(w, 1));
    add_round(w, 2, kContractPlayer, 1, 1, make_date(2023, 7, 21));
    CHECK(sweep(w) == make_date(2023, 7, 21));
  }
  {  // sub_140EE9050 for a user-club player in a queued deal: the deal's first live TeamContract decides
    World w = make_world(today);
    Contract pc; pc.kind = kContractPlayer; pc.subject = 1;
    Contract tc; tc.kind = kContractTeam; tc.subject = kUser; tc.player = 1;
    const uint16_t a = register_contract(w.deals.station, pc, 4), b = register_contract(w.deals.station, tc, 4);
    w.deals.queued.push_back({a, b});
    CHECK(player_not_loan_bound(w, 1));  // permanent transfer
    for (Contract& c : w.deals.station.contracts) if (c.id == b) c.loan_date = make_date(2024, 6, 30);
    CHECK(!player_not_loan_bound(w, 1));  // loan
    w.deals.queued = {{a}};
    CHECK(player_not_loan_bound(w, 1));  // no TeamContract in the deal
    CHECK(!player_not_loan_bound(w, 2));  // not in a deal
  }
  {  // Calendar_TransferWindowStatus events 2 / 9: the wake date counts only on today; other dates give 1 without an issue
    World w = make_world(today);
    const uint32_t d2 = make_date(2023, 7, 26);
    calendar_add(w, 9, today);
    calendar_add(w, 9, d2);
    w.user_wake_date = today;
    CHECK(event_day_status(w, today, kDateInvalid, false) == 2);
    w.user_wake_date = d2;
    CHECK(event_day_status(w, today, kDateInvalid, false) == 1);
    CHECK(event_day_status(w, d2, kDateInvalid, false) == 1);  // not today
    CHECK(event_day_status(w, d2, d2, false) == 2);           // +0x1789474
    w.user_wake_date = today;
    CHECK(event_day_status(w, today, kDateInvalid, true) == 1);          // August-start flag: 2 -> 1
  }
  {  // settings audit S131-2: "Stops during transfer window" (+0x1789480) in events 2 / 9 and 0x31 (today 20 July 2023)
    World w = make_world(today);
    const uint32_t d22 = make_date(2023, 7, 22), d25 = make_date(2023, 7, 25), d17 = make_date(2023, 7, 17);
    for (uint32_t d : {today, d22, d25}) calendar_add(w, 9, d);
    calendar_add(w, 0x31, d17);
    w.user_wake_date = kDateInvalid;
    auto st = [&](uint32_t d, uint32_t stored) { return event_day_status(w, d, stored, false); };
    const uint32_t s = make_date(2023, 7, 16);  // +0x1789474: the last stop, 4 days before today
    CHECK(st(today, s) == 1 && st(d22, s) == 1);  // 0: only the wake date (today) and the stored date stop
    w.transfer_stops = 1;
    CHECK(st(today, s) == 2 && st(d22, s) == 2 && st(d22, kDateInvalid) == 2);  // every day
    w.transfer_stops = 5;  // the days run from the last stop to today, whatever date is asked about (0x14150D990 under emulation, session 145)
    CHECK(st(today, s) == 1 && st(d22, s) == 1 && st(d25, s) == 1);
    const uint32_t s15 = make_date(2023, 7, 15);
    CHECK(st(today, s15) == 2 && st(d25, s15) == 2);
    CHECK(st(d22, d25) == 1 && st(d25, d22) == 1 && st(d22, kDateInvalid) == 1);  // a stored date after today, or none: not counted
    w.transfer_stops = 31;  // "Never": still a stop 31 days after the last one
    CHECK(st(d25, make_date(2023, 6, 19)) == 2 && st(d25, make_date(2023, 6, 20)) == 1);
    w.user_wake_date = today;  // the wake date counts only with the setting 0
    CHECK(st(today, s) == 1);
    CHECK(event_day_status(w, d17, kDateInvalid, false) == 0);  // 0x31: only with the setting 0
    w.transfer_stops = 0;
    CHECK(st(today, s) == 2 && event_day_status(w, d17, kDateInvalid, false) == 2);
  }
  {  // the calendar row answers for its day in any year; the year and month tests use today; events 0x28 and 0x36; season-event days
    World w = make_world(today);
    calendar_add(w, 3, make_date(2023, 9, 1));
    calendar_add(w, 0xC, make_date(2023, 9, 2));
    calendar_add(w, 0x28, make_date(2023, 9, 3));
    calendar_add(w, 0x36, make_date(2023, 9, 4));
    auto st = [&](int y, int d) { return event_day_status(w, make_date(y, 9, d), kDateInvalid, false); };
    CHECK(st(2023, 1) == 2 && st(2024, 1) == 2);
    CHECK(st(2020, 2) == 2);  // 0xC: 2 because today is after 2020
    CHECK(st(2023, 3) == 0 && st(2023, 4) == 1);  // no play-off match of the user's club; no Champions League winner
    Match m; m.reg = 16; m.round = 51; m.date = make_date(2023, 8, 22);
    for (const Team& tm : w.teams) if (tm.user) m.away = tm.handle;
    w.matches.push_back(m);
    CHECK(st(2023, 3) == 2);
    MlTables t;
    t.competitions.season_events.push_back({13, calendar_row(make_date(2021, 8, 5)), 2021, 331, -1});
    CHECK(season_event_day(t.competitions, make_date(2024, 8, 5)) && !season_event_day(t.competitions, make_date(2024, 8, 6)));
  }
  if (fails) { std::printf("wake_date: %d failures\n", fails); return 1; }
  std::printf("wake_date: ok\n");
  return 0;
}
