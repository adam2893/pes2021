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

inline constexpr int64_t kYenPerUnit = 12500;   // the currency the game starts with
std::string grouped(int64_t number);    // "184,075,000"
std::string yen(int64_t hundreds);      // an amount of the game (units of 100) in the currency the game starts with, without its sign: "184,075,000"
std::string amount(const CareerSession& s, int64_t hundreds);          // the same with the currency: "¥ 184,075,000"
std::string signed_amount(const CareerSession& s, int64_t hundreds);   // what comes in or goes out: "¥ +925,000", "¥ -925,000", "¥ +0" (0x141567C50)

std::string out_for(const CareerSession& s, int days);                 // how long a player is out: "5 day(s)", "2 week(s)"; nothing for 0
std::vector<std::string> squad_list_titles(const CareerSession& s);      // the seven lists of values that the triggers turn through
screens::PlayerListView::Row squad_row(const CareerSession& s, const CareerScreens& screens, const ml::view::PlayerCard& p);

inline constexpr size_t kPlayerPages = 9, kRolePage = 6;                 // of the panel, from 0
struct PlayerPanel { std::string title; screens::PlayerPage page; };
// other: the player he is compared with, or null.
PlayerPanel player_page(const CareerSession& s, const CareerScreens& screens, const ml::view::PlayerCard& p, size_t page, const ml::view::PlayerCard* other = nullptr);

}  // namespace pes::platform
