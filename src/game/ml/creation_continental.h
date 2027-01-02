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

// Competition_NextList_Helper53890 (0x141553890): true when a list holding `n` clubs of association `a` may take no further one. `type` is the qual type
// (0 reg 3, 1 reg 2, 2 reg 5, 3 reg 9, 4 reg 8, 7 reg 15). A career allows one club fewer for type 0 than a cup played for itself.
bool association_limit_reached(int type, int32_t a, int n, bool career = true);
// FUN_141554CF0: the two halves of Asia, 0 the eastern and 1 the western associations.
bool in_asian_half(int half, int32_t association);

// The end of a next-season entrant list, after its places from leagues, cups and holders. `step`: the lists this build has stored so far, by regulation;
// `tiers`: the target regulation has no runtime record (creation; the December builds), so the pool goes by entry-key tiers before club rank.
// Competition_NextList_BuildByKind (0x141355C90), qual types 0, 1, 2 (regs 3, 2, 5) and 3, 4 (regs 9, 8): five passes over the pool of clubs without
// a league of the game (Helper55750), the fill from the confederation's leagues by club rank (0x141352020), the cut to 24, 16, 40, 28 or 8.
void complete_continental_list(const World& w, const MlTables& t, int type, bool tiers, const std::map<int, std::vector<uint32_t>>& step,
                               std::vector<uint32_t>& list);
// Reg 15 (0x141363280, 0x1413636C0): the halves of 16 (Helper54590) tried twice, three passes over the pool, the same fill, 32 clubs.
void complete_afc_list(const World& w, const MlTables& t, bool tiers, const std::map<int, std::vector<uint32_t>>& step, std::vector<uint32_t>& list);

// Competition_NextList_Helper57470 (0x141357470) without its holder rule (UEFA at creation, creation_entrants.cpp): the clubs a league without a table
// (not finished, no runtime record) sends to the list of `type`: as many as its country has slot rows, from its entrants by entry-key tier and club rank,
// without the clubs in `list` and those this build has placed.
std::vector<uint32_t> unplayed_league_picks(const World& w, const MlTables& t, int league, int type, const std::map<int, std::vector<uint32_t>>& step,
                                            const std::vector<uint32_t>& list);

namespace creation_continental_detail {
// The pre-draw list of a group-1 qual type (3 -> reg 9, 4 -> reg 8); `step` holds the lists stored so far (reg 9 for type 4).
std::vector<uint32_t> libertadores_list(const World& w, const MlTables& t, int type, const std::map<int, std::vector<uint32_t>>& step);
}  // namespace creation_continental_detail

}  // namespace pes::ml
