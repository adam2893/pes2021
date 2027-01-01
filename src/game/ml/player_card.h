// What the original's squad list and its player panel show of a player beside career_view's PlayerView, and the orders the list can be put in.
// Read from the Windows binary (FINDINGS 2026-12-29, squad list); compared with one captured squad list of the original.
// Not kept by the career and therefore not here: how used a player is to the club's tactics, his development history, his impact on the day he joined
// (register UI-P16).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ml/career_view.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

inline constexpr int kMostProgress = 10000;      // of an ability to its next point, of a position to its best rank
inline constexpr int kMostImpact = 255;

struct PlayerCard {
  PlayerView player;
  int country = 0;                               // of his nationality
  int league = -1;                               // the club's league, a regulation; -1: none
  uint32_t playing_style = 0, role = 0;          // texts of the game
  int role_level = 0;                            // 1 to 3; 0: the role has none
  bool draws_salary = true;                      // the list writes "-" otherwise
  std::optional<int64_t> release_fee;            // in units of 100; none: not known
  int affection = 0;                             // 0 to 100 and more; of a player on loan to the club it is one of its own (after_match_loan)
  Day contract_end;                              // with the new contract he has agreed to; none: "-"
  bool final_season = false;                     // it ends within a year
  std::array<int, 13> positions{};               // by Position: 0 cannot play there, 1, 2
  std::array<int, 13> mastery{};                 // the same finer, 0 to kMostProgress
  bool trains = false;                           // a player of the manager's own, who grows by training: `progress` counts
  std::array<int, size_t(Field::Count)> progress{};   // to the next point, 0 to kMostProgress
  std::array<int, 4> personality{};              // -100 to 100: towards the left or the right word of personality_text
  int impact = 0;                                // 0 to kMostImpact
};
int affection_of(const World& w, uint32_t player);   // PlayerCard::affection alone
PlayerCard player_card(const World& w, const MlTables& t, uint32_t player);
std::vector<PlayerCard> squad_cards(const World& w, const MlTables& t, uint32_t team);   // by the places of its line-up: the eleven, then the others

// The six corners of the original's ability graph, 0 to 100.
enum class Corner { shooting, passing, strength, defending, speed, dribbling };
std::array<int, 6> ability_graph(const DevelopmentTables& t, const PlayerView& p);
// What a player "inspires" his team mates to do: 0, 1 or 2 stars.
enum class Inspires { dribbling, low_pass, lofted_pass };
int inspire_stars(const PlayerView& p, Inspires what);
// How good a value is, for its colour: 0 to 3.
int ability_class(Field f, int value);
// The value of an ability as the panel writes it: the four that count from 0 are written from 1.
int written_ability(const PlayerView& p, Field f);

// The words at the two ends of a personality scale, 0 to 3 (0x141539FF0 over the category pairs 0x142985C10).
uint32_t personality_text(int scale, bool right);
uint32_t playing_style_text(const pes::team::TrainingTables& t, int style);   // 0x1427D3500
bool playing_style_active(const pes::team::TrainingTables& t, int style, int position);   // whether he plays by it at a position; true without a style
uint32_t style_key_text(size_t key);                                     // the 22 styles as the search lists them; the first is none
uint32_t team_role_text(int phase);                                      // 0x142984D30
// What a role does, as the original's window tells it (0x14153A3E0; static, probable): texts of the game, `strength` the text of the first one's %s, 0 none.
// The window only: whether the career carries an effect out is another matter.
struct RoleEffect { uint32_t text = 0, strength = 0; };
struct RoleEffects { std::vector<RoleEffect> basic, special; };
RoleEffects role_effects(int phase);
std::array<int, 4> role_strengths(int phase);   // on the club's finances, the condition, the growth, the team spirit: 0 to 3

enum class SquadOrder { none, rating, value, contract, name, nationality, height, age, position };
// 0x140CCE740 and its comparators: equal players follow each other by rating, the best first, whatever the direction, and then by their number.
// `none` leaves the list as it is. name: what the list calls him.
void sort_squad(std::vector<PlayerCard>& list, SquadOrder by, bool ascending, const std::function<std::string(uint32_t player)>& name);

}  // namespace pes::ml::view
