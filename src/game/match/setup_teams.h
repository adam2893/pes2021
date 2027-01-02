// Both teams of a match from what a career or a local match hands over (match_interface.h): the formations, tactics and instructions of their coaches as the match reads them, and what their men can do.
// Source: PES2021.exe 1.01.00, 0x141FC1590 (a coach's record becomes the game plan of a match) with 0x14051B3F0 (the places), and 0x1408C5920 (what of it counts). Places, positions and styles equal those of the
// recorded match; the corrections of a line-up with too few or too many in a row are read only.
// fidelity: behavioural. The match begins with the first of the coach's three tactics, and the computer's coach does not change it (0x1408C5F10 and the change of tactics are not reconstructed).
#pragma once

#include <array>
#include <cstdint>

#include "match/match_interface.h"
#include "match/pitch_measures.h"
#include "match/player_frame.h"
#include "match/team_play.h"

namespace pes::match {

struct MatchTeams {
  std::array<TeamSheet, 2> sheets;
  // By the players' numbers in the match: eleven of the first side, then eleven of the second, each in the order of SetupSide::places, the goalkeeper first.
  std::array<PlayerTraits, 22> traits;
  std::array<bool, 22> plays{};              // false: nobody stands on that place
  int32_t level = 500;                       // of the computer, 0 to 600: a hundred for each step of the setting (probable). Not in the setup: as in the recorded match
};
MatchTeams teams_of(const Setup& setup, const PitchMeasures& pitch);

// The place of a slot on the pitch of a team that attacks along +x, from the two numbers of the editor: 0 the own goal line to 47, and 0 to 104 across. 0x14051B3F0
Vec3 place_in_plan(const std::array<uint8_t, 2>& depth_and_across, const PitchMeasures& pitch);
// The position codes (0 to 12) with one goalkeeper, two to five defenders, one to six midfielders and one to five forwards. 0x141FC1590
void correct_rows(std::array<uint8_t, kShapeMen>& positions);

}  // namespace pes::match
