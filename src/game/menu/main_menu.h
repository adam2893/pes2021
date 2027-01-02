// The original's main menu: its seven pictures, what lies behind them, and moving in and out. No drawing, no input device, no career.
// The rows are the original's own table; evidence: FINDINGS 2026-12-29 (moving through a menu).
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace pes::menu {

struct MainChoice {
  enum class Kind : uint8_t { mode = 1, mode_from = 2, submenu = 3, quit = 4 };
  enum class From : uint8_t { automatic_save = 0, beginning = 1, save = 2 };   // for mode_from
  int8_t id;
  int8_t parent;              // id of the submenu it stands in; -1 = the first page
  uint32_t text;              // numbers in the game's text files
  uint32_t description;       // 0 = none
  Kind kind;
  uint8_t mode;               // the original's number of the mode; 0 = none
  std::string_view picture;   // name of the submenu's picture
  From from;
};

constexpr uint8_t kModeMasterLeague = 19, kModeLeague = 18, kModeCup = 9;
constexpr int8_t kFirstPage = -1, kSettings = 30, kEdit = 31, kSystemSettings = 34, kLocalMatch = 1, kEuropeanMatch = 47, kRandomSelection = 3, kOptions = 35;   // ids of choices

std::span<const MainChoice> main_choices();   // in the original's order
// A mode that exists only on the original's servers: the lobbies, all of "eFootball", the three pages of online numbers, the update, the settings of an
// account and myClub. Their pages come after a sign-in.
bool needs_server(const MainChoice& c);
// Whether a choice can be taken at all: not "Continue" without an automatic save, nor "Legal and Privacy", whose texts come from the servers (seen without a
// connection: dimmed, and the focus passes it by).
bool can_be_taken(const MainChoice& c, bool automatic_save);

class MainMenu {
 public:
  // `available`: whether a choice can be taken now (can_be_taken). The focus does not go to one that cannot. A mode that this program does not have is still a choice: the caller says so when it is taken.
  using Available = std::function<bool(const MainChoice&)>;
  explicit MainMenu(Available available);

  std::vector<const MainChoice*> page() const;   // what stands on the page now
  size_t focus() const { return focus_.back(); }
  bool available(const MainChoice& c) const { return available_(c); }
  bool in_submenu() const { return pages_.size() > 1; }
  const MainChoice* submenu() const;             // the choice that led to this page; nullptr on the first page

  void set_focus(size_t place);                  // ignored for a choice that cannot be taken
  // Takes the choice in focus: opens its page and gives nothing, or gives the choice for the caller to carry out.
  const MainChoice* confirm();
  bool back();                                   // to the page before, with the focus where it was; false on the first page

 private:
  Available available_;
  std::vector<int8_t> pages_{kFirstPage};
  std::vector<size_t> focus_{0};
};

}  // namespace pes::menu
