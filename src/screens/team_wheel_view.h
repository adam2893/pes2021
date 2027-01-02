// "Select Team" and "Nationality/Region": a wheel of cards with the one with the focus large, and its best players at the right. The original uses it
// on two levels: leagues and then their clubs, parts of the world and then their countries. A level is a view of its own.
// Before a match outside a career two wheels stand side by side, for the home and the away team.
// Layouts teamSelectSingle and teamSelectMatch (the pages) and cmnTeamSelect (the wheel). Evidence: FINDINGS 2026-12-30 (Advanced Search), 2027-01-02
// (matches outside the career).
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "screens/league_info.h"
#include "ui/focus.h"
#include "ui/shared_parts.h"

namespace pes::screens {

// One wheel, in a place of a page.
class TeamWheel {
 public:
  struct Strength { std::array<int, 3> lines{}; float stars = 0; };   // forwards, midfield, defence; 0 to 5
  struct Card {
    enum class Kind : uint8_t { team, competition, country, countries, clubs, classics, stored } kind = Kind::team;   // countries, clubs: those of a part of the world; stored: teams saved from a career
    uint32_t number = 0;                    // of its emblem; the country's; of the part: Europe, Africa, North America, South America, Asia
    std::string name;
    std::optional<int> country;             // its flag at the right
    std::optional<Strength> strength;
    bool unavailable = false;               // dimmed
  };

  // `above`: what was chosen on the level before, "" on the first.
  void fill(ui::Scene& scene, std::string place, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now);
  bool move(ui::Scene& scene, ui::Step step);      // up and down; the wheel has two ends
  void ready(ui::Scene& scene, bool is, uint32_t now);   // its team is taken: it stands alone with "OK" below
  void active(ui::Scene& scene, bool is, uint32_t now);  // the one that is operated has its large card lit
  const std::vector<Card>& cards() const { return cards_; }
  size_t focus() const { return focus_; }

 private:
  void show(ui::Scene& scene);
  void emblem(ui::Scene& scene, const std::string& at, const Card* card, float width);

  std::string place_;
  std::vector<Card> cards_;
  size_t focus_ = 0;
};

class TeamWheelView {
 public:
  using Strength = TeamWheel::Strength;
  using Card = TeamWheel::Card;
  struct Player { int position = 0; std::string name; };   // see position_icon
  static constexpr size_t kPlayers = 32;        // that have a place; the page says how many more there are

  TeamWheelView(ui::Library& lib, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now);

  void players(const std::vector<Player>& best);   // of the card with the focus
  // In place of the players: what is told about the league with the focus, or only a text.
  void league(const LeagueInfo& info);
  void help(std::string text);
  void nothing();
  bool move(ui::Step step, uint32_t) { return wheel_.move(scene_, step); }
  size_t focus() const { return wheel_.focus(); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void headline(uint32_t text);

  ui::Library& lib_;
  ui::Scene scene_;
  TeamWheel wheel_;
};

// The page with two wheels.
class TeamPairView {
 public:
  enum Side : uint8_t { home, away };
  explicit TeamPairView(ui::Library& lib);
  void fill(Side side, std::string title, std::string above, std::vector<TeamWheel::Card> cards, size_t focus, uint32_t now);
  bool move(Side side, ui::Step step) { return wheels_[side].move(scene_, step); }
  void ready(Side side, bool is, uint32_t now) { wheels_[side].ready(scene_, is, now); }
  void active(Side side, uint32_t now) { for (const Side s : {home, away}) wheels_[s].active(scene_, s == side, now); }
  const TeamWheel& wheel(Side side) const { return wheels_[side]; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
  std::array<TeamWheel, 2> wheels_;
};

}  // namespace pes::screens
