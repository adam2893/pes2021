// What a man who goes for the ball (get_ball.h) keeps from frame to frame. Part of the match state: plain values, no padding.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "match/ball_path.h"

namespace pes::match {

// What the others can read of a man who goes for the ball. The numbers are the original's (object +108); the names are probable.
enum class GetBallKind : int32_t { runs = 0, steps_aside = 1, contests = 5, comes_to_a_stop = 7, turns_to_it = 8, none = 9 };

// A value that goes to another one by steps of a frame. 0x140934E10
struct Stepped {
  float now = 0, by = 0, to = 0;
  void step() {
    if (by == 0.0f) now = to;
    else if (std::fabs(by) <= std::fabs(now - to)) now -= by;
    else now = to, by = 0.0f;
  }
};

struct GetBallMemory {
  static constexpr Vec3 kNowhere{0.0f, -1.0f, 0.0f};
  struct Route {
    int32_t pace = 4, watches = false;
    Vec3 look = kNowhere, second = kNowhere;
    int32_t frames = 0, active = false;
  };
  struct Plan {                              // how he runs to a place
    int32_t pace = 0, watches = false;
    Vec3 place, made_for, then;              // where he stands when he plays the ball; where the ball is then; and where he comes to with it
    int32_t kind = 7, frame = -1;            // the action with which he plays the ball there, and how long after its beginning
  };
  struct Run : Route {
    Plan plan;
    int32_t settled = false;                 // +52: the plan does not quite fit, and he keeps to it
    int32_t lets_pass = false;               // +1470: the ball overtakes him
    int32_t cuts = false;                    // +1471: he goes to a place a little further on,
    Vec3 cut_to, place;                      // +1476: this one; +1488
    int32_t frame = 0;                       // +1500: of the place he goes to
    int32_t beside = false;                  // +1504: he leaves the ball's way to one side
    int32_t watched = 0;                     // +1508: frames in which he kept to the plan
    int32_t renews = false;                  // +1512
    int32_t has_speed = false; float speed = 0;      // +1513, +1516, km/h: that of the ball
    int32_t has_steps = false; Stepped steps;        // +1520, +1524: he slows down little by little
    int32_t turns_to_way = false, for_way = false;   // +1537, +1538: the ball runs the way he wants to go
    int32_t free = true, at_leisure = false;         // +1539, +1540
  } run;
  struct Stop : Route {
    int32_t lets_go = false, comes_to_stop = false, turns = false;   // +1416, +1417, +1419
    Vec3 offset;                             // +1420
    float way = 0;                           // +1432
    int32_t slows = false;                   // +1436
  } stop;
  struct Aside : Route {
    int32_t mode = 2;                        // +1416
    int32_t has_time = false;                // +1420: the ball is long on its way to him
  } aside;
  struct Opponent : Route {
    int32_t closes = true;                   // +1416: he can be there before him
    int32_t fastest = 4;                     // +1428
    int32_t seen_in = 0;                     // +1436: frame of the match
    Vec3 seen;                               // +1440: where he meant to go then
    std::array<int32_t, 2> to_stand{};       // frames until he would stand there, at the paces 3 and 4
  } opponent;

  struct Situation {
    Vec3 place, offset;                      // where he means to play the ball, and how far beside it he goes
    int32_t how = 0, state = 0, whom = kNoPlayer;
    Vec3 newest;                             // BoardPlayer::newest_meeting of this frame
    int32_t to_pass = 0, newest_frames = 0;  // until the ball is there, and until he is
    Vec3 nearest;                            // the point of its way next to him
    int32_t nearest_frame = 0;
    int32_t other_frames = 0, other = kNoPlayer;     // the first of the other side: when, and who
    int32_t frame = 0;                       // of `place`
    int32_t leaves = -1;                     // in which the ball leaves the pitch; -1: it stays in
    float since = 0;                         // seconds since the last touch
    int32_t turned_away = false, by_wish = false;    // +96, +97
  } at;

  enum class State : int32_t { fresh = 0, settled = 1, contest = 2 };
  enum class Wish : int32_t { none = 0, behind = 1, along = 2, towards = 3 };   // how he gets the ball the way he wants to go with it (the names are guesses)
  State state = State::fresh;
  int32_t whom = kNoPlayer;
  int32_t frames = 0, wished = 0;            // in this state; with a way that he wants to go
  Vec3 settled;
  int32_t own_through = false;               // +10933: the last touch was a through ball of his side
  int32_t turned_away = false;               // +10934
  int32_t other_frames = 0, other = kNoPlayer;       // the first of the other side: when, and who
  int32_t touched = 0, lands_in = 0;         // frame of the last touch, and after how many the ball is down
  int32_t near_goal = false;                 // +10952: he is not alone with it before a goal
  Vec3 wish_place;
  float wish_way = -1;
  int32_t no_wish = 0;                       // frames without a way that he wants to go
  int32_t stays_in = -1;                     // frames from the touch until the ball leaves the pitch
  int32_t renews_in = -1;
  int32_t wished_way = 0;                    // frames in a row with one
  int32_t had_none = false, flag_10989 = false;
  Vec3 newest;
  Wish wish = Wish::none;

  // What he goes by; a route leaves what it does not say.
  struct Order {
    int32_t stands = true, free = true, watches = false, pace = 3;
    float speed = 16;                        // km/h
    Vec3 target, look, second;
  } order;
  int32_t begun = false, contests = false, contested = kNoPlayer;
  GetBallKind kind = GetBallKind::none;
  Vec3 meets;                                // +11132: where the ball is when he gets it
};
static_assert(sizeof(GetBallMemory) % 4 == 0);

}  // namespace pes::match
