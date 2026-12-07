// Preseason deal records (apply_deals through run_preseason_day) on the start dump of the audit, for a season that is not 2021.
// Checks what the deals must leave behind: loans carry an end date, an owner and the loan flag; permanent moves clear them; contracts end
// after the world's season; free signings sign an existing free agent (no record is made up), with a contract and a wage. No deal touches a side that is not a club
// (national and special sides, the exhibition sides: audit finding 13). Skips (77) without PES_DATA / PES_PRIVATE.
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/squad.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static int club_of(const World& w, uint32_t idx) {
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const Team& t = w.teams[k];
    if (!is_club_team(t)) continue;
    for (uint32_t i : t.roster) if (i == idx) return int(k);
  }
  return -1;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.derbies = pes::platform::read_derbies(data);
  std::ifstream f(std::string(priv) + "/probe38/edit38_1.bin", std::ios::binary);
  const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
  if (raw.empty() || !tab.complete()) { std::printf("start dump or tables missing: skipped\n"); return 77; }
  CHECK(!pes::platform::read_ml_tables(std::string(priv) + "/probe38/edit38_1.bin").complete(), "a file other than the pinned exe is refused");
  World w = pes::platform::load_ml_world(raw);
  for (Team& t : w.teams) t.user = false;
  const int year = 2023;  // not the 2021 the model's constants came from
  w.date = make_date(year, 7, 1);
  const World w0 = w;
  const size_t n0 = w.players.size();
  std::vector<int> club0(n0);
  std::vector<Player> p0 = w.players;
  for (size_t i = 0; i < n0; ++i) club0[i] = club_of(w, uint32_t(i));
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  size_t deals = 0;
  for (int d = 181; d <= 211; ++d) deals += run_preseason_day(w, tab, d, rng);
  long long wage_sum = 0;
  size_t winter_contracts = 0, loaned_moved = 0, loans = 0, perms = 0, fresh = 0, owner_is_seller = 0, same_contract = 0;
  for (size_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    CHECK(i < n0, "a record was made up: %zu", i);
    const int c1 = club_of(w, uint32_t(i));
    if (p0[i].loan_end && c1 != club0[i] && club0[i] >= 0) ++loaned_moved;  // a loaned player is not sold or loaned on (game: 0 of 3,000 moves)
    if (c1 >= 0 && club0[i] < 0) {  // a free agent signed: an existing record, placed, with a contract and a wage
      ++fresh;
      CHECK(p.contract_year > year && p.contract_year <= year + 6 && (p.contract_month == 8 || p.contract_month == 1), "free signing %zu contract %d/%d", i, p.contract_year, p.contract_month);
      CHECK(p.wage > 0, "free signing %zu has wage %d", i, p.wage);
      CHECK((p.w13c & 0xF) == 0 && (p.loan_end || !(p.f14a & 1)), "free signing %zu keeps a free state or a loan flag without a loan (state %u, f14a %u)", i, p.w13c & 0xF, p.f14a);  // loaned out again in the window is fine
      CHECK(p0[i].age == p.age && (p0[i].w13c >> 26 & 1) == 0 && (p0[i].w13c & 0xF) != 3 && (p0[i].w13c & 0xF) != 4, "free signing %zu was not a free agent (age %d, state %u)", i, p0[i].age, p0[i].w13c & 0xF);
      wage_sum += p.wage;
      winter_contracts += p.contract_month == 1;
      continue;
    }
    if (c1 < 0 || c1 == club0[i]) continue;
    if (club0[i] < 0) continue;
    if (p.loan_end && !p0[i].loan_end) {
      ++loans;
      const uint32_t y = p.loan_end & 0xFFFF, m = p.loan_end >> 16 & 0xFF, d = p.loan_end >> 24;
      CHECK((y == uint32_t(year) && m == 12 && d == 31) || (y == uint32_t(year) + 1 && m == 6 && d == 30), "loan end %u-%u-%u", y, m, d);
      owner_is_seller += p.loan_owner == w.teams[size_t(club0[i])].handle;  // not always: a player moved twice in the window
      CHECK(p.f14a & 1, "loan flag of %zu", i);
      same_contract += p.contract_year == p0[i].contract_year;
    } else if (!p.loan_end) {
      ++perms;
      CHECK(!(p.f14a & 1), "permanent mover %zu keeps the loan flag", i);
      CHECK(p.contract_year > year, "mover %zu contract %d", i, p.contract_year);
    }
  }
  // The 40-player limit counts the club's players on loan elsewhere (transfer_model.h Club::loaned_out): after the window no club holds more than
  // 40 with them, and when every loan has ended and come back (a returning loanee is the case the limit is for) no squad is over 40.
  {
    auto over_40 = [](const World& x) {
      std::vector<int> out(x.teams.size(), 0);
      std::vector<uint8_t> seen(x.players.size(), 0);
      for (size_t k = 0; k < x.teams.size(); ++k) {
        if (!is_club_team(x.teams[k])) continue;
        for (uint32_t i : x.teams[k].roster) {
          if (seen[i]++) continue;
          const Team* ow = x.team_of(x.players[i].loan_owner);
          if (x.players[i].loan_end && ow && is_club_team(*ow) && ow != &x.teams[k]) ++out[size_t(ow - x.teams.data())];
        }
      }
      size_t n = 0;
      for (size_t k = 0; k < x.teams.size(); ++k) n += is_club_team(x.teams[k]) && x.teams[k].roster.size() + size_t(out[k]) > 40;
      return n;
    };
    CHECK(over_40(w0) == 0, "the start dump has %zu clubs over 40 with their loanees", over_40(w0));
    CHECK(over_40(w) == 0, "%zu clubs over 40 with their loanees after the window", over_40(w));
    World v = w;
    v.date = make_date(year + 5, 7, 1);
    const size_t back = return_due_loans(v, tab.rating);
    size_t big = 0;
    for (const Team& t : v.teams) big += is_club_team(t) && t.roster.size() > 40;
    std::printf("loan returns after the window: %zu back, clubs over 40: %zu\n", back, big);
    CHECK(back > 100 && big == 0, "%zu loans back, %zu clubs over 40", back, big);
  }
  size_t bad_owner = 0;  // every loaned player has an owner team other than the holder
  for (size_t i = 0; i < w.players.size(); ++i) {
    if (!w.players[i].loan_end) continue;
    const Team* ow = w.team_of(w.players[i].loan_owner);
    const int holder = club_of(w, uint32_t(i));
    if (!ow || !is_club_team(*ow) || (holder >= 0 && w.teams[size_t(holder)].handle == ow->handle)) {
      if (!bad_owner++) std::printf("first bad owner: player %zu loan_owner 0x%X holder %d was on loan %d old club %d\n", i, w.players[i].loan_owner, holder, p0[i].loan_end != 0, i < n0 ? club0[i] : -2);
    }
  }
  CHECK(bad_owner == 0, "%zu loaned players without a valid owner club", bad_owner);
  // Nobody moved to or from a side that is not a club: the rosters of those sides are what the dump had.
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (!is_club_team(w.teams[k])) CHECK(w.teams[k].roster == w0.teams[k].roster, "non-club side %zu changed its roster", k);
  std::printf("preseason %d: %zu deals, %zu loans, %zu permanent moves, %zu free signings (mean wage %lld)\n", year, deals, loans, perms, fresh, fresh ? wage_sum / (long long)fresh : 0LL);
  CHECK(owner_is_seller * 10 >= loans * 9 && same_contract * 10 >= loans * 9, "loans: owner is the seller %zu, contract kept %zu of %zu", owner_is_seller, same_contract, loans);
  CHECK(loaned_moved == 0, "%zu loaned players moved on", loaned_moved);
  CHECK(w.players.size() == n0, "records made up: %zu", w.players.size() - n0);
  CHECK(loans > 100 && perms > 100 && fresh > 50, "too few deals of a kind");
  CHECK(winter_contracts * 100 >= fresh * 20 && winter_contracts * 100 <= fresh * 60, "free signings on a winter contract: %zu of %zu (game 64 of 159)", winter_contracts, fresh);
  // Loan returns (the switch does it on 1 July, the 1 January step on 1 January): every loan that has ended goes back to its owner, none is left overdue.
  {
    World v = w0;
    for (Team& t : v.teams) t.user = false;
    v.date = make_date(2021, 12, 31);
    size_t due = 0, kept = 0;
    std::vector<uint32_t> ids;
    for (uint32_t i = 0; i < v.players.size(); ++i) {
      if (!v.players[i].loan_end) continue;
      if ((v.players[i].loan_end & 0xFFFF) <= 2021) {  // ends in 2021 (the dump's loans end 2021-06 or 2021-12)
        ++due; ids.push_back(i); } else ++kept;
    }
    const size_t back = return_due_loans(v, tab.rating);
    size_t overdue = 0, at_owner = 0;
    for (uint32_t i : ids) {
      overdue += v.players[i].loan_end != 0;
      const Team* ow = v.team_of(w0.players[i].loan_owner);
      at_owner += ow && std::count(ow->roster.begin(), ow->roster.end(), i) == 1;
    }
    size_t still_loaned = 0;
    for (const Player& p : v.players) still_loaned += p.loan_end != 0;
    std::printf("loan returns on 31 December 2021 from the March 2021 dump: %zu due, %zu went back, %zu at their owner, %zu overdue left, %zu loans not due kept\n", due, back, at_owner, overdue, kept);
    CHECK(due > 100 && overdue == 0 && still_loaned == kept && back + 20 >= due && at_owner + 20 >= due, "loan returns");
  }
  // The switch (retirements, regens, loan returns, deals) leaves every national and special side's squad as it was: the game's reset keeps a record in its
  // national squad (probes 38 to 49: the 102 national sides hold the same 2,346 entries in every dump, across the 1 July switch too).
  {
    World v = w0;
    for (Team& t : v.teams) t.user = false;
    v.date = make_date(2021, 7, 1);
    pes::competition::Xorshift128 r2;
    r2.s = {123456789u, 362436069u, 521288629u, 88675123u};
    run_season_switch(v, tab, r2);
    size_t changed = 0, national = 0;
    for (size_t k = 0; k < v.teams.size(); ++k)
      if (!is_club_team(v.teams[k])) { changed += v.teams[k].roster != w0.teams[k].roster; national += v.teams[k].national && v.teams[k].roster.size() >= 11; }
    std::printf("after the switch: %zu national sides with 11 or more players, %zu non-club squads changed\n", national, changed);
    CHECK(changed == 0 && national == 102, "non-club squads changed %zu, national sides with a squad %zu", changed, national);
  }
  // Departures before the switch-day deals (Retirement_PostPlayerLeaves / TransferManager_OnPlayerLeaves; probe 42's switch day: the 775
  // departures run before the first deal removal). From the game's own 30 June 2022 dump (probe 47 dump 11, after the winter roll) and its 1 July
  // dump 12: every flagged club player the game lets go (its 30 June IccEligible gate) leaves his club in the pre-build part, all those removals come after the loan returns and
  // before the first deal removal, no deal takes a departed player, and the post-build part retires or frees every one of them.
  {
    std::ifstream f47(std::string(priv) + "/probe47/edit47_11.bin", std::ios::binary);
    const std::vector<uint8_t> raw47((std::istreambuf_iterator<char>(f47)), {});
    if (raw47.empty()) {
      std::printf("probe 47 dump 11 missing: departure check skipped\n");
    } else {
      World v = pes::platform::load_ml_world(raw47);
      const World v0 = v;
      std::vector<int> c0(v.players.size());
      for (size_t i = 0; i < v.players.size(); ++i) c0[i] = club_of(v, uint32_t(i));
      // The game's departures: flagged club players of dump 11 whose flag is gone in the game's 1 July dump 12 (retired and reused for a
      // regen, or left as a free record). The ones the game keeps, flagged at their club, are the 30 June IccEligible gate's
      // (Retirement_PostPlayerLeaves(1), 0x140FD10D0): 4 month-8 players of non-ICC clubs stay, 6 month-1 players of ICC clubs leave,
      // so the earlier contract-month-8 rule was not the game's (2026-11-30).
      std::ifstream f12(std::string(priv) + "/probe47/edit47_12.bin", std::ios::binary);
      const std::vector<uint8_t> raw12((std::istreambuf_iterator<char>(f12)), {});
      CHECK(!raw12.empty(), "probe 47 dump 12 missing: the game's departure set cannot be taken");
      const World g = raw12.empty() ? World{} : pes::platform::load_ml_world(raw12);
      size_t want = 0;
      std::vector<uint8_t> flagged(v.players.size(), 0);
      for (size_t i = 0; i < v.players.size() && i < g.players.size(); ++i)
        if (v.dev[i].present && c0[i] >= 0 && (v.players[i].w13c >> 26 & 1) && !(g.players[i].w13c >> 26 & 1)) { flagged[i] = 1; ++want; }
      static std::vector<uint32_t> order;  // removals in order (the removal observer)
      static std::vector<std::pair<uint32_t, uint32_t>> moves;  // per removal: the two team handles the observer gets
      order.clear(); moves.clear();
      g_remove_observer = [](const World&, const Team& a, const Team& b, uint32_t p) { order.push_back(p); moves.push_back({a.handle, b.handle}); };
      pes::competition::Xorshift128 r3;
      r3.s = {123456789u, 362436069u, 521288629u, 88675123u};
      SwitchReport rep = run_season_switch_pre(v, tab, r3);
      g_remove_observer = nullptr;
      std::vector<uint8_t> departed(v.players.size(), 0);
      size_t club_departures = 0;  // the game's departure set below is its club players; flagged records at no club are freed too (session 94)
      for (const auto& [idx, club] : rep.departed) { departed[idx] = c0[idx] >= 0; club_departures += c0[idx] >= 0; CHECK(club == c0[idx], "departure %u recorded at club %d, was at %d", idx, club, c0[idx]); }
      size_t missing = 0, still_rostered = 0;
      for (size_t i = 0; i < v.players.size(); ++i) {
        missing += flagged[i] && !departed[i];
        still_rostered += departed[i] && club_of(v, uint32_t(i)) >= 0;
      }
      // the order: loan returns (loans due on 30 June), then the departures, then the deals
      auto is_return = [&](uint32_t i) { return v0.players[i].loan_end && (v0.players[i].loan_end & 0xFFFF) <= 2022 && !departed[i]; };
      long last_departure = -1, first_deal = -1, first_departure = -1, last_return = -1;
      std::vector<uint8_t> removed_before(v.players.size(), 0);  // a returned loan player can be sold by a later deal: only his first removal is the return
      for (size_t k = 0; k < order.size(); ++k) {
        const uint32_t i = order[k];
        const bool first_removal = !removed_before[i];
        removed_before[i] = 1;
        if (departed[i]) { last_departure = long(k); if (first_departure < 0) first_departure = long(k); }
        else if (is_return(i) && first_removal) last_return = long(k);
        else if (first_deal < 0) first_deal = long(k);
      }
      std::printf("switch 2022 (probe 47 dumps 11, 12): %zu game departures, %zu departed, removals %zu (returns up to %ld, departures %ld to %ld, first deal %ld)\n",
                  want, club_departures, order.size(), last_return, first_departure, last_departure, first_deal);
      if (missing || club_departures != want) {  // diagnostic: the records on which the departure set and the flag rule disagree, with the game's next dump
        for (size_t i = 0, shown = 0; i < v.players.size() && shown < 12; ++i)
          if (flagged[i] != departed[i]) {
            ++shown;
            const int gc = raw12.empty() ? -2 : club_of(g, uint32_t(i));
            std::printf("  %s %zu: club %d (team %u) month %d loan_end %08x f14a %x w13c %08x | game after: club %d w13c %08x\n", flagged[i] ? "missing" : "extra", i, c0[i],
                        c0[i] >= 0 ? v0.teams[size_t(c0[i])].handle >> 14 : 0u, v0.players[i].contract_month, v0.players[i].loan_end, v0.players[i].f14a, v0.players[i].w13c,
                        gc, raw12.empty() ? 0u : g.players[i].w13c);
          }
      }
      CHECK(want > 500 && missing == 0 && club_departures == want,"departures: %zu of %zu flagged, %zu missing", club_departures, want, missing);
      CHECK(still_rostered == 0, "%zu departed players are in a club squad after the deals", still_rostered);
      if (last_return >= first_departure && last_return >= 0) {  // diagnostic: the late removal counted as a loan return
        const uint32_t i = order[size_t(last_return)];
        std::printf("  late return %ld: record %u loan_end %08x month %d w13c %08x club before %d, game after %d; teams %u -> %u, loan owner %u\n", last_return, i, v0.players[i].loan_end,
                    v0.players[i].contract_month, v0.players[i].w13c, c0[i], i < g.players.size() ? club_of(g, i) : -2,
                    moves[size_t(last_return)].first >> 14, moves[size_t(last_return)].second >> 14, v0.players[i].loan_owner >> 14);
        for (size_t k = 0; k < order.size(); ++k) if (order[k] == i) std::printf("  record %u removed at %zu\n", i, k);
      }
      CHECK(last_return < first_departure && (first_deal < 0 || last_departure < first_deal), "removal order: returns, departures, deals");
      run_season_switch_post(v, tab, r3, rep);
      std::vector<uint8_t> out(v.players.size(), 0);
      for (uint32_t i : rep.retired_ids) out[i] = 1;
      for (uint32_t i : rep.left_ids) out[i] = 1;
      size_t not_out = 0, signed_on = 0;
      for (const auto& [idx, club] : rep.departed) { not_out += !out[idx]; signed_on += club_of(v, idx) >= 0 && v.players[idx].age > 16; }
      std::printf("  after the post-build part: %zu departed players neither retired nor left free, %zu signed by a club\n", not_out, signed_on);
      CHECK(not_out == 0 && signed_on == 0, "departed players: %zu not retired or freed, %zu at a club", not_out, signed_on);
      // Agents on (session 94): TransferManager_OnPlayerLeaves frees a flagged record at no club too (decompile 0x140F153B0: its only early
      // return is an invalid player ref), before the agents' index rebuild: state 4, flag and contract cleared, recorded with club -1. A
      // flagged club-less record that stays flagged is one the 30 June gate (the user club's IccEligible) keeps.
      World va = v0;
      pes::competition::Xorshift128 r4;
      r4.s = {123456789u, 362436069u, 521288629u, 88675123u};
      const SwitchReport ra = run_season_switch_pre(va, tab, r4, true);
      size_t freed = 0, bad = 0, kept = 0;
      for (const auto& [idx, club] : ra.departed) {
        if (club >= 0) continue;
        ++freed;
        const Player& p = va.players[idx];
        bad += (p.w13c & 0xF) != 4 || (p.w13c >> 26 & 1) || p.contract_year != 0 || c0[idx] >= 0;
      }
      for (size_t i = 0; i < v0.players.size(); ++i) kept += v0.dev[i].present && c0[i] < 0 && (v0.players[i].w13c >> 26 & 1) && (va.players[i].w13c >> 26 & 1);
      std::printf("  agents on: %zu flagged club-less records freed (%zu wrong), %zu kept flagged by the gate\n", freed, bad, kept);
      CHECK(freed > 0 && bad == 0, "agents on: %zu club-less departures, %zu not freed as OnPlayerLeaves frees", freed, bad);
    }
  }
  std::printf(fails ? "FAILED\n" : "OK\n");
  return fails ? 1 : 0;
}
