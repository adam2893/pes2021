// Master League day driver: chains the ported per-day systems in the order the game runs them (probe 38 log order,
// confirmed by the draw-site blocks of probes 38 and 40; guide track C). Pure logic on plain data: the platform layer
// builds an MlWorld from an EditData dump (src/platform/pc/editdata.h); nothing here knows the game's layouts.
//
// One run_day call = one ML "day step": the CPU matches dated today, then the advance to the next date that has
// matches (days_passed >= 1). Order inside the step (fidelity per system):
//   1 CPU matches, day-table order         exact (match_day.h); the user club's matches are skipped unless
//                                           MlOptions::sim_user_matches (the probe logs show the game simulating them)
//   2 weekly young-player roll             exact bounds (weekly_roll.h); firing rule probable, see weekly_due
//   3 unmodelled draw (game 0x1412E0063)   hook only
//   4 daily development sample             exact (dev_sample.h)
//   5 post-match morale pass               exact (morale.h), turn of a month first; non-club sides skipped; the condition boost reads boost_regulation_allowed (row +0x230)
//   6 injury countdown                     days out drop by the days passed (injury.h); the block's own draws unmodelled
//   7 condition pass for the stop date     exact (condition.h), user-club stamina recovered and national duty stamina set first; skipped when no match is dated then
//   8 user-club condition boost            exact on probe 39 (condition_boost.h), when the stop date has a user match
//                                           (guess: not for competition 108, which has none in probes 38/40)
//   9 daily player-event roll              player_event.h; real roll when MlOptions::player_events is set, else hook only
// shortcut: the world keeps no injuries from matches, club stamina loss, form or results; ages advance only at the season switch.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
#include <string>
#include <vector>

#include "ml/mail.h"
#include "ml/news_item.h"
#include "ml/date.h"
#include "ml/pass_deal.h"
#include "competition/derby.h"
#include "competition/xorshift_alt.h"
#include "competition/filing.h"
#include "competition/fixtures.h"
#include "ml/coaches.h"
#include "ml/manager_automation.h"
#include "ml/manager_history.h"
#include "ml/manager_offers.h"
#include "ml/finance.h"
#include "ml/ml_tables.h"
#include "ml/scenes.h"
#include "ml/text_tables.h"
#include "ml/title_race.h"
#include "ml/objectives.h"
#include "match/match_interface.h"
#include "ml/player_event.h"
#include "scout/club_plan_types.h"
#include "scout/scout_block.h"
#include "competition/league_order.h"
#include "competition/match_sim.h"
#include "competition/standings.h"
#include "match/match_day.h"
#include "team/condition_boost.h"
#include "team/dev_sample.h"
#include "ml/date.h"
#include "ml/user_tracker.h"
#include "team/development.h"
#include "team/regen.h"
#include "team/rating.h"
#include "team/tactics.h"
#include "team/weekly_roll.h"

namespace pes::competition { struct GroupDrawTeam; }

namespace pes::ml {

// Team-record fields the search reads that ml::Team does not hold (loaded by the platform, one per team record, in w.teams order): +0x63C raw,
// the three region / regulation shorts +0x664 (a player's region +0x144 and the league regulation are both compared with them), the league
// handles +0x678, and the two handle triples +0x658 and +0x630.
struct TeamSearchFields {
  uint32_t w63c = 0;
  // The fields of Team.bin that +0x63C holds, by their first bit there. The last three are the club's transfer policy.
  void set_policy(uint32_t b5, uint32_t b9, uint32_t b15, uint32_t b25, uint32_t b27, uint32_t b29) { w63c = b5 << 5 | b9 << 9 | b15 << 15 | b25 << 25 | b27 << 27 | b29 << 29; }
  void clear_policy() { w63c = (w63c & 0xA8000000u) | 0x28000000u; }  // the manager's club when a career starts with its original line-up
  std::array<uint16_t, 3> region3{};
  std::array<uint32_t, 3> league_slot{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  std::array<uint32_t, 3> league_value{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};  // +0x66C: the league values the try kinds 11..13 match
  std::array<uint32_t, 3> link_a{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  std::array<uint32_t, 3> link_b{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  // read by the club pass's offers (scout/club_pass.h), not by the search: +0x598 (a fee figure; -1 in every vanilla record), +0x648 (the
  // fee limit FUN_140F2D1D0 scales; 0 = the tier table's) and the three related-club handles +0x684 (FUN_140F1C740)
  int32_t w598 = -1;
  int32_t w648 = 0;
  int32_t preset_transfer = 0;  // +0x644, Team.bin: the transfer budget a manager starts with there; 0 = from the squad's value (Finance_InitBudgets)
  std::array<uint32_t, 3> related{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
};

struct SearchLayer {
  int layer = 0;
  std::vector<uint32_t> clubs;  // team handles, shuffled
  uint32_t cursor = 0;          // layer object +0x20
  int set = 2;                  // layer object +0x24: the process set the next batch runs (2..4); the constructor 0x140F9A2B0 starts it at 2
};

// The CPU player search's index (agent +0x268 + 0x198; scout/player_search.cpp): 70 buckets by the 0xD rating (40..109) at the last
// PlayerSearch_Index_Rebuild, one 0x18-byte entry per player. It lives with the agent component: built with the layers, rebuilt only on the
// 1 January / 1 July step (RebuildStep), otherwise only refreshed, so its buckets and marks carry over between days (FINDINGS session 88).
struct SearchIndexEntry {
  uint32_t player = 0, team = 0xFFFFFFFFu, league_value = 0xFFFFFFFFu, flags = 0, mask = 0;  // ref, team handle, league value, flags, position mask
};
struct SearchIndex {
  std::array<std::vector<SearchIndexEntry>, 70> buckets{};
  bool built = false;
};



struct Player {
  int age = 0;
  int cond = 2;       // condition level 0..4
  int stamina = 100;  // 0..100
  int days_out = 0;   // injury days left; 0 = available. Record byte +0x148, its only store (f148 does not hold it)
  int morale = 0;     // +0x13C bits 18..24 (0..100)
  int32_t wage = 0;          // +0x15C (units of 100 EUR, probable)
  int contract_year = 0;     // +0x138 (0 = none, the game's 0xFFFF)
  int contract_month = 0;    // +0x13A: 8 (summer) or 1 (winter)
  uint32_t f13c = 0;         // +0x13C >> 6 & 0xFFF, the monthly income factor (meaning not read)
  uint32_t team0 = 0xFFFFFFFFu;  // +0x12C: team handle of slot 0 (player_event gate)
  uint32_t w13c = 0;             // +0x13C raw (player_event gate: bits 4, 5, 26)
  int age_adj = 0;               // EditData +0x1676324 + 4 * index, bits 24..27 signed (player_event type 18)
  uint32_t growth = 0;           // the same word: bits 0..8 and 9..16 are the season development's growth and decline factors (percent)
  int f149 = 0;                  // byte +0x149, its only store (adds f149 / 500 to the wage rule's factor, finance.h player_value; 0 on a reset player)
  uint32_t f14a = 0;             // +0x14A, the one store of this record byte: bit 0 = on loan (on_loan), bits 1 / 2 = transfer / loan listed,
                                 // bit 3 = youth intake exclusion (+0x148 bit 19)
  uint32_t loan_end = 0;         // +0x16C date word (year | month << 16 | day << 24); 0 = not on loan (the game stores 0xFFFFFFFF)
  uint32_t loan_owner = 0xFFFFFFFFu;  // +0x160: parent club handle while on loan, else the previous club
  uint32_t club164 = 0xFFFFFFFFu;     // +0x164: the club the record belongs to (a youth-list player keeps his parent club here)
  uint32_t f144 = 0;                  // +0x144 (u16): region, compared with the user club's country by the youth intake
  uint32_t f148 = 0;                  // +0x148 dword: only its byte 3 (+0x14B, meaning not read; 0 at creation). Bytes 0, 1 and 2 have one
                                      // store each: days_out, f149 and f14a (C26a, C26do, C26-f149)
  uint32_t home_club = 0xFFFFFFFFu;   // +0x14C: a club handle (Player.bin +0x00 as id << 14, written by the loader); read by the setup's phase pass and the squad meter
  uint32_t stored_wage = 0;           // +0x170: Finance_Player_WageValue's first choice (the club pass's offers, scout/club_pass.h)
  uint32_t stored_value = 0;          // +0x174: Finance_Player_Value's
  // +0x178, +0x179: the age and rating when +0x174 was stored (Player_LoadDerivedFields at creation; the 2022 dumps still hold the
  // creation values). Finance_Player_Value scales +0x174 by the change since; loaded record fields like stored_value.
  uint8_t stored_age = 0;
  uint8_t stored_rating = 0;
  // +0x147 bits 3..7 (byte & 0xF8; bits 0..2 are `cond`). Bit 6 = the +0x144 dword's bit 30, "the current contract carries an offer value"
  // (kF147OfferValue; writers and readers below). Bit 4 = +0x144 bit 28: set by PlayerRecord_Init (or 0x12640000) on every record, cleared
  // only by ML_UserClub_DailyUpdate (0x1413309F2, with bit 27; not ported). Bits 3, 5, 7: 0 at creation (probe 62), writers not read.
  uint8_t f147 = 0;
  uint32_t joined = kDateInvalid;     // +0x168: the day he joined his club for good (a loan and its end leave it; execute_moves)
  uint16_t shirt = 0;                 // his number in his club (team +0x29A by the place in the squad); 0 in no club. ml/shirt_numbers.h
  uint16_t shirt_wanted = 0;          // +0x140 bits 7-16: the number he had when the career was made. Belongs to the running program: no save holds it
  uint16_t nation_shirt = 0;          // the same two for the squad of his national team; 0 when he is not in it
  uint16_t nation_shirt_wanted = 0;   // +0x140 bits 17-26: his number there in the game's files
  uint32_t id30 = 0;                  // +0x30: the record id, the high dword of every squad ref to this record (a regen keeps it: FINDINGS 2026-11-18)
};

// A player's contract end as a date word: the World keeps year and month; the end day is the month's last (the remap's ends are 31 August
// and 31 January: probe 64, 17,165 of 17,165). Date_Invalid when there is no contract.
inline uint32_t contract_date(const Player& p) {
  return p.contract_year == 0 ? kDateInvalid : make_date(p.contract_year, p.contract_month, month_length(p.contract_month));
}

struct Team {
  uint32_t handle = 0;
  int kind = 0;               // 0 = no club (national or unassigned teams)
  bool user = false;          // controlled by the user (the CPU lineup and roll skip it)
  bool roll_skipped = false;  // the weekly roll's per-team skip flags
  bool national = false;      // team +0x420 & 0x1C000000 == 0x4000000 (the 102 national teams)
  bool non_club = false;      // team +0x420 & 0x1C000000 != 0 (national and special sides; no fatigue-injury roll)
  bool pool_first = false;    // team +0x420 bit 25 = Team.bin bit 675 (Pesdb_LoadTeams): the continental pool's first pass takes these kind-0x45 clubs (Helper55750)
  int country = 0;            // team +0x418 (u16): the association code the continental group draw reads
  uint32_t parent = 0xFFFFFFFFu;    // team +0x628: parent club handle (reserve sides); invalid for normal clubs
  int tier = 0;                     // team +0x63C bits 5..8 (the wage rule reads it: (5 - tier) / 20 when non-zero)
  int stadium = -1;                 // team +0x294 (u16): the home stadium id
  uint16_t coach = kNoCoach;        // team +0x28C: his place in World::coaches
  int64_t cpu_budget = -1;          // transfer model's budget of a CPU club (transfer/club_money.h, ours; the game's CPU clubs have none); -1 = not set yet
  std::vector<uint32_t> roster;     // player indices, team order: the game's squad refs (team +0x14C, count +0x424 bits 16..22), whose order and
                                    // positions they keep (no null ref inside the count in seven dumps); squad_ref() forms the compact ref
  pes::team::Tactics tactics;       // his coach's: formations, options and set-piece takers; positions() is the formation the career reads
  std::array<uint8_t, 40> slots{};  // formation: roster index per slot (first 11 start)
  uint8_t captain = 0xFF;           // formation +0x251: the captain's roster index (0xFF = none). Set by the team loader from PlayerAssignment
                                    // (career_squads.h file_captain), renumbered by a removal like the slots, re-picked by every lineup select
                                    // (match::lineup_captain, Lineup_FinaliseA)
  // The squad mix (team +0x64C..+0x657, scout/squad_mix.h): the three most common player regions (+0x144; 0xFFFF = none) with their
  // shares in percent, and the shares of players under 24, 24 to 29 and 30 or over.
  std::array<uint16_t, 3> mix_region{0xFFFF, 0xFFFF, 0xFFFF};
  std::array<uint8_t, 3> mix_region_share{};
  std::array<uint8_t, 3> mix_age_share{};
  TeamSearchFields search;  // the record fields the CPU agents' search and offers read (loaded by the platform)
  // Team +0x2EC: the competition slots, in slot order (competition/standings.h). The standings sort reads its statistics from here.
  std::array<pes::competition::CompetitionSlot, pes::competition::kCompetitionSlots> competitions{};
};

// A side that plays as a club: the game's own team type fields (+0x41C kind 0 = none; +0x420 bits 26..28 set = national and special sides;
// kind 0x7B = the exhibition sides). Not a heuristic on its players: a national side's squad is club players on loan from the clubs' view.
// The loan flag is +0x14A bit 0 (f14a), one bit of the record. MatchSim_PostMatchDraw (0x141508690) makes its Below(99) only when it is
// clear (ML only), and the daily event roll, the budget squad and the dev pass read it too. C26a: f14a is its only store; the earlier
// post_draw bool and f148 bit 16 copies went stale on the deal path (FINDINGS session 95).
inline bool on_loan(const Player& p) { return (p.f14a & 1u) != 0; }
inline bool transfer_listed(const Player& p) { return (p.f14a & 2u) != 0; }
inline bool loan_listed(const Player& p) { return (p.f14a & 4u) != 0; }
inline void set_loan_listed(Player& p, bool on) { p.f14a = on ? p.f14a | 4u : p.f14a & ~4u; }
inline bool watched(const Player& p) { return (p.w13c >> 25 & 1) != 0; }   // one of the manager's "Listed Players"
inline void set_watched(Player& p, bool on) { p.w13c = on ? p.w13c | 1u << 25 : p.w13c & ~(1u << 25); }
inline bool ends_career(const Player& p) { return (p.w13c >> 26 & 1) != 0; }  // set for the season after which he retires
inline uint32_t popularity(const Player& p) { return p.f13c; }
inline uint32_t state_of(const Player& p) { return p.w13c & 0xF; }                 // 3: in the youth team
inline bool in_youth_pool(const Player& p) { return state_of(p) == 3; }
inline bool moves_now(const Player& p) { return (p.w13c & 0x30) != 0; }            // he has just moved, or a move of his is agreed
// Record +0x144 bit 30 (Player::f147 bit 6), session 108 (scan private-reference/t7/a7/scan_bit30.py, asm). Writers: MLSetup_FlagPlayer at
// creation (sets it); TransferManager_ExecuteDeal, MLTransfer_Player_AddToTeam and TransferManager_ExecuteDeal_B, each = (the move's
// PlayerContract offer value, payload +0x10, > 0). Readers: Finance_Player_OfferValue's gate in the fee cap, the offer draft, the user
// tracker's squad entries (UserClub_Tracker_CreateSquadEntries, setup pass 0x140F0A230), 0x140F006C0, 0x140F0C6C0, 0x140BA2970.
constexpr uint8_t kF147OfferValue = 0x40;
inline bool has_offer_value_flag(const Player& p) { return (p.f147 & kF147OfferValue) != 0; }
inline void set_offer_value_flag(Player& p, int32_t offer_value) {
  p.f147 = offer_value > 0 ? uint8_t(p.f147 | kF147OfferValue) : uint8_t(p.f147 & ~kF147OfferValue);
}
inline void set_loan_flag(Player& p, bool on) { p.f14a = on ? p.f14a | 1u : p.f14a & ~1u; }

inline bool is_club_team(const Team& t) { return t.kind != 0 && !t.non_club && t.kind != 0x7B; }

// A squad ref as the game stores it at team +0x14C (index | PlayerRecord +0x30 id << 32), compacted to index | id << 16 (FINDINGS 2026-11-18).
struct World;
uint64_t squad_ref(const World& w, uint32_t idx);

// Player_LastPlayedMatch (0x14154E940): the date of the latest match before `before` whose lineup entry for the player is flagged as
// played, 0 = none. Read from the calendar each time: a new edition drawn over the records of the old one takes its matches away.
uint32_t last_played_match(const World& w, uint32_t idx, uint32_t before);

// The match sim's view of a team (roster values, formation positions and starting slots), as run_day hands it to sim_cpu_match and the
// creation's lineup rebuilds (ml::build_creation_formations) to match::auto_lineup.
pes::match::SimTeam sim_team(const World& w, const Team& t);

struct Match {
  uint32_t record = 0;  // index in the match table (the order matches are played in)
  int reg = 0;          // competition regulation id (match word low 16 bits)
  int round = 0;        // match word bits 16-27: league round, or a knockout round code (0x2E and up)
  uint32_t date = 0;
  uint32_t home = pes::competition::kInvalidTeamHandle, away = pes::competition::kInvalidTeamHandle;
  pes::competition::TieRules rules;
  int home_goals = -1, away_goals = -1;
  pes::competition::MatchGoals goals;  // full result once simulated (extra time and penalties too)
  // Set by file_match (the filing draws of Competition_Calendar_FileMatchOnDay); loaded records leave them unset.
  int hour = -1, minute = -1;
  // Record +0x12. 0 where no venue draw wrote it: Competition_MatchRecord_Clear (0x140AF1ED0) zeroes the record and FileMatchOnDay writes
  // +0x12 only when VenueNeeded (read 2026-11-22; all 13,000 free records of probes 58 and 59 hold 0).
  int venue = 0;
  bool night = false;
  bool played = false;      // simulated by run_day
  bool recorded = false;    // the loaded record already holds a result (+4 bit 30); goals are then loaded too
  std::vector<uint32_t> lineup[2];  // player indices of each side's final XI once simulated (match record +0x24)
  // The per-match result record (user decision 2026-12-04): match record +0x24, 2 sides x 17 entries {u64 player ref, u8 goals, u8 assists,
  // ..., u32 flags at +0xC: bits 0..6 minutes, 7..13 rating x 10, 14..17 position group, bit 22 played}, as the user growth
  // (ml/user_growth.h), the player-event lists and the awards read it. Loaded from a dump for recorded matches, written by run_day for
  // simulated ones (has_result). Not in the state baseline (world_state.h).
  struct ResultEntry {
    uint64_t ref = 0xFFFF;
    int minutes = 0, rating = 0;
    bool played = false;
    uint8_t goals = 0, assists = 0, role = 0;
    bool operator==(const ResultEntry&) const = default;
  };
  std::array<std::array<ResultEntry, 17>, 2> result{};
  bool has_result = false;
  bool fin_done = false;    // the user club's per-match income was already booked (loaded results count as booked)
};

// Whether two records are the legs of one tie. The game goes through the round's tie entry (Competition_Tie_FirstLegMatchId 0x141510B30); the same
// regulation and round with the sides swapped picks the same record on every tie of 542 captures (102,845; FINDINGS "S1c package B: two-leg ties").
inline bool legs_of_one_tie(const Match& a, const Match& b) {
  return a.reg == b.reg && a.round == b.round && a.rules.leg + b.rules.leg == 1 && a.home == b.away && a.away == b.home;
}

// One event slot of a day-table row (u16 type, u16 param, u32 date); type 0x3F or 0 = free (ml/calendar.h).
struct CalendarSlot {
  uint16_t type = 0x3F;
  uint16_t param = 0xFFFF;
  uint32_t date = 0x0000FFFFu;  // kDateInvalid
  bool operator==(const CalendarSlot&) const = default;
};
using CalendarRow = std::array<CalendarSlot, 18>;

// EditData +0x1674D98: 40 rows of a player and a byte of 0 to 100 that a match moves (MatchSim_PostMatchDraw; event type 15 needs 100). The players of
// the manager's club have one, and those of his youth list as far as there is room.
struct SquadMeter {
  struct Row {
    uint32_t player = 0xFFFFFFFFu;
    int value = 0;
    int loan = 0;  // 0 to 100: the affection of a player the club has on loan (after_match_loan); shown, not in the state baseline (world_state.h)
  };
  std::array<Row, 40> rows;
  Row* row(uint32_t player);   // nullptr: none
  int* find(uint32_t player);  // the value in his row
  const int* find(uint32_t player) const { return const_cast<SquadMeter*>(this)->find(player); }
  // MLSquadMeter_Insert (0x140F068E0): a player who has a row keeps it as it is; else the last free row, or row 0 over whoever has it when none is free.
  void insert(uint32_t player, int value);
  void erase(uint32_t player);
};

struct World {
  std::vector<Team> teams;                         // team record order; handle & 0x3FFF is the index
  std::vector<Player> players;
  // EditData +0x17893F4, the Master League start type (MenuModeStartType_ApplyChoice): true Club Team Lineup, false Original Lineup
  // (the season build's user-club skips read it: Helper54510). Not in the state baseline (world_state.h).
  bool club_team_lineup = true;
  bool cpu_club_budgets = false;                   // our own option, not game behaviour: CPU clubs pay fees from budgets (transfer/club_money.h). The game's CPU clubs have no money (FINDINGS 2026-11-18)
  // The manager's club (EditData_FindTeamByKind kind 3 -> manager 0, the dump's team with +0x41D != 0xFF), kept when a harness hands the
  // club to the CPU (Team::user cleared): the retirement roll and Retirement_PostPlayerLeaves read it for free records. Not in the state
  // baseline (world_state.h).
  uint32_t manager_club = 0xFFFFFFFFu;
  // EditData +0x1798AB0: manager 0's club job (EditData_FindTeamByKind kind 0 reads it; +0x1798AB4 is the national-team job, kind 1).
  // Invalid during the setup (the lookup then scans for the manager's team), the user club in season (probe 74). Not in the state
  // baseline (world_state.h).
  uint32_t club_job = 0xFFFFFFFFu;
  uint32_t national_job = 0xFFFFFFFFu;             // EditData +0x1798AB4: the national team he manages; invalid in every capture
  std::vector<pes::team::DevSamplePlayer> dev;     // parallel to players
  std::vector<Match> matches;                      // dated matches, record order
  // The day table's event slots (EditData +0x16038A8 + row x 0x2C4 + 0x234): 365 rows (no 29 February) of 18 dated slots; empty = not
  // held. The one authoritative calendar (session 123): every event read is a dated query over it (ml/calendar.h).
  std::vector<CalendarRow> calendar;
  bool own_fake_slots = true;  // EditData +0x1789466 (a creation setting; 1 in every capture): Calendar_EventsForDate's filter at a refill
  std::vector<std::vector<int>> day_matches;       // per day of year (366): match records in the day table's order
  int reg2_teams = 0;                              // regulation 2's row +0x30A (16 in probe 40; guess: team count)
  std::vector<std::pair<int, int>> regs;           // regulation table: (id, row +0x30A) in table order
  // A competition's row (EditData regulation record), as the original packs it (+0x300 to +0x30C), read by name below.
  // next = row +0x78 (the next stage's regulation id, -1 = 0xFFFF: Competition_Season_ProgressionSwitch's knockout target); w2f8 = row +0x2F8 (the standings criteria mode, Competition_Standings_SetMode); w230 = row +0x230 (the pot draw's sort key: 1 = national ranking, 0 = club ranking); w76 = row +0x76 (parent id), kind = +0x80, type = +0x84, below = +0x7E (the division below, the relegation target; -1 none); regulation row words +0x300 (date mode bits 29-31), +0x304 (tie/flag bits) and +0x30C (tie-break bits 8-11; FINDINGS calls it the +0x308 word, but the 2/1/1 pattern of regs 19/79/17 is at +0x30C)
  struct RegWords {
    uint32_t w300 = 0, w304 = 0, w30c = 0, w308 = 0;
    int w76 = -1, kind = 0, type = 0, below = -1;
    uint32_t w230 = 0, w2f8 = 0;
    int next = -1;
    uint32_t date_mode() const { return w300 >> 29; }            // which rounds of the date list are kept (competition::apply_date_mode)
    int conf() const { return int(w300 >> 25 & 0xF); }
    uint32_t division() const { return w304 >> 30; }             // 1 the top division of a country, 2 the second
    uint32_t groups() const { return w304 >> 24 & 0x3F; }
    uint32_t places_through() const { return w304 >> 20 & 0xF; }  // places of a group that go through
    bool third_place_match() const { return w304 >> 9 & 1; }
    bool may_enter() const { return w304 >> 8 & 1; }
    bool extra_time_away_goals() const { return w304 >> 6 & 1; }
    bool away_goals() const { return w304 >> 5 & 1; }
    bool extra_time() const { return w304 >> 4 & 1; }
    bool penalties() const { return w304 >> 3 & 1; }
    uint32_t legs() const { return w308 >> 29; }
    int period() const { return int(w308 >> 23 & 0x3F); }        // the kind of competition (regulation_queries.h: league, cup, group round and so on)
    uint32_t live_teams() const { return w308 >> 16 & 0x7F; }    // teams entered this season
    int area() const { return int(w30c >> 7 & 0x3F); }           // country
    uint32_t places() const { return w30c & 0x7F; }              // teams the competition is made for
    int group_naming() const { return int(w300 >> 16 & 7); }     // how a group is called: 0 by a number, 1 by a letter
    int group_index() const { return int(w30c >> 13 & 0xF); }    // which of its competition's groups it is, from 0
  };
  std::map<int, RegWords> reg_words;               // by regulation id
  pes::competition::VenueData venue;               // stadium ids (EditData +0x18378A0, 200 bytes each, id at +4) and the stadium / regulation-kind / weight table (+0x183B0F8)
  std::vector<std::pair<uint32_t, uint32_t>> nation_ranking;  // national ranking (edit+0x167348C): team handle, rank (1 = best)
  std::vector<uint32_t> club_ranking;              // club-ranking table handles, best first (table order)
  struct ClubRankPoints { int16_t base = 0, current = 0, bonus = 0; };  // record +8 the club's strength at creation, +0xA the value it is ranked by, +0xC the points of its results (stays at the table position)
  std::vector<ClubRankPoints> club_rank_points;    // parallel to club_ranking
  // The last finished season of each competition in this career: regulation -> its first and second club (the game's runtime result records, owner +0x78: of a
  // competition's two season entries Competition_Runtime_IndexRow 0x14159ECD0 takes the newest one whose objects are all finished). Empty at creation. Not part
  // of EditData: nullopt for a World loaded from a capture, which cannot tell.
  std::optional<std::map<int, std::array<uint32_t, 2>>> last_results;
  // The best manager of each competition's last finished season, by regulation (award table +0x734): shown by a page, read by no rule.
  struct SeasonManager {
    uint16_t coach = 0xFFFF;   // World::coaches
    uint32_t team = 0xFFFFFFFFu;
    bool operator==(const SeasonManager&) const = default;
  };
  std::map<int, SeasonManager> season_managers;
  // One entry of a competition's award table (runtime object +0x1130, 92 entries of 20 bytes) or of the eleven of the month; kinds: ml/awards.h.
  struct Award {
    int kind = 0;
    uint32_t player = 0, team = 0;
    int year = 0, value = 0;  // value: goals, assists or the average match rating (x 10, rounded)
    bool operator==(const Award&) const = default;
  };
  // The awards of each competition's last finished season, by regulation. Not part of EditData: empty for a World loaded from a capture.
  std::map<int, std::vector<Award>> awards;
  // EditData +0x1836370: the last eleven of the month of the league of the user's club, with the day it was made (+0x744).
  struct MonthlyEleven {
    int reg = -1;
    uint32_t date = kDateInvalid;
    std::vector<Award> entries;
  } monthly_eleven;
  // EditData +0x1824478: the players of the year (ml/players_of_year.h), by Kind.
  struct PlayerOfYear {
    enum class Kind { World, Uefa, Conmebol, Afc };
    struct Place {
      uint32_t player = UINT32_MAX, team = pes::competition::kInvalidTeamHandle;
      int votes = 0;
      bool valid() const { return player != UINT32_MAX; }
      bool operator==(const Place&) const = default;
    };
    struct Candidate {
      uint32_t player = 0;
      int points = 0;
      int reg = 0xFFFF;
      bool operator==(const Candidate&) const = default;
    };
    int year = 0;
    std::array<Place, 3> published, decided;  // +8, +0x38: decided on one day, published on a later one
    std::vector<Candidate> noted;             // +0x68: best players kept from leagues whose next season begins before the award; the World's candidates
  };
  std::array<PlayerOfYear, 4> players_of_year;
  std::vector<Coach> coaches;                      // EditData +0xC4CA0C (ml/coaches.h); empty for a World without them: nobody changes then
  std::vector<uint16_t> recent_coaches;            // EditData +0x1798BA8: the coaches of the last moves, oldest first
  std::vector<CoachMove> coach_moves;              // the moves still to be made
  CoachOfYear coach_of_year;                       // EditData +0x182D388
  SquadMeter squad_meter;
  std::map<int, std::vector<uint32_t>> reg_teams;  // team lists the day driver files (reg 105 / 107: the ICC groups)
  struct LeagueKey { int key = 0; std::vector<uint32_t> teams; };  // a league-type regulation's draw key and live team list
  std::vector<LeagueKey> league_keys;              // regulation table order; the group draw's association key (first list holding a club)
  // User-club finances (EditData +0x16ECBF4 block, FINDINGS 2026-11-08). loaded = false when the dump has none.
  struct Finance {
    bool loaded = false;
    int32_t transfer = 0, wage = 0;   // +0x16ECBF4 transfer budget, +0x16ECC08 wage budget
    int32_t transfer_snapshot = 0;    // +0x16ECC04, taken at each monthly settlement
    int32_t headroom = 0;             // +0x16ECC10, wage budget minus squad wages at the settlement
    uint32_t fans = 0;                // +0x1798B80: popularity counter that scales the per-step income of item 1
    bool has_rank = false;            // the user club has an entry in the club-ranking table (EditData +0x16705A8)
    int rank_byte = 0;                // that entry's byte +0xE (popularity class, guess)
    int level = 0;                    // byte 0x1789487 (difficulty-like setting; (level + 1) / 3 scales incomes)
    std::array<int32_t, 6> items{};   // +0x16EF29C pending items
    std::array<int32_t, 6> dest{};    // +0x16F072C: 0 = transfer budget, 1 = wage budget
    int32_t expense = 0;              // +0x16EF2B4 pending expense (players' bonus clauses, resale shares paid), settled monthly
    int32_t expense_dest = 0;         // +0x16F0744: budget the expense comes from (0 transfer, 1 wage)
    // Per-competition records (EditData +0x16ECC30, 300 x 0x18 bytes): reg (-1 = free), stage code reached (+4), prize
    // posted (+8), match bonuses (+0xC), gate receipts (+0x10), processed flag (+0x14).
    struct Entry { int reg = -1; int32_t stage = 0, prize = 0, bonus = 0, gate = 0; bool done = false; };
    std::vector<Entry> entries;
    // Spectators of both sides at the user club's last home match (match_spectators, ML_UserMatch_Prepare 0x1415251E0 writes them into the
    // live match object, which no dump holds); 0 = none, or no table of grounds: no gate receipts.
    int32_t attendance = 0;
    // Season figures (+0x16ECC20 and +0x16ECC24, reset on the 1 July step by an inline block of Finance_AccrueStepIncome 0x14133D5A0), the
    // user club's position in the club-ranking table (entry +4; -1 = no entry) and the date word at +0x16F0724.
    int32_t season_a = 0, season_b = 0, rank_pos = -1;
    uint32_t season_date = 0;
    // What the last step booked from the squad as it stood then (run_season_switch redoes these with the squad the switch leaves):
    // the item-1 accrual, and the monthly settlement's squad income and wages when that step settled a month.
    int32_t step_add = 0;
    bool month_settled = false;
    int64_t month_income = 0, month_wages = 0;
    // Pending signings (EditData +0x16F0764, 34 x {player ref, agreed wage} of 12 bytes): Finance_WageHeadroom counts their wages and
    // not the squad wage of a listed player. ref: low 16 bits = player record index, high dword = player id (0 = empty).
    struct Pending { uint64_t ref = 0xFFFF; int32_t amount = 0; };
    std::vector<Pending> pending;
    // A7 path E (UserFinance_CommitAnswer, session 104/105; probable, static). Two display fields and the transfer ledger. Read only by
    // the coach comment and UI code found so far. Loaded from the dump (session 106). Career creation clears all three, the monthly
    // settlement zeroes last_fee and wage_commit, the 1 July step empties the ledger (probe 42).
    int32_t last_fee = 0;     // +0x16ECBF8: Finance_SetLastFee (clamp of the last fee, negative for a purchase)
    int32_t wage_commit = 0;  // +0x16ECC0C: Finance_AddWageCommitment (saturating sum of wage changes)
    // Ledger (EditData +0x16EF2D4, 100 x 52 bytes). Only ref (+0), amount (+0x20) and kind (+0x24) are written; the other bytes are not
    // modelled. An entry with player id 0 is free. Held in slot order; slots past the vector's end are free.
    struct LedgerEntry { uint64_t ref = 0xFFFF; int32_t amount = 0; int32_t kind = 0; };
    std::vector<LedgerEntry> ledger;
    // What released players cost the club (book_severance; static, probable; read only by the pages about the budgets). Amounts below zero.
    int32_t last_severance = 0;       // +0x16ECC00: the last one, until the month is settled
    int32_t severance_total = 0;      // +0x16EF07C: since the season began
    std::vector<Pending> severances;  // +0x16EF080, ten players: who and how much, since the season began
    int32_t severance_rest = 0;       // +0x16EF288: those after the tenth, together
    void clear_severances() { severance_total = severance_rest = 0; severances.clear(); }
    // What only the pages about the club's money read (ml/money_view.h; static, compared with the captures).
    int32_t fan_income = 0;             // +0x16ECC28: the fan count the last step's income was counted with
    std::vector<Pending> merchandise;   // +0x16EE854, 40 rows: what each player of the squad has brought since the season began
    // The latest thing worth a line on the budget report. The game has two places (+0x16F0ADC) and only ever uses the first (0x1415692B0).
    struct Notice {
      enum class Kind : uint8_t { none, owner_bonus, prize, match_bonus, first_month, gate_raised } kind = Kind::none;
      int32_t value = 0;                // prize, match_bonus: the regulation; gate_raised: by how many per cent
      bool operator==(const Notice&) const = default;
    } notice;
    // The month settled last (0x14133C3D0): what went to which budget (+0x16EF2B8, +0x16EF2D0, +0x16F0748, +0x16F0760), and its notice (+0x16F0B0C).
    struct Settled {
      std::array<int32_t, 6> items{}, dest{};
      int32_t expense = 0, expense_dest = 0;
      Notice notice;
      bool operator==(const Settled&) const = default;
    } settled;
    bool first_month_told = false;      // +0x1795D40: the notice first_month is given once in a career
  } finance;
  // The user player table (EditData +0x1676324 + 0x493EC, 82 entries of 0x170 bytes, slot order): the user club's training entries.
  // MLUser_TrainingTable_Allocate / _FillEntry (0x141530880, 0x144AE00F0) add players; UserPlayerTable_Find (0x140AC6840) looks them up
  // by key. Only the fields the training rules read or write are held (FINDINGS 2026-12-03 "B10"); the entry's other bytes are not
  // modelled. Not in the state baseline until the D2b pass is wired (world_state.h).
  struct TrainingEntry {
    uint64_t ref = 0xFFFF;          // +0: player key (low 16 bits record index, high dword player id; id 0 = free slot)
    int32_t kind = 0;               // +0xF8: training kind (0x16 custom, 0x17..0x1D weighted, 0x1E = "the entry's kind" in callers)
    std::array<int8_t, 7> weights{};  // +0xFC: custom weights / multipliers (PlayerDev_TrainingAmount)
    uint8_t b103 = 0, b104 = 0;     // +0x103 the points of the focused training not given yet; +0x104, both set to 5 by MLUser_Training_SetKindWeights
    int32_t appearances = 0;        // +0x10C: user-match appearances while in the table (FUN_14132ADD0, played bit)
    int32_t since_phase = 0;        // +0x110: appearances since the last D2b phase change (0 at the change, 15 at the setup); D2b's lock
    // +0x158 / +0x15C / +0x160 (U9, session 93; Windows decompiles of SetKindWeights 0x141534940 and ML_UserClub_DailyPointsRoll 0x1412DF260,
    // probable): the entry's target style (SetKindWeights: PlayerDev_StyleKey; DailyPointsRoll: the helper's style for the kind), its
    // progress while the kind is non-zero (SetKindWeights: 0x28 when the style is non-zero, else 0) and its progress while the kind is 0.
    // The table's clear (Allocate / ClearAll / Construct) zeroes all three. Captures (64 dumps, 4,233 entries): style == StyleKey,
    // style_progress 0 or 40, style_progress0 always 0.
    int32_t style = 0;              // +0x158
    int32_t style_progress = 0;     // +0x15C
    int32_t style_progress0 = 0;    // +0x160
    // +0x16 + 2 x id (id < 0x6C): the int16 growth accumulators FUN_1412DB3A0 keeps per Player_GetField id (ml/user_growth.h). The daily
    // growth uses ids 14..41 (0..9999, a carry of +-10000 moves the ability by one); ids 1..13 and 60..107 have other rules.
    std::array<int16_t, 0x6C> acc{};
    int32_t top_ratings = 0;        // +0x138: the club's matches in which he, without a role, had the best rating of those without one; role 2 wants ten
    bool from_youth = false;        // +0x13C is 3 instead of 11: he came to the squad from the youth team (0x140EF3F80); "Youth Prospect" is for these
    // His rating at every half year from ten years of age on (1 January, 1 July): a table of its own beside this one, made and dropped with the entry.
    // Shown by the development sheet alone (ml/rating_course.h), so not in the state fingerprint; all 0 = not made yet (a save from before version 49).
    std::array<uint8_t, 90> ratings{};
    int32_t month_rating = 0;       // +0x164: his overall rating when the month last turned, 0 = not yet; for the month's report alone, so not in the fingerprint either
    int32_t skill = 0x6C;           // +0x154: the skill field (60..107) the manager has him learn, 0x6C = none; one player of the squad at a time
  };
  std::vector<TrainingEntry> training;  // empty when the dump has no table
  // EditData +0x16ECBCC: a player key; the user-team development pass (ml/user_dev_pass.h) runs the training rules and its gate A only
  // while it holds the invalid ref. Its meaning and writer are not read (tracked, private-reference/b10/notes.md); invalid (id 0) in every
  // captured dump.
  uint64_t training_hold_key = 0xFFFF;
  // The manager's message store (manager record +0x80A98 = EditData +0x1819548; 200 records of 0x38 bytes, id 0xFF = free), written by
  // Manager_Messages_Post (0x1414DC4E0). The posting and clearing rules: ml/messages.h; which ids the port posts: docs/s1d-messages.tsv.
  struct Message {
    uint32_t id = 0xFF;                       // +0x00 message id (0xFF free)
    uint64_t a = 0, b = 0, c = 0;             // +0x04, +0x0C, +0x14 payloads (player keys or values, by id)
    uint32_t team = 0;                        // +0x1C team handle
    uint16_t w20 = 0;                         // +0x20
    std::array<uint8_t, 2> pad22{};           // +0x22 carried
    uint32_t w24 = 0;                         // +0x24
    uint16_t w28 = 0, w2a = 0;                // +0x28, +0x2A
    uint32_t w2c = 0;                         // +0x2C
    uint16_t w30 = 0;                         // +0x30
    std::array<uint8_t, 2> pad32{};           // +0x32 carried
    uint32_t date = 0;                        // +0x34 post date
    bool operator==(const Message&) const = default;
  };
  std::vector<Message> messages;  // empty when the dump has no store
  // The mails sent to him, the oldest first, at most kMailboxSize (ml/mailbox.h). Written where a person plays (ml/career.h) and by no rule read; not in the
  // reference fingerprint (world_state.h).
  std::vector<MailboxItem> mailbox;
  std::vector<TrainingNews> training_news;  // since the last stop; no rule reads it, and no save holds it: a career is saved at a stop
  std::vector<Mail> talks_news;             // the same for mail 27 (ml/negotiation_news.h)
  // The report over the career's main menu since the last stop, and the stories it has ever told, by number (ml/news.h). Written where a person plays and by
  // no rule read; not in the reference fingerprint.
  std::vector<NewsItem> news;
  std::vector<int> news_told;
  std::vector<uint32_t> news_moves;  // whose move the report has named as his league's top one in this window (EditData +0x1676054: 90 players)
  ManagerHistory history;          // his seasons, titles and favourite players (ml/manager_history.h)
  // "Data Management" of the game plan: three places for a whole plan (EditData's object +0x50, 780 bytes each). His men by player id, everything else that
  // names a player by the slot he had. Read only when he loads one (ml/game_plan.h).
  struct StoredPlan {
    bool used = false;
    uint32_t team = 0xFFFFFFFFu;  // whose name the place shows
    pes::team::TacticBlocks blocks{};
    std::array<uint32_t, 40> players{};                  // per slot, 0 = nobody
    std::array<std::array<uint32_t, 4>, 3> named{};      // per tactics and instruction: the own player it names, 0 = nobody
    std::array<uint8_t, 6> takers{};
    std::array<uint8_t, 3> joins{};
    uint8_t captain = 0xFF;
    pes::team::SupportSettings support;
    bool operator==(const StoredPlan&) const = default;
  };
  std::array<StoredPlan, 3> stored_plans;
  // What "General Settings" and "Manager Settings" keep and no rule of a career reads: how amounts are shown, what his own matches are played with
  // (ml/general_settings.h) and what he wears.
  struct Preferences {
    enum class Currency : uint8_t { yen, euro, dollar, pound, real };
    enum class Attire : uint8_t { suit, shirt, sportswear };
    static constexpr uint8_t kHighestLevel = 6;                    // 0 Beginner to 6 Legend
    static constexpr std::array<uint8_t, 14> kMatchMinutes{5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 25, 30};
    Currency currency = Currency::yen;
    bool weekly_salaries = false;
    uint8_t match_level = 2, match_minutes = 10;
    Attire attire = Attire::suit;
    bool operator==(const Preferences&) const = default;
  } preferences;
  // Moves of known players, the oldest first (TransferManager's data +0x48, records of 48 bytes): shown by a page, read by no rule (ml/transfer_news.h).
  struct TransferNews {
    uint32_t player = 0, from = 0xFFFFFFFFu, to = 0xFFFFFFFFu;
    int32_t fee = 0;
    uint32_t date = 0;
    uint8_t state_before = 0;   // record +0x13C bits 0 to 3 before he moved
    bool loan = false;
    bool operator==(const TransferNews&) const = default;
  };
  std::vector<TransferNews> transfer_news;
  // What is played in this world: a career, or a League or a Cup of its own (ml/competition_mode.h). Not in the state baseline (world_state.h).
  struct Mode {
    enum class Kind : uint8_t { career, league, cup };
    enum class Format : uint8_t { groups, knockout };
    Kind kind = Kind::career;
    int competition = 0;                       // its number (RegWords::kind); the KONAMI League and the KONAMI Cup are the two with rules of one's own
    std::vector<uint32_t> people;              // the team of each person, in their order
    std::vector<uint8_t> presets;              // with several people: the number of each one's personal preset
    bool injuries = true, fatigue = false;
    Format format = Format::groups;            // the rules of one's own from here on
    uint8_t teams = 0, two_legs = 0;           // two_legs: 0 single matches, 1 home and away but for the final, 2 home and away
    uint8_t cards = 1, standings = 1;          // the numbers of the types the pages offer
    bool third_place = false;
    std::vector<uint32_t> further;             // a European cup played without the other: the eight clubs that join its knockout (ml/cup_draw.h)
    bool tires() const { return kind == Kind::career || fatigue; }
    bool hurts() const { return kind == Kind::career || injuries; }
    bool operator==(const Mode&) const = default;
  } mode;
  // Of the manager's match today (ml/match_weather.h); what an older save does not have is fine weather.
  struct MatchWeather {
    enum Sky : uint8_t { fine, rain, snow };
    uint8_t sky = fine, strength = 0;   // 0 to 2
    bool winter = false;
    bool operator==(const MatchWeather&) const = default;
  } match_weather;
  // How long the grass of his own ground is and how wet the pitch, as he chose it last (EditData +0x1787A4F and +0x1787A6F, by user): the numbers of
  // menu::Grass and menu::PitchState, without "Random".
  struct OwnGround {
    uint8_t grass = 1, pitch = 1;
    bool operator==(const OwnGround&) const = default;
  } own_ground;
  bool auto_save = false;         // EditData +0x17894FC: the career is saved by itself, on the days it stops (ml/general_settings.h)
  bool simple_plan = false;       // beside them (+0x56): "Game Plan" opens with the simple settings
  uint32_t explained = 0;         // what the staff has explained (ml/explained.h), a bit each; set where a person looks at the pages, read by no rule
  bool signing_explained = false;  // EditData +0x1824470: mail 5 has been sent, once in a career
  bool treble_noted = false;      // EditData +0x181ED20 bit 29: this season's treble message is posted; cleared on calendar event 1 (1 July)
  // The story scenes of the season (ml/scenes.h), by id. The game keeps them in its runtime block, not in EditData: empty for a World loaded from a
  // capture without that block, which then shows none until the next season resets them.
  std::vector<SceneRecord> scenes;
  uint32_t scenes_day = kDateInvalid;  // the last stop whose scenes were judged (next_scene)
  int last_scene = -1;                 // the scene he saw last (+0x10C1958 of a saved career; without a day of its own: its record has it); -1: none
  // How much the manager's club uses its players (EditData +0x1675158: 69 rows of 44 bytes): the matches each was in the squad for, those he played and the marks he
  // got, this season and the one before. Only the sports director (ml/director_comments.h) and the news read it.
  struct SquadUse {
    uint32_t player = 0;
    std::array<uint16_t, 2> matches{}, played{};   // this season's, the last one's
    std::array<uint16_t, 2> rated{}, marks{};      // matches with a mark above 2.0, and the sum of these marks in tenths
  };
  std::vector<SquadUse> squad_use;
  SceneWait scene_wait;                // not saved: a career with an open scene cannot be saved
  std::vector<TitleRace> title_races;  // the titles his club plays for (ml/title_race.h)
  std::vector<TitleRace> group_races;  // the cups' groups his club wants to go on from; read by the news only, not in the reference fingerprint
  // The followers of the manager's club (EditData +0x1798B8C..+0x1798BA4; +0x1798B80, the base, is Finance::fans).
  struct Followers {
    uint32_t total = 0;                // +0x1798B8C
    uint32_t previous = 0;             // +0x1798B90: the total as the user last proceeded
    uint32_t date = kDateInvalid;      // +0x1798B94: the last gain that names a player or a club
    uint64_t player = 0xFFFF;          // +0x1798B98: that player
    uint32_t team = 0xFFFFFFFFu;       // +0x1798BA0: that club
    uint8_t point_factor = 0;          // +0x1798BA4: 0..100, moved by the scenes' answers
    bool operator==(const Followers&) const = default;
  } followers;
  // The manager's career, as far as the rules read it.
  struct Job {
    struct Post {  // one of his posts, ten rows of 20 bytes a kind from EditData +0x17B578C on
      uint32_t team = 0xFFFFFFFFu;
      uint32_t from = kDateInvalid, until = kDateInvalid;  // until: invalid while he has it
      uint32_t played = 0;
      uint16_t won = 0, lost = 0;
      bool operator==(const Post&) const = default;
    };
    std::array<Post, 10> clubs, nations;    // in order; the last used row of each kind is the present or latest post
    uint32_t club_left = 0xFFFFFFFFu;       // +0x1798AB8: the club before this one
    uint32_t squad_nation = 0xFFFFFFFFu;    // +0x1798ABC: the national team whose squad was last named for him; at a new one the team before it
    bool took_over = false;                 // +0x1795D24: a post was taken in this step; cleared as its stop is reached (1 July: as the manager goes on)
    bool dismissed = false;                 // +0x17B5788 bit 31: his club has dismissed him; he keeps it on paper until he joins another (ml/manager_posts.h)
    uint16_t last_match = 0xFFFF;           // +0x17894B8: the match of his, club or national team, played in the step to this stop (emptied by 0x1412FD300 when he proceeds)
    uint32_t season_club = 0xFFFFFFFFu;     // club of the last entry of his history (one per season and club: +0x17B59E0 + 2,020 i, +0xC), and of the one before
    uint32_t previous_club = 0xFFFFFFFFu;   // invalid in the first entry
    uint16_t country = kNoCountry;          // his nationality (+0x1789464), chosen in the creation menu
    uint32_t figure = 0;                    // the manager of the game's files he was chosen as (+0x17B54D8): his portrait; 0: none
    uint32_t since() const {                // first day at the club he has now
      for (auto p = clubs.rbegin(); p != clubs.rend(); ++p) if (p->team != 0xFFFFFFFFu) return p->from;
      return kDateInvalid;
    }
    bool operator==(const Job&) const = default;
  } job;
  ManagerOffers manager_offers;             // who offers him a post (ml/manager_offers.h)
  OwnerObjectives objectives{};  // EditData +0x1818404 (ml/objectives.h), loaded with the finance block
  // Definition +0x34 of each objective (0x1434C4630 + id x 0x38): FUN_140EC27A0's one-shot latch for season tasks in league regulation
  // 0x1E. Process state, not saved: 0 when the executable starts. Not in the state baseline (world_state.h).
  std::array<uint8_t, 89> objective_latch{};
  // EditData +0x178947C, written only by MLScene_ProceedStatus (0x1412F4413): 0 in all 67 dumps of a creation day or of 1 August of a new
  // career, 1 in the 423 later ones. The constructor clears it, run_day sets it when the user proceeds from the season's first day. The
  // season objectives' activation gate reads it. Not in the state baseline (world_state.h).
  bool scene_active = true;
  // Manager 0's match streaks: the manager record at EditData +0x17B54D4, words +0x2B0 (+0x17B5784) and +0x2B4 (+0x17B5788). Written
  // after each user match by 0x14132E2A0 (manager_streaks_after_match) and cleared by ML_DayDriver on a calendar-event-0x19 day; the
  // owner objectives' Lg*Wins and Lg*Lose Judges read them. The words' other bits (+0x2B0 bits 24-31, +0x2B4 bits 28-31) are not modelled.
  struct ManagerStreaks {
    uint16_t league_wins = 0;    // +0x2B0 bits 0-11: consecutive wins in league-type matches (other matches neither add nor break)
    uint16_t wins = 0;           // +0x2B0 bits 12-23: consecutive wins, any club match
    uint16_t league_losses = 0;  // +0x2B4 bits 0-15: consecutive defeats in league-type matches
    uint16_t losses = 0;         // +0x2B4 bits 16-27: consecutive defeats, any club match
  } streaks;
  // Competition-entry key lists (EditData +0xD0BD04: 0x7B keys of up to 0x2EE team ids, counts at +0x5A168 + 2 * key).
  // The Libertadores and AFC pools are keys 73 and 30 (FINDINGS 2026-11-08). Team ids, not handles (handle >> 14).
  std::map<int, std::vector<uint32_t>> entry_keys;
  // Entrant lists stored for the next season (Competition_Season_StoreEntrants), by regulation id: the game keeps them
  // apart from the live lists and copies them over on the 31 December build (FillEntrantLists).
  std::map<int, std::vector<uint32_t>> next_entrants;
  std::map<uint32_t, int> club_rank_byte;          // club-ranking table: team handle -> byte +0xE
  int32_t user_club_old_rank = 0;                  // EditData +0x181C108: his club's place before the last update; read by the news only, not in the reference fingerprint
  // The renewal threshold table (0x1436FCCE0) is filled by the first ComAgent_RenewContracts call of a session and never again, from the
  // calendar as it stood then (renewal.h); a captured world cannot know that call's calendar, so a caller may seed it.
  std::array<int32_t, 24> renew_thr{};
  bool renew_thr_set = false;
  uint32_t date = 0;                               // today's date word
  // EditData +0x1789474: the date of the last stop whose day status (FUN_14150D990) was 2 (FUN_1412F8E60 stores it after
  // MatchSim_RunDay); the national duty window starts there. 0 = unknown (the window then reaches back to the year's start).
  uint32_t duty_from = 0;
  bool august_start = false;                       // EditData +0x1795D25 (the user league plays an August-May season)
  int season_month = 0;                            // EditData +0x1789470: the month the ML year starts in (1: January start, 7: August start); 0 = unknown
  int year = 2021;
  int day = 0;                                     // day of year, 0-based (EditData day word, low 16 bits)
  // State of the CPU agents (heap in the game, not EditData), built at the setup. The game's save carries the layers, not the index.
  struct AgentState {
    std::array<SearchLayer, 4> layers{};
    bool layers_built = false;
    SearchIndex index;       // process-lifetime (session snapshot only): built again at every load
    std::map<uint32_t, pes::scout::ClubPlan> plans;  // by club handle (map at agent +0xAD8), process-lifetime: scout::agent_club_plan
    uint8_t difficulty = 0;  // EditData +0x1789485
    // A7 I2b (ml/agent_queue.h): the agent's deal queue (+0x250), filled by the player-event generator and the agents' passes, drained by
    // ComAgent_FlushDeals at the end of the agents' block. Empty between days in every run the port makes (the flush drains it the same
    // day); saved and hashed anyway (only when non-empty) so no state is lost.
    std::vector<PassDeal> deal_queue;
  } agents;
  // B3: the user club's scout component (heap in the game; the game's save keeps it: probe 81 leg A after a load). Empty unless the
  // host seeds it (MlOptions::scout_day; a dump does not hold it). Saved and hashed only when present.
  std::optional<pes::scout::ScoutBlock> scout;
  // EditData +0x1789488: ComAgent_DailyWorkGate's second flag (1 in every captured season and creation dump; writer unread).
  bool contract_gate = true;
  // EditData +0x178946C, the season's first day (Competition_MLSetup_BuildRankings). Read by the scout day (no scout search on that
  // day). Its writer at a season switch is unread: the loaded value is kept (residual, b3 notes "CallerB wiring").
  uint32_t season_start = kDateInvalid;
  // EditData +0x1674D94, the user wake date (MLOwner block +0x1674D90 + 4; session 130, probable). Read by Calendar_TransferWindowStatus
  // (events 2 / 9, game kind 9: only when the queried date is today; status 2 iff equal). Writers: UserClubTracker_SweepWakeDate
  // (sweep_wake_date, ML_DayDriver), ScoutComponent_StampListDate (tomorrow, scout_day), ScoutComponent_Step's no-result branch (tomorrow)
  // and UserPlayerAgent_SetTargetWake (0x140FA80B0), reached only from the menu::TeamSelectRequest / TeamSelectRequestML dialogs, a user
  // command the port has no producer for. That writer is the game-kind-10 class: in Master League the Agent entity holds
  // UserCoachAgentComponent, whose slot-18 counterpart (0x140FA72E0) posts 0x10C001A and does not write this word (session 138, row 27
  // notes; static). Saved with the career (save v11 slot, formerly scout_list_date).
  uint32_t user_wake_date = kDateInvalid;
  // A7 stage 1: the user club's contract station and negotiation tracker (ml/user_tracker.h). Empty until a producer fills it; hashed
  // only when non-empty (world_state.h), saved always.
  UserDeals deals;
  // The transfer deadline day (ml/deadline_day.h): the user's hours left (EditData +0x1795DBC) and the byte set once the day has started
  // (+0x181ED29); both 0 on every other day. The automatic acceptance of renewals waits for both to be 0. The byte +0x1789486 is a career
  // setting (2 in every dump) scoring -20 per unit in the renewal score. Saved; hashed with the tracker.
  uint32_t deadline_hours = 0;
  uint8_t deadline_started = 0;
  uint8_t renewal_setting = 0;
  // EditData dword +0x1789480, ML General Settings "Stops during transfer window" (settings audit, session 131): 0 "Only when there is
  // progress" (the reset's default, every dump), 31 "Never", 1 "Every day", 5 "Every 5 days" (the menu values; the readers are generic in the value). Read by
  // Calendar_TransferWindowStatus (events 2 / 9 / 0x31, ml::event_day_status) and UserOffer_RoundDeadline. Saved (v30); hashed as
  // `settings_stops` only when non-zero.
  uint32_t transfer_stops = 0;
  // The mode object's pending-event vector (MLMode_PendingEvents_*, FINDINGS 2026-11-12): the state MlOptions::player_event_step rolls on.
  // Not in EditData (a dump loads it empty); saved (v24); hashed as `player_events` only when non-empty.
  PlayerEventState player_events;
  const Team* team_of(uint32_t handle) const;
  Team* team_of(uint32_t handle);
  const Team* user_team() const;                   // first user-controlled team
};

// One row of a final table for the Italian playoff selection: points are the standings row's byte at +8 (probable: points).
struct PlayoffRow { uint32_t team = 0; int points = 0; bool has_parent = false; };
// Competition_Team_AssociationKey (see ml_day.cpp): the first league-type regulation holding the club maps its area to a
// country code, else the club's own country.
int32_t association_key(const World& w, uint32_t h);
// A club as the group draw looks at it, with the place the caller gives it in the order of strength.
pes::competition::GroupDrawTeam group_draw_team(const World& w, uint32_t h, uint32_t rank);

// Record builders of the next-season continental competitions (run_day uses them on 31 December and in February).
// make_group_stage: children (k << 10) | base of a 4(k-1)..4k-1 split of `order` (base 9 or 15), 12 matches each on the
// rounds of `dates` (flag 2 rows); make_playoff: children (k << 10) | 8 of the pairs of `order`, first leg at the first
// club, rows with flag 0 and 1 of `dates`. Both drop the old records of those children first, then take the lowest free
// record indices; reg_teams of each child is set. Returns the new record indices. fidelity: exact on the 2021 records of
// probe 38 (ml_continental_records); run_day files them with file_match.
// A group child's matches as Competition_FixtureBuilder_BuildLeague makes them (fixed group tables, else the round table).
std::vector<pes::competition::LeagueMatch> group_matches(const World& w, int id, const std::vector<uint32_t>& teams);
std::vector<uint32_t> make_group_stage(World& w, int base, const std::vector<uint32_t>& order,
                                       const std::vector<pes::competition::RoundDate>& dates);
std::vector<uint32_t> make_playoff(World& w, const std::vector<uint32_t>& order,
                                   const std::vector<pes::competition::RoundDate>& dates);

// Competition_Playoff_BuildItaly (0x141347590): skip two clubs without a parent club, the next one tops the list; clubs
// within 14 points below it follow (at most 6 in all), none if the club after it is 10 or more points behind. Result in
// the bracket order of SetEntrantsAndQueue; empty when there is no playoff. probable (read, no positive capture).
std::vector<uint32_t> italy_playoff_entrants(const std::vector<PlayoffRow>& rows);

// Italy's promotion playoff (reg 82 -> 85, Competition_Playoff_BuildItaly 0x141347590, then the knockout builder
// Competition_FixtureBuilder_BuildKnockout 0x1413F49F0): on the day reg 82's last match is played, picks the entrants
// (italy_playoff_entrants), stores them in w.reg_teams[85] and, when the tables hold date case 30 and the bye tables, adds
// the bracket's records (new record indices in `recs`; the caller files them). Returns false when there is no playoff.
bool create_italy_playoff(World& w, const CompetitionTables& t, std::vector<uint32_t>& recs);

// UserMatchMorale, WinterSwitch, WinterDevelopment, WinterWindow and Agents (engineering audit 2026-11-18, section 3.2) only report draws that ran
// outside any block before; their order and counts are unchanged.
enum class Block { Match, Weekly, UserPoints, DevSample, MonthPass, Injury, Condition, Boost, Transfer, Scout, UserMatchRoll, KnockoutDraw, Filing,
                   UserMatchMorale, WinterSwitch, WinterDevelopment, WinterWindow, Agents, Coaches };
const char* block_name(Block b);

// Whether a day counts: Calendar_TransferWindowStatus (0x14150D990) gives 1 or 2 on `date`, for a match of any two known teams on the day
// (Calendar_DayMatches_Status 0x14151CC70: 1, and 2 when it is the manager's; with `today` any match in that day's row of the calendar, whatever
// its year, else one of the date not yet played), for the day's events (event_day_status; the August-start flag only turns 2 into 1) or for a
// season-event day. Equal to the original under emulation (spec_ml_settings.py, "turn").
bool day_counts(const World& w, const CompetitionTables& t, uint32_t date, bool today);
// The day the game stops at after `today` (day number, the World's date): the first day that counts (Calendar_DaysToNextStop 0x1415120D0, which
// ML_DayDriver asks after the day's matches). 282 captured steps: every one that has a capture at each stop, 29 November (a season-event day
// without a match) among them.
// shortcut: a match whose teams are not known yet counts too, because the World's knockout rounds are filled after this point of the day step.
// While the August-start flag is set the next stop is the season start: the game passes July of a new career in one step (probe 115, three
// careers, 1 July to 1 August: one accrual in finance item 1, no draw before the club pass, no message). confirmed (captures); its code is not read.
int64_t next_stop_day(const World& w, const CompetitionTables& t, int64_t today);
// The career's date: World::date, day and year together. Nothing else writes them.
void set_date(World& w, uint32_t date);
// The career on another date while this lives: a pass that the day step runs for the date it is about to reach. World::year stays.
class OnDate {
 public:
  OnDate(World& w, uint32_t date);
  ~OnDate();
  OnDate(const OnDate&) = delete;
  OnDate& operator=(const OnDate&) = delete;
 private:
  World& w_;
  uint32_t date_;
  int day_;
};
// True for systems whose draws this driver reproduces (the others draw nothing here).
constexpr bool block_modelled(Block b) {
  return b == Block::Match || b == Block::Weekly || b == Block::UserPoints || b == Block::DevSample || b == Block::Condition ||
         b == Block::Boost;
}

struct MlOptions {
  // Who plays the manager's match: setup in, report out (match/match_interface.h). It is asked before the step changes anything, and what the match gives is
  // applied after the day's other matches (ml/played_match.h). Throws: the match is not played; a report the career cannot take throws std::invalid_argument
  // out of run_day. Empty: the step decides the match itself, as the next option says.
  std::function<pes::match::Report(const pes::match::Setup&)> play_match;
  bool sim_user_matches = false;
  // A skipped user match (sim_user_matches off) rolls the morale of the user squad after it (after_match_morale): draws the logged replays do not
  // count, so off by default.
  bool user_match_morale = false;
  // Date word to advance to (must be after today). 0 = the next date that has matches. Probe 40 steps one day at a
  // time from day 174 although matches are dated later, so the stop date is the caller's (calendar) decision.
  uint32_t stop_date = 0;  // 0 = next_stop_day()
  // Generator state for the World Cup draw (reg 34). The draw runs on its own copy of the generator; replay tests set the
  // state the game had there (probe 43 and 44: found by search, see worldcup_draw.h).
  std::optional<std::array<uint32_t, 4>> world_cup_state;
  // Called before every block starts (Match: item = match record index). Replay tests use it to resynchronise the
  // generator to a logged state; free runs leave it empty and unmodelled blocks draw nothing.
  std::function<void(Block, uint32_t item, pes::competition::Xorshift128&)> on_block;
  // Overrides the default presence rule of MonthPass, Injury and Transfer (replay tests take it from a log).
  std::function<bool(Block)> present;  // also overrides the boost
  // Replay tests: the group draw's result per base regulation (3, 5) in the game's order, used instead of drawing.
  std::map<int, std::vector<uint32_t>> forced_group_order;
  // The daily player-event roll (Block::Transfer). Null = the block draws nothing; set = the real roll with these hooks
  // for the state EditData does not hold (see player_event.h).
  const PlayerEventHooks* player_events = nullptr;
  // Without `player_events`: the roll on World::player_events with the career's own conditions (ml/player_event_career.h). On in career_options,
  // off in the gates.
  bool player_event_step = false;
  // A7 I2b (docs/a7-path-i-criteria-2026-12-12.md 8.1; with player_event_step): a maturity hit becomes a CPU offer for the user's player
  // (the generator), queued on World::agents.deal_queue and flushed at DailyClubPass's place (ml/agent_queue.h). On in career_options.
  bool player_event_offers = false;
  // T7d: the CPU agents' transfer chain (scout::run_agents_day: club pass, layer passes, flush) on every transfer-window day in the place
  // of the behaviour model's deals (run_switch_day, run_winter_day, the window days). Off: the model (baseline C6). On in career_options.
  bool agent_transfers = false;
  // B7a step 6: the owner-objective cycle (objectives_cycle.h) in the day step, and the switch keeps the records (Event19 on 30 June
  // resets the finished ones) instead of clearing every state. On since baseline C8 (user approval 2026-12-01); off: the C7 behaviour
  // (the cycle does not run, the switch clears every state).
  bool objective_cycle = true;
  // The game's second generator (process-level, created at boot, seeded from the clock; not saved): the host owns it and picks the seed.
  // Null: the game's missing object (Random_GlobalAlt_Below gives 0).
  pes::competition::XorshiftAlt* alt_random = nullptr;
  // B3: the user club's daily scout check (scout::scout_day, ScoutComponent_CallerB) in the place of the one-draw placeholder
  // (Block::Scout). Needs World::scout (else it reports an issue and draws nothing). Off: the placeholder. On in career_options.
  bool scout_day = false;
  // A7 stage 2b (ml/user_renewal.h): the user club's renewal requests on 1 January and their automatic acceptance on 31 August / 31 January.
  // Changes the generator stream and the squad's contracts. On since baseline C27 (user approval 2026-12-08, session 101, promoted
  // session 102); off: the C26b behaviour.
  bool user_renewals = true;
  // Set by run_until, which runs the agents' days of 1 July to 31 August after the step: the user's due deals and the contract station of those
  // days follow the agents there. Unset: run_day runs them itself on every day.
  bool summer_days_follow = false;
  // A person plays (ml/career.h). Only a day he stops on (stands_at_stop) has scenes, clears his messages as he leaves and keeps its event on the
  // schedule (calendar_keep_shown). Off in the reference careers, which take every day that counts for a stop until their next migration (S1b-M6).
  bool person_plays = false;
  // Who answers the story scenes when no person does (ml/scene_automation.h). Null, as in a played career: the host shows and closes them itself
  // (next_scene, close_scene), and run_day throws std::logic_error rather than pass a day with one open.
  SceneAnswer scene_answer;
  // What the manager does about his posts when no person does (ml/manager_automation.h). By default no offer is taken; with scene_answer set a
  // dismissal is then reported and not carried out.
  ManagerPolicy manager;
};

// The options a running career uses (user decision 2026-12-23): the CPU clubs' original transfer search (agent_transfers, T7); with a user club,
// the daily player events, the CPU clubs' offers for its players and the scouts, the scouts only when the World holds their block (a new career
// or a save; a memory dump has none and keeps the placeholder draw). MlOptions{} stays the bare set that the replay tests and the reference
// audits choose from.
MlOptions career_options(const World& w);

struct BlockReport {
  Block kind = Block::Match;
  uint32_t item = 0;    // Match: record index
  uint32_t draws = 0;   // generator calls made in the block (Next counts one)
  std::vector<uint32_t> bounds;  // the bounds drawn, Next as 0 (what tests compare with a log)
};

// One CPU-agent PlanTransfer call or executed deal (diagnostic, A7 item 3; filled on every agents' day, read by the audit only).
// outcome: 0 queued, 1 refused at planning (ComAgent_Offer_Check before the queue), 2 executed (the flush's surviving deal).
struct AgentPlanEntry {
  uint32_t club = 0xFFFFFFFFu, player = 0, seller = 0xFFFFFFFFu, date = 0;
  uint8_t process = 0, plan_kind = 0, outcome = 0;
  uint8_t age = 0, state = 0xFF;  // the player's age and +0x13C state when planned (0xFF on executed entries)
};

struct DayReport {
  int day_before = 0, day_after = 0, days_passed = 0;
  uint32_t date_before = 0, date_after = 0;
  std::vector<BlockReport> blocks;       // in execution order
  size_t matches_played = 0;
  std::vector<uint32_t> user_matches_skipped;  // match records
  SceneReport scenes;                    // the story scenes of the stop the step left (none when the host had shown them itself)
  bool must_choose_club = false;         // nothing was done: a dismissed manager has to choose a club first (ml::must_choose_club)
  ObjectiveDayReport objectives;         // MlOptions::objective_cycle: every pass of the step merged
  size_t weekly_hits = 0;                // players whose roll draw was below 100
  size_t scout_steps = 0;                // MlOptions::scout_day: ScoutComponent_Step calls
  size_t agent_deals = 0;                // MlOptions::agent_transfers: the agents' deals executed in the step (1 January and window days)
  std::vector<std::string> agent_issues; // their unported branches met
  std::vector<AgentPlanEntry> agent_plans;  // diagnostic: the agents' PlanTransfer calls and executed deals of the step (all paths but 1 July)
  DealsReport deals;                     // A7 stage 1: messages and requests the tracker and station steps would hand on (nothing is posted)
  std::vector<std::string> unsupported;  // other unported game branches met in the step, each naming the substitute used
  size_t dev_stepped = 0;
  int user_dev_phase_changes = 0;        // phases the user-team development pass set (ml/user_dev_pass.h)
  size_t injuries = 0;                   // fatigue-injury roll hits
  size_t morale_up = 0, morale_down = 0; // post-match morale pass (0x141321110)
  size_t ko_draws = 0;                   // in-season knockout draws (next round filled)
  size_t playoffs_created = 0;           // promotion playoffs filed (regs 83, 84)
  size_t euro_playoffs_created = 0;      // period-23 European play-offs filed (regs 151, 159)
  size_t split_stages_created = 0;       // split leagues' second-phase regulations filed (BuildSplit: 148 / 175, 156 / 172, 135 / 136)
  size_t italy_playoff_entrants = 0;     // reg 85 entrants chosen (its bracket is filed too when the tables are present)
  size_t group_stages_created = 0;       // CL / EL group stages filed (regs 3, 5)
  size_t knockouts_created = 0;          // CL / EL knockout stages filed after the groups (regs 4, 6)
  size_t next_lists_built = 0;           // next season's reg 15 (5 Dec) and reg 8 / 9 (12 Dec) entrant lists built
  size_t euro_lists_stored = 0;          // next season's regs 3, 2, 5 stored on reg 83's final day (day_season_end_draw)
  size_t continental_builds = 0;         // 31 Dec build (regs 8 and 15 records) and 11 Feb completion (reg 9 records) done
  size_t cwc_created = 0;                // Club World Cup (reg 1) filed
  size_t bracket_fills = 0;              // knockout rounds whose winners went into the next round
  size_t records_filed = 0;              // matches of a season that begins at this step (competition_day.h; a career's seasons are run_until's)
  size_t contracts_released = 0;         // players whose contract ran out at this step (1 Sep / 1 Feb)
  size_t cond_teams = 0, cond_players = 0;
  std::vector<PlayerEventPost> player_events;  // events posted by the daily roll (Block::Transfer)
  // A7 I2b: offers the generator queued, and offers to the user club the shared flush posted (run_day's flush, plus the T7 day's flush
  // for the summer window days season_run runs after this step). Queued == posted + refused-at-post shows nothing posted twice or lost.
  size_t offers_queued = 0, offers_posted = 0;
  int boost_raises = -2;                 // -2 not run, else N
  bool boost_derby = false;
  bool advanced = false;                 // a next date with matches was found
};

// Is the weekly roll due when the world moves from `day` to `day + days_passed`? Probable rule fitted to probes 38 and
// 40 (23 spans): once if any passed day d in [day, day + days_passed) has d % 7 == 6 or 0. The EditData day word
// alone (w % 7 on the start day) fails probe 40 span 5 (159 -> 161); two such days in one span (153 -> 156) roll once.
bool weekly_due(int day, int days_passed);

// PlayerEvent_DailyStep_ML's per-player gates on the world: team slot 0 is the user's club or state 3, +0x14A bit 0 clear,
// +0x13C bits 4, 5, 26 clear, age < 45; ascending record order.
std::vector<PlayerEventCandidate> player_event_candidates(const World& w);
// The input of the PlayerEvent_Manager lists (types 8, 9, 13) from the user club's squad, formation slot map, ratings
// (position 0xD, condition level 2) and recorded matches. Empty squad when there is no user club.
ManagerInput manager_input(const World& w, const pes::team::RatingTables& rating);

// Standings of one regulation from World data: the clubs holding a competition slot of it, with their slot statistics (a split league's
// second phase includes the carried points), sorted by the game's comparator (sort_regulation_standings; FINDINGS "B5 standings
// comparator"), starting from team id order; a split league's (type 6) from its phases (standings_table, ml/standings_world.h).
std::vector<pes::competition::StandingRow> reg_table(const World& w, int reg);
// Competition_Team_AtPosition(reg, 0xD): the standings head of a complete league (type 1, 5 or 6); kInvalidTeamHandle for a complete
// regulation of another type, a missing regulation or an empty table. Not complete: the standings head (shortcut, see the definition).
uint32_t league_champion(const World& w, int reg);
// First club of the competition's last finished season in this career (World::last_results); invalid when there is none or the World cannot tell.
uint32_t last_season_champion(const World& w, int reg);
// Reg 3 pot 1 champions, one per entry of kChampionCountryOrder (ContinentalGroups_Setup, read 2026-11-16, probable): the
// entry of the country's national super cup list (type 3 regulation of that country index; entry 1 instead of 0 when
// regulation +0x300 bits 29-31 are 010 and its first two entries are not both empty, Spain), kept only when the club is
// listed by the first league regulation of the same country index. kInvalidTeamHandle when no such club exists.
std::vector<uint32_t> pot1_cup_champions(const World& w);
// Cup winner = winner of the regulation's last played record (aggregate with extra time, then penalties).
uint32_t cup_winner(const World& w, int reg);
uint32_t cup_runner_up(const World& w, int reg);  // the other side of the cup's last played match
// Competition_Regulation_GetKnockoutWinnerTeam (0x14151B2E0): for a knockout regulation (+0x84 == 3) the winner of its round-0x35
// (final) record (Competition_Match_TieOutcome over both legs); kInvalidTeamHandle when it has none or it is not played.
uint32_t knockout_winner(const World& w, int reg);
// Competition_Regulation_GetLeaderOrWinnerTeam (0x14151B3E0): knockout_winner for type 3, else the table's position-1 team;
// kInvalidTeamHandle when the regulation is not in the table.
uint32_t leader_or_winner(const World& w, int reg);
// The losing side of the `entry`-th tie of a knockout round (0x141545DD0 / 0x141516A40 over 0x1415107C0); kInvalidTeamHandle when there is none.
uint32_t knockout_loser(const World& w, int reg, int round, int entry = 0);
// Competition_Regulation_PlaceOfTeam (0x1415794C0): how far `team` got in a complete regulation. 0 winner, 1 losing finalist, 2 / 3 third place match
// won / lost, 4 semi-final, 5 quarter-final, 6, 8 and 41 earlier rounds, 9 / 10 a group place that goes through / does not, 11 a lost
// play-off tie, 12 + position in a league, 42 no known round; kNoPlace otherwise. A group place that goes through answers for the next stage.
// shortcut: a regulation that is not complete reads the runtime record (0x141590680) in the game; kNoPlace here.
inline constexpr int kNoPlace = 43;
int competition_place(const World& w, int reg, uint32_t team);
// 0x141579380: the same for a competition code (row +0x80), over the stage of it that lists the team last; 42 while it is not complete.
int competition_place_by_code(const World& w, int code, uint32_t team);
// Competition_Regulation_IsComplete (0x141546C70).
bool regulation_complete(const World& w, int reg);
// Competition_Match_TeamOutcome (0x141510F00, through Competition_Match_TieOutcome 0x141514CD0 with its flag set): match record
// `record` from `team`'s side: 0 won, 1 lost, 2 drawn, 3 not played (or not in a round record), 4 its regulation not in the table.
// nullopt: a regulation type other than 1, 3 and 4, or a record or first leg the World does not hold.
std::optional<int> team_match_outcome(const World& w, int record, uint32_t team);
// Competition_Match_VenueNeeded (0x14154FC70) for a match record: its regulation asks for a drawn (neutral) venue.
bool match_venue_needed(const World& w, const Match& m);
// The filing's view of regulation `reg` for venue_needed / pick_venue (its row and its kind's row).
pes::competition::VenueReg venue_reg_of(const World& w, int reg);
// One match record's result (0x1414E1950): 0 not played (+4 bit 30 clear), 1 home won, 2 away won, 3 drawn; penalties decide when either
// side has one, else the goals with extra time.
int match_record_result(const Match& m);
// Competition_MatchRecord_TeamOutcome (0x1414E19B0) for side 0 (home), 1 (away) or 2 (neither): 0 won, 1 lost, 2 drawn, 3 not played.
int match_record_outcome(const Match& m, int side);
// 0x1414E1A70: the winning side's team, kInvalidTeamHandle when the match is drawn or not played.
uint32_t match_record_winner(const Match& m);

// The knockout regulation a finished group stage is drawn into (ProgressionSwitch: the group regulation's +0x78 for 3, 9, 15 and 34 (World Cup); 6 for
// the EL's 5, unread); -1 for any other group regulation or no next stage.
int knockout_target(const World& w, int group_reg);
// Files the knockout stage of group_reg (CL 3, EL 5, Libertadores 9, AFC 15; the target from knockout_target, drawn by the ported drawers
// of 4, 6, 10 and 16) from the finished group stage (children (k << 10) | group_reg):
// the group tables (head-to-head first), the pairing of the first round, every round's match records at the lowest
// free record indices with their dates, reg_teams[ko_reg] = the pairing list. The EL takes the CL group thirds as
// extras, so the CL groups must be finished too. False (world untouched) when a group is unfinished, the stage
// exists, or the pairing fails. run_day calls it on the day the last group match is played.
// created: receives the record indices of the new matches (the caller files them with file_match).
bool create_continental_knockout(World& w, const CompetitionTables& t, int group_reg, std::vector<uint32_t>* created = nullptr);

// Competition_Calendar_FileMatchOnDay's draws for a newly created match record: PickMatchSlot (kick-off hour and
// minute; regulation type 3 uses the round code lists), then PickVenue when the regulation asks for one (venue_needed).
// Writes Match::hour, minute, night and venue. fidelity: exact on the 12 ICC fixtures of probe 40 day 175 (draws,
// hours, minutes and venues equal the log and the next dump) and on the playoff / European play-off filings of days
// 149 and 161 (ml_day_replay). Venue cases not seen in a capture: the fixed-stadium finals (FUN_14154e6c0) and the
// team-type 0x79 / 0x77 special cases (read, probable).
void file_match(const World& w, const CompetitionTables& t, Match& m, pes::competition::Xorshift128& rng);

// Two parts of ML_DayStep_Outer for the user club, in this order; no effect while the finance block is not loaded or there is no user club.
// Finance_AccrueStepIncome (0x14133D5A0): pending item 1 accrues the step income (finance.h) of the squad as it stands, with the fan count the step
// before stored (173 of 173 captured steps; the new count is wrong on the four where the fans moved most).
void accrue_step_income(World& w);
// The write at 0x141300D72, the step's end: the fan count over the squad.
void recount_fans(World& w);
// Finance_WageHeadroom (0x141567EF0): the wage budget minus the wages of the user club's players (at the club and not on loan, or out on
// loan from it), a player with a non-zero pending amount counted by that amount instead, plus pending signings not yet at the club.
int32_t wage_headroom(const World& w);
// The finance writers UserFinance_CommitAnswer uses (session 104/105; probable, static). Each acts on World::finance as it is.
// Finance_PendingSigning_Add (0x140EF41D0): {ref, wage} into the first free of the 34 pending entries (no duplicate check); false and no
// change when all 34 are taken.
bool pending_signing_add(World& w, uint64_t ref, int32_t wage);
// Finance_AddTransferBudget (0x141565D90): the amount clamped to +-99999999, then added (an int32 sum; the budget itself is not clamped).
void add_transfer_budget(World& w, int32_t amount);
// The club's place in the ranking of clubs (rebuild_club_ranking), which the fan count and the budgets read.
void set_club_rank(World& w, uint8_t rank_byte, int32_t place);
// Finance_SetLastFee (0x141569DE0): last_fee = clamp(fee).
void set_last_fee(World& w, int32_t fee);
// Finance_AddWageCommitment (0x141565A40): wage_commit = clamp(wage_commit + delta), +-99999999.
void add_wage_commitment(World& w, int32_t delta);
// Finance_LedgerAppend (0x141565A90): only when the buyer or the seller is the user club. Amount = fee, negated when the user club is the
// buyer. Kind: 8 when `exchange`, else 2 for a loan (kind argument 2), else 5 when the user club is the seller, else `kind`. The first free
// entry of 100 takes it; false and no change when there is none or the user club is neither side.
bool ledger_append(World& w, uint64_t ref, uint32_t seller, uint32_t buyer, int32_t fee, int32_t kind, bool exchange);
// What it costs to release him today (0x14156F9D0): a tenth of his yearly wage for every year begun until his contract ends.
int32_t severance(const World& w, uint32_t player);
// 0x140EFDA70: pays it from the transfer budget and notes it. The wage commitment is set to his wage, not lowered by it, as in the original.
void book_severance(World& w, uint32_t player);
// What the last deal changed in the two budgets, as the staff's letter tells it; telling it clears the notes (0x140B92910). Every menu and the typed program
// take it after a deal, so that both leave the same career.
struct BudgetChange { int32_t transfer = 0, salary = 0; };
BudgetChange take_budget_change(World& w);

// Plays today's CPU matches, runs the systems above and moves the world to the next date that has matches
// (one day when there is none). Mutates the world; report may be null.
// Pays the user club a decided competition result into pending item 2 and pays the same-day items at once
// (ML_Finance_DailyUpdate 0x14133DA00 for the stage prize, FUN_14133DFC0 for the match bonus; items 2 and 3 are
// scheduled 0 = paid the same day, Finance_ItemSchedule). `prize` is the list prize of the stage reached
// (Finance_PrizeForStage), `bonus_amount` the per-match table amount (0 for none). rating < 0 = rate the user squad now;
// replay tests pass the rating the game saw. The caller decides when a stage is decided (the day driver skips user matches).
void credit_user_result(World& w, const DevelopmentTables& t, int32_t prize, int32_t bonus_amount, int rating = -1);
// FUN_140FB62E0's row test for the owner reward: the row's key must match; a key-5 row pays when its byte +9 (f2) differs from
// "the user league's +0x304 top bits are 01", the objective's target position is below half the league's team count, or byte +8
// (f1) is set (B6 F5, static read).
bool owner_reward_row_pays(int key, const FinanceTables::OwnerReward& row, bool league_bits01, uint32_t target, int league_teams);

// The user club's finance work of one day step (called by run_day; public for tests). Order as in the game: results of
// the user's matches (gate receipts into item 0, the per-match bonus into item 2; Finance_UserGateReceipts
// 0x14133DFC0), then ML_Finance_DailyUpdate (0x14133DA00): the owner reward on a calendar event 0x20 day
// (`event_day` = the day word the step starts from), the prize of every competition of the user that ended
// (stage via Competition_Regulation_PlaceOfTeam 0x1415794C0, prize via Finance_PrizeForStage), and the same-day payment.
// rating < 0: rate the user squad as it stands. month_settles: the monthly settlement follows in this step; it pays the day's items with the rest.
// Followers of both sides who come to a match on the home side's ground (expected_spectators of each); 0 without the table of grounds.
int32_t match_spectators(const World& w, const MlTables& t, const Match& m);
void settle_user_finance(World& w, const MlTables& t, int event_day, int rating = -1, bool month_settles = false);

// Competition_UserClub_ListCompetitions (0x141522010): the regulations the user's club is in (a competition slot or the live list; not a
// period-6 league) whose last match is dated from the finance season's first day (+0x16F0724) to today: the final of a cup, the last
// round of a league without a parent or of a split league's phase. In the order of the match records. Groups of a cup are not listed.
std::vector<int> finished_user_competitions(const World& w);
// 0x1414CA760 (period 9) and 0x1414CAA00 (period 10): the play-off a second division's phase leads to: the regulation itself or the first
// of its kick-off row's linked regulations with that period; -1 when none.
int linked_playoff(const World& w, const CompetitionTables& t, int reg, int period);
// Finance_PrizeForStage / MatchBonusAmount inputs are in MlTables (kickoff prize lists, bonus_table).

// Money of a contract's extra clauses (ContractOption_PayResaleShare 0x140F7ADA0, ContractOption_PayBonusClause 0x140F7A710): a positive amount
// (a resale share received) goes to item 4 (paid monthly to the transfer budget), zero or negative (a share or a player's bonus paid) adds to
// the pending expense, which the monthly settlement takes from the budget named by expense_dest. Transfer fees do not pass here. The game never pays a
// resale share: both callers of the option's payment slot (0x140F776A0, 0x140F776D0) first ask a slot that is constantly false for that option.
void post_transfer_money(World& w, int32_t amount);
// ContractStation_PayMatchBonuses (0x140F56B80, the first part of MLDay_TrackerComponentsStep) on the day `date` that ends: when the user club has played on
// it, each active player contract pays its bonus clauses once: appearance (0x140F786E0), a goal or more (0x140F795E0), a win (0x140F79C30: the match, or the tie
// after its second leg), no goal against, penalties included (0x140F7A320). The last three not while he is on loan.
void pay_bonus_clauses(World& w, uint32_t date, std::vector<std::string>* issues = nullptr);

// The career-load boundary: ComAgentComponent_Ctor (0x140F267D0) builds the agents' search index at every career load, from the World as
// loaded (probe 89), before the user can act in the menus, and the save's search layers are sorted into today's ranking bands
// (scout::reload_search_layers). With opt.agent_transfers on and no index yet (a dump or a career save; a session snapshot carries it), does
// both; draws nothing. A host calls this as soon as a loaded World becomes the active career, before
// any menu action (transfers, squad edits, renewals) can change the index's inputs. run_day calls it too, as the fallback for drivers
// that step a loaded World at once (no menu gap: then the two are the same).
void career_loaded(World& w, const MlTables& t, const MlOptions& opt);

void run_day(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DayReport* report = nullptr,
             const MlOptions& opt = {});

// Calendar_TransferWindowStatus (0x14150D990) in game kind 9 (EditData +0x17B5788 >= 0), without its match part (0x14151CC70: a
// user-club match on the day gives 2) and season-event part (season_event_day): the status (0, 1, 2) the events in the calendar row of
// `date` give; the first event giving 2 ends the loop; then the August-start flag turns 2 into 1. `stored` is EditData +0x1789474.
// A national post (World::national_job) counts on the call-up days and its own days. Compared with the game's
// function under emulation (src/tools/oracle/spec_ml_settings.py).
// For a dismissed manager only his offers count: 2 on the days they come (event 13) and end (event 26), 1 on every other day with an event.
int event_day_status(const World& w, uint32_t date, uint32_t stored, bool august_start);
// The whole function for `date`, == 2: the game stops there for the manager. An unplayed match of his decides alone (a dismissed manager's: no stop), else the
// events.
bool stops_for_manager(const World& w, uint32_t date);
// Where a person plays: he has the career in hand today. career_next judges the scenes of a stop as it reaches it, and only there; so this stays true
// whatever he then changes, as the original decides the day's status once, before its menu opens (+0x178950D).
bool stands_at_stop(const World& w);
// Its last part: one of Competition_SeasonEvents_Load's 15 rows names this day of the year, in any year: a status 0 becomes 1.
bool season_event_day(const CompetitionTables& t, uint32_t date);

// Season switch (probe 42 day 180 -> 181; call after run_day has reached 1 July). Exact from the data: loan returns, the
// retirement set (+0x13C bit 26 flags), small state changes (bits 4/5). Behaviour models: development (each
// ability draws), regen club and contract, renewals of CPU clubs, the other switch-day deals (transfer_model.h).
// fidelity: approximate (development.h, transfer_model.h); the draws are not the game's.
struct SwitchReport { std::vector<std::vector<uint32_t>> coach_market;  // the clubs whose coach may be drawn (coach_market_clubs), by the tables before the build
                    std::vector<AgentPlanEntry> agent_plans;  // diagnostic: the 1 July agents' day (as DayReport::agent_plans)
                    size_t developed = 0, retired = 0, deals = 0, renewed = 0, loans_returned = 0, regens_placed = 0, youth_picks = 0; std::vector<uint32_t> retired_ids;
                    std::vector<uint32_t> left_ids;     // flagged club players that left as free state-4 records instead of being replaced
                    std::vector<std::pair<uint32_t, int32_t>> departed;  // switch-day departures: record, club (team index) before it
                    std::vector<uint8_t> departed_month;  // MlOptions::agent_transfers: per departure, the contract month player_leaves cleared
                    std::vector<uint8_t> summer_gate;  // per record: Retirement_PostPlayerLeaves(1)'s IccEligible gate, before the build
                    std::vector<std::string> agent_issues;  // MlOptions::agent_transfers: the agents' unported branches met
                    std::vector<std::string> unsupported;  // the switch's other unported game branches met (distinct)
                    DealsReport user_deals; };  // the user's deals due on 1 July and the contract station's pass

// The game's order (correction C2, FINDINGS 2026-11-19; probe 48 draw log): run_season_switch_pre (loan returns, renewals, switch-day
// deals), then the build (run_season_build with season_team_keys taken from the world at that point: the squads after the step's moves,
// the ratings before the development), then run_season_switch_post (retirement, development, regens, finance). run_season_switch runs
// the two parts without a build between them.
// The step that reaches the season's first day includes the switch: run_day leaves the fan count to run_season_switch_post, as the game counts after it.
constexpr bool season_switch_day(uint32_t date) { return date_month(date) == 7 && date_day(date) == 1; }
SwitchReport run_season_switch_pre(World& w, const MlTables& t, pes::competition::Xorshift128& rng, bool agent_transfers = false);
void run_season_switch_post(World& w, const MlTables& t, pes::competition::Xorshift128& rng, SwitchReport& rep,
                            const std::array<int, 2>* finance_draws = nullptr, bool keep_objectives = false);
SwitchReport run_season_switch(World& w, const MlTables& t, pes::competition::Xorshift128& rng, const std::array<int, 2>* finance_draws = nullptr);
// Preseason transfer day (probe day_index 181..211), approximate.
// Sends every player whose loan has ended (loan end on or before w.date) back to the club that owns him; returns how many went. The switch (30 June loans) and the
// 1 January step (31 December loans) do this themselves; exposed for the test.
size_t return_due_loans(World& w, const pes::team::RatingTables& rating);
// TransferManager_OnPlayerLeaves (0x140F153B0, message 0x10C0010; read 2026-11-30): the player leaves club `team` (index; out of range =
// no club: nothing is removed and +0x160 becomes Team_InvalidHandle), whose squad
// loses him through MLTransfer_Player_RemoveFromTeam (lineup repair, +0x160 = that club, listing bits and slot 0 cleared), and his record
// becomes a free one: state 4 with +0x13C bits 0, 1, 3, 25 and 26 cleared, bits 29 / 30 by Player_GetField 0x30 (below 5: both set when
// +0x160 is the manager's club, else both cleared; else bit 30 only), bytes +0x148 and +0x149 0, the loan bit cleared, and the contract end
// (+0x138) and the loan date (+0x16C) Date_Invalid. Leaving the manager's club drops his squad-meter entry (MLTransfer_PostUserMove).
// A state-3 player (the youth pool) loses his training entry too (YouthManager_OnMoveRecord 0x140FABDB0). Not ported: +0x158 (not in the
// World), the history and news records.
void player_leaves(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating);
// TransferManager_OnContractExpired (0x140F13730, message 0x10C000F; read 2026-11-30): the player leaves club `team` through
// MLTransfer_Player_RemoveFromTeam (out of range: nothing is removed), then his record becomes a free agent: state 2 (+0x13C & ~0xD | 2,
// the other bits kept), byte +0x148 0, the loan bit cleared, the contract end (+0x138) and the loan date (+0x16C) Date_Invalid. Not
// ported: the history record (FUN_14158A9B0 with the move's clubs), FUN_141571C60 (a scan of 80 0x15FC-byte entries at +0x1719B94, unread),
// the reset of a UI-selected player ref (+0x84 of FUN_140E98C40). The manager's-club branch (MLTransfer_PostUserMove) drops the
// player's squad-meter entry. `issue` is kept for unported branches.
void contract_expires(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating, std::string* issue = nullptr);
// TransferManager_OnMessage11 (0x140F133D0; static, probable): the manager's club `team` releases a player who is not on loan. He is free as after the end
// of his contract; his last club is noted and he is on no list (MLTransfer_Player_RemoveFromTeam 0x140F142B0). An injury stays.
void player_released(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating);
// One move record of TransferManager_ExecuteDeal_Mode0 (0x140F15770): `from` / `to` are team handles (0xFFFFFFFF: none).
struct Move {
  uint32_t player = 0;                  // player index
  uint32_t from = 0xFFFFFFFFu, to = 0xFFFFFFFFu;
  bool loan = false;                    // move record kind 1: a loan end and no contract
  uint32_t loan_end = 0x0000FFFFu;
  uint32_t contract_end = 0x0000FFFFu;  // the contract's end (none on a loan)
  int32_t wage = 0;
  // The PlayerContract's offer value (payload +0x10): AddToTeam writes record +0x144 bit 30 = (value > 0) with the wage. No default: a
  // contract move without it leaves the bit and is reported.
  std::optional<int32_t> offer_value;
  int32_t fee = 0;                      // move record +0x14: the TeamContract's fee (none: 0); only the messages and the news read it
  bool exchanged = false;               // he goes the other way in another player's deal: no news of his own
};
// TransferManager_ExecuteDeal_Mode0's moves: every removal (MLTransfer_Player_RemoveFromTeam), then every addition (AddToTeam), each
// followed by MLTransfer_PhaseAfterMove and the loan terms. Mode 0 checks no squad size: Team_Squad_AddPlayer refuses a 41st player, but
// slot 0 is still written. The club pass and the user deal (ml/user_commands) share it. Unported branches are reported in `issues`
// (each text once). The order between several moves of one deal is from the decompile only (probable); one-move deals are unaffected.
void execute_moves(World& w, const pes::team::RatingTables& rating, const std::vector<Move>& moves, std::vector<std::string>& issues);
// TransferManager_ExecuteDeal_B's move record kind 3 (0x140F14770; A7 path L, session 117; probe 102 player record on 1 January 2023): a
// loaned player bought by the club that holds him. Record +0x148 bit 16 (the loan bit) cleared and the loan date (+0x16C) Date_Invalid;
// from the buy-out PlayerContract the wage (+0x15C), +0x144 bit 30 (offer value > 0) and the contract end (+0x138). No squad change, no
// MLTransfer_PhaseAfterMove (kind-0 records only); +0x160 keeps the former owner (probe 102). Shared by the user's exercise (ml/user_commands).
struct BuyoutMove {
  uint32_t player = 0;
  uint32_t contract_end = 0x0000FFFFu;
  int32_t wage = 0;
  int32_t offer_value = 0;
};
void execute_buyout(World& w, const BuyoutMove& m);
// Files the playoff `po` of a two-part league's part `league` (160 after 168, 161 after 169) from the top 8 of the part's final table; false when it already has records or no rule fits.
bool create_table_playoff(World& w, const CompetitionTables& t, int league, int po, pes::competition::Xorshift128& rng);
// The split leagues' second phases (Competition_Playoff_BuildSplit, ProgressionSwitch's split cases), filed when the period-12 phase `league`
// has finished: its final table in order is dealt to the same-area regulations of period 13, then 14, then 15, each taking its +0x30C & 0x7F
// clubs. Returns the regulations filed (ascending id), empty when nothing is filed.
std::vector<int> create_split_stage(World& w, const CompetitionTables& t, int league, pes::competition::Xorshift128& rng);
// Its two parts. split_stage_lists: the dealing (BuildSplit's loop) from a standings order, team handles best first; empty when `league` is not a
// split case of period 12. file_split_stage: the filing in ascending regulation id; returns the regulations filed. create_split_stage passes
// reg_table's order, which differs from the game's live standings on at least one tie (reg 155, 2022: FINDINGS "B5 tie-break evidence";
// split_stage_e2e is the tracked known failure).
std::map<int, std::vector<uint32_t>> split_stage_lists(const World& w, int league, const std::vector<uint32_t>& standings);
std::vector<int> file_split_stage(World& w, const CompetitionTables& t, const std::map<int, std::vector<uint32_t>>& lists, pes::competition::Xorshift128& rng);
// One day of the winter window, 2 to 31 January (probe 51: the window is daily; 2 January first resets the winter leavers). Returns the number of deals.
// agent_issues non-null (MlOptions::agent_transfers): the CPU agents' day (scout::run_agents_day) instead of the model's deals; the
// winter leavers' reset of 2 January runs either way. Returns the deals executed.
size_t run_winter_window_day(World& w, const MlTables& t, int january_day, pes::competition::Xorshift128& rng,
                             std::vector<std::string>* agent_issues = nullptr, std::vector<AgentPlanEntry>* agent_plans = nullptr);
size_t run_preseason_day(World& w, const DevelopmentTables& t, int day_index, pes::competition::Xorshift128& rng);

}  // namespace pes::ml
