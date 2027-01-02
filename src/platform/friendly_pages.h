// "Local Match" and "Random Selection Match": a match that belongs to no career, from the choice of the sides to its result and back. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"
#include "option_pages.h"
#include "system_pages.h"

namespace pes::platform {

struct LocalMatch {
  SettingsMenu settings;                    // the match menu leads to them as well
  std::function<void(uint32_t now)> leave;  // closes everything above the main menu
  enum class Kind : uint8_t { ordinary, european, random_selection } kind = Kind::ordinary;   // european: "Local Match (UEFA EURO 2020)", its teams, grounds, ball and look
  bool european() const { return kind == Kind::european; }
  bool random() const { return kind == Kind::random_selection; }
};
// The career that was open is closed: the pages show the teams as they are before one. `asked`: the question about the live update has been put since the
// program began; the original puts it once.
void open_local_match(Pages& pages, CareerSession& session, LocalMatch match, bool& asked, uint32_t now);

}  // namespace pes::platform
