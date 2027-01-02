// A window with one player of the original on a pitch of the original, moving by the original's clips (stage G1, docs/gfx/plan.md). For looking at models,
// clothes and clips; the match has its own view. What is not the original's in the picture is listed in docs/s1b-obligations.md section 10 (PH-G1 to PH-G4).
#pragma once
#include <string>

namespace pes::platform {

struct PlayerView {
  std::string mods;      // folder of the mods, or empty
  std::string clip;      // name of the first clip, or empty
  std::string ground = "st048";  // the stadium (scene/stadium.h, ground_of); st048 has no stands
  std::string snapshot;  // the last picture as BMP
  int camera = 0;        // 0 to 3: beside him, before him, his face, as television shows a match
  long frames = -1;      // no window: so many pictures of 1/60 second, then the end, and how long they took
};
int run_player_view(const std::string& data_dir, const PlayerView& options);

}  // namespace pes::platform
