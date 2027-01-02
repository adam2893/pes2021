// Internal to the season builds (season_refile.cpp, season_lists.cpp, season_build.cpp): the helpers they share. Not a public interface.
#pragma once
#include <map>
#include <optional>
#include <vector>

#include "competition/fixtures.h"
#include "ml/continental_next.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"

namespace pes::ml::season_detail {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
using pes::competition::Xorshift128;

// Removes every record of `reg` from the match table and the day table; returns their indices, ascending.
std::vector<uint32_t> free_records(World& w, int reg);
// Date list of a regulation (its master id picks the case, its own words the filters), nullopt when the case is not ported.
std::optional<std::vector<pes::competition::RoundDate>> date_list(const World& w, const CompetitionTables& t, int reg);
// Days of the season below 180 fall in the next calendar year (see season_refile.cpp).
uint32_t season_date(const World& w, int day, int calendar_year = 0, int roll_day = 0);
bool is_feeder(const World::RegWords& c);
std::vector<uint32_t> table_of(const World& w, int reg);
bool contains(const std::vector<uint32_t>& v, uint32_t x);
// The pot draw (FUN_1415299B0): the sorted list cut into pots of as many teams as there are groups, each pot shuffled; group g takes the g-th team of
// every pot, and the groups follow each other. A list that does not divide comes back as it is.
std::vector<uint32_t> deal_pots(const std::vector<uint32_t>& sorted, size_t groups, Xorshift128& rng);

// Competition_Regulation_SetEntrants and the round records of the fixture builder, for a regulation that is not held every season.
void set_counts(World& w, int reg, size_t teams, size_t rounds);

// season_lists.cpp
std::vector<int> fill_order(const World& w, const std::vector<int>& regs, bool calendar = false);
void draw_lists(const World& w, const MlTables& t, std::map<int, std::vector<uint32_t>>& out, Xorshift128& rng, const std::map<uint32_t, int>* keys, bool calendar,
                const std::map<int, std::vector<uint32_t>>* final_lists);
std::vector<int> calendar_build_regs(const World& w, const CompetitionTables& t);
// The rules' new lists of `regs` before any draw (lists_for = derive_lists, then `given`, then `final_lists`, which are not drawn again, then draw_lists).
// `before_playoffs`: regs 3, 2 and 5 hold only the slot rows' clubs and the holders, without the European play-offs' rows (european_place_holders).
std::map<int, std::vector<uint32_t>> derive_lists(const World& w, const MlTables& t, const std::vector<int>& regs, std::vector<SlotTrace>* trace = nullptr,
                                                  bool before_playoffs = false);
// A July list the game stores with StoreEntrants' mode false (+0x304 bit 8 clear), so BuildFixturesAndEnter refuses it and nothing is
// filed or entered until a later build: reg 1, the Club World Cup's head (probe 77 dumps 7 and 8: bit 8 clear, live list of one club; the
// cup is built in November). probable (one capture of the July build with this field read).
inline bool stored_without_build(int reg) { return reg == 1; }
std::map<int, std::vector<uint32_t>> lists_for(const World& w, const MlTables& t, const std::vector<int>& regs, bool calendar, Xorshift128& rng,
                                               const std::map<uint32_t, int>* keys, const std::map<int, std::vector<uint32_t>>& given,
                                               const std::map<int, std::vector<uint32_t>>& final_lists, std::vector<SlotTrace>* trace = nullptr);

}  // namespace pes::ml::season_detail
