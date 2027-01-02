// What the original shows after a match day: the results of the round, then the table.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "menu_pages.h"

namespace pes::platform {

// `done` is called when the last of these pages has closed.
void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round, std::function<void(uint32_t now)> done, uint32_t now);

// Who was drawn together (ml::view::drawn_today), left with the button for "next". Then `done`.
void open_draw(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round, std::function<void(uint32_t now)> done);

// A round as the schedule opens it: a few matches at a time, turned with the shoulder buttons, left with the button for "return".
void open_fixtures(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round);

// A competition's group stage, left the same way; it opens on the manager's own group. False: it has none that the page can show.
bool open_groups(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, ui::PageHead head);

// A table as it stood, left with the button for "confirm": of a league with several people, as its season ends. Then `done`.
void open_last_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::TableView& table, int competition, std::function<void(uint32_t now)> done);

// The table of a competition, left with the button for "return". False: it is a group's small one, whose page is not built yet (UI-P12).
// shown: how the page names the competition, when that is not the part's own name.
bool open_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, const screens::CompetitionName* shown = nullptr);
// The squad of the special side of one of the two yearly matches; false: neither side is one.
bool open_participants(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::ListedCompetition& competition);
void open_scorers(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, bool assists, const screens::CompetitionName& shown);

}  // namespace pes::platform
