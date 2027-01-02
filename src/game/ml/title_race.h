// The titles the manager's club plays for: whether a league title is still open, lost or won while the league goes on (EditData +0x1876C38, seven
// entries of 0x98 bytes: competition, club, seven outcomes of {index, state, state before the last match}). The story scenes of the title race read
// the first outcome, the title: World::title_races. The fifth, a place among those a cup's group sends on, is read by the news: World::group_races.
// Read 2026-12-24 (IDA; FINDINGS "S1d packages E and F: the title race"); compared with the original program by src/tools/oracle/spec_scenes.py.
#pragma once

#include <cstdint>

namespace pes::ml {

struct World;

struct TitleRace {
  enum State : uint8_t { Open = 0, Lost = 1, Won = 3 };
  int reg = -1;
  uint32_t club = 0xFFFFFFFFu;
  uint8_t state = Open;
  uint8_t previous = Open;  // before the club's last match of a league or group
  bool operator==(const TitleRace&) const = default;
};

const TitleRace* title_race_of(const World& w, int reg);  // null: the club does not play for this title, or has not played for it yet

const TitleRace* group_race_of(const World& w, int reg);  // the same for a cup's group: Won = he is certain to go through

// 0x14134BFB0, from ML_DayStep_Outer on a day with a match of the club: an entry for every league it plays in.
void title_races_open(World& w);
// 0x14134EDC0, from ML_UserMatch_PostFlow after the club's match: from half-way through the league on, is the title decided?
// shortcut: the day's other matches count as played (the port plays the day at once); the game may ask before they are.
void title_races_after_match(World& w);

}  // namespace pes::ml
