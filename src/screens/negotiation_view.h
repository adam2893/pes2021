// The original's page of players in negotiation (layout negotiation): the list at the left, and at the right the pages about the focused one: what is offered
// for him, what he is offered, and who he is.
// Evidence: FINDINGS 2026-12-30 (negotiations, the list).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "screens/player_panel_view.h"
#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

struct NegotiationRow {
  enum class Mark : uint8_t { none, in, out, both };            // he may come, he may go
  std::string name;
  int position = 0;
  std::string rating;
  Mark mark = Mark::none;
  bool fresh = false;                                           // the dot of what the user has not seen
};

// An offer, beside what holds now.
struct NegotiationOffer {
  enum class Kind : uint8_t { buying, contract, selling };
  struct Sum { std::string text, difference; };                 // difference: against the round before, "" = not shown
  struct Line { std::string name, value; };
  Kind kind = Kind::selling;
  std::string with, picture;                                    // the club and its emblem ("" without one), or the player and his portrait
  std::string status;
  Sum fee, salary;                                              // the fee not of a contract, the salary not of a sale
  std::string value, held_salary;                               // his market value, his salary now; as above
  std::string salary_name, held_salary_name;
  std::vector<Line> details, held;                              // from the top
  std::string comment;                                          // the sports director's; not of a contract
};

struct NegotiationPlayer {
  struct Club { std::string name, emblem; };
  PlayerFacts facts;                                            // the pictures, rating, nationality, playing style and inspires count
  std::string role, matches, grade, goals, assists;
  std::array<Club, 4> in_contact;
  std::array<bool, 4> policy{};                                 // on the transfer list, on the loan list, open to high offers, all refused
};

struct NegotiationAbilities { std::vector<PlayerRows::Row> rows; };   // up to 34, `ability` and `value`
struct NegotiationSkills {
  PlayerPositions positions;
  std::array<std::string, 10> skills;
  std::array<std::string, 5> styles;
};

struct NegotiationRole { PlayerRole role; Development development; };

using NegotiationPage = std::variant<NegotiationOffer, NegotiationPlayer, NegotiationAbilities, NegotiationSkills, NegotiationRole>;

class NegotiationView {
 public:
  static constexpr size_t kRows = 17;                           // on a page
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  NegotiationView(ui::Library& lib, uint32_t now);

  void rows(std::vector<NegotiationRow> rows, size_t focus, uint32_t now);
  bool move(ui::Step step, uint32_t now);                       // whether another row has the focus; the one it leaves has been seen
  size_t focus() const { return at_.focus; }
  void page(const NegotiationPage& content, std::string title, size_t number, size_t pages);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  void show(uint32_t now);
  void fill(const NegotiationOffer& o);
  void fill(const NegotiationPlayer& p);
  void fill(const NegotiationAbilities& a);
  void fill(const NegotiationSkills& s);
  void fill(const NegotiationRole& n);
  std::string text(uint32_t n) const { return std::string(lib_.text(n).value_or("")); }

  ui::Library& lib_;
  std::vector<NegotiationRow> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
