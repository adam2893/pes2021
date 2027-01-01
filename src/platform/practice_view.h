// A window with the practice match (practice.h) from above: one player whom a user steers with a controller or the keyboard, and the goalkeeper before him.
// Presentation only: it draws the state of the match and passes on what the user holds. Plain on purpose, until the real match is drawn.
#pragma once
#include <string>

#include "match_view.h"

namespace pes::platform {

struct PracticeOptions {
  std::string start;      // where player and ball begin, his abilities: a file as for run_control. Its buttons are pressed when `frames` is set;
                          // in the window too if it has an opponent: the user steers him then
  std::string recording;  // the user's buttons go here, in the same form, so that --control plays them again
  std::string snapshot;   // the last picture as BMP
  bool original = false;     // drawn with the original's models (match_scene.h) instead of lines and discs; V changes between the two
  std::string mods_dir;      // for that: folder of the user's mods, or empty
  std::string ground = "st002";  // and the stadium (scene/stadium.h, ground_of)
  long frames = -1;       // no window: so many frames, then the end. For checks without a person
};
int run_practice(const std::string& data_dir, const PracticeOptions& options);

// The same window for a match of a career, until the user closes it. Returns the seconds that were played; throws std::runtime_error without a window.
double run_match_view(const std::string& data_dir, const ViewedMatch& match);
// The first picture of that window as BMP, without opening it.
void save_match_view(const std::string& data_dir, const ViewedMatch& match, const std::string& path);

}  // namespace pes::platform
