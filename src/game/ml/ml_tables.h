// What a career takes from the game's program and its data files, by owner. Filled once by the platform (pc/exe_tables.cpp); a career never changes it.
// A function takes the part it needs; only the day step and the builds that touch everything take MlTables.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "competition/derby.h"
#include "competition/filing.h"
#include "competition/fixtures.h"
#include "ml/finance.h"
#include "ml/player_event.h"
#include "ml/scenes.h"
#include "ml/text_tables.h"
#include "scout/scout_block.h"
#include "team/condition_boost.h"
#include "team/dev_sample.h"
#include "team/development.h"
#include "team/rating.h"
#include "team/regen.h"
#include "team/weekly_roll.h"

namespace pes::ml {

// ComAgent_RenewContracts' tables (renewal.h): the new contract length by club tier * 3 + age class (0x1427EC4E0) and the squad
// average a club falls back on (0x1427F5A68, one byte pair per club-ranking byte; the first byte of the pair is the value).
struct RenewTables {
  std::array<int32_t, 24> years{};
  std::array<uint8_t, 32> avg_fallback{};
  bool loaded = false;
};

// FUN_1412DBE20's tables (ml/career_growth.h): the age adjustments 0x1428C3530, the per-class weight rows 0x1428C3560 (key, then 11
// percent weights of `adjust`; the code reads the weights at +4), the per-class potential bounds 0x1428C34D0 {minimum, cap from age 27,
// cap below 27}.
// The user-club daily growth (ml/user_growth.h, FUN_141535AE0): four table sets (0x142982A58 + 0x30 x set: default, param 3, loaned or
// state 3, param 4), each three float[4] arrays {age t0, training t1, match t2} by band; the three extra ability ids of
// MLUser_TrainingAbilityList (0x1429829E0, after the 25 of MLSeason_DevAbilityOrder); byte 2 of the 0x142984F60 phase rows (the
// teammate class FUN_14153C6B0 reads).
struct UserGrowthTables {
  std::array<std::array<std::array<float, 4>, 3>, 4> terms{};
  std::array<int32_t, 3> extra_ids{};
  std::array<uint8_t, 23> teammate_class{};
  std::array<std::array<int32_t, 3>, 23> captain_traits{};  // the ints at +4, +8, +0xC of the same rows (FUN_141538720, 10 = none)
  bool loaded = false;
};

struct GrowthTables {
  std::array<int32_t, 11> adjust{};
  std::array<std::array<int32_t, 11>, 8> weights{};
  std::array<std::array<uint32_t, 3>, 8> caps{};
  bool loaded = false;
};

// The CPU player search's layers (scout/search_layers.h): one 7-byte row per layer, {club-ranking byte low, high, five batch sizes by
// difficulty}, layers 0..3 (the exe's PlayerSearch_LayerRows).
struct SearchLayerTables {
  std::array<std::array<uint8_t, 7>, 4> rows{};
  bool loaded = false;
  // The creation-day club pass (scout/player_search.h): by plan tier byte the (minimum, maximum) rating pair (PlayerSearch_TierRatingBand
  // 0x1427F5A68) and the class cap (PlayerSearch_TierFieldMax 0x1427F5A90); the layer-1 try kinds (PlayerSearch_Tries_L1 0x1427FD430).
  std::array<uint8_t, 20> tier_band{};
  std::array<uint8_t, 10> tier_field_max{};
  std::array<int32_t, 4> tries_l1{};
  // The other try tables (scout/player_search.cpp; each holds three kinds then a zero, FillPositionQuotas is given 3): PlayerSearch_Tries_L2
  // 0x1427FD440, _L3 0x1427FD450, _L3Young 0x1427FD460, and the set-4 coin table 0x1427FD470 (six kinds), and the age-band pairs 0x1427FD688.
  std::array<int32_t, 4> tries_l2{}, tries_l3{}, tries_l3young{};
  std::array<int32_t, 6> tries_coin{};
  std::array<uint8_t, 6> age_pairs{};
  bool player_loaded = false;
};

// How players grow, age and are rated.
struct DevelopmentTables {
  GrowthTables growth;
  UserGrowthTables user_growth;
  pes::team::RatingTables rating;
  pes::team::DevTables dev;
  pes::team::TrainingTables training;     // the user training tables (ml/user_training.h)
  pes::team::RegenTables regen;           // the regen reset's tables (regen.h); incomplete: the fitted regen model
  pes::team::SeasonDevTables season_dev;  // the season development's ability ids and coefficients; incomplete: the fitted fallback
  std::vector<pes::team::YoungRollRow> roll;
  pes::team::BoostPhaseTable boost;
  struct ClubIcon { int team = 0, player = 0; };
  std::vector<ClubIcon> club_icons;       // the 99 {team id, player id} pairs of FUN_14151C000 (0x1429809E0): development phase 0x12
  // What no part of a career changes about a player, by his id: the Player_GetField numbers of kFixedFields (foot, height, weight, ways of running and
  // kicking, celebration). The original copies them into the player's record; no rule of the career reads them, so this World's records leave them 0 and
  // view::player_view takes them from here. The host fills them from Player.bin (platform read_fixed_fields).
  static constexpr std::array<uint8_t, 14> kFixedFields{42, 43, 46, 47, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58};
  std::map<uint32_t, std::array<uint8_t, kFixedFields.size()>> fixed_fields;
  bool complete() const { return rating.complete() && dev.complete() && roll.size() == 22 && boost.complete(); }
};

// The clubs' search, their renewals, the scouts and the daily events of a player's contract.
struct TransferTables {
  SearchLayerTables search;
  RenewTables renew;
  pes::scout::ScoutTables scout;  // the scout step's filter rows (exe) and country regions (EditData; filled by the host)
  PlayerEventTables pe;           // PlayerEvent_Roll's type rows and age curves
};

// What the career has to know of one competition besides its regulation row in the save (type, legs, clubs: World::reg_words).
// A competition that the original does not have gets its dates by an entry here; none is built yet.
struct CompetitionFormat {
  // Competition_Calendar_GetRoundDates picks a list by the regulation id's date case and may trim or filter it (competition::fixture_dates).
  int date_case = -1;
  std::vector<std::vector<pes::competition::RoundDate>> lists;  // {day of the year, round, flags}, in the program's order
  std::vector<std::vector<int32_t>> drop;                       // the rounds small leagues leave out, by size
  int own = 0;                                                  // which of the lists the competition's builder takes as it stands
  bool european_playoff() const { return !lists.empty() && (date_case == 52 || date_case == 55); }  // regs 151 and 159
  pes::competition::DateCaseData date_data() const {
    pes::competition::DateCaseData d;
    for (size_t i = 0; i < lists.size() && i < d.rows.size(); ++i) d.rows[i] = lists[i];
    for (size_t i = 0; i < drop.size() && i < d.drop.size(); ++i) d.drop[i] = drop[i];
    return d;
  }
};

// The competitions, their formats, and the season's calendar.
// The weather of the manager's matches (ml/match_weather.h): which climate a league has, and how likely each weather is there by the month.
struct WeatherTables {
  struct Row { int part = 0; std::array<uint8_t, 3> months{}; std::array<int, 5> shares{}; };   // of 100: fine, three strengths of rain, snow
  std::map<int, int> part_of_league;     // 2 for every other
  std::vector<Row> rows;                 // the first that fits
  std::set<int> roofed, snow;            // grounds: no weather, and snow can lie (StadiumList.bin; filled by the host)
};

struct CompetitionTables {
  std::map<int, CompetitionFormat> formats;  // by competition id (a group or a tie of it takes its parent's)
  // The list of round dates that the competition's builder takes as it stands (or the given one of its lists); empty when there is none.
  const std::vector<pes::competition::RoundDate>& rounds(int id, int list = -1) const {
    static const std::vector<pes::competition::RoundDate> none;
    const auto f = formats.find(id);
    if (f == formats.end()) return none;
    const size_t i = size_t(list < 0 ? f->second.own : list);
    return i < f->second.lists.size() ? f->second.lists[i] : none;
  }
  WeatherTables weather;                                 // not part of complete(): without it every match has fine weather
  std::vector<pes::competition::RivalPair> rivals;
  std::map<int, uint32_t> grounds;                       // seats of each ground (Stadium.bin, ml/venue_table.h): the user club's gate; empty = no gate receipts
  std::vector<pes::pesdb::Derby> derbies;                // Derby.bin records (from the game's data, not the exe): the user league's related clubs
  std::map<unsigned, std::vector<int32_t>> pot_tables;   // DrawPots slot tables by entrant count (national cup draws); empty when not loaded
  std::vector<int> duty_days;                            // national-team duty dates (day of year), the international calendar's round days
  // Calendar_EventsForDate's static table (FUN_141575D40: 200 rows of 20 bytes at 0x14298A9E0): month, day, event type, flags +8 and +9,
  // the slot parameter / sort key +0xC, the region class +0x10 (4 = every region).
  struct CalendarEvent { int month = 0, day = 0, type = 0, flag8 = 0, flag9 = 0; uint32_t value = 0; int cls = 0; };
  std::vector<CalendarEvent> calendar_events;
  // Qualification slot table (Competition_RegulationSlotTable_Unknown): the club at table row pos - 13 of regulation
  // `reg` goes to the regulation `target` (-1 when the slot key maps to none). Entries in table order.
  struct QualSlot { int reg = 0, pos = 0, target = -1, kind = 0; };  // kind: the slot key itself (1, 4, 7: the main continental cup)
  std::vector<QualSlot> qual_slots;
  pes::competition::KickoffTable kickoff;                  // Competition_KickoffConfig_Table (165 rows) and its alias table
  pes::competition::VenueFixed venue_fixed;                // FUN_14154e6c0 stadium pick tables
  std::map<uint32_t, std::vector<int32_t>> bye_tables;     // Competition_Knockout_HasByeAfter's tables for 2 to 6 teams (bye after team i)
  std::vector<int> switch_regs;                            // regulations of the season events due on day 181 (1 July; include table keys 0 and 3), table order: the 1 July build re-runs them
  std::map<int, std::vector<int>> include_regs;           // the include table (0x14298CB60) by event key: regulation ids in table order (key 10: the World Cup, key 11: its qualifiers)
  std::vector<std::pair<int, int>> include_table;          // the same table in its own order: (regulation id, event key), 246 entries
  // Season zones (FUN_14157F6F0, FUN_141576140): a season step's event key and a regulation's country (+0x30C area) map to a zone; a step
  // builds only the leagues, cups and super cups of its zone (0 Europe, 3 Argentina's, 1 the calendar-year countries; 5 when absent).
  std::map<int, int> key_zone, area_zone;
  std::vector<int> year_turn_regs;                         // regulations of the season events due on day 0 (include table keys 1, 2 and 4): their records are freed on 1 January
  // The season events (0x14298CA30, 15 x {key, day, year, day2, year2}; -1 = any year): Competition_Season_EventDriver fires a key on its day.
  struct SeasonEvent { int key = 0, day = -1, year = -1, day2 = -1, year2 = -1; };
  std::vector<SeasonEvent> season_events;
  // Competition_SuperCup_SourceRegulations (0x141544680): super cup id -> the regulations whose stored entrants its two places come from
  std::map<int, std::pair<int, int>> supercup_sources;
  std::map<int, std::array<int, 3>> supercup_shown;        // and the two competitions its rules name, then the one that sends another club when one club won both
  std::map<int, int> card_rules;                           // regulation -> which rule about cautions holds (CompetitionRegulation.bin, live +0x2F4); from the game's data, not the exe
  bool complete() const {
    return duty_days.size() == 12 && formats.size() == 175 && qual_slots.size() == 0x70 && kickoff.rows.size() == 165 && kickoff.aliases.size() == 28 &&
           venue_fixed.pick4.size() == 4 && venue_fixed.pick3.size() == 3 && bye_tables.size() >= 5;
  }
};

struct MlTables {
  CompetitionTables competitions;
  DevelopmentTables development;
  TransferTables transfers;
  FinanceTables finance;
  SceneTables scenes;  // the story scenes (ml/scenes.h); not part of complete()
  TextTables texts;    // mails to text numbers (ml/career_texts.h); not part of complete()
  NewsTables news;     // the stories of the news report (ml/news.h); not part of complete()
  bool complete() const {
    return competitions.complete() && development.complete() && finance.bonus_table.size() == 37 && finance.owner_pairs.size() == 17 && finance.owner_rewards.size() == 12;
  }
};

}  // namespace pes::ml
