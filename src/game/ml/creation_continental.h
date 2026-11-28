// Constructor stage K9: the continental entrant lists the first Competition_Season_BuildSeason of a Master League career stores on a
// 1 January creation (RunMLSteps keys 1, 2, 4; step object +0x32 clear, no finished season, no runtime competition objects).
//  * key 2 (Competition_Season_Dec31StepA 0x1413664D0 -> Competition_Libertadores_PrepareNext 0x141365FB0): BuildByKind (0x141355C90)
//    for group 1 type 3 (reg 9, 28 clubs, stored mode 0) then type 4 (reg 8, 8 clubs, drawn, stored mode 1, split into its tie children).
//  * key 4 (Competition_Season_Dec31StepB 0x141366140 -> FUN_1413636C0): reg 15 (AFC, 32 clubs, drawn, stored mode 1, split into its
//    group children).
// Plain data in, plain data out; the draws come from `rng` in the game's order. Every rule is read from the decompile (addresses in
// db/seeds/k9n1.tsv); shortcuts are marked in creation_continental.cpp.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct ContinentalList {
  int reg = 0;
  std::vector<uint32_t> list;                        // as stored (after the draw)
  bool mode = false;                                 // StoreEntrants' 4th argument (drawn lists: true)
  std::map<int, std::vector<uint32_t>> children;     // tie / group children the store splits the list into (id order)
};

// `stored`: the lists the step has stored before this build, by regulation (the leagues of the confederation: Helper57470 reads the
// step's stored list first and falls back to the regulation's live list); null = the World's live lists.
// Regs 9 then 8 (+ children), in store order.
std::vector<ContinentalList> creation_libertadores(const World& w, const MlTables& t, pes::competition::Xorshift128& rng,
                                                   const std::map<int, std::vector<uint32_t>>* stored = nullptr);
// Reg 15 (+ children).
ContinentalList creation_afc(const World& w, const MlTables& t, pes::competition::Xorshift128& rng,
                             const std::map<int, std::vector<uint32_t>>* stored = nullptr);

namespace creation_continental_detail {
// The pre-draw list of a group-1 qual type (3 -> reg 9, 4 -> reg 8); `step` holds the lists stored so far (reg 9 for type 4).
std::vector<uint32_t> libertadores_list(const World& w, const MlTables& t, int type, const std::map<int, std::vector<uint32_t>>& step,
                                        const std::map<int, std::vector<uint32_t>>* stored);
}  // namespace creation_continental_detail

}  // namespace pes::ml
