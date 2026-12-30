// A window with the practice match (practice.h) from above: one player whom a user steers with a controller or the keyboard, and the goalkeeper before him.
// Presentation only: it draws the state of the match and passes on what the user holds. Plain on purpose, until the real match is drawn.
#pragma once
#include <string>

namespace pes::platform {

struct PracticeOptions {
  std::string start;      // where player and ball begin, his abilities: a file as for run_control. Its buttons are pressed when `frames` is set
  std::string recording;  // the user's buttons go here, in the same form, so that --control plays them again
  std::string snapshot;   // the last picture as BMP
  long frames = -1;       // no window: so many frames, then the end. For checks without a person
};
int run_practice(const std::string& data_dir, const PracticeOptions& options);

}  // namespace pes::platform
