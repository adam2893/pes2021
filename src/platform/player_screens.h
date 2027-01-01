// What the original's lists of players and the panel beside them say about a player of the career: from his values (ml/player_card.h), the names and the
// texts of the game to the content of the screens (src/screens/player_list_view.h, player_panel_view.h).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "ml/player_card.h"
#include "screens/player_list_view.h"
#include "screens/player_panel_view.h"

namespace pes::platform {

std::string amount(const CareerSession& s, int64_t hundreds);          // CareerNames::amount in his career
std::string signed_amount(const CareerSession& s, int64_t hundreds);
std::string signed_salary(const CareerSession& s, int32_t salary);
std::string salary_amount(const CareerSession& s, int32_t salary);     // a yearly one, as the career's settings show it
std::string salary_word(const CareerSession& s);                       // "Annual salary", "Weekly salary"

std::string out_for(const CareerSession& s, int days);                 // how long a player is out: "5 day(s)", "2 week(s)"; nothing for 0
std::vector<std::string> squad_list_titles(const CareerSession& s, bool nation = false);   // the lists of values that the triggers turn through: seven, five for a national squad
screens::PlayerListView::Row squad_row(const CareerSession& s, const CareerScreens& screens, const ml::view::PlayerCard& p, bool nation = false);

inline constexpr uint32_t kTrainingEffect = 3342463;                     // "Effect of Training and Team Role"
inline constexpr size_t kPlayerPages = 9, kRolePage = 6;                 // of the panel, from 0
struct PlayerPanel { std::string title; screens::PlayerPage page; };
// other: the player he is compared with, or null.
PlayerPanel player_page(const CareerSession& s, const CareerScreens& screens, const ml::view::PlayerCard& p, size_t page, const ml::view::PlayerCard* other = nullptr);

// The course of his rating, `years` back and as many ahead. The page of the negotiations shows two years, the panel beside the lists three.
screens::Development development(const CareerSession& s, const ml::view::PlayerCard& p, int years, std::string training_words);

}  // namespace pes::platform
