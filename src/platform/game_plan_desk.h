// What the pages of "Game Plan" have in common: the plan of the manager's club, or of any club to look at only; the plan as he came with it, the one he works on, which of its tactics and formations is shown, and how a man, the
// pitch, the list and the instructions are put into the page's words. Nothing is written into the career before the last page is left (ml::set_game_plan).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "ml/game_plan.h"
#include "ml/player_card.h"
#include "screens/game_plan_view.h"

namespace pes::platform {

// The seven instructions of a tactic in the game's words: style, build up, zone, positioning; style, containment area, pressure.
std::array<std::string, 7> instruction_words(const CareerNames& names, const pes::team::TacticBlock& block);

class PlanDesk {
 public:
  using View = screens::GamePlanView;
  // `team` is a club of the career. look: nothing can be changed.
  PlanDesk(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, bool look);

  Pages& pages;
  CareerSession& session;
  const CareerScreens& contents;
  const bool look;
  const ml::Team stored;
  ml::Team plan;
  size_t block = 0, formation = 0;                          // of the three "Preset Tactics", and of the three formations of one that is fluid
  View::Icons icons = View::Icons::position;
  std::optional<View> opponent;                             // beside every page; to look at only
  screens::Board board() const { return opponent ? screens::Board::left : screens::Board::alone; }
  const size_t below;                                       // pages of the menu it was opened from

  pes::team::TacticBlock& tactic() { return plan.tactics.blocks[block]; }
  const pes::team::TacticBlock& tactic() const { return plan.tactics.blocks[block]; }
  const ml::World& world() const { return session.career.world; }
  const pes::team::RatingTables& rating() const { return session.tables.development.rating; }
  std::string text(uint32_t number) const { return pages.text(number); }

  // `man`: a roster index, the content of a slot.
  const ml::view::PlayerCard* card(uint8_t man) const { return man < cards_.size() ? &cards_[man] : nullptr; }
  bool fit(uint8_t man) const { return card(man) && world().players[plan.roster[man]].days_out == 0; }
  int rating_at(uint8_t man, int position) const { return ml::plan::rating_at(world(), plan.roster[man], position, rating()); }
  std::optional<size_t> starter(uint8_t man) const;         // his slot among the eleven
  std::vector<size_t> list() const;                         // the slots of the others
  int position_of(size_t slot) const;                       // of an eleven's slot the one it has in the shown formation, else his own

  View::Club club() const;
  View::Man man(uint8_t man, int position, int rated_at) const;
  View::Pitch pitch(const pes::team::TacticBlock& block) const;     // his eleven in the shown formation of a block
  std::vector<View::Man> bench(size_t first = 0) const;
  std::array<std::string, 7> instructions(const pes::team::TacticBlock& block) const { return instruction_words(session.names, block); }
  View::Judged judged(uint8_t man, int position) const;
  std::string tactics_title() const;                        // "Preset Tactics", or which of the three
  std::string formation_name(size_t formation) const;

  void turn_formation(int by);
  void show_opponent(uint32_t now);                         // on the day of a match of his club
  ui::DrawList beside(ui::DrawList page, uint32_t now) const;   // the page and, below it, the opponent's plan
  void leave(uint32_t now);                                 // closes all its pages; what has changed becomes his club's

 private:
  std::vector<ml::view::PlayerCard> cards_;                 // by roster index
};

// A page of "Game Plan" with the frame, and what the buttons do on all of them.
class PlanPage : public Page {
 public:
  ui::DrawList draw(uint32_t now, bool) const override { return d_->beside(view_.draw(now), now); }
  void again(uint32_t now) override { show(now); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override;

 protected:
  PlanPage(std::shared_ptr<PlanDesk> desk, const std::string& title, uint32_t now);
  virtual void show(uint32_t now) = 0;
  // The triggers, the right stick; true when that was what he pressed.
  bool common(const MenuInput& in, uint32_t now);

  std::shared_ptr<PlanDesk> d_;
  PlanDesk::View view_;
  bool pitch_ = true, turns_ = true, switches_ = true;      // the pitch is shown; its formation can be turned; the men's icons can be switched
  bool confirms_ = true, heat_ = true;
};

// The pages that choose a man (team_sheet_page.cpp).
void open_team_sheet(std::shared_ptr<PlanDesk> desk, uint32_t now);
struct ManChoice {
  std::string title;
  size_t start = 0;                                         // the slot with the focus at first
  std::optional<size_t> role;                               // his ability for it stands in place of position and rating
  bool keeper = true;                                       // whether the goalkeeper can be chosen
  bool stays = true;                                        // the page stays open after a choice, until "return"
  bool stacked = false;                                     // the hidden formations lie below the pitch
  std::function<std::vector<uint8_t>()> holders;            // who has it now: framed
  std::function<void(uint8_t man)> taken;
  std::function<void(uint32_t now)> after;                  // once the page has closed after a choice
};
// The eleven in the middle of the page, with their ability for a role if one is named.
PlanDesk::View::Pitch role_pitch(const PlanDesk& desk, std::optional<size_t> role, bool stacked);
void open_man_choice(std::shared_ptr<PlanDesk> desk, ManChoice choice, uint32_t now);

}  // namespace pes::platform
