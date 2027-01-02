// The manager's match played outside the career, by a stand-in or a match engine: asked for before the day step changes anything, applied after the other
// matches of the day. In the original's order (MatchSim_RunDay 0x141333AD0 leaves his match open, ML_UserMatch_PostFlow 0x1412FD680 follows it; read).
#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "match/match_interface.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct PlayedMatch {
  uint32_t record = 0xFFFF;
  pes::match::Report report;
};

// His first match of today that has no result yet, nullptr without one or while he is dismissed.
const Match* match_of_today(const World& w);

// Asks `play` for every match of his today and checks each report (pes::match::report_fault). The career's generator gives the seeds without a draw. The
// only change to the career: the Old Boys get the squad they come with (exhibition_side_match).
// Throws std::invalid_argument for a report that cannot be taken; what `play` throws goes through.
std::vector<PlayedMatch> play_matches_of_today(World& w, const MlTables& t, const pes::competition::Xorshift128& rng, const MlOptions& opt, std::vector<std::string>* issues);
// The same for one of them.
PlayedMatch play_match_of_his(World& w, const MlTables& t, const Match& m, const pes::competition::Xorshift128& rng, const MlOptions& opt, std::vector<std::string>* issues = nullptr);

// What the match did to its players (MatchSim_UserMatchPost 0x14134AA50): the report goes into the record; then side by side, player by player, morale of both
// squads (one draw each, none for players on loan), appearances and caps of those who played, and for the manager's side the loss of stamina by minutes
// and the injury draw. Not in it, because only a match engine knows them: 21 counts a player whose comparison with the team's average raises
// categories of abilities (0x14132B550), and the counters of development phase 21. (S1b-M1)
// shortcut: in the order of the squad; the original goes through the places of the match engine (S1-A8).
void apply_played_match(World& w, const MlTables& t, Match& m, const pes::match::Report& r, pes::competition::Xorshift128& rng);

// The injury draw for one player of the manager's side (same function). `resistance`: his injury resistance, 1 to 3; `injured`: how many others of the
// squad are out. A mark decides alone; without one the strain does. Days out and the message that tells it.
struct MatchInjury { int days = 0; uint32_t message = 0; };
std::optional<MatchInjury> match_injury(const pes::match::Harm& h, int resistance, int injured, pes::competition::Xorshift128& rng);

// MLUser_MatchPost_TrainingCounters (0x14132ADD0), a match of the manager's club: who played has one appearance more and, after a win, one step of development
// progress; the best rating among the players without a role counts for role 2. In the original it follows a simulated match of his as well, with one
// step more for one of the best rated after a win; the day step does not do that yet (S1b-M2).
// The day's match of the club in World::squad_use (0x1415287A0 in the original, from both ends of a match): not a friendly of regulation 103 nor one of a regulation
// without counted matches (+0x230). Who left the club loses his row (0x140EF6B60). At the turn of a season this season's numbers become the last one's.
// fidelity: static, one capture (probable); the original's place for that turn was not found.
void squad_use_after_match(World& w);
void squad_use_new_season(World& w);
void training_after_match(World& w, const Match& m, std::vector<std::string>* issues = nullptr);

}  // namespace pes::ml
