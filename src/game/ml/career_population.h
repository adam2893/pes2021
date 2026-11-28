// Constructor stage K3 (docs/ml-constructor-plan-2026-11-20.md): which players a new Master League career holds, in which record order,
// and the state nibble the setup gives each (player record +0x13C bits 0-3). Ports the player collection of Competition_MLSetup_BuildTeams
// (0x14126C640) with its helpers 0x1412646D0 (duplicate test), 0x141267790 (special clubs), 0x141265080 (new faces) and the free-agent
// filter (SpecialPlayerAssignment kinds, PlayerDeleteList). Pure logic on plain data; src/platform/pc/career_files.h reads the inputs.
//
// fidelity: exact for membership and order on probe 53/54 (Arsenal, 17,289 of 17,289 players in record order, from the files alone);
// the state nibble exact for all 17,289 players there. The inputs that depend on the user club (special_state, newface_region) are
// given by the caller.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "ml/regulation_table.h"

namespace pes::ml {

struct PopulationTeam {
  uint32_t id = 0;
  int cls = 0;                    // team record +0x420 bits 26-28: 0 club, 1 nation, 2 World Selection
  std::vector<uint32_t> roster;   // file roster (PlayerAssignment) in squad order
};

struct PopulationInput {
  std::vector<PopulationTeam> teams;                  // the career's teams in record order (ml::build_teams)
  std::map<uint32_t, std::vector<uint32_t>> rosters;  // every team's file roster, also teams outside the career
  std::vector<uint32_t> extra_teams;                  // the setup's team list +0x80 (0x1412659C0), in order
  std::array<uint32_t, 3> special_clubs{};            // setup +0xC8, +0xE0, +0xF8 (Competition_MLSetup_CollectSpecialClubs)
  std::array<int, 3> special_state{};                 // state of each special club's players (special_club_states)
  std::array<std::vector<uint32_t>, 4> newface;       // SpecialPlayerAssignment kinds 1-4 (ML_NEWFACE_*), ascending ids
  int newface_region = 0;                             // the newface list (0-3) of the user's region: its players get state 3, the rest 2
  std::set<uint32_t> excluded;                        // never free agents: SpecialPlayerAssignment kinds 5, 6, 8, 9 and PlayerDeleteList
  std::vector<uint32_t> players;                      // every Player.bin record id, in file order
  std::map<uint32_t, int> nationality;                // Player.bin nationality (record +0x144), for the duplicate test
};

enum class Source { Club, Nation, Extra, Special, Newface, Free };

struct Member {
  uint32_t id = 0;
  int state = 0;  // +0x13C bits 0-3: 0 club, 1 nation-only or extra, 2 free agent or other newface, 3 newface of the user's region, special
  Source source = Source::Club;
};

// Records in the order the setup appends them:
// 1. every player of each club-class team (cls 0) of `teams`, in order, without a duplicate test (state 0);
// 2. each nation's roster (cls 1), skipping players already held (state 1); the game then empties the national rosters;
// 3. the rosters of `extra_teams`, skipping held players (state 1);
// 4. every player of the three special clubs, skipping held players (special_state; 10 is resolved later, ml::rebuild_user_squad);
// 5. the four newface lists in kind order (state 3 for list newface_region, else 2);
// 6. every other record in file order that is on no roster in `rosters`, not excluded, with an id outside 0x80000000..0x800000BA and
//    bits 0x0FF00000 clear, skipping held players (state 2).
// "Held" is the game's duplicate test: the same id & 0x8FFBFFFF (variant bits 28-30 and 18 ignored) and the same nationality.
// Roster ids with no Player.bin record are skipped (the game looks each one up in the player table).
std::vector<Member> creation_population(const PopulationInput& in);

// Competition_MLSetup_BuildExtraTeamList (0x1412659C0) on the branch of setup +0x7C 0x13 and 0x14 (every captured Master League career):
// for each key of `keys` (0x1428BFAE0: 16 entry-table keys, 11 club keys then the nation keys 0-4) the entry table's team ids in order,
// skipping `skip_id` (EditData +0x1789468; 0x3FFFF, none, in Club Team Lineup) and ids whose base id (Team_IdFromHandle, id & 0x23FFF) is
// already listed; then with own_fake_slots 0 the same for keys 0x10 and 0x11. Last, against a copy of that list, an entry is dropped when
// another entry of the same base id ranks better: the rank of a variant ((id >> 14) & 7, Team_VariantOfId) from the 7 {variant, rank}
// pairs at 0x1428BFB30, lower first, an unlisted variant 0xFFFFFFFF; on a tie the other entry wins, so tied entries all go.
// The listing already keeps one id per base id, so on this branch the ranking pass finds no rival (kept as the game has it).
std::vector<uint32_t> extra_team_list(const std::map<int, std::vector<uint32_t>>& key_teams, const std::vector<int>& keys, uint32_t skip_id,
                                      bool own_fake_slots, const std::vector<std::pair<uint32_t, uint32_t>>& variant_rank);

// The special clubs' states from the user league regulation's region (live regulation +0x300 bits 25-28, 0x141267790): region 0 or 2
// gives {4, 4, 10}, 3 or 5 gives {4, 10, 4}, others {10, 4, 4} (the game's values, read 2026-11-27). State 10 is resolved by
// RebuildFromList's start-type step (ml::rebuild_user_squad): state 2 with no team in Club Team Lineup (probe 53: 28 of 28 players of club
// 140 in state 2), the user's squad in Original Lineup (probe 62).
std::array<int, 3> special_club_states(int region);

// The user-club inputs of the collection (read 2026-11-22). The user club's setter (0x140ADFAC0) stores the user league regulation at
// EditData +0x1789400: Competition_Team_GetLeagueRegulation in mode 0 (0x141510160), the first regulation in table order whose period
// is 1, 6, 11 or 49 (mask 0x2000000000842) and whose live list holds the club (none: -1).
//  * league_region (0x141267790): that regulation's +0x300 bits 25-28, 9 when there is none;
//  * newface_region (0x141265080): the confederation group of that regulation (0x141511070: its +0x76 parent if set; +0x300 bits 25-28
//    0 or 2 -> 2, 1 -> 0, 3 -> 5, 5 -> 1, 6 -> 4, else 6). Groups 0-3 pick that newface list, any other group list 0.
// `regs`: the regulation table when the user club is set (the load-time table; its lists hold team id << 14). `user`: Team.bin id.
// shortcut: 0x141265080 gives state 2 to every newface list when the user club and its reserve side (team +0x62C, its +0x628 parent)
// are both in regulation 19 or 80 (0x141571BA0, 0x1415719D0). No vanilla team has either link, so the flag is false; a modded database
// with reserve sides in those regulations would get wrong newface states. Carry +0x62C in the team data when such data is supported (S1).
struct UserRegion {
  int user_league = -1;
  int league_region = 9;
  int newface_region = 0;
};
// `chosen` >= 0: the league the creation menu asks for when the user club plays in none (EditData +0x1789400: a club of kind 0x45, 0x46,
// 0x49 or 0x4B; probes 62h and 62i), used in place of the search.
UserRegion user_region(const std::vector<Regulation>& regs, uint32_t user, int chosen = -1);

}  // namespace pes::ml
