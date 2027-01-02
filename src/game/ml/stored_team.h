// "Save Team Data": the club of a career, kept in a file of its own, for the matches outside it. Evidence: FINDINGS 2027-01-02.
#pragma once
#include <cstdint>

#include "ml/ml_day.h"

namespace pes::ml {

// Such a file is a slot of its own (ml/save_slots.h, kTeamFiles).
// shortcut: it holds the whole career, of which only the club is read; write the club alone when files are to be exchanged with others.

// The manager's club, or the national team he has without one, as a further team at the end of `w` with players of its own: as they are in his career,
// but rested, in usual form and without injuries.
struct BroughtTeam {
  enum class Refused : uint8_t { no, unknown_team, too_few } refused = Refused::no;
  uint32_t team = 0;                                  // its handle in `w`
  bool strangers = false;                             // somebody is not in this database
};
BroughtTeam bring_team(World& w, const World& career);

}  // namespace pes::ml
