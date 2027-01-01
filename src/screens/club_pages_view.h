// Three pages about the manager's own players: "Edit Player Number" (editUniformNumberSet), "Player Status" with who is called up, who is absent and who
// comes or goes (playerState), and "Player Results", their figures by competition (playerRecord). What they show comes from outside; the head with the
// club is a scene of its own (team_header). Evidence: FINDINGS 2026-12-31 (the club's pages).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

// The numbers 1 to 999, a hundred on a page and 51 of them seen at once in three columns.
class ShirtNumbersView {
 public:
  struct Holder { int position = 0; std::string name; };   // position: see position_icon
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  ShirtNumbersView(ui::Library& lib, std::map<uint16_t, Holder> holders, uint32_t now);

  void holders(std::map<uint16_t, Holder> holders, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  void turn(int pages, uint32_t now);            // round and round; the focus stays at its place
  void pick(uint16_t number, uint32_t now);      // the number to be exchanged shows pale; 0: none
  uint16_t picked() const { return picked_; }
  uint16_t number() const { return uint16_t(page_ * kOnPage + focus_ + 1); }   // the one with the focus
  // Where the original offers to confirm: not at the place of the picked one, whatever the page.
  bool can_confirm() const { return !picked_ || (picked_ - 1u) % kOnPage != focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  static constexpr size_t kOnPage = 100, kPages = 10;
  size_t total() const { return page_ + 1 < kPages ? kOnPage : kOnPage - 1; }
  void show(uint32_t now);

  std::map<uint16_t, Holder> holders_;
  size_t page_ = 0, focus_ = 0, first_ = 0;      // first_: the row on top
  uint16_t picked_ = 0;
  ui::Scene scene_;
};

// Players in two columns, ten seen at once; nothing on it can be chosen, up and down roll it by a row.
class PlayerStatusView {
 public:
  enum class Kind : uint8_t { called_up, absent, movements };
  enum class Arrow : uint8_t { none, in, out };
  struct Row {
    std::string picture, name;                   // the portrait's file
    int position = 0, rating = 0;
    std::string words;                           // his national team, how long he is out, what becomes of him
    Arrow arrow = Arrow::none;                   // of a movement
  };
  PlayerStatusView(ui::Library& lib, Kind kind, std::vector<Row> rows);

  void roll(int rows);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }
  static constexpr size_t kPages = 3;            // one for each kind

 private:
  void show();

  Kind kind_;
  std::vector<Row> rows_;
  size_t first_ = 0;                             // the row on top
  ui::Scene scene_;
};

// One row a player, sixteen seen at once; up and down roll it by a row.
class PlayerResultsView {
 public:
  struct Row {
    int position = 0;
    std::string name;
    std::array<std::string, 6> values;           // matches, goals, assists, mean rating, yellow and red cards
  };
  struct Page { std::string title; std::vector<Row> rows; };
  PlayerResultsView(ui::Library& lib, std::vector<Page> pages, bool own);   // own: of the manager's club, with the cards

  void turn(int pages);                          // round and round, where there is more than one
  void roll(int rows);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show();

  std::vector<Page> pages_;
  std::string form_;                             // of the layout: with or without the cards
  size_t page_ = 0, first_ = 0;
  ui::Scene scene_;
};

// "Club Performance": the menu before the club's figures. Six of its eight entries need statistics that only played matches give; the original greys them
// while there are none, and the career has none yet (register UI-P24).
class ClubPerformanceView {
 public:
  enum class Entry : uint8_t { competitions, players };
  ClubPerformanceView(ui::Library& lib, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  Entry entry() const { return Entry(at_.focus); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::ListFocus at_;
  ui::Scene scene_;
};

// "Team Role": at the left the roles with their stars, eight seen at once, the first row telling what roles are; at the right two pages about the one
// with the focus.
class TeamRolesView {
 public:
  struct Row { std::string name; int stars = 0; };
  struct Trait { std::string left, right; bool lit_left = false, lit_right = false; };
  struct Holder { int position = 0; std::string name; };
  struct Content {
    std::string title;
    std::array<std::string, 2> explained;        // only of the first row: a text for each page
    std::string second_heading;                  // of the second page
    std::array<Trait, 4> personality;
    std::array<std::pair<std::string, int>, 4> effects;   // 0 to 3 blocks
    std::string nobody;                          // instead of the holders
    std::vector<Holder> holders, candidates;
    std::string more_holders, more_candidates;   // how many have no place
    std::vector<std::string> basic, special;     // what it does; each may take more than one line
  };
  static constexpr size_t kHolders = 7, kCandidates = 4;
  TeamRolesView(ui::Library& lib, std::vector<Row> rows, uint32_t now);

  bool move(ui::Step step, uint32_t now);        // then show the content of the new row
  void turn();                                   // there are two pages
  void content(const Content& c);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void rows(uint32_t now);
  void page();
  void lines(const std::string& group, const char* part, size_t places, const std::vector<std::string>& texts);

  ui::Library& lib_;
  std::vector<Row> rows_;
  std::string title_;
  size_t page_ = 0;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
