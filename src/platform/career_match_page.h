// A career's match day: the menu before the match and the page of who plays. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <functional>
#include <optional>

#include "career_screens.h"
#include "career_session.h"
#include "full_time_page.h"
#include "menu/match_settings.h"
#include "menu/side_choice.h"
#include "menu_pages.h"
#include "ml/career_view.h"
#include "ml/season_run.h"
#include "system_pages.h"

namespace pes::platform {

// The manager has a match today. `kick_off` is called once the menu has gone: what was changed of his game plan stays; back from the menu it is lost.
// Everything but that function outlives the pages.
void open_career_match(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, const menu::SideChoice& sides,
                       std::function<void(const menu::KickOff&, uint32_t now)> kick_off, uint32_t now);
void open_participants(Pages& pages, menu::SideChoice& sides, const UserSettings& user, uint32_t now);

// The rules go on from a stop to the next one, and what the pages show of his match. kick_off: from the menu before it; without one it is skipped.
// The round is looked at as the day's step ends: the same call may go on into the next season, where its matches are gone.
struct WentOn {
  ml::RunReport run;
  std::optional<ml::view::RoundView> round;   // of his match, if there was one today
  std::optional<ml::view::RoundView> drawn;   // ml::view::drawn_today, of the days gone by
  PlayedMatch played;                         // without a setup: none was played from a menu
};
WentOn go_on(CareerSession& session, const CareerScreens& contents, const std::optional<menu::KickOff>& kick_off, const std::function<ml::RunReport(const ml::RunObserver&)>& run);

}  // namespace pes::platform
