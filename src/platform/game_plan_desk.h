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
#include "menu/plan_help.h"
#include "ml/game_plan.h"
#include "ml/player_card.h"
#include "profile.h"
#include "screens/game_plan_view.h"

namespace pes::platform {

inline constexpr std::array<uint32_t, 3> kPresets{36700612, 4325428, 327728};       // names of the three "Preset Tactics" (0x142980D08)

// The seven instructions of a tactic in the game's words: style, build up, zone, positioning; style, containment area, pressure.
std::array<std::string, 7> instruction_words(const CareerNames& names, const pes::team::TacticBlock& block);

// "Player Details", here and in the Random Selection Match: what its page `page` says of him but for his head, and the names of the abilities on it.
screens::PlanDetails::Man card_details(const CareerSession& session, const ml::view::PlayerCard& card, size_t page);
std::vector<std::string> ability_names(const CareerSession& session, size_t page);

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
  screens::Board side = screens::Board::alone;              // on the day of a match the home club stands at the left
  screens::Board board() const { return side; }
  // Of the plan an explanation is shown with: the explanation's name stands over each page.
  std::string explanation;
  View::Guide guide = View::Guide::none;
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

  void turn_icons() { icons = icons == View::Icons::position ? View::Icons::condition : View::Icons::position; }
  void turn_formation(int by);
  void show_opponent(uint32_t now);                         // on the day of a match of his club
  void show_opponent(uint32_t team, bool home, uint32_t now);   // home: the plan's own team is at home
  ui::DrawList beside(ui::DrawList page, uint32_t now) const;   // the page and, below it, the opponent's plan
  // What is shown to a user only once: still to come, and done with.
  bool to_come(Profile::PlanOnce what) const { return !look && !(profile_.plan_seen & what); }
  void seen(Profile::PlanOnce what);

  void leave(uint32_t now);                                 // closes all its pages; what has changed becomes his club's

 private:
  std::vector<ml::view::PlayerCard> cards_;                 // by roster index
  Profile profile_;
};

// A page of "Game Plan" with the frame, and what the buttons do on all of them.
class PlanPage : public Page {
 public:
  ui::DrawList draw(uint32_t now, bool) const override { return d_->beside(view_.draw(now), now); }
  void again(uint32_t now) override { show(now); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override;
  bool explains() const override { return true; }
  void explain(Pages& pages, uint32_t now) override;

 protected:
  PlanPage(std::shared_ptr<PlanDesk> desk, const std::string& title, uint32_t now);
  virtual void show(uint32_t now) = 0;
  // The triggers, the right stick; true when that was what he pressed.
  bool common(const MenuInput& in, uint32_t now);

  std::shared_ptr<PlanDesk> d_;
  PlanDesk::View view_;
  size_t topic_ = menu::plan_help::all;                     // where the help opens
  bool pitch_ = true, turns_ = true, switches_ = true;      // the pitch is shown; its formation can be turned; the men's icons can be switched
  bool confirms_ = true, heat_ = true;
};

// The help of all these pages (game_plan_help.cpp).
void open_plan_help(std::shared_ptr<PlanDesk> desk, size_t line, uint32_t now);
// An explanation with the page itself; at its end so many pages are left, and `then` goes on.
void open_explanation(const std::shared_ptr<PlanDesk>& desk, size_t line, size_t back_to, uint32_t now, std::function<void(uint32_t now)> then = {});
// At the first time the explanation comes before the page (0x1408E6F90).
void open_explained(const std::shared_ptr<PlanDesk>& desk, Profile::PlanOnce what, size_t line, std::function<void(uint32_t now)> open, uint32_t now);
// The pages that the explanations are shown with, at the entry they speak about (game_plan_pages.cpp).
enum class Explained : uint8_t { support_tile, support, tactics_tile, tactics, advanced };
std::shared_ptr<PlanPage> explained_page(std::shared_ptr<PlanDesk> desk, Explained which, uint32_t now);

// The small window over the page (game_plan_message.cpp). `taken` gets the answer once the window has closed; the first one has the focus, "return" is the first one too.
void open_plan_message(const std::shared_ptr<PlanDesk>& desk, const std::string& text, std::vector<std::string> answers, std::function<void(size_t answer, uint32_t now)> taken, uint32_t now);

// The pages that choose a man (team_sheet_page.cpp).
std::shared_ptr<PlanPage> team_sheet_page(std::shared_ptr<PlanDesk> desk, uint32_t now);
struct ManChoice {
  std::string title;
  size_t topic = menu::plan_help::player_settings;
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
