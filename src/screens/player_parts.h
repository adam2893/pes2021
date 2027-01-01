// What several of the original's pages show of a player in the same way, by parts of the same names: the box of his position, his foot, his graph and the pitch
// of his positions, the numbers of his abilities, his mastery of the positions, his personality and his impact on the club. `at`: the part they stand in.
// Evidence: FINDINGS 2026-12-29 (the squad list).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/scene.h"

namespace pes::screens {

// The word in the coloured box, by its position from the goal to the front: GK, CB, LB, RB, DMF, CMF, LMF, RMF, AMF, LWF, RWF, SS, CF. None: "---".
void position_icon(ui::Scene& s, const std::string& part, std::optional<int> position);

struct PlayerPictures {
  using Graph = std::array<double, 6>;                         // shooting, passing, strength, defending, speed, dribbling, each 0 to 1
  enum class Foot : uint8_t { right, left, both };
  int position = 0;                                            // see position_icon
  Foot foot = Foot::right;
  Graph graph{};
  std::optional<Graph> other;                                  // of the player he is compared with
  std::array<int, 13> pitch{};                                 // by position: 0 cannot play there, 1, 2
};
void player_pictures(ui::Scene& s, const std::string& at, const PlayerPictures& f);
// The graph alone, in the movie at `main`.
void player_graph(ui::Scene& s, const std::string& main, const PlayerPictures::Graph& values, const std::optional<PlayerPictures::Graph>& other);

// His foot and the positions he plays, each in the movie at `main`.
void player_foot(ui::Scene& s, const std::string& main, PlayerPictures::Foot foot);
void player_pitch(ui::Scene& s, const std::string& main, const std::array<int, 13>& positions);

struct Inspire { std::string what; int stars = 0; };
void inspire(ui::Scene& s, const std::string& words, const std::string& stars, const Inspire& i);

void ability_number(ui::Scene& s, const std::string& part, const std::string& value, int good);   // good: the colour behind it, 0 to 3

struct Mastery { std::string rank; ui::Colour colour; double part = 0; };                           // how well he plays a position
void mastery(ui::Scene& s, const std::string& at, int position, const Mastery& m);

struct Scale { std::string left, right; double at = 0.5; };                                         // of his personality; 0: wholly the left word, 1: the right one
void personality(ui::Scene& s, const std::string& at, const Scale& p);

void impact(ui::Scene& s, const std::string& at, double value);                                     // 0 to 1

// The course of his rating over the years, at every half year. A rating is a hundredth of what is shown; 0: nothing there.
struct Development {
  std::array<int, 3> ages{};                                                                        // below the graph
  int now = 0;                                                                                      // the number at the end of the curve so far
  float within = 0;                                                                                 // how much of the present half year has passed
  std::vector<float> actual, expected, training;                                                    // the curves; expected, training: empty if not shown
  std::string training_words;                                                                       // what the last curve is called
};
// graph: the part of the three curves and their base; words: the parts of the explanations but for their numbers.
void development(ui::Scene& s, const std::string& graph, const std::string& words, const Development& d);

}  // namespace pes::screens
