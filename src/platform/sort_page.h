// The dialog that puts a list of the club's players in order, as the squad list and the pages of negotiations open it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "career_session.h"
#include "menu_pages.h"
#include "ml/player_card.h"

namespace pes::platform {

struct Sorting { size_t by = 0; bool ascending = false; };   // by: the dialog's categories, from 0

void open_sorting(Pages& pages, Sorting at, std::function<void(Sorting chosen, uint32_t now)> taken, uint32_t now);
void sort_players(const CareerSession& session, std::vector<ml::view::PlayerCard>& list, Sorting by);

}  // namespace pes::platform
