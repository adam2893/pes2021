// The page "Regulations" of a competition.
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"
#include "ml/competition_view.h"

namespace pes::platform {

void open_rules(Pages& pages, const CareerSession& session, const ml::view::ListedCompetition& competition, ui::PageHead head, uint32_t now);

}  // namespace pes::platform
