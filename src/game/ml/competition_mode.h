// The modes League and Cup: one competition, or the leagues and cups a club plays in, without the career around it. Which regulations such a game runs
// (Competition_MLSetup_SelectRegulations 0x141264880), and for the two competitions whose rules a person sets himself, the KONAMI League and the KONAMI
// Cup, who takes part (0x141556200, 0x14155F090), the draws (0x14155A600) and the fixtures (0x1413156E0). The day: ml/competition_day.h.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include "competition/filing.h"
#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"
#include "ml/regulation_table.h"

namespace pes::ml {

inline constexpr int kKonamiCup = 37, kKonamiLeague = 86;                       // the numbers of the two competitions (RegWords::kind)
inline constexpr int kKonamiLeagueTable = 99, kKonamiGroups = 47, kKonamiKnockout = 48;  // and their regulations
inline constexpr size_t kGroupSize = 4;
// The cups in the order of the original's page, each with the regulation of its first stage.
struct CupOf { int competition, regulation; };
inline constexpr std::array<CupOf, 10> kCups{{{33, 41}, {2, 3}, {3, 5}, {5, 9}, {8, 15}, {27, 34}, {36, 46}, {34, 104}, {35, 44}, {kKonamiCup, kKonamiKnockout}}};

inline bool own_rules(const World::Mode& m) { return m.competition == (m.kind == World::Mode::Kind::league ? kKonamiLeague : kKonamiCup); }
// The regulation that lists everybody who takes part in a cup or in the KONAMI League.
int entrants_regulation(const World::Mode& m);
std::vector<int> groups_of(const World& w, int parent);   // the regulations of a stage's groups, in the order of their letters

// The regulations of the mode out of the load-time table, in the order the game keeps them, with the rules of one's own written into them. Their lists
// of teams are still those of the load. Empty: the competition is none the mode offers.
std::vector<Regulation> mode_regulations(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, const World::Mode& mode);

// How a cup of the files is played, as the page tells on which one is chosen: how many teams it begins with (without qualifying ties), and its rounds.
struct CupRules { int teams = 0; bool groups = false, two_legs = false, final_two_legs = false, third_place = false; };
CupRules cup_rules(const std::vector<Regulation>& load, int competition);

// The entry keys of the first leagues (0x1414CAC20), of all or of one confederation (RegWords::conf).
std::vector<int> league_entry_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, std::optional<int> confederation = {});
// The groups of teams a person chooses his own from, and another one for a place of the draw (0x141509DC0): entry keys, among them the nations by parts
// of the world (0 to 4) and the classic teams (5).
std::vector<int> choice_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff, const World::Mode& mode);
// Who may be drawn into the KONAMI League and the KONAMI Cup: the entry lists of every first league and of eleven more keys.
std::vector<int> konami_entry_keys(const std::vector<Regulation>& load, const pes::competition::KickoffTable& kickoff);
std::vector<uint32_t> konami_pool(const World& w, const std::vector<int>& keys);   // their teams with eleven players or more, each once

// As many teams as the mode has, the people's first, and then drawn into their places.
std::vector<uint32_t> draw_entrants(const World& w, const DevelopmentTables& t, const std::vector<uint32_t>& pool, pes::competition::Xorshift128& rng);
// The places alone: a league and a knockout are shuffled; groups come out of pots by the teams' strength, one group after the other.
void draw_places(const World& w, const DevelopmentTables& t, std::vector<uint32_t>& teams, pes::competition::Xorshift128& rng);
void set_people(World& w, const std::vector<uint32_t>& teams);   // the team of each person; the first one's is the manager's
// The teams take their places in the regulations.
void set_entrants(World& w, const std::vector<uint32_t>& teams);
std::vector<uint32_t> entrants_of(const World& w);   // as set_entrants took them

// The season events of the day: of any year for a cup (0x141314FC0), else of this one.
std::vector<int> mode_event_keys(const World& w, const CompetitionTables& t);
// The fixtures of a cup or of the KONAMI League, where one of the season events `keys` asks for them. A league is shuffled first. A round that lies before
// today in the calendar belongs to the next year. Returns how many matches have been filed.
size_t build_own_fixtures(World& w, const MlTables& t, const std::vector<int>& keys, pes::competition::Xorshift128& rng);
// The knockout after the groups (0x141559910): the people's group winners, then their runners-up, each shuffled, then the others by strength; the table
// of the size gives the places. Empty while a group is open.
std::vector<uint32_t> konami_knockout_entrants(const World& w, const MlTables& t, pes::competition::Xorshift128& rng);

}  // namespace pes::ml
