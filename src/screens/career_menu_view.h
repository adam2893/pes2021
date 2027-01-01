// The original's main menu of a career as a picture that can be moved through: the tabs with their lists, the diary, the news, the ranking, four
// matches, followers and partners. It draws the state of menu::CareerMenu and changes it, and it shows the content it is given; it knows no career,
// no window, no input device and no renderer.
// Not there yet, and left empty: the diary's picture and the news' film or picture, the points for more than one piece of news, sounds.
// Evidence: FINDINGS 2026-12-29 (the career's main menu).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "menu/career_menu.h"
#include "screens/emblems.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

// What stands on the page. Teams and competitions by their emblems' numbers.
struct CareerMenuContent {
  uint32_t team = 0;                       // whose badge stands on top: the manager's club or his national team
  uint32_t followed = 0;                   // whose followers are counted
  ClubColour colour;
  std::string hashtag, followers;          // "" = none of the two
  bool national = false;                   // decides the partners' logos
  std::string diary;
  struct News {
    std::string title, text;
    std::string picture;                   // one of the layout's, by name
    std::optional<uint32_t> competition, team;   // the badge over it
    bool operator==(const News&) const = default;
  };
  std::vector<News> news;                  // the stories of the report, at most eight; shown one after the other
  struct Rank { std::string place; uint32_t team = 0; std::string name, points; };
  std::vector<Rank> ranking;               // at most ten; see ranking_window
  struct Match {
    uint32_t competition = 0, home = 0, away = 0;
    std::string time, stadium, date;
    struct Score { std::string home, away; std::optional<std::array<std::string, 2>> penalties; };
    std::optional<Score> score;            // of a match that is over
    bool next = false;
  };
  std::vector<Match> matches;              // at most four
};

// Which rows of a table of `teams` the page shows, for the club in row `own`: the first of them. The original's own rule.
constexpr size_t kRankingRows = 10;
size_t ranking_window(size_t teams, size_t own);

class CareerMenuView {
 public:
  // Times are pictures at 60 a second. Opens the menu's packages; the shared ones (cmn...) must be open. Throws std::runtime_error if something is missing.
  CareerMenuView(ui::Library& lib, menu::CareerMenu& menu, CareerMenuContent content, uint32_t now);

  bool move(ui::Step step, uint32_t now);   // whether the focus went elsewhere
  std::optional<menu::CareerMenu::Taken> confirm(uint32_t now);   // as menu::CareerMenu
  bool back(uint32_t now);
  // The report goes on by itself; to be called for every picture. turn_news: the next piece of it or the one before; false when there is no other.
  void run_news(uint32_t now);
  bool turn_news(bool back, uint32_t now);
  std::vector<ui::ButtonHint> hints() const;
  // The same while the list comes and goes, and how strongly they stand there. A list that comes has none until it is there; one that goes keeps its own.
  std::pair<std::vector<ui::ButtonHint>, float> footer(uint32_t now) const;
  static constexpr uint32_t kListGone = 8;       // pictures in which the list goes
  bool list_closed(uint32_t now) const { return list_seen_ && !menu_.entry() && list_since_ == now; }   // just now
  bool explains() const { return !menu_.entry(); }   // the help button does something only while no list is open
  // `covered`: a question lies over it. The original has one veil, below what lies on top.
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  std::string text(uint32_t number) const;
  void fill_page();
  void show_news();
  void show_picture(const std::string& place, size_t story);
  bool more_news() const;
  void show_focus(uint32_t now);
  void show_list(uint32_t now, bool open);
  std::vector<ui::ButtonHint> buttons(bool list) const;

  ui::Library& lib_;
  menu::CareerMenu& menu_;
  CareerMenuContent content_;
  ui::Scene info_, bar_, list_;
  std::vector<std::vector<std::string>> news_lines_;   // of each story
  size_t story_ = 0, sheet_ = 0;           // which one stands there, and which four of its lines
  uint32_t news_since_ = 0;
  uint32_t list_since_ = 0;                // when it was opened or closed last
  bool list_seen_ = false;                 // the list has been open: it may still be going out
};

}  // namespace pes::screens
