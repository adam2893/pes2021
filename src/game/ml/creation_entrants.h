// Constructor stage K6b (docs/ml-constructor-plan-2026-11-20.md section 23): the entrant lists the first Competition_Season_BuildSeason of a
// career stores before FillEntrantLists. RunMLSteps runs key 0 (Competition_Season_YearTurnStepA 0x141366380, confederation 1) and key 3
// (Competition_Season_Dec31StepA 0x1413664D0, confederation 5) on a fresh step object (+0x32 clear: no finished season, no runtime
// competition objects; probe 59's dump of the runtime block at BuildSeason entry holds none). Every list comes from the setup's state
// (K5b regulation lists and the CompetitionEntry key lists), not from tables or results. Read 2026-11-22; the writer of each list is
// confirmed by probe 59's StoreEntrants log (caller per regulation).
//
//  * Leagues (Competition_Season_StoreLeagueEntrants 0x141365ED0, from FilterLeaguesByConfederation 0x141365C50): the live list; the
//    user's league is reordered by OrderUserLeague (draw). A split league's stage regulations get the same list (StoreEntrants).
//  * National cups (0x141364AB0 / 0x141364DE0 -> 0x141364370): each league of the confederation is paired with the first unused cup of
//    its country (0x141362980); the cup's entrants are the league's stored list then the list of the division below (+0x7E), without
//    reserve sides; then DrawPots.
//  * National super cups (0x14135C200 -> 0x14135C980): the regulation's own entry key in key order, first two; reversed when
//    +0x300 & 0xE0000000 == 0x40000000 (reg 87).
//  * Reg 7 (0x141364240 -> 0x141360B20): entry key 25 in key order, first two (the CL and EL holders).
//  * Regs 3, 2, 5 (Competition_NextList_BuildByKind 0x141355C90, qual types 0, 1, 2): per league the country's slot-row count from
//    the league's entrants by entry-key tier and club rank (Helper57470, TieredByRank), the holders (Helper571C0), the kind-0x45 pool
//    (Helper55750), cut to 24 / 16 / 40; reg 2 is drawn and its tie children take consecutive pairs.
//  * Regs 105, 107 (2020 only, Competition_Season_YearRoutine 0x141358230 -> DrawRegulation69Pool 0x141359570): draw_reg69_pool, then
//    the two-group deal by association.
// Reg 1 is not stored by these steps (probe 59); its list comes later in BuildSeason (K6c).
//
// A 1 January creation fires keys 1, 2 and 4 (probes 62e, 62g, 62i, 62j to 62l; RunMLSteps 0x141367290): key 1 is
// Competition_Season_YearTurnStepA with key 1 (confederation 1: nothing to store on vanilla data), key 2 Competition_Season_Dec31StepA
// with key 2 (confederation 5, then the Libertadores, Competition_Libertadores_PrepareNext, and in 2020 reg 106, FUN_1413598C0), key 4
// Competition_Season_Dec31StepB (confederation 2, then the AFC, FUN_1413636C0). Keys 0 and 3 are the 1 July creation's.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct CreationEntrants {
  std::map<int, std::vector<uint32_t>> lists;  // regulation id -> stored list (after the creation draws)
  std::vector<int> order;                      // StoreEntrants order (probe 59)
  std::map<int, bool> mode;                    // StoreEntrants' 4th argument (SetEntrants sets +0x304 bit 8 from it): false for regs 3 and 5 (probe 59)
  std::vector<int> cleared;                    // reset and cleared by FilterLeaguesByConfederation (zone leagues of periods other than 1, 6, 11)
  std::vector<std::string> issues;             // steps or lists of the event keys not ported (the World is not trustworthy when non-empty)
};

// The creation-time stored lists of keys 0 and 3, with the creation draws taken from `rng` in the game's order (user league, cup pots,
// reg 2, the ICC pool and deal, then the confederation-5 cups). `keys`: team ratings for the cup pot sort (season_team_keys when null).
// `year`: the calendar year of the build (the ICC routine runs in 2020 only).
CreationEntrants creation_entrants(const World& w, const MlTables& t, pes::competition::Xorshift128& rng, int year,
                                   const std::map<uint32_t, int>* keys = nullptr, const std::vector<int>& event_keys = {0, 3});

// Competition_SeasonEnd_FilterLeaguesByConfederation (0x141365C50): true when every league (periods 1, 6 and 11) of the event key's confederation and
// zone has a finished season (Competition_Regulation_Flag90750). One league without lets the whole key take its lists as at creation: the live league
// lists, cups from them, super cups from their entry keys. A World from a capture does not know (World::last_results): true.
// shortcut: Competition_Season_BuildSuperCups (0x14135C200) makes the same test on the super cups themselves; here they follow their leagues.
// Upgrade when a career is found where the two differ.
bool key_leagues_finished(const World& w, const MlTables& t, int key);
// The leagues, national cups and super cups of those `event_keys` whose leagues have no finished season: final lists, drawn, in store order. The
// first 1 January of a career that began in July (keys 1, 2, 4): probe 33 holds the same league and super cup fixtures, record for record.
CreationEntrants first_season_entrants(const World& w, const MlTables& t, pes::competition::Xorshift128& rng, const std::map<uint32_t, int>& keys,
                                       const std::vector<int>& event_keys);

// FUN_1413624C0 on the World (pes::competition::fill_short_list): the candidates are the live lists (World::reg_teams) of the league-type
// regulations (Competition_LeagueRegulationList: period in 0xF9C2) in table order whose country index (+0x30C bits 7-12) is not 0 or 0x1D
// and whose zone (regulation_zone, regulation 99 counts as zone 0) is 0 or 3 for mode 1 (FUN_141577380: the ICC pool, YearRoutine) or 1
// or 2 for mode 0 (the relocated ordinary body 0x144B20F40: reg 106); value = club-ranking position. Equal to the emulated function on
// probe 40 (spec_short_list_fill.py). shortcut: the game passes every regulation in mode 1 and none in mode 0 when EditData +0x1787B58 ==
// 0x56 (no World field; 0xFFFFFFFF in probes 58-60).
bool fill_short_list(const World& w, const CompetitionTables& t, std::vector<uint32_t>& out, size_t n, int mode);

// Original Lineup (World::club_team_lineup clear): the regulations where the user club would take one of the first two places of the
// entry key, which the game then refuses it (Helper54510 in StoreHoldersFromKey; the super cups' user check) and refills by an unread
// rule (the club ranking fill, Competition_SuperCup_FillFromRanked). Reg 7 (key 25) and the national super cups (period 3). Empty in
// Club Team Lineup; the caller treats a non-empty result as an unported branch.
std::vector<int> original_lineup_unported(const World& w, const MlTables& t);

namespace creation_detail {
// The pre-draw list of one UEFA qualification type (0 -> reg 3, 1 -> reg 2, 2 -> reg 5). `step`: the lists stored so far, by regulation (the types
// built before, reg 7's pair of holders). Exposed for the unit test.
std::vector<uint32_t> uefa_list(const World& w, const MlTables& t, int type, const std::map<int, std::vector<uint32_t>>& step);
// The extra lists of keys 2 (the Libertadores, reg 106 in 2020) and 4 (the AFC), stored into `out` in the game's order.
void key2_continental(const World& w, const MlTables& t, int year, const Team* user, pes::competition::Xorshift128& rng, CreationEntrants& out);
void key4_continental(const World& w, const MlTables& t, pes::competition::Xorshift128& rng, CreationEntrants& out);
bool reg106_eligible(const World& w, const CompetitionTables& t, uint32_t team);
// The winter tournament's (reg 106) clubs while it has never been held: drawn from its entry key (a shuffle), the user club first when it is in the key;
// empty when too few clubs qualify.
std::vector<uint32_t> reg106_first_list(const World& w, const MlTables& t, const Team* user, pes::competition::Xorshift128& rng);
}  // namespace creation_detail

}  // namespace pes::ml
