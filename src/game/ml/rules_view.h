// The rules of a competition as the original's page "Regulations" explains them: headings, each with texts of the game and what stands in their places.
// Read only. Evidence: FINDINGS 2026-12-31 (the page "Regulations"); captures of a cup, a league, a farewell match and a promotion playoff.
#pragma once
#include <cstdint>
#include <variant>
#include <vector>

#include "ml/competition_view.h"

namespace pes::ml::view {

struct RuleCompetition { int regulation = 0; bool operator==(const RuleCompetition&) const = default; };   // its name
struct RuleClub { uint32_t team = 0; bool operator==(const RuleClub&) const = default; };                  // his club's name
using RuleValue = std::variant<int, RuleCompetition, RuleClub>;

struct RuleText {
  uint32_t text = 0;                // of the game; 0: only the first value stands there
  std::vector<RuleValue> values;
  int lines_before = 1;             // line ends between this text and the one before it
  bool operator==(const RuleText&) const = default;
};
struct RuleTopic {
  uint32_t title = 0;               // a text of the game
  std::vector<RuleText> texts;
  uint32_t yellow = 0, red = 0;     // texts of the game: what cautions and dismissals lead to, told under two headings of their own instead of `texts`
  bool operator==(const RuleTopic&) const = default;
};
// What the types mean that a person chooses by their numbers, from 1: the order of clubs level on points (0: none has it), and what cards lead to.
uint32_t standings_order_text(uint32_t type);
inline constexpr int kCardTypes = 7;
RuleTopic card_rules_of_type(size_t type);

std::vector<RuleTopic> competition_rules(const World& w, const MlTables& t, const ListedCompetition& c);

}  // namespace pes::ml::view
