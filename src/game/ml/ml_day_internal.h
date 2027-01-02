// Private helpers shared by the Master League implementation files (src/game/ml/*.cpp). Not part of the public API (ml_day.h);
// a helper used by one file only stays in that file.
#pragma once
#include <algorithm>
#include <set>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/ml_day.h"
#include "team/development.h"
#include "transfer/transfer_model.h"

namespace pes::ml::detail {

// The length of the id list FUN_141551080 (from ML_UserMatch_Prepare 0x1415251E0, game kind 9) shuffles for the user's match `m`: 5 ids per
// group G0..G6 (ids 1-5 .. 31-35) chosen by the competition code (ml_day.cpp). Its shuffle (0x14475A050 -> 0x14475D910, MSVC std::shuffle
// over Random_Xorshift128_Next) draws length - 1 Next plus the rejection retries; the ids go to a presentation block, not EditData.
int user_match_pass_ids(const World& w, const Match& m);

// The player's rating from his abilities (team/rating.h player_rating over the world's dev fields).
int rating_of(const World& w, uint32_t idx, const DevelopmentTables& t);

// Team_IsRival (0x14151D700): either team's id is among the first three handles at the other's record +0x630 (TeamSearchFields::link_b).
bool is_rival(const World& w, uint32_t a, uint32_t b);

bool boost_regulation_allowed(const World& w, int reg);  // the boost's own test of the match's regulation
// ML_UserClub_ConditionBoost for the user club `club` before its match on `date` (team/condition_boost.h): the raises granted and whether
// the match is a derby. A match without ratings (Match::has_result unset) never counts as a poor last match.
// 0x141510000: the club's latest match before `date` in the same year, by the day table; null without one.
const Match* last_match_this_year(const World& w, uint32_t club, uint32_t date);
std::pair<int, bool> boost_user_club(World& w, const MlTables& t, uint32_t club, const Match& match, uint32_t date,
                                     pes::competition::Xorshift128& rng);

// Morale lives in PlayerRecord +0x13C bits 18..24; Player::morale is its decoded copy. Every write goes through here so the two agree.
inline void set_morale(Player& p, int m) { p.morale = m; p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(m) << 18; }

// The ids of the 25 abilities the development changes, in DevPlayer::ability order; to_dev / from_dev copy them between the world and a DevPlayer.
inline constexpr int kAbilityIds[pes::team::kDevAbilities] = {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                                                              0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
pes::team::DevPlayer to_dev(const World& w, uint32_t idx);
void from_dev(World& w, uint32_t idx, const pes::team::DevPlayer& d);
// The record's age bits; Player_GetField 0x2D reads them, so its value in the development data follows.
inline void set_age(World& w, uint32_t idx, int age) {
  w.players[idx].age = age;
  w.dev[idx].f[0x2D] = age;
}

// The transfer model's view of the clubs, the budgets written back, and the deals applied to the world (player_moves.cpp).
pes::transfer::World transfer_world(const World& w, const DevelopmentTables& t);
void store_budgets(World& w, const pes::transfer::World& tw);
// mark: summer-window deals set +0x13C bits 4 and 5 on the mover.
size_t apply_deals(World& w, const DevelopmentTables& t, const std::vector<pes::transfer::Deal>& deals, bool mark = true);
int club_contract_month(const World& w, uint32_t team);

// EditData_FindTeamByKind(kind 3): the manager's club (World::manager_club), else the first user team.
inline const Team* manager_team(const World& w) {
  if (const Team* t = w.manager_club != 0xFFFFFFFFu ? w.team_of(w.manager_club) : nullptr) return t;
  return w.user_team();
}
// UserClub_SquadHoldsPlayer(ref, 0, 0): the manager's club (kind 3) squad holds the player.
inline bool squad_holds(const World& w, uint32_t p) {
  const Team* u = manager_team(w);
  return u && std::find(u->roster.begin(), u->roster.end(), p) != u->roster.end();
}
// EditData_FindTeamByKind(kind 0, manager 0) (0x1414BB650): the manager's club job (World::club_job), else the same scan as kind 3.
inline const Team* club_job_team(const World& w) {
  if (const Team* t = w.team_of(w.club_job)) return t;
  return manager_team(w);
}

// The retirement-flag roll (FUN_140FD0550, read 2026-11-29; winter_switch.cpp): message type 7 of the handler behind stub 0x140FD00E0, event
// 0x10 on 30 June with `europe` false, event 0xE on 31 December with `europe` true. Sets +0x13C bit 26 on the records it picks, one
// Below(101) per drawn candidate in record order. Returns the number of draws; `drawn` (optional) receives (record, weight) per draw.
size_t roll_retirement_flags(World& w, const MlTables& t, bool europe, pes::competition::Xorshift128& rng,
                             std::vector<std::pair<uint32_t, int>>* drawn = nullptr);

// Finance_Player_WageValue (career_values.h finance_player_wage) for record `idx` at club `team` (index, -1 = none) with the rating given
// (season_switch.cpp). `age_step` is added to the age where the world still holds the ages before the 1 January step.
int32_t wage_rule(const World& w, uint32_t idx, int rating, int32_t team, int age_step = 0);

// The youth list of `club` (YouthManager_PostPlayerLeaves 0x140FABF10, at the season switch and at a change of club; youth_intake.h): which of
// `youth` leave (the caller moves them) and which of the players `waiting` (record order) come in; these are new players on return.
struct YouthListChange { std::vector<uint32_t> release, picks; };
YouthListChange youth_list_intake(World& w, const DevelopmentTables& t, const Team& club, const std::vector<uint32_t>& youth, const std::vector<uint32_t>& waiting,
                                  pes::competition::Xorshift128& rng, std::vector<std::string>& unsupported);

// Retirement_YouthPath (0x140FD1A30) for the records `retirees` with the exe's tables: the user's youth intake, the reset to age 16 and the
// placement (club_of[idx]: the club whose Below(10) keeps the record, -1 for none), contracts, free states, f13c and wages (season_switch.cpp).
struct YouthPathResult { size_t reset = 0, placed = 0, picks = 0; std::vector<std::string> unsupported; };  // unported branches met (distinct)
YouthPathResult youth_path(World& w, const MlTables& t, pes::competition::Xorshift128& rng, std::vector<uint32_t>& retirees,
                           std::vector<int32_t>& club_of);

// Sends the loans that have ended by `today` back to their owners; club_of is kept up to date (player_moves.cpp). `user_leaver` runs after each
// player who goes back from the manager's club.
size_t return_loans_with(World& w, std::vector<int32_t>& club_of, uint32_t today, const pes::team::RatingTables& rating,
                         const std::function<void(uint32_t player)>& user_leaver = {});
// The hook of a day that signs a player at once when the manager's club is short (emergency_signing): club_of follows. The references must outlive it.
std::function<void(uint32_t)> emergency_hook(World& w, const MlTables& t, pes::competition::Xorshift128& rng, std::vector<int32_t>& club_of,
                                             std::vector<std::string>& issues);

// Competition record helpers shared by the competition rules and run_day (competition_rules.cpp): the winner of a decided tie from its last
// leg, one group child's table (complete when every record is played), dropping regulations' records (before_year: only records dated
// earlier), a season-table day's date, adding a record at the lowest free index, and a record's leg rules from its regulation.
uint32_t tie_winner(const Match& m);
bool extra_time_away_goals(const World& w, const Match& m);  // 0x144ADC450: a goal of the away side in extra time decides a level tie
inline void add_cap(Player& p, int n = 1) { p.f149 = (p.f149 + n) & 0xFF; }  // record byte +0x149: international appearances
std::vector<uint32_t> group_order(const World& w, int id, bool& complete);
void drop_regs(World& w, const std::vector<int>& regs, int before_year = 0);
uint32_t table_date(const World& w, int day);
uint32_t add_record(World& w, Match m);
// Competition_Calendar_FileMatchOnDay's day-table part (0x141350290): `m`, already in w.matches, goes to the end of its day's row. A third-place
// match (round 0x36) takes the place of the row's first final (0x35, of any competition), which moves to the end; without a final it is not entered.
void file_on_day(World& w, const Match& m);
// Today's matches in the order of the day's row, which is the order the game plays them in (MatchSim_RunDay 0x141333AD0).
std::vector<Match*> todays_matches(World& w);
// The calendar's international duty days between the last stop (World::duty_from) and the day before `date`: the latest (day of the year) and how many.
struct DutyDays { int last = 0, count = 0; };
std::optional<DutyDays> international_duty_days(const World& w, const CompetitionTables& t, uint32_t date);
void set_rules(const World& w, Match& m, int leg);

// Captures the bounds a block draws while forwarding them to a trace the caller may have set.
struct Tap {
  pes::competition::Xorshift128& r;
  std::vector<uint32_t>* prev;
  std::vector<uint32_t> own;
  explicit Tap(pes::competition::Xorshift128& rng) : r(rng), prev(rng.trace) { r.trace = &own; }
  ~Tap() {
    r.trace = prev;
    if (prev) prev->insert(prev->end(), own.begin(), own.end());
  }
};

// One day step's shared handles (run_day): the world, the tables, the generator, the options and the day's report, by reference (no copies of
// world state). block, present and file_records are run_day's former lambdas, unchanged: a block reports its kind and item to opt.on_block, then
// records the bounds its body draws (Tap) in a BlockReport; file_records files new records in one Filing block (Competition_Calendar_FileMatchOnDay).
struct DayCtx {
  World& w;
  const MlTables& t;
  pes::competition::Xorshift128& rng;
  const MlOptions& opt;
  DayReport& R;
  template <class F>
  void block(Block k, uint32_t item, F&& body) {
    if (opt.on_block) opt.on_block(k, item, rng);
    BlockReport b;
    b.kind = k;
    b.item = item;
    {
      Tap tap(rng);
      body();
      b.bounds = tap.own;
    }
    b.draws = uint32_t(b.bounds.size());
    R.blocks.push_back(std::move(b));
  }
  bool present(Block k, bool dflt) const { return opt.present ? opt.present(k) : dflt; }
  void file_records(int item, const std::vector<uint32_t>& recs) {
    block(Block::Filing, uint32_t(item), [&] {
      for (uint32_t r : recs)
        for (auto it = w.matches.rbegin(); it != w.matches.rend(); ++it)
          if (it->record == r) { file_match(w, t.competitions, *it, rng); break; }
    });
  }
};

// The players' part of a day (day_players.cpp), shared with the competitions outside a career.
void match_over(DayCtx& ctx, Match& m);                                   // the match is played: its places in the competition, the return leg's goals
void simulate_match(DayCtx& ctx, Match& m, bool his_match);               // MatchSim: the result and what it does to both squads
void rest_opponent(World& w, const Match& m);                             // after a match of a person: the computer's side is fresh again
void tire_players(World& w, const Match& m);                              // the stamina a simulated match takes from a person's side
void injuries_day(DayCtx& ctx, int days, uint32_t reached);               // Player_InjuryCountdown with its roll of fatigue
const Match* match_of_his(const World& w, uint32_t date);                 // the first match of a person's side on that date
void condition_day(DayCtx& ctx, uint32_t date);                           // ML_Condition_UpdateDay for the sides of that date
void opponent_stamina(World& w, const Match& m, uint32_t date);
void prepare_match(DayCtx& ctx, const Match& m, uint32_t date);           // ML_UserMatch_Prepare

// PlayerEvent_DailyStep_ML's roll dated `date`; `deadline_hours`: the hours left on the transfer deadline day (ml/deadline_day.h), else 0.
void day_player_events(DayCtx& ctx, uint32_t date, int deadline_hours);

// Calendar_NextContractWindowEnd for the station's apply step (ml/user_tracker.h WindowEndFn); `w` is a World.
std::optional<uint32_t> station_window_end(const void* w, uint32_t date);
// TransferManager_RunDueDeals on `date`, after the day's agents (MLMode_DailyComponentsStep 0x140F67630). The world shows `date` meanwhile.
void due_deals(World& w, const MlTables& t, uint32_t date, pes::competition::Xorshift128& rng, DealsReport& r, std::vector<std::string>& issues,
               bool person);  // person: the day's news about negotiations first (ml/negotiation_news.h)
// ContractStation_DailyPass, reached through PlayerSearch_SaleObject_DailyRefresh in ML_DayStep_Outer's tail: on a stop only, not on the days a step
// passes (probe 103 run A: a contract to be released from 2 September on is released at the stop of 9 September).
void station_day(World& w, DealsReport& r);

// The day's competition passes (day_competitions.cpp), called by run_day in its order.
// World::last_results: the competitions finished by today's matches.
void day_results(DayCtx& c);
// Season-end playoffs: England and Spain promotion, Chile, Italy, the European play-offs.
void day_playoffs(DayCtx& c);
// Competition_Playoff_BuildEuropean (0x141346880): the clubs of the European play-off `reg`, from the slot table's places in finished leagues. A
// club in `held` (it has a European place already) gives its slot to the best free club of the country's split league (period 11).
std::vector<uint32_t> european_playoff_clubs(const World& w, const CompetitionTables& t, int reg, const std::set<uint32_t>& held);
// In-season knockout draws (CL, EL, Libertadores, AFC): the next round from the winners of a two-legged round finished today.
// ML_CompetitionFinishCheck (0x141348470): true when the finished second-leg round `round` of `reg` draws the next round.
bool knockout_round_drawn(int reg, int round);
void day_knockout_draws(DayCtx& c);
// CL and EL group stages: entrants, group draw and records on the day the last reg 2 return legs are played.
void day_group_stages(DayCtx& c);
// Knockout stages: CL / EL / Libertadores / AFC from their groups, then the World Cup knockout (reg 35).
void day_knockouts(DayCtx& c);
// Next season's Libertadores and AFC Champions League (lists, deals, playoff, groups) and this season's Club World Cup.
void day_next_continental(DayCtx& c);
// Knockout brackets: the playoff finals (regs 83, 84), then the fixed brackets' next rounds.
void day_brackets(DayCtx& c);
// ICC_SelectEntrants (0x141358BD0) before its Random_ShuffleTeams: the fixed picks in order, the candidate champions in
// order (the shuffle's input) and the target size (reg 105 + reg 107 team counts). Rules in day_competitions.cpp.
struct IccPicks {
  std::vector<uint32_t> fixed, candidates;
  size_t target = 0;
};
IccPicks icc_picks(const World& w, const CompetitionTables& t);
// ICC entrants (event 0x32): returns whether new lists were stored (run_day files their fixtures after the transfer area).
bool day_icc_entrants(DayCtx& c);
// Season-end draw on the day of event 0x38: the reg 2 shuffle's draws only.
void day_season_end_draw(DayCtx& c);
// World Cup qualifiers and group stage; found, next_date and today are the step's next stop (as in run_day).
void day_world_cup(DayCtx& c, bool found, uint32_t next_date, int64_t today);
// Reg 103 (the user club's yearly friendly): entrants and record on the day of calendar event 0x13.
void day_reg103(DayCtx& c, bool found, uint32_t next_date, int64_t today);
// Reg 108 (the exhibition match): entrants and record on the day of calendar event 0x36.
void day_reg108(DayCtx& c, bool found, uint32_t next_date, int64_t today);
// Reg 106 (4 clubs, round robin): the next edition's list and fixtures on season event 7.
void day_reg106(DayCtx& c, bool found, uint32_t next_date, int64_t today);
// The ICC groups' fixtures (regs 105 and 107), filed when day_icc_entrants stored new lists this step.
void day_icc_fixtures(DayCtx& c, bool icc_new);

}  // namespace pes::ml::detail
