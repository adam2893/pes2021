// What the original asks before time goes on (MainMenuML_TakeEntry 0x140B85170, MainMenuML_AskOffersFirst 0x140B85A50; stage UI-4, static, probable).
// It asks one thing at a time. The rules are the career's; how they are put to the manager is the interface's.
// Not here: the friendly or competition of a national team's call-up day (its choice of the competition is not modelled), a club that used its option for a
// player we lent, and whether both shirts look alike (UI-P12, UI-P24).
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/career_texts.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct GoingOnQuestion {
  enum class Kind : uint8_t {
    sales,        // bids that cannot be refused: he returns, or accepts them all and what follows is asked next
    choose_club,  // a manager without a club on the last day of the offers: nothing goes on before he has chosen one
    confirm       // no or yes; with yes time goes on and nothing more is asked
  };
  Kind kind = Kind::confirm;
  TextLine text;
  std::vector<uint32_t> players;  // sales: whom the bids are for
};

enum class GoingOn : uint8_t { day, match, hour };  // to the next stop, "Skip Match" and the way into a match, "Skip One Hour"

// nullopt: nothing to ask. The deadline day's own question comes after these.
std::optional<GoingOnQuestion> before_going_on(const World& w, const MlTables& t, GoingOn how);

// Accepts the bids of a `sales` question, as 0x140B865F0 does: without the menus' pre-check and without hours of a deadline day. False: one of
// them could not be accepted, and nothing has changed for it.
bool accept_forced_sales(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DealsReport* r = nullptr);

}  // namespace pes::ml
