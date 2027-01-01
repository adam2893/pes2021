// "Select Team" and "Nationality/Region": a wheel of cards with the one with the focus large, and its best players at the right. The original uses it
// on two levels: leagues and then their clubs, parts of the world and then their countries. A level is a view of its own.
// Layouts teamSelectSingle (the page) and cmnTeamSelect (the wheel). Evidence: FINDINGS 2026-12-30 (Advanced Search).
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "screens/league_info.h"
#include "ui/focus.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class TeamWheelView {
 public:
  struct Strength { std::array<int, 3> lines{}; float stars = 0; };   // forwards, midfield, defence; 0 to 5
  struct Card {
    enum class Kind : uint8_t { team, competition, country, countries, clubs } kind = Kind::team;   // countries, clubs: those of a part of the world
    uint32_t number = 0;                    // of its emblem; the country's; of the part: Europe, Africa, North America, South America, Asia
    std::string name;
    std::optional<int> country;             // its flag at the right
    std::optional<Strength> strength;
    bool unavailable = false;               // dimmed
  };
  struct Player { int position = 0; std::string name; };   // see position_icon
  static constexpr size_t kPlayers = 32;        // that have a place; the page says how many more there are

  // `above`: what was chosen on the level before, "" on the first.
  TeamWheelView(ui::Library& lib, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now);

  void players(const std::vector<Player>& best);   // of the card with the focus
  // In place of the players: what is told about the league with the focus, or only a text.
  void league(const LeagueInfo& info);
  void help(std::string text);
  void nothing();
  bool move(ui::Step step, uint32_t now);          // up and down; the wheel has two ends
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void headline(uint32_t text);
  void show();
  void emblem(const std::string& at, const Card* card, float width);

  ui::Library& lib_;
  std::vector<Card> cards_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
