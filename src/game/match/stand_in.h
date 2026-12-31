// A stand-in for the match engine: it plays a match from the setup alone, with random numbers of its own from the setup's seed, and answers as a match
// engine will. Inside is the reconstructed simulation of matches between computer clubs (match_day.h), verified for those. That it decides the manager's
// match is ours: placeholder PH-1 (docs/s1b-obligations.md, section 10), until slice E of the match engine.
#pragma once
#include "match/match_interface.h"
#include "team/rating.h"

namespace pes::match {

// What it does not know stays empty: the minutes of goals, energy, injuries.
// shortcut: both elevens of the setup play the 90 minutes, nobody is substituted (as the original simulates the manager's side); the match engine brings the
// real minutes.
Report stand_in_match(const Setup& setup, const pes::team::RatingTables& ratings);

}  // namespace pes::match
