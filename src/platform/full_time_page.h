// The page after a match outside a career. The match engine's stand-in decides it until the match engine is joined (placeholder PH-1); the window's title says so.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "career_session.h"
#include "match/match_interface.h"
#include "menu_pages.h"

namespace pes::platform {

struct PlayedMatch {
  std::shared_ptr<const match::Setup> setup;
  match::Report report;
  std::array<std::string, 2> clubs;
};
struct AfterMatch {
  // Each closes the pages from this one on; rematch: "Start Match". A career has only the last.
  std::function<void(uint32_t now)> rematch, teams, leave;
  std::function<void(uint32_t now)> plan;                    // the game plan, over the page "Rematch"
  uint32_t teams_text = 0;                                   // what the second is called, where it is not "Select Team"
};
void open_full_time(Pages& pages, const CareerSession& session, PlayedMatch played, AfterMatch after, uint32_t now);

}  // namespace pes::platform
