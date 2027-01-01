// What stands on the original's career screens, put together from the career's views, the names and the texts of the game. The screens themselves
// (src/screens) know no career; this is the only place where the two meet.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "career_session.h"
#include "menu/career_menu.h"
#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/knockout_view.h"
#include "screens/career_menu_view.h"
#include "screens/competition_lists.h"
#include "screens/competition_pages.h"
#include "screens/mail_view.h"
#include "screens/calendar_view.h"
#include "screens/schedule_view.h"
#include "screens/tournament_view.h"

namespace pes::platform {

class CareerScreens {
 public:
  // The session has to outlive it. Throws std::runtime_error when a file is missing.
  explicit CareerScreens(const CareerSession& session);

  pes::menu::CareerDay day() const;
  pes::screens::CareerMenuContent menu() const;

  std::vector<pes::screens::ResultsView::Match> results(const std::vector<pes::ml::view::TieView>& ties) const;
  pes::screens::TournamentView::Contents tree(const pes::ml::view::TreeView& t) const;   // without its title and pages
  std::vector<pes::screens::RankingView::Row> ranking(const pes::ml::view::TableView& table) const;

  std::vector<pes::screens::ScheduleDay> schedule(const std::vector<pes::ml::view::ScheduleDayView>& season) const;
  // The days from one stop to the next; both by their numbers in the career.
  pes::screens::CalendarContent calendar(uint32_t from, uint32_t to) const;
  pes::screens::Opponent opponent(const pes::ml::view::MatchView& match) const;

  std::vector<pes::screens::MailRow> mails(const std::vector<size_t>& box) const;   // positions in the career's mailbox
  pes::screens::MailBody mail(size_t position) const;

  std::vector<pes::screens::CategoryListView::Row> categories(const std::vector<int>& list) const;
  std::vector<pes::screens::CompetitionName> competitions(const std::vector<pes::ml::view::ListedCompetition>& list) const;
  std::vector<pes::screens::CompetitionListView::Team> teams(const std::vector<uint32_t>& list) const;

  std::string date(pes::ml::view::Day day) const;   // in the order of the language
  std::string month_name(int month, int year) const;
  std::string club(uint32_t team) const;            // as the original's lists write it; empty without one
  bool managed(uint32_t team) const;                // by the career's manager
  pes::screens::Manager manager(pes::ui::Library& lib, uint16_t coach) const;   // of the career's coaches

 private:
  const pes::ml::World& world() const { return s_.career.world; }

  const CareerSession& s_;
  std::unordered_map<uint32_t, pes::screens::ClubColour> colours_;   // a team's first colour, by its number in the files
};

}  // namespace pes::platform
