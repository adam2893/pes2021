// "Random Selection Match": from the categories of both sides to the squads of 24 that are drawn and traded. Evidence: FINDINGS 2027-01-02 (matches outside
// the career).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "ml/random_selection.h"
#include "screens/random_selection_view.h"

namespace pes::platform {

// What the user has settled. It outlives the pages: they show it again.
struct RandomCategories {
  struct Line { screens::CategoryPairView::Line shown; ml::Category of; };
  std::array<std::array<Line, ml::kCategories>, 2> lines;   // home, away
  size_t rounds = 1;                                        // of the trade
};
struct RandomSelection {
  const CareerSession& session;
  const CareerScreens& contents;
  std::array<uint32_t, 2> bases{};          // the teams whose name, strips and tactics they get
  size_t own = 0;                           // the user's side; the program trades for the other
  ml::Chance chance;
  std::function<void(const std::array<ml::Squad, 2>& squads, uint32_t now)> ready;   // opens the next page
  std::function<void(uint32_t now)> leave;  // back to the base teams
};
void open_random_selection(Pages& pages, RandomSelection with, RandomCategories& categories, uint32_t now);

}  // namespace pes::platform
