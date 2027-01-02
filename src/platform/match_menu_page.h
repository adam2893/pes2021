// The menu before a match: both elevens, "Strip", "Stadium", "Kick Off", "Game Plan" and the settings. Of a career and of a match that belongs to none; what
// becomes of a kick-off and of "return" is the owner's. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "career_screens.h"
#include "career_session.h"
#include "match/match_interface.h"
#include "menu/match_settings.h"
#include "menu/side_choice.h"
#include "menu/strips.h"
#include "menu_pages.h"
#include "screens/match_menu_view.h"
#include "system_pages.h"

namespace pes::platform {

void settle_into(match::Setup& setup, const menu::KickOff& k);   // where, in which weather, in which strips and by whom it is played
std::array<std::vector<uint8_t>, 2> pads_of(const menu::SideChoice& sides);   // home, away

class MatchMenuPage : public Page {
 public:
  void act(const MenuInput& in, uint32_t now) override;
  void again(uint32_t) override;
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override;

 protected:
  struct Match {
    std::array<uint32_t, 2> teams{};         // home, away
    size_t own = 0;                          // the side whose game plan opens
    std::array<bool, 2> coached{};           // a user who only gives the orders
    std::array<std::vector<uint8_t>, 2> pads;
    std::optional<uint32_t> competition;     // its picture stands between the teams
    std::array<std::vector<menu::Strip>, 2> strips;
    menu::MatchPlace place;
    std::optional<menu::MatchRules> rules;   // without them "General Settings" cannot be taken: a career has its own
    uint32_t question = 0;                   // text of the game, asked before the menu is left
  };
  // The session, the contents and the settings outlive the page.
  MatchMenuPage(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, Match m, uint32_t now);

  virtual void play(uint32_t now) = 0;       // "Kick Off"
  virtual void leaves(uint32_t now) = 0;     // closes the page
  void leave(uint32_t now);                  // what was changed of the plans here is lost
  void open_plan(uint32_t now);
  void add_sides(menu::KickOff& k) const;    // what both sides wear and who plays for them

  Pages& pages_;
  CareerSession& session_;
  const CareerScreens& contents_;
  const SettingsMenu& settings_;
  Match match_;

 private:
  void show();

  menu::MatchStrips strips_;
  std::array<ml::Team, 2> plans_;            // as the teams came
  screens::MatchMenuView view_;
  bool edits_ = false;                       // a page of the user's settings lies over this one
};

}  // namespace pes::platform
