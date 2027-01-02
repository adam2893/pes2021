// The match as a scene (engine/scene/scene.h): the bodies, clothes, ball, goals and pitch of the original where the match engine has them. It reads the state of
// the match and never changes it. Not the original's: who plays and wears what, the cameras, and nets and flags that hang still (PH-G4 to PH-G6).
#pragma once
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "match/match_interface.h"
#include "practice.h"
#include "scene/faces.h"
#include "scene/gestures.h"
#include "scene/hands.h"
#include "scene/player.h"
#include "scene/television_camera.h"

namespace pes::platform {

// Whom the picture shows, and where. Nothing of it reaches the rules of the match.
struct Lineup {
  struct Man { uint32_t id = 0; int shirt = 0; std::string name; };   // number in Player.bin; 0: nobody
  struct Side { uint32_t team = 0; std::array<Man, kShapeMen> men; int strip = 0; };  // number in Team.bin; the men by their places, the goalkeeper first; 0 the first kit, 1 the second, ...
  std::array<Side, 2> sides;
  std::string ground = "st002";   // which stadium, and when (scene/stadium.h, ground_of)
  int ball = 0;                   // number in Ball.bin, which is also that of its folder (49 of 49)
};
// From what a career or the menus hand over. `man`: shirt and name of a player of a side, which a setup does not carry.
// Without a choice everybody wears the first kit of his club. Goalkeepers have no choice in the setup.
Lineup lineup_of(const Setup& setup, const std::function<Lineup::Man(size_t side, const SetupPlayer&)>& man);

class MatchScene {
 public:
  // `mods_dir`: folder of the user's mods, or empty. Throws std::runtime_error when a file of the game is missing.
  // `ground`: which stadium, and when (scene/stadium.h, ground_of).
  explicit MatchScene(const std::string& data_dir, const std::string& mods_dir = {}, const std::string& ground = "st002");   // two clubs of ours, PH-G4
  MatchScene(const std::string& data_dir, const std::string& mods_dir, const Lineup& lineup);
  MatchScene(const MatchScene&) = delete;
  MatchScene& operator=(const MatchScene&) = delete;

  // The match as it stands. `near`: from the side of the ball instead of from the stand.
  const scene::Scene& of(const Practice& practice, bool near);
  const scene::Scene& scene() const { return scene_; }
  const scene::Rig& rig() const { return *rig_; }
  const scene::Instance& ball() const { return scene_.instances[ball_]; }
  // Where the bones of a player are in the last scene; nullptr for one who does not play.
  const std::vector<scene::Affine>* bones_of(int player) const;
  const scene::Point& head_of(int player) const { return heads_.at(size_t(player)); }

 private:
  MatchScene(const std::string& data_dir, const std::string& mods_dir, const Lineup* lineup, const std::string& ground);
  void follow_hands_and_face(const Practice& practice, size_t player, std::vector<scene::Affine>& bones);
  void look_at(const Practice& practice, bool near);

  vfs::Vfs files_;
  scene::Assets assets_;
  std::unique_ptr<const scene::Rig> rig_;
  std::unique_ptr<const scene::Hands> hands_;
  std::unique_ptr<const scene::Faces> faces_;
  std::unique_ptr<const scene::Sequences> sequences_;
  std::array<std::shared_ptr<const scene::Model>, kPlayers> players_;
  std::array<scene::Figure, kPlayers> figures_;
  std::array<scene::FaceShape, kPlayers> shapes_;
  scene::Scene scene_;
  size_t ball_ = 0, first_player_ = 0;   // instances
  std::array<size_t, kPlayers> instance_{};  // of each player in the last scene; 0: none
  std::array<scene::Point, kPlayers> heads_{};
  std::array<scene::Gestures, kPlayers> gestures_{};
  std::array<scene::Blink, kPlayers> blinks_{};
  uint32_t frame_ = 0, frames_passed_ = 0;   // of the match, at the last scene and since the one before
  scene::TelevisionCamera television_;
  uint32_t in_play_ = 0;                     // frames since the ball came into play
  bool was_near_ = false, was_out_ = false;
};

}  // namespace pes::platform
