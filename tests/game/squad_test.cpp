// roster_remove / roster_add (src/game/ml/squad.h). Acceptance criteria, written first:
//  1. Removal renumbers the slot map as Team_Squad_RemovePlayer does (read): the removed index's slot is emptied, every entry above it drops by one,
//     the roster closes up (verified game algorithm).
//  2. The bench (slots 11..39) is closed up (matches the game's dumps; the code was not read).
//  3. A vacated starting slot is refilled from the bench while the club has more than 10 players (the choice is ours); the map stays valid:
//     11 distinct starters, every entry below the roster size.
//  4. An add appends at index = old count and puts the player in the first free slot after the bench; adding to a club with a hole refills it.
//  5. A player not in the roster changes nothing.
//  6. set_starters writes the XI and keeps the map a permutation of the roster: no player twice, none dropped, bench order kept minus the new starters.
//  7. The World overloads keep the club slot (+0x12C): set to the club on joining (a loan: the holder), invalid on leaving; national and
//     exhibition sides never touch it (recovered rule and six dumps, FINDINGS 2026-11-18).
#include <algorithm>
#include <cstdio>
#include <optional>
#include "match/match_day.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/squad.h"

using namespace pes::ml;
static int fails = 0;
static const pes::team::RatingTables kRt;  // empty tables: the World overload runs the mode 1 repair, whose choice these checks do not test
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static Team make(size_t n) {
  Team t;
  for (size_t k = 0; k < n; ++k) t.roster.push_back(uint32_t(1000 + k));
  t.slots.fill(0xFF);
  for (size_t k = 0; k < n && k < 40; ++k) t.slots[k] = uint8_t(k);
  return t;
}
static bool valid(const Team& t) {
  std::array<bool, 256> seen{};
  for (size_t k = 0; k < 11; ++k) {
    if (t.slots[k] >= t.roster.size() || seen[t.slots[k]]) return false;
    seen[t.slots[k]] = true;
  }
  return true;
}

int main() {
  {  // 1 + 2: a bench player leaves
    Team t = make(20);
    CHECK(roster_remove(t, 1013), "present");
    CHECK(t.roster.size() == 19 && t.roster[13] == 1014, "closed up");
    for (size_t k = 0; k < 13; ++k) CHECK(t.slots[k] == k, "slot %zu = %d", k, t.slots[k]);
    for (size_t k = 13; k < 19; ++k) CHECK(t.slots[k] == k, "slot %zu = %d", k, t.slots[k]);  // old 14..19 drop to 13..18
    CHECK(t.slots[19] == 0xFF, "last slot empty");
  }
  {  // 2: gap in the bench closes
    Team t = make(20);
    t.slots[13] = 0xFF;  // bench slot 13 empty, entries after it stay
    CHECK(roster_remove(t, 1019), "present");
    CHECK(t.slots[13] == 14 && t.slots[14] == 15, "closed: %d %d", t.slots[13], t.slots[14]);
  }
  {  // 3: a starter leaves; the first bench entry takes his slot
    Team t = make(20);
    CHECK(roster_remove(t, 1004), "present");
    CHECK(valid(t), "valid");
    CHECK(t.slots[4] == 10, "bench head (old 11, now 10) starts: %d", t.slots[4]);
    CHECK(t.slots[11] == 11, "bench closed: %d", t.slots[11]);
  }
  {  // 3: no bench entry, an unslotted roster member fills it
    Team t = make(11);
    t.roster.push_back(2000);  // index 11, not in any slot
    CHECK(roster_remove(t, 1002), "present");
    CHECK(valid(t) && t.slots[2] == 10, "fills with the unslotted one: %d", t.slots[2]);
  }
  {  // 3: 10 players left, no refill
    Team t = make(11);
    CHECK(roster_remove(t, 1000), "present");
    CHECK(t.slots[0] == 0xFF, "a club of 10 keeps the hole");
  }
  {  // 4: add, and add refills a hole
    Team t = make(12);
    roster_add(t, 3000);
    CHECK(t.roster.size() == 13 && t.slots[12] == 12 && valid(t), "appended");
    Team u = make(10);
    roster_add(u, 3001);
    CHECK(u.roster.size() == 11 && u.slots[10] == 10 && valid(u), "11th player starts");
  }
  {  // 5
    Team t = make(15);
    const Team before = t;
    CHECK(!roster_remove(t, 9999) && t.roster == before.roster && t.slots == before.slots, "no change");
  }
  {  // 6
    Team t = make(14);
    std::array<int, 11> xi = {13, 12, 0, 1, 2, 3, 4, 5, 6, 7, 11};
    set_starters(t, xi);
    std::array<int, 14> count{};
    for (uint8_t s : t.slots) if (s != 0xFF) ++count[s];
    bool perm = true;
    for (int c : count) perm = perm && c == 1;
    CHECK(perm && valid(t), "permutation");
    CHECK(t.slots[0] == 13 && t.slots[10] == 11, "xi written");
    CHECK(t.slots[11] == 8 && t.slots[12] == 9 && t.slots[13] == 10, "bench keeps its order: %d %d %d", t.slots[11], t.slots[12], t.slots[13]);
    CHECK(t.slots[14] == 0xFF, "rest empty");
    std::array<int, 11> bad = {3, 3, -1, 99, 0, 1, 2, 4, 5, 6, 7};  // a repeat, a gap and an out-of-range entry
    set_starters(t, bad);
    CHECK(valid(t), "valid after a bad XI");
  }
  {  // 7: the club slot (Player::team0, +0x12C) through the World overloads: a move, a loan out and back, a release; national and
     // exhibition sides leave it alone (MLTransfer_Player_AddToTeam / RemoveFromTeam, read; six dumps).
    World w;
    w.players.resize(4000);
    w.dev.resize(4000);  // the mode 1 repair reads the players' getters (sim_team)
    auto club = [](uint32_t h) { Team t = make(15); t.handle = h; t.kind = 7; return t; };
    w.teams = {club(0x4000), club(0x8000), club(0xC000)};
    Team nat = make(15); nat.handle = 0x10000; nat.kind = 1; nat.non_club = true; nat.national = true;
    Team exh = make(0); exh.handle = 0x14000; exh.kind = 0x7B;
    w.teams.push_back(nat); w.teams.push_back(exh);
    const uint32_t p = 1003;  // in all three club rosters of make(); use club 0's
    for (Team& t : w.teams) t.roster.erase(std::remove(t.roster.begin(), t.roster.end(), p), t.roster.end());
    w.teams[0].roster.push_back(p);
    w.players[p].team0 = 0x4000;
    CHECK(roster_remove(w, w.teams[0], p, kRt) && w.players[p].team0 == kNoTeamSlot, "leaving a club clears slot 0: %x", w.players[p].team0);
    roster_add(w, w.teams[1], p, kRt);
    CHECK(w.players[p].team0 == 0x8000, "a move sets the new club: %x", w.players[p].team0);
    roster_remove(w, w.teams[1], p, kRt); roster_add(w, w.teams[2], p, kRt);
    CHECK(w.players[p].team0 == 0xC000, "a loan: the holding club: %x", w.players[p].team0);
    roster_remove(w, w.teams[2], p, kRt); roster_add(w, w.teams[1], p, kRt);
    CHECK(w.players[p].team0 == 0x8000, "loan return: the owner: %x", w.players[p].team0);
    roster_add(w, w.teams[3], p, kRt);
    CHECK(w.players[p].team0 == 0x8000, "a national squad leaves slot 0: %x", w.players[p].team0);
    roster_remove(w, w.teams[3], p, kRt);
    CHECK(w.players[p].team0 == 0x8000, "leaving a national squad leaves slot 0: %x", w.players[p].team0);
    roster_add(w, w.teams[4], p, kRt);
    CHECK(w.players[p].team0 == 0x8000, "an exhibition side leaves slot 0: %x", w.players[p].team0);
    CHECK(roster_remove(w, w.teams[1], p, kRt) && w.players[p].team0 == kNoTeamSlot, "a release clears slot 0: %x", w.players[p].team0);
    CHECK(!roster_remove(w, w.teams[1], p, kRt) && w.players[p].team0 == kNoTeamSlot, "not in the roster: nothing changes");
  }
  {  // 8: the kept-regen signing at the summer switch (sign_kept_regen: ComAgent_Offer_Check's squad limit, Team_SquadChangeAllowed +1)
    World w;
    w.players.resize(4000);
    w.dev.resize(4000);
    auto club = [](uint32_t h, size_t n) { Team t = make(n); t.handle = h; t.kind = 7; return t; };
    w.teams = {club(0x4000, 39), club(0x8000, 40), club(0xC000, 38)};
    for (size_t k = 0; k < 38; ++k) w.teams[2].roster[k] = uint32_t(2000 + k);  // own records, apart from the other clubs'
    // 39 players: one regen signs (40), a second the same day is refused and keeps no club.
    CHECK(squad_change_allowed(w, &w.teams[0], 1), "39 + 1 allowed");
    CHECK(sign_kept_regen(w, w.teams[0], 3500, kRt, 1000) && w.teams[0].roster.size() == 40, "39: signed");
    CHECK(has_offer_value_flag(w.players[3500]), "signed with an offer value > 0: record +0x144 bit 30 set");
    CHECK(w.players[3500].team0 == 0x4000 && w.players[3500].club164 == 0x4000, "slot 0 and +0x164 set: %x %x", w.players[3500].team0, w.players[3500].club164);
    w.players[3501].f147 = kF147OfferValue;
    CHECK(!sign_kept_regen(w, w.teams[0], 3501, kRt, 0) && w.teams[0].roster.size() == 40, "second same-day regen refused at 40");
    CHECK(w.players[3501].f147 == kF147OfferValue, "refused: bit 30 untouched");
    CHECK(w.players[3501].team0 == kNoTeamSlot && w.players[3501].club164 == Player{}.club164, "refused: no slot 0, +0x164 untouched");
    // 40 players: refused, nothing changes.
    CHECK(!squad_change_allowed(w, &w.teams[1], 1) && !sign_kept_regen(w, w.teams[1], 3502, kRt, 1000) && w.teams[1].roster.size() == 40, "40: refused");
    CHECK(w.players[3502].team0 == kNoTeamSlot, "40: slot 0 stays invalid");
    // 38 players with 2 loaned out (+0x14A bit 0, +0x160 = the club): 38 + 2 + 1 > 40 refused; with one loan back the regen signs.
    w.players[3600].f14a = 1; w.players[3600].loan_owner = 0xC000;
    w.players[3601].f14a = 1; w.players[3601].loan_owner = 0xC000;
    CHECK(!sign_kept_regen(w, w.teams[2], 3503, kRt, 1000), "loaned-out players count toward 40");
    w.players[3601].f14a = 0;
    w.players[3503].f147 = uint8_t(0x10 | kF147OfferValue);
    CHECK(sign_kept_regen(w, w.teams[2], 3503, kRt, 0) && w.teams[2].roster.size() == 39, "39 counted: signed");
    CHECK(w.players[3503].f147 == 0x10, "signed with offer value 0: bit 30 cleared, bit 28 kept");
    CHECK(squad_change_allowed(w, nullptr, 1), "no team: allowed");
    // T7 A1-2: ComAgent_Offer_SquadBlocked also refuses a player the user club's tracker holds (UserClub_TrackerHoldsPlayer, round
    // offsets 0 and 1): here an exchange player of a list-1 TeamContract (not in the user squad), in the previous round behind a later one.
    Contract ex;
    ex.kind = kContractTeam; ex.player = 3700; ex.members = {3504};
    Contract later;
    later.kind = kContractTeam; later.player = 3700;
    const uint16_t exid = register_contract(w.deals.station, ex, 1), lid = register_contract(w.deals.station, later, 1);
    w.deals.lists[1].push_back(TrackerSlot{{Negotiation{{Round{exid, 1}, Round{lid, 1}}}}});
    w.players[3600].f14a = 0;  // the other loan back: 39 counted, so only the tracker can refuse
    CHECK(squad_change_allowed(w, &w.teams[2], 1), "39 counted: the squad allows one more");
    CHECK(!sign_kept_regen(w, w.teams[2], 3504, kRt, 1000) && w.teams[2].roster.size() == 39, "held by the tracker (back 1): refused");
    CHECK(w.players[3504].team0 == kNoTeamSlot, "held: slot 0 stays invalid");
    w.deals.lists[1].clear();
    CHECK(sign_kept_regen(w, w.teams[2], 3504, kRt, 1000) && w.teams[2].roster.size() == 40, "no longer held: signed");
  }
  {  // 8b: execute_moves writes record +0x144 bit 30 (Player::f147 bit 6) = (the PlayerContract's offer value > 0), as
     // MLTransfer_Player_AddToTeam does with the wage (asm 0x140F141C5, session 108); a loan move has no contract and leaves it; a
     // contract move without its value leaves it and is reported; the other f147 bits are kept.
    World w;
    w.players.resize(4000);
    w.dev.resize(4000);
    auto club = [](uint32_t h, size_t n) { Team t = make(n); t.handle = h; t.kind = 7; return t; };
    w.teams = {club(0x4000, 30), club(0x8001, 30)};
    auto move = [&](uint32_t p, uint32_t to, bool loan, std::optional<int32_t> v) {
      Move m;
      m.player = p;
      m.to = to;
      m.loan = loan;
      if (loan) m.loan_end = make_date(2023, 6, 30);
      else m.contract_end = make_date(2024, 6, 30);
      m.wage = 100;
      m.offer_value = v;
      std::vector<std::string> issues;
      execute_moves(w, kRt, {m}, issues);
      return issues;
    };
    w.players[3700].f147 = 0x98;  // bits 3, 4 and 7
    CHECK(move(3700, 0x4000, false, 500).empty() && w.players[3700].f147 == 0xD8, "value 500: bit 6 set, others kept: %02x", w.players[3700].f147);
    CHECK(move(3700, 0x8001, false, 0).empty() && w.players[3700].f147 == 0x98, "successive move, value 0: cleared: %02x", w.players[3700].f147);
    w.players[3701].f147 = 0x50;
    CHECK(move(3701, 0x4000, false, -5).empty() && w.players[3701].f147 == 0x10, "negative value: cleared: %02x", w.players[3701].f147);
    w.players[3702].f147 = 0x50;
    CHECK(move(3702, 0x4000, true, std::nullopt).empty() && w.players[3702].f147 == 0x50, "loan: no contract, bit kept: %02x", w.players[3702].f147);
    w.players[3703].f147 = 0x10;
    CHECK(move(3703, 0x4000, true, 900).empty() && w.players[3703].f147 == 0x10, "loan: a value is ignored: %02x", w.players[3703].f147);
    w.players[3704].f147 = 0x50;
    const auto iss = move(3704, 0x4000, false, std::nullopt);
    CHECK(iss.size() == 1 && w.players[3704].f147 == 0x50, "contract move without a value: reported, bit kept");
    CHECK(w.players[3704].wage == 100 && w.players[3704].team0 == 0x4000, "the rest of the move still runs");
  }
  {  // 8: the captain byte (+0x251) through a removal (Team_Squad_RemovePlayer's slot walk, disassembly 0x141572200)
    Team t = make(20);
    t.captain = 15;
    squad_detail::renumber_after_removal(t, 3);
    CHECK(t.captain == 14, "a captain above the removed index drops with his slot: %d", t.captain);
    t.captain = 5;
    squad_detail::renumber_after_removal(t, 5);
    CHECK(t.captain == 5, "a removed captain's byte is left as it is: %d", t.captain);
    t.captain = 2;
    squad_detail::renumber_after_removal(t, 9);
    CHECK(t.captain == 2, "a captain below the removed index stays: %d", t.captain);
    // A retained byte past the roster (the last player was captain, no repair with 10 or fewer left) is no captain to every reader.
    Team s = make(10);
    s.captain = 9;
    s.roster.pop_back();
    squad_detail::renumber_after_removal(s, 9);
    CHECK(s.captain == 9 && s.captain >= s.roster.size(), "retained out of range: %d", s.captain);
    pes::match::SimTeam sim;
    sim.roster.resize(s.roster.size());
    for (size_t k = 0; k < sim.roster.size(); ++k) sim.roster[k].captain_score = 50 + int(k);
    std::array<int, 40> map;
    map.fill(-1);
    for (size_t k = 0; k < 9; ++k) map[k] = int(k);
    CHECK(pes::match::lineup_captain(sim, map, s.captain) == 8, "FinaliseA re-picks over an out-of-range captain (first maximum)");
    sim.roster[4].captain_score = 99;
    CHECK(pes::match::lineup_captain(sim, map, 2) == 2, "an available XI captain is kept even when not the best");
    sim.roster[2].available = false;
    CHECK(pes::match::lineup_captain(sim, map, 2) == 4, "an unavailable captain is replaced by the best available");
    CHECK(pes::match::captain_score(25, 0, 0, 0, 0) == 40 && pes::match::captain_score(33, 50, 7, 1, 1) == 92,
          "captain_score: %d %d", pes::match::captain_score(25, 0, 0, 0, 0), pes::match::captain_score(33, 50, 7, 1, 1));
  }
  {  // 9: MLTransfer_PhaseAfterMove (0x140F17A60) on every phase, and through the World removal
    for (int ph = 0; ph < 23; ++ph)
      for (int bucket = 0; bucket < 4; ++bucket) {
        pes::team::DevSamplePlayer d;
        d.phase = ph;
        d.bucket = bucket;
        d.progress = 77;
        d.phase_mark = 1;
        phase_after_move(d);
        const bool reset = ph == 1 || ph == 2 || ph == 0x12;
        CHECK(d.phase == (ph == 1 || ph == 2 ? 0 : ph == 0x12 ? 0xD : ph) && d.bucket == (reset ? 0 : bucket), "phase %d bucket %d -> %d %d", ph, bucket, d.phase, d.bucket);
        CHECK(d.progress == 77 && d.phase_mark == 1, "phase %d: progress and mark untouched", ph);
      }
    World w;
    w.players.resize(3);
    w.dev.resize(3);
    Team club;
    club.handle = 0x4000;
    club.kind = 1;
    club.roster = {0, 1};
    club.slots.fill(0xFF);
    club.slots[0] = 0; club.slots[1] = 1;
    w.dev[0].phase = 0x12; w.dev[0].bucket = 2;
    w.dev[1].phase = 6;    w.dev[1].bucket = 3;
    w.dev[2].phase = 1;    w.dev[2].bucket = 1;
    CHECK(roster_remove(w, club, 0, kRt) && w.dev[0].phase == 0xD && w.dev[0].bucket == 0, "a removed 0x12 player becomes 0xD: %d", w.dev[0].phase);
    CHECK(w.dev[1].phase == 6 && w.dev[1].bucket == 3, "a player who stays is untouched");
    CHECK(!roster_remove(w, club, 2, kRt) && w.dev[2].phase == 1 && w.dev[2].bucket == 1, "a failed removal resets nothing");
  }
  {  // 10: Lineup_LinkValue's tie (ML): a player of the user club's squad whose slot 0 is the user club (a user player on call-up)
    World w;
    w.players.resize(4);
    w.dev.resize(4);
    Team user;
    user.handle = 0x4000; user.user = true; user.roster = {0, 1};
    Team nat;
    nat.handle = 0x10000; nat.national = true; nat.roster = {0, 1, 2};
    w.teams = {user, nat};
    w.players[0].team0 = 0x4000;   // tied
    w.players[1].team0 = 0x8000;   // in the user roster, slot 0 elsewhere: not tied
    w.players[2].team0 = 0x4000;   // slot 0 the user club, not in its roster: not tied
    const auto s = pes::ml::sim_team(w, w.teams[1]);
    CHECK(s.roster[0].user_tied && !s.roster[1].user_tied && !s.roster[2].user_tied, "tie: %d %d %d", s.roster[0].user_tied,
          s.roster[1].user_tied, s.roster[2].user_tied);
  }
  std::puts(fails ? "FAILED" : "squad ok");
  {  // 11: the agents-off winter leavers (winter_retirements through run_winter_window_day, day 2) sign through sign_kept_regen:
     // a club that cannot take one more refuses; the refused record keeps no club, no slot 0 and no contract (session 102: club 1218 at 40),
     // and the draws equal those of an unrefused run (the contract draw is taken either way).
    auto run = [](size_t squad, Team* out_team, std::vector<Player>* out_players) {
      World w;
      w.players.resize(1100);
      w.dev.resize(1100);
      Team c = make(squad);
      c.handle = 0x4000; c.kind = 7;
      w.teams = {c};
      w.year = 2023;
      w.date = make_date(2023, 1, 2);
      for (uint32_t i = 100; i < 120; ++i) {  // 20 leavers in state 4 whose club when they left (+0x160) is the club
        w.dev[i].present = true;
        w.players[i].w13c = 4;
        w.players[i].loan_owner = 0x4000;
        w.players[i].team0 = kNoTeamSlot;
      }
      MlTables tab;
      pes::competition::Xorshift128 rng;
      rng.s = {1, 2, 3, 4};
      run_winter_window_day(w, tab, 2, rng, nullptr);
      *out_team = w.teams[0];
      *out_players = w.players;
      return rng.s;
    };
    Team t39, t20;
    std::vector<Player> p39, p20;
    const auto s39 = run(39, &t39, &p39);
    const auto s20 = run(20, &t20, &p20);
    CHECK(s39 == s20, "refusals take the same draws as signings");
    CHECK(t39.roster.size() == 40, "39: one regen signs, the rest are refused: %zu", t39.roster.size());
    size_t at_club20 = 0, refused = 0;
    for (uint32_t i = 100; i < 120; ++i) {
      const bool in39 = std::find(t39.roster.begin(), t39.roster.end(), i) != t39.roster.end();
      CHECK(in39 == (p39[i].team0 == 0x4000), "slot 0 matches membership: %u", i);
      if (!in39) CHECK(p39[i].team0 == kNoTeamSlot && p39[i].contract_year == 0, "not signed: no slot 0, no contract: %u", i);
      const bool in20 = std::find(t20.roster.begin(), t20.roster.end(), i) != t20.roster.end();
      at_club20 += in20;
      refused += in20 && !in39;
      if (in20 && !in39) CHECK((p39[i].w13c & 0xF) == 0 && p39[i].club164 == Player{}.club164, "refused: state 0, +0x164 untouched: %u", i);
    }
    CHECK(at_club20 >= 2 && refused == at_club20 - 1, "every placement after the 40th is refused: %zu placed at 20, %zu refused at 39", at_club20, refused);
  }
  return fails ? 1 : 0;
}
