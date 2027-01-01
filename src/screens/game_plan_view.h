// The original's page "Game Plan" and its sub-pages (layout gamePlan): one frame with the club's head and a title; in it the pitch with the eleven, at its right the
// substitutes, the instructions or the words about a moving picture, and below them the tiles, a list of settings, the taken player or a question.
// Not drawn: the team spirit, its shield and the glow round the players (register UI-P26). Evidence: FINDINGS 2026-12-31 (the game plan).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "screens/player_parts.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

enum class Board : uint8_t { alone, left, right };          // where the page stands: on the day of a match the opponent's plan stands at its right

class GamePlanView {
 public:
  static constexpr size_t kBench = 12;   // rows of the right-hand list
  struct Man {
    std::string name, picture;           // the portrait's file, on the pitch only
    int position = 0, rating = 0;
    int condition = 2;                   // 0 to 4
    double stamina = 1;                  // 0 to 1
    std::optional<int> ability;          // of a role, in place of position and rating: its colour, 0 to 3
  };
  enum class Icons : uint8_t { position, condition };
  using Place = std::array<float, 2>;                       // depth 0 to 47, across 0 to 104; not whole while a man is dragged
  struct Pitch {
    std::array<Man, 11> men;                                // an empty name: nobody
    std::array<Place, 11> places{};
    std::string formation;                                  // "4-2-3-1"
    std::optional<size_t> captain;
    bool middle = false;                                    // in the middle of the page, with nothing at its right
    struct Fluid { std::string name; size_t shown = 0; bool turns = true, stacked = true; };   // which of three formations; whether another can be shown here
    std::optional<Fluid> fluid;
  };
  struct Club { uint32_t team = 0; std::string name, manager; };

  GamePlanView(ui::Library& lib, const Club& club, const std::string& title, uint32_t now, Board board = Board::alone);

  void title(const std::string& words);
  void icons(Icons i) { icons_ = i; }                       // counts from the next pitch() and bench() on
  void pitch(const Pitch& p);
  void bench(const std::vector<Man>& men);                  // the first kBench are shown
  // Below an explanation only the entry with the focus counts: it rests, waits for what he shall press, or has had it.
  enum class Guide : uint8_t { none, rests, waits, past };
  enum class Tile : uint8_t { tactics, team_sheet, players, support, data };
  void tiles(size_t focus, const std::string& words, uint32_t now, std::optional<size_t> preset = {}, bool look = false, Guide guide = Guide::none, bool fresh = false);   // fresh: the mark "New" at the first one
                                                            // preset: which one the first tile stands for, if there are several; look: the three of a plan to look at only
  // The three of "Simple Settings": the line-up, the tactics, back to the usual page.
  void simple_tiles(size_t focus, const std::string& words, uint32_t now);

  // The seven instructions in words: style, build up, zone, positioning; style, containment area, pressure.
  void instructions(const std::array<std::string, 7>& words);
  // A moving picture of the original in place of the pitch, with the words about it.
  void moving_picture(const std::string& movie, const std::string& title, const std::string& words, uint32_t now);

  static constexpr size_t kRows = 4;
  struct Row {
    enum class Kind : uint8_t { plain, choice, bar, opens };   // opens: the choice of a list of its own
    std::string name, value;
    Kind kind = Kind::plain;
    int at = 0, most = 10;                                  // of a bar
    std::optional<int> sign;                                // of an advanced instruction: attack 0 and 1, defence 2 and 3
    bool enabled = true;
    bool fixed = false;                                     // its value cannot be changed here
    bool fresh = false;                                     // the mark "New"
  };
  void rows(const std::vector<Row>& rows, const ui::ListFocus& at, uint32_t now);

  // The one with the focus, below the pitch: what he is and, where a choice would move him, what he would be.
  struct Judged {
    std::string name, picture;                              // "49 J. DOKU"
    int position = 0, rating = 0;
    std::optional<int> new_position;
    int new_rating = 0;
    double stamina = 1;
    PlayerPictures::Graph graph{};
  };
  void judged(const Judged& left, const std::optional<Judged>& right);

  // A question with two answers, or the places of the stored plans, over all below the club's head.
  void question(const std::string& text, const std::array<std::string, 2>& answers, size_t focus, uint32_t now);
  // The help, over the same place: a list, or a text from its line `first` on; gives the number of its lines.
  static constexpr size_t kHelpLines = 19;                  // that have room
  void help_list(const std::vector<std::string>& lines, size_t focus, uint32_t now);
  size_t help_text(const std::string& text, size_t first);
  // A stored plan: whose it was, and its presets with their formations; a single one stands in the middle row.
  struct Stored { std::string name; std::vector<std::array<std::string, 2>> presets; bool used = false; };
  void stored(const std::array<Stored, 3>& places, const std::string& empty, bool saving, size_t focus, uint32_t now);

  // The choosing among the men: how each is framed, the parts of the pitch that are dark, and the hand at one of them.
  enum class Frame : uint8_t { none, taken, fits };
  enum class Hand : uint8_t { no_exchange, exchange, pitch, holding, bench };   // in the original's order (0x1434A2248)
  struct Zone { int depth0, depth1, across0, across1; };    // of the pitch's 48 by 105 places, both ends in it
  struct Choosing {
    std::array<Frame, 11> pitch{};
    std::array<Frame, kBench> bench{};
    std::vector<Zone> dark;
    bool keeper = false;                                    // the goalkeeper's own place stays bright
    std::optional<Hand> hand;
    bool on_bench = false;                                  // where the hand is
    size_t at = 0;
    std::string hint;                                       // beside the hand: the confirm button and what holding it does
    size_t men = 0, first = 0;                              // of the list at the right, for its bar
  };
  void choosing(const Choosing& c, uint32_t now);

  // The places of the men that the hand can go to, for ui::next_around: the eleven, then the rows of the list.
  std::vector<ui::Box> choices(size_t rows) const;
  const ui::Box& upper() const { return upper_; }           // where a sheet over the page stands

  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;
  // Where the point of a place of the pitch lies, inside the pitch's own picture.
  std::pair<float, float> point(size_t slot, Place place) const;
  Place moved(Place from, float right, float down) const;   // by so much of the picture, kept inside the field players' part of the pitch

 private:
  void show_man(const std::string& at, size_t i, const Man& m, bool on_pitch);
  void tile_row(const std::vector<std::string>& pictures, size_t focus, const std::string& words, uint32_t now, bool presets, Guide guide = Guide::none);
  std::string upper_page(const char* movie);                // in place of all below the club's head

  void bottom(const char* movie);                           // changes what stands below; the old parts are forgotten

  Board board_;
  Icons icons_ = Icons::position;
  bool middle_ = false;                                     // where the pitch is
  float middle_x_ = 0;                                      // how far to the right of the usual place
  std::optional<ui::Scene> choosing_;                       // its dark parts lie below the men, the frames and the hand above everything
  std::array<Place, 11> places_{};
  ui::Library& lib_;
  uint32_t born_ = 0;                                       // the names' own clock begins with the page
  ui::Scene scene_;
  std::pair<float, float> moving_;                          // where the moving pictures stand, from there
  ui::Box pitch_, field_, keeper_, window_, upper_;                          // of the layout: the picture, the part of it for the players, the goalkeeper's point, the page, where a sheet over it stands
};

// The four pages about the man with the focus, over the whole page ("Player Details"); beside him the taken one.
struct PlanDetails {
  static constexpr size_t kPages = 4;
  struct Facts { std::string role, age, height, weight, style; PlayerPictures::Foot foot = PlayerPictures::Foot::right; std::array<int, 13> pitch{}; std::array<int, 3> inspires{}; bool style_active = true; };
  struct Ability { std::string value; int good = 0; };
  struct Man {
    GamePlanView::Judged judged;
    Facts facts;                                            // page 0
    std::vector<Ability> abilities;                         // pages 1 and 2, as the names of the rows
    std::vector<std::string> skills, styles;                // page 3: up to 10 and 5
  };
  std::string title;
  size_t page = 0;
  Man left;
  std::optional<Man> right;
  std::vector<std::string> names;                           // of the abilities on this page
  std::array<std::string, 3> inspires;                      // page 0: what a player can inspire the others to do
};
ui::Scene plan_details(ui::Library& lib, const PlanDetails& d, Board board = Board::alone);

// The positions a man can be given at his place, over the page: one or two rows.
class PositionMenuView {
 public:
  struct Row { int position = 0; std::string name; int rating = 0; };
  PositionMenuView(ui::Library& lib, const ui::Box& over, const std::string& name, std::vector<Row> rows, size_t focus, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  std::vector<Row> rows_;
  size_t focus_;
  ui::Scene scene_;
};

// The small window over a page of the plan, with one answer or two beside each other. The left one has the focus at first.
class PlanMessageView {
 public:
  PlanMessageView(ui::Library& lib, const std::string& text, std::vector<std::string> answers, uint32_t now, Board board);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }
  size_t answers() const { return answers_.size(); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return ui::put(scene_.draw(now, report), at_); }

 private:
  void show(uint32_t now);
  std::vector<std::string> answers_;
  size_t focus_ = 0;
  ui::Scene scene_;
  ui::Place at_;
};

// The explanation over the page: all is dark but the part it speaks about, the words stand in the dark.
class PlanTutorialView {
 public:
  PlanTutorialView(ui::Library& lib, Board board);
  enum class Bright : uint8_t { below, pitch_and_below, nothing, moving_picture_and_below };
  void show(const std::string& words, std::optional<Bright> bright);   // none: as before
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return ui::put(scene_.draw(now, report), at_); }

 private:
  ui::Library& lib_;
  ui::Scene scene_;
  ui::Place at_;
};

}  // namespace pes::screens
