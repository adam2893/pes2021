// The pages of the Random Selection Match: by which teams, leagues and nations the players of both sides are drawn, the two squads that come out, the
// choice of a player for a trade, and the windows that explain and show a trade. Layouts teamSelectRandomMatch (with teamSelectSet, teamSelectCategory and
// cmnTeamSelect in its two places), playerLotteryResult, playerTrade (with playerTradeSelect), explanationDialog and playerTradeDialog.
// Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "screens/game_plan_view.h"
#include "screens/team_wheel_view.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class CategoryPairView {
 public:
  using Side = TeamPairView::Side;
  static constexpr size_t kLines = 4, kOk = kLines, kKinds = 3;
  struct Line {
    enum class Kind : uint8_t { any, team, competition, country } kind = Kind::any;
    uint32_t number = 0;                    // of the team's or the competition's emblem; the country's
    std::string name;
  };
  struct Plate {
    std::array<Line, kLines> lines;
    std::optional<size_t> focus;            // a line or kOk; none: the other side is operated
    bool settled = false;                   // its "OK" has been pressed: the lines are dimmed
  };
  CategoryPairView(ui::Library& lib, std::array<std::string, 2> titles);

  void plate(Side side, const Plate& p, uint32_t now);
  void kinds(Side side, std::string above, const std::array<std::string, kKinds>& words, size_t focus, uint32_t now);   // a team, a league, a nation
  void wheel(Side side, std::string above, std::vector<TeamWheel::Card> cards, size_t focus, uint32_t now);
  bool turn(Side side, ui::Step step) { return sides_[side].wheel.move(*sides_[side].scene, step); }
  size_t turned(Side side) const { return sides_[side].wheel.focus(); }
  const TeamWheel::Card& card(Side side) const { return sides_[side].wheel.cards().at(turned(side)); }   // the one with the focus
  ui::DrawList draw(uint32_t now, bool covered = false) const;

 private:
  enum class Shows : uint8_t { nothing, plate, kinds, wheel };
  struct Half { std::optional<ui::Scene> scene; Shows shows = Shows::nothing; TeamWheel wheel; };   // the whole layout with one of its places in use
  ui::Scene& place(Side side, Shows what, const char* movie);

  ui::Library& lib_;
  std::array<std::string, 2> titles_;
  std::array<Half, 2> sides_;
};

struct SquadPlayer {
  uint32_t id = 0;                          // in the game's files
  std::string name, position_name;
  int position = 0, rating = 0;             // see position_icon
};
struct SquadHead { uint32_t team = 0; std::string name, line; };

// Both squads side by side. They come one after the other, from the last place to the first, and two may change places.
class DrawnSquadsView {
 public:
  using Squads = std::array<std::vector<SquadPlayer>, 2>;
  DrawnSquadsView(ui::Library& lib, const std::array<SquadHead, 2>& heads, const Squads& squads);
  void reveal(uint32_t now);                // all places are empty and fill from then on
  void all_there(uint32_t now);             // the rest of them at once
  void trade(const std::array<size_t, 2>& places, const std::array<SquadPlayer, 2>& come, uint32_t now);
  bool moving(uint32_t now) const { return now < until_; }
  ui::DrawList draw(uint32_t now, bool covered = false) const { return covered ? ui::draw_covered(scene_, now) : scene_.draw(now); }
  void go(uint32_t now);                    // the next one comes

 private:
  struct Coming { uint32_t at; std::array<size_t, 2> places; std::array<SquadPlayer, 2> who; };
  ui::Scene scene_;
  std::optional<uint32_t> begins_;          // the places fill from then on
  size_t shown_ = 0;                        // so many are there
  uint32_t until_ = 0;
  std::optional<Coming> coming_;
};

// One side's squad to choose from and the other's beside it.
class TradeChoiceView {
 public:
  static constexpr size_t kPlaces = 24, kOk = kPlaces;
  // barred: a place that cannot be taken, dimmed.
  TradeChoiceView(ui::Library& lib, const std::array<SquadHead, 2>& heads, const DrawnSquadsView::Squads& squads, std::optional<size_t> barred, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  void tick(std::optional<size_t> place, uint32_t now);
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, bool covered = false) const { return covered ? ui::draw_covered(scene_, now) : scene_.draw(now); }

 private:
  void show(uint32_t now);
  std::vector<std::string> choices() const;

  ui::Scene scene_;
  std::optional<size_t> barred_, ticked_;
  size_t focus_;
};

// "Player Details" in the place of the list to choose from; the other squad stays beside it.
struct TradeDetails {
  static constexpr size_t kPages = PlanDetails::kPages, kRows = 7;
  SquadHead beside;
  std::vector<SquadPlayer> others;
  std::string side;                         // whose players the narrow list has
  std::vector<SquadPlayer> list;            // from its place `first` on
  size_t first = 0, focus = 0, page = 0;
  std::string title;
  PlanDetails::Man man;                     // the one with the focus; of `judged` only the graph
  std::vector<std::string> names;           // pages 1 and 2: the abilities
  std::array<std::string, 4> items;         // page 0: age, height, weight, foot
  std::string inspire;
  std::array<std::string, 3> inspires;
  std::array<std::string, 2> lists;         // page 3: above the skills, above the styles
};
ui::Scene trade_details(ui::Library& lib, const TradeDetails& d, uint32_t since);

// The windows of a trade with one answer.
struct TradeNotice {
  enum class Icon : uint8_t { target, unwanted, kept };
  // players: whom the other side wants, home's first. instead: who goes in the place of a protected one. done: what came of it, not only who was chosen.
  struct Result { std::array<SquadPlayer, 2> players, instead; std::array<bool, 2> kept{}; bool done = false; };
  std::string title, text, button;
  std::optional<Icon> icon;                 // the one that explains; otherwise
  std::optional<Result> result;             // the one with both players
};
class TradeNoticeView {
 public:
  TradeNoticeView(ui::Library& lib, const TradeNotice& n, uint32_t now);
  ui::DrawList draw(uint32_t now, bool covered = false) const;

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
