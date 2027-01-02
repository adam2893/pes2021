// The original's main menu of a Master League career: its six tabs, what stands behind each on a given day, and moving in and out.
// No drawing, no input device, no career: what can be taken and what is new comes from the caller.
// The rows and groups are the original's own tables; evidence: FINDINGS 2026-12-29 (the career's main menu).
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace pes::menu {

struct CareerEntry {
  // The numbers are the original's. Named are those this program can carry out.
  enum Id : uint8_t {
    negotiations = 6, to_next_match = 9, participants = 10, coach_match = 11, next = 12, skip_match = 13, next_season = 14, skip_hour = 16, game_plan = 18, national_teams = 25, club_team = 26, nation_plan = 69, nation_shirts = 70, nation_selection = 71, nation_schedule = 72, club_plan = 73, nation_players = 74, entered_competitions = 74 /* in a League */, player_results = 76, training = 19, skill_training = 20, youth_training = 21, shirt_numbers = 23, squad_list = 38, schedule = 39, player_status = 40, team_roles = 41, club_performance = 42, account = 46, management_career = 50, favourite_players = 57, budget_settings = 47, budget_report = 49, messages = 59, competition_info = 60, team_information = 61, transfer_news = 30, individual_titles = 90, club_ranking = 88, nation_ranking = 89, save = 64, auto_save = 65, save_team = 66, general_settings = 67, import_player = 106
  };
  uint8_t id;
  uint32_t text;   // number in the game's text files
};

struct CareerTab { CareerEntry title; std::vector<CareerEntry> entries; };

struct CareerDay {
  enum class Kind : uint8_t { ordinary, match_day, season_end } kind = Kind::ordinary;
  bool transfer_deadline = false;   // the day whose last hours can be skipped one by one
  bool nation_plays = false;        // a match day, and the match is his national team's: the club's entries stand behind "Club Team"
};

std::vector<CareerTab> career_tabs(const CareerDay& day);   // in the original's order

// The menus of the modes League and Cup (0x140C907F0, 0x140C901A0). A tab without entries is one itself.
struct ModeDay {
  bool cup = false;
  bool own_rules = false;    // the KONAMI League: no club ranking
  bool several = false;      // people
  bool match = false;        // one of a person is open today
  bool season_end = false;   // of a league
};
std::vector<CareerTab> mode_tabs(const ModeDay& day);

class CareerMenu {
 public:
  using Of = std::function<bool(uint8_t id)>;
  enum class Panel : uint8_t { diary, news, ranking };   // the three pictures below the tabs
  static constexpr size_t kPanels = 3;
  struct Taken { std::optional<Panel> panel; uint8_t entry = 0; };   // a panel, or an entry's id

  // `available`: whether an entry can be taken now; the focus does not go to the others. `is_new`: whether it has the mark of something new.
  CareerMenu(std::vector<CareerTab> tabs, Of available, Of is_new);   // the focus on the first tab that can be taken

  const std::vector<CareerTab>& tabs() const { return tabs_; }
  bool available(const CareerTab& t) const;      // it can be taken: one of its entries can
  bool available(const CareerEntry& e) const { return available_(e.id); }
  bool is_new(const CareerTab& t) const;
  bool is_new(const CareerEntry& e) const { return is_new_(e.id); }

  // The focus stands on a tab or on a panel, or on an entry of the tab that is open.
  size_t tab() const { return tab_; }
  std::optional<Panel> panel() const { return panel_; }
  std::optional<size_t> entry() const { return entry_; }

  void focus_tab(size_t tab);                    // each ignored for what cannot be taken; not while a tab is open
  void focus_panel(Panel panel);
  void focus_entry(size_t entry);                // only while a tab is open
  std::optional<Taken> confirm();                // opens the tab in focus and gives nothing, or gives what the caller is to carry out (also a tab without entries)
  bool back();                                   // closes the open tab; false if none is

 private:
  std::vector<CareerTab> tabs_;
  Of available_, is_new_;
  size_t tab_ = 0;
  std::optional<Panel> panel_;
  std::optional<size_t> entry_;
};

}  // namespace pes::menu
