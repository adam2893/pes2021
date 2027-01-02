// What a man reads who goes at the opponent with the ball, to press or to delay him, and the questions that both kinds of work ask: whom he goes at, and by which way he comes.
// Source: PES2021.exe 1.01.00, 0x1409634B0 (whom), 0x140697970 (a bend that helps somebody else who presses), 0x140965E20 and 0x140962F50 (a bend to the place where he meets him; the two are the same
// but for their addresses). The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (delay_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/first_defender.h"
#include "match/press.h"

namespace pes::match {

struct CoverTuning;

struct CloserSight {
  const DefenderSight* defenders = nullptr;
  const BallPath* path = nullptr;
  const PressConstants* pressing = nullptr;
  const CoverTuning* covering = nullptr;
  struct Player {
    float sends_to = 0;                      // ActionState +284: the way his action sends him or the ball (probable)
    bool bends = false;                      // the way he is on was laid with a bend (PlayerData +0; the name is a guess)
    int32_t way_pace = 0;                    // of the way he is on (0x140A75BE0)
    int32_t aggression = 40;                 // ability 31
    int32_t speed = 40;                      // ability 39
    bool steered = false;                    // by a user
    bool waited_for = false, flag_3 = false; // as MarkerOther's
    bool has_style_0 = false;                // ShapeMan::has_style(0)
    int32_t style = 8;                       // in which he stands or goes now (PlayerData +1544): MoveOrder::style
  };
  std::array<Player, kPlayersOnPitch> players;
  std::array<Vec3, kPlayersOnPitch> looks_at;  // what each of them watches (PlayerData +1516)
  std::array<int32_t, kShapeMen> shuts_out = nobody();   // +1568: to whom of the others each man is to close the way
  std::array<int32_t, kShapeMen> plays_at = nobody();    // ActB +80 (open)
  std::array<float, 4> round_ways{};         // +42332: by which way each of DefenderSight::round_ball comes
  bool closes_round = false;                 // +241, +46866 or +46869: they take their places round him
  int32_t last_toucher = kNobodyInShape;     // the last one who touched the ball, also when it has met a post or the net since (0x140A3E880)
  bool keeper_claims = false;                // KeeperPlay::claims of his side
  int32_t user_help = kNobodyInShape;        // how much help a user who plays this side has; 255: nobody does (0x140A55D40)
  float ball_way = 0;                        // degrees (ball +10564)
  std::array<int32_t, 3> nearest_others{kNobodyInShape, kNobodyInShape, kNobodyInShape};   // of the others to where the ball is expected (kept +149260)

  std::array<Vec3, kShapeMen> next_places{};   // ManOrders::next_place, with ShapeMan::next_task
  int32_t closed_side = 3;                   // +1772: which side of the pitch the team closes, 0 or 1; 3: neither (the name is a guess)
  bool ball_deep = false;                    // the ball is so far in the own half that the board counts it there (kept +104 is 2)

  const MarkSight& marks() const { return *defenders->marks; }
  const WalkSight& around() const { return *marks().around; }
  const ShapeSight& team() const { return *around().team; }
  bool helped(int32_t most) const { return user_help <= most; }

 private:
  static constexpr std::array<int32_t, kShapeMen> nobody() {
    std::array<int32_t, kShapeMen> none{};
    none.fill(kNobodyInShape);
    return none;
  }
};

// How a man goes who looks after somebody of the others, or goes at the ball.
struct CloserOrder {
  Vec3 target;
  int32_t corners = 0;                       // WayWish::corners
  std::array<Vec3, 3> corner;
  bool bends = false;                        // CloserSight::Player::bends
  bool early = false;                        // MoveOrder::early_turn
  int32_t pace = 3, action = 3;              // as WalkOrder
  int32_t style = 0;                         // MoveOrder::style
  Vec3 looks_at;
};

// 255: nobody
int32_t whom_to_close(const CloserSight& sight);
// What the shared rules of press.h and closing_in.h need of the two.
PressSituation closing_situation(const CloserSight& sight, int man, int32_t other);
// Too tired to go at the ball as he should. 0x1405BE1B0
bool is_tired(const CloserSight& sight, int man);
// Where he goes now: the next point of the way he is on, or its end. 0x140A75720
Vec3 next_on_way(const Walker& he);
// Where he will be on that way after so many frames, if he starts at `from` and goes on with so many metres a frame. 0x140A75740
Vec3 along_way(const Walker& he, const Vec3& from, int32_t frames, float metres, float rate);
// The corner of his way, if it has one.
std::optional<Vec3> corner_for_presser(const CloserSight& sight, int man, const Vec3& target);
std::optional<Vec3> corner_to_meet(const CloserSight& sight, int man, const Vec3& target);
// Where a man looks while his team has not got the ball: at the ball, or already at the place of the next play. 0x140515610, without what a team with the ball and goalkeepers at restarts do
Vec3 looks_without_ball(const CloserSight& sight, int man);

}  // namespace pes::match
