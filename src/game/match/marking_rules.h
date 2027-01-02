// The steps and questions of marking.h, one by one, for marking.cpp, for mark_place.cpp and for the comparison with the original's own functions (marking_port.cpp).
// Men of this team and opponents are counted from 0 to 10; whoever is counted from 0 to 21 is called a player.
#pragma once

#include <array>
#include <cstdint>

#include "match/marking.h"

namespace pes::match {

struct Marking {
  Marking(const MarkSight& sight, MarkMemory& memory);

  // The steps in their order. What they go on with is below.
  void say_who_was_whose();                  // the first part of 0x140534A20
  void find_out_who_can();                   // 0x140531490
  void give_fixed();                         // 0x140531810
  void step_between();                       // 0x140531E00
  void measure_line();                       // 0x140531260
  void list_opponents();                     // 0x1405325E0
  void give_chosen();                        // 0x14052F4F0
  void keep();                               // 0x14052F720
  void find();                               // 0x140532F70
  void settle();                             // the end of 0x1405346E0

  bool after_corner(int opponent) const { return s.others[i(opponent)].after_corner; }
  bool is_ball_man(int32_t player) const;    // 0x14052C440
  bool busy(int32_t player) const;           // 0x140529D30
  bool ball_is_sent() const;                 // 0x14052A700
  float open_angle(const Vec3& from, const Vec3& opponent) const;   // 0x140526430: by how much the way from the opponent to the goal passes this man
  float advance_limit() const;               // 0x14062ACF0
  bool left_out(int opponent) const;         // 0x140528070
  float danger(int opponent) const;          // 0x140529490, 0x1405296B0
  bool left_offside(int opponent, const Vec3& soon) const;   // 0x14052D350
  bool is_free(int opponent, const Vec3& soon) const;        // 0x14052BDA0
  float radius(int opponent) const;          // 0x140529330
  bool runs(int opponent) const;             // 0x1405A4830
  float reach(int man, int opponent) const;  // 0x140533BC0
  bool allowed(int opponent, int man) const; // 0x140527E10
  bool takes_over(int from, int man, int opponent, int best) const;   // 0x140526890; best: 255 for nobody
  bool alone(int except, int opponent) const;                // 0x140622490; except: 255 for nobody
  int helper(int man, int opponent, bool has_to_follow, bool always) const;   // 0x140527140
  bool crosses(int man, int opponent, int other) const;      // 0x14052A080
  bool in_way(int man, int opponent, int other) const;       // 0x1405276C0
  bool may_follow(int opponent, int man, bool always) const; // 0x140528380
  bool better(int man, int other, int opponent) const;       // 0x14052A820
  bool hands_over(int man, int opponent, int next) const;    // 0x14052EAB0
  bool covers_box(int man, int opponent) const;              // 0x14052C2A0
  bool nearer(int man, int a, int b) const;  // 0x14052DD90
  bool outruns(int man, int a, int b) const; // 0x14052E310

  static constexpr int kNone = kNobodyInShape;
  const MarkSight& s;
  const WalkSight& w;
  const ShapeSight& t;
  const TeamShape& shape;
  const MarkTuning& g;
  MarkMemory& m;
  const float up;

  std::array<int, kShapeMen> sorted{};       // the opponents, the nearest to the goal first
  std::array<int, kShapeMen> before{}, old{};             // who looked after an opponent in the frame before, and whom a man did; 255: nobody
  std::array<int, kShapeMen> owner{}, owns{};             // and now
  std::array<bool, kShapeMen> can{}, fixed{};
  std::array<int, kShapeMen> list{}, candidate{};         // the opponents who need somebody, and who of the men may be it
  int listed = 0;
  float line = 0;                            // where the defence stands on average, on the pitch,
  int line_men = 0;                          // and how many of it do
  mutable std::array<std::array<std::array<int8_t, kShapeMen>, kShapeMen>, kShapeMen> helps{};    // what helper() has found out: -1 not asked yet

 protected:
  static constexpr size_t i(int n) { return static_cast<size_t>(n); }
  int32_t mine(int man) const { return t.player(man); }
  int32_t his(int opponent) const { return opponent + kShapeMen * (1 - t.side); }
  int32_t ball_man() const { return is_player(t.holder) ? t.holder : t.other_nearest; }   // 255: nobody has it, and nobody of the others goes for it
  static bool is_player(int32_t p) { return p >= 0 && p < kPlayersOnPitch; }
  const Vec3& place(int32_t player) const { return w.place(player); }
  const Vec3& step(int32_t player) const { return w.on_pitch(player).velocity; }
  Vec3 soon(int32_t player, int32_t frames) const { return plus(place(player), static_cast<float>(frames), step(player)); }
  const Neighbour& near(int opponent, int n) const { return w.pitch->near[i(his(opponent))][i(t.side)][i(n)]; }
  int32_t row(int man) const { return shape.seats[0][i(man)].row; }
  Role role(int man) const { return shape.roles[i(man)]; }
  const RowPlace& defence() const { return shape.rows[0][0]; }
  int first_marker(int opponent) const;      // who looked after him in the frame before; 255: nobody
  bool follows_forward(int man) const;       // by his role he is no defender, or he has been sent forward
  bool steered(int man) const { return t.men[i(man)].steered; }
  bool all_forward() const { return t.told(13) || t.attack_level >= 3; }
  float limit_line() const { return t.own_lines().offside; }
  int32_t knows(int a, int b) const { return (s.men[i(a)].knows_plan + s.men[i(b)].knows_plan) >> 1; }
  float their_way() const { return w.home_way(); }
  bool pressing(int man, bool at_ball) const { return s.men[i(man)].presses != 0 && (s.men[i(man)].presses != 5 || !at_ball); }
  void give(int opponent, int man) { owner[i(opponent)] = man, owns[i(man)] = opponent; }
};

}  // namespace pes::match
