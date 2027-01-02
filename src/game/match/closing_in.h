// What pressing and delaying have in common: where the ball will be that he goes for, and on which side of the opponent he comes.
// Source: PES2021.exe 1.01.00, 0x140639100, 0x140638FB0 and 0x1406378F0.
#pragma once

#include "match/pitch_math.h"
#include "match/press.h"

namespace pes::match {

struct ClosingIn {
  const PressSituation& s;
  const PressBody &own = s.own, &other = s.other;
  const Vec3 &place = own.place, &his = other.place;

  float side() const { return static_cast<float>(s.side); }
  float attack_way() const { return s.side > 0 ? 90.0f : 270.0f; }
  static float length(const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); }
  float speed(const PressBody& who) const { return length(step_if_moves(who.step, who.gait, s.rate)); }   // metres in a frame
  Vec3 ball(int32_t frames = 0) const { return s.ball.point(frames).position; }
  int32_t sixth() const { return static_cast<int32_t>(static_cast<uint32_t>(s.rate) / 6); }

  float his_way() const;                     // the way he is going to take with the ball. 0x140638FB0
  Vec3 where_held_ball_goes() const;         // the second part of 0x140639100: the other one has it
  Vec3 where_ball_goes() const;              // 0x140639100
  // He does not go straight at the ball but a little to one side, between the opponent and where that one wants to go. Moves `target` and gives the side, 1 or -1; 0: he goes straight.
  // `kept_side`: what it was in the frame before. 0x1406378F0
  float beside(Vec3& target, float kept_side, bool delays) const;

 private:
  bool on_his_way(float share_above, float share_below) const;
};

}  // namespace pes::match
