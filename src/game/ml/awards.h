#pragma once
// Statistics and awards of the competitions, made on the day being finished from the match records' lineup entries (Match::result): the scorer and
// assist tables, the awards of a finished competition and the eleven of the month. The game's driver is mode::offline::EventCompeResultListener, run
// by ML_DayDriver before the development passes: MonthlyBest, GoalAssistRanking, FinishCheck, SplitCheck, TitleCheck. No draws.
// fidelity: read from the Windows binary; compared with the runtime tables of probe 77 (tests/game/awards_probe77_test.cpp).
// Not kept: the manager of the season (0x140FC4020 stores a coach ref in the award table; the World has no coach records).

#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// World::Award::kind, the first word of an award table entry.
namespace award {
inline constexpr int kBestPlayer = 0;
inline constexpr int kTopScorer = 1;   // one entry per player level at the top, at most 40
inline constexpr int kTopAssists = 2;  // as kTopScorer
inline constexpr int kFirstOfEleven = 3, kLastOfEleven = 13;  // goalkeeper, left back, two centre backs, right back, left, defensive, central or attacking, right midfield, two forwards
}  // namespace award

int player_class(const World& w, uint32_t idx);  // the player's class (0x141517BC0), 0 to 7

struct ScorerRow {
  uint32_t player = 0, team = 0;
  int value = 0, rank = 0;  // players level on value share the rank (1, 1, 3)
};

// The regulation's scorer (or assist) table, best first, at most 40 rows (0x140FBD080, insertion 0x140FBCA80); empty for a regulation that has none.
std::vector<ScorerRow> scorer_table(const World& w, int reg, bool assists);

// Whether the competition gives season awards (0x14157C580): domestic leagues and cups and the Club World Cup.
bool gives_awards(const MlTables& t, int reg);

// The awards of a finished regulation (0x140FBFBE0), in the table's order. `eleven_complete` receives whether all eleven places are filled.
std::vector<World::Award> season_awards(const World& w, const MlTables& t, int reg);

// The eleven of the month of `reg` on w.date (0x140FC4DC0).
std::vector<World::Award> month_eleven(const World& w, const MlTables& t, int reg);

// The whole flow of the day being finished, after its matches: World::monthly_eleven, World::awards with their messages, the best player's effects.
void awards_day(World& w, const MlTables& t);

// On a stop of the user in a new month: the kMonthlyEleven message about the last month's eleven of his league (0x14130C4F0). Before the stop
// stores its date in World::duty_from.
void monthly_eleven_message(World& w);

// Finance_Player_StarTerms' part from the competitions' awards, in hundredths: 10 for each league (type 5, or type 1 without a parent) whose last
// finished season's best player he is.
int best_player_terms(const World& w, uint32_t player);

// Finance_Player_StarTerms (0x141568D00): nothing below class 5 or in state 1 or 3; else the terms of the leagues and of the players of the year.
float star_terms(const World& w, uint32_t player);

}  // namespace pes::ml
