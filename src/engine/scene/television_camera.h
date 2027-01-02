// The original's camera "Stadium", which offline matches begin with: a stand behind the near touchline that turns after the play, keeps the ball and the players who matter in the picture and
// draws back when they spread. Read from the program (0x1408A5B60, 0x1408A4730, 0x1408A6B40; docs/gfx/plan.md, G8). It sees only what it is given and changes nothing.
#pragma once
#include <array>
#include <cstdint>

#include "scene/scene.h"

namespace pes::scene {

class TelevisionCamera {
 public:
  static constexpr int kMen = 22, kSide = 11;  // the goalkeeper first on each side
  struct Play {
    struct Man { bool there = false; Point at; };
    Point ball, ball_step;      // where it is, and how far it goes in one frame
    std::array<Man, kMen> men;
    int side = -1;              // 0 or 1: who had the ball last; -1: nobody yet
    bool keeper_holds = false;  // the goalkeeper of that side, in his hands
    float attacks = 1;          // where side 0 attacks: 1 or -1
    float half_length = 52.5f, half_width = 34, area_x = 36, area_half_width = 20.16f;  // of the pitch, and where its penalty areas begin
    uint32_t frames = 0;        // since play began or began again
  };
  // The three settings of the camera's page, 0 to 10, as they are in a fresh system file.
  struct Settings { int zoom = 2, height = 3, angle = 6; };
  TelevisionCamera() : TelevisionCamera(Settings{}) {}
  explicit TelevisionCamera(const Settings& settings);

  // One frame of the match (54 a second). The first one, and one after jump(), goes to its place at once.
  const Camera& follow(const Play& play);
  void jump() { at_once_ = true; }
  const Camera& camera() const { return camera_; }

 private:
  struct Ground { float x = 0, z = 0; };
  struct Wish { Point at; float widest = 1.6f; };
  Wish wish(const Play& play);
  float zoom_for(const Play& play, const Wish& wish) const;
  Ground step(const Play& play, Ground to, const Ground& reach, float side, float nearest, float farthest);

  float back_, high_, turns_with_, farthest_, sideways_, deep_;   // where it stands, how far it goes along, and how far it looks
  Camera camera_;
  bool at_once_ = true;
  Point at_;                                // looked at
  Ground wanted_, wanted_speed_, speed_;    // wanted in the frame before, and the speeds of that and of the camera
  float zoom_ = 1, zoom_speed_ = 0;
  std::array<Ground, 2> of_side_{};         // the last wish for the play of each side
  int last_side_ = -1;
  float since_ = 0;                         // frames since the other side had the ball
};

}  // namespace pes::scene
