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

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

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
  struct Pitch {
    std::array<Man, 11> men;                                // an empty name: nobody
    std::array<std::array<uint8_t, 2>, 11> places{};        // depth 0 to 47, across 0 to 104
    std::string formation;                                  // "4-2-3-1"
    std::optional<size_t> captain;
    bool middle = false;                                    // in the middle of the page, with nothing at its right
  };
  struct Club { uint32_t team = 0; std::string name, manager; };

  GamePlanView(ui::Library& lib, const Club& club, const std::string& title, uint32_t now);

  void icons(Icons i) { icons_ = i; }                       // counts from the next pitch() and bench() on
  void pitch(const Pitch& p);
  void bench(const std::vector<Man>& men);                  // the first kBench are shown
  enum class Tile : uint8_t { tactics, team_sheet, players, support, data };
  void tiles(size_t focus, const std::string& words, uint32_t now);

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
  };
  void rows(const std::vector<Row>& rows, const ui::ListFocus& at, uint32_t now);

  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }
  // Where the point of a place of the pitch lies, inside the pitch's own picture.
  std::pair<float, float> point(size_t slot, std::array<uint8_t, 2> place) const;

 private:
  void show_man(const std::string& at, size_t i, const Man& m, bool on_pitch);

  void bottom(const char* movie);                           // changes what stands below; the old parts are forgotten

  Icons icons_ = Icons::position;
  uint32_t born_ = 0;                                       // the names' own clock begins with the page
  ui::Scene scene_;
  ui::Box pitch_, field_, keeper_;                          // of the layout: the picture, the part of it for the players, the goalkeeper's point
};

}  // namespace pes::screens
