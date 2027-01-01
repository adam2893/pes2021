// Which of the awards the career menu's "Individual Titles" can show (0x140F0F9C0, its cases 79 to 84). Read only, like ml/career_view.h.
#pragma once
#include "ml/ml_day.h"

namespace pes::ml::view {

// Once there is one, from the day it is given until the next one's nominees are known.
bool players_of_year_shown(const World& w, World::PlayerOfYear::Kind kind);
bool manager_of_year_shown(const World& w);
bool team_of_month_shown(const World& w);
inline bool any_award_shown(const World& w) {
  for (size_t k = 0; k < w.players_of_year.size(); ++k) if (players_of_year_shown(w, World::PlayerOfYear::Kind(k))) return true;
  return manager_of_year_shown(w) || team_of_month_shown(w);
}
// Whether a competition is a league of one part, whose best player is the one of the season and not of the tournament.
bool is_plain_league(const World& w, int regulation);

// The league whose team of the season the original shows by itself after `day` (0x14130E080): the club's, when that day had a match of its last round and it is
// over. A league divided late counts the rounds after the division, one with opening and closing halves each half. -1: nothing is shown.
int season_eleven_due(const World& w, uint32_t club, uint32_t day);

}  // namespace pes::ml::view
