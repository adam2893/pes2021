#include "nation_pages.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "list_page.h"
#include "menu/career_menu.h"
#include "ml/career_view.h"
#include "submenu_page.h"

namespace pes::platform {
namespace {

using menu::CareerEntry;

constexpr uint32_t kSelection = 1704482;
constexpr CareerEntry kNation[] = {{CareerEntry::nation_plan, 1048613}, {CareerEntry::nation_selection, kSelection}, {CareerEntry::nation_shirts, 2097165}, {CareerEntry::nation_schedule, 1638810}};
constexpr CareerEntry kClub[] = {{CareerEntry::club_plan, 1048613},      {CareerEntry::negotiations, 1900577},     {CareerEntry::training, 60948489},
                                 {CareerEntry::skill_training, 1704263}, {CareerEntry::youth_training, 3342469},   {CareerEntry::shirt_numbers, 2097165}};

void open_entries(Pages& pages, uint32_t title, std::vector<CareerEntry> entries, const EntryOpen& available, const EntryOpen& is_new, EntryTaken taken, uint32_t now) {
  std::vector<std::string> rows;
  SubmenuLook look;
  for (const CareerEntry& e : entries) {
    rows.push_back(pages.text(e.text));
    look.closed.push_back(!available(e.id));
  }
  look.mark = "newIcon_campaign";
  look.marked = [entries, is_new]() -> std::optional<size_t> {   // one entry at most has a mark: "Negotiations"
    const auto at = std::ranges::find_if(entries, [&](const CareerEntry& e) { return is_new(e.id); });
    return at == entries.end() ? std::nullopt : std::optional<size_t>(at - entries.begin());
  };
  open_submenu(pages, title, std::move(rows), 0, [entries = std::move(entries), taken = std::move(taken)](size_t row, uint32_t then) { taken(entries[row].id, then); }, std::move(look), now);
}

}  // namespace

void open_national_teams(Pages& pages, const EntryOpen& available, const EntryOpen& is_new, EntryTaken taken, uint32_t now) {
  open_entries(pages, 7078056, {std::begin(kNation), std::end(kNation)}, available, is_new, std::move(taken), now);
}
void open_club_team(Pages& pages, const EntryOpen& available, const EntryOpen& is_new, EntryTaken taken, uint32_t now) {
  open_entries(pages, 42008603, {std::begin(kClub), std::end(kClub)}, available, is_new, std::move(taken), now);
}

void open_national_schedule(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  constexpr int kFriendlies = 56;
  const ml::World& w = session.career.world;
  std::vector<screens::FixtureListView::Row> rows;
  for (const ml::view::NationalFixture& f : ml::view::national_schedule(w, session.tables.competitions)) {
    const std::string round = f.round.text ? session.names.line(w, f.round, session.manager) : "";
    rows.push_back({contents.date(f.day), session.names.competition(f.competition) + " " + round, f.competition == kFriendlies ? 0 : session.names.competition_picture(f.competition),
                    ml::view::team_id(f.opponent), contents.club(f.opponent)});
  }
  open_list(pages, {screens::FixtureListView(pages.lib(), std::move(rows))});
}

}  // namespace pes::platform
