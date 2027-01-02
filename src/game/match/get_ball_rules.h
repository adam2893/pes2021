// The questions that all parts of "get the ball" ask of the ball's way and of the man himself. Only for the files get_ball*.cpp.
// Source and fidelity: get_ball.h; each one names its function.
#pragma once

#include <algorithm>
#include <cmath>

#include "match/ball_meeting.h"
#include "match/get_ball.h"
#include "match/next_play.h"
#include "match/pitch_math.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match::getting {

inline constexpr int32_t kLast = BallPath::kPoints - 1;
inline constexpr int32_t kAcross = 5, kTrap = 7;                                      // kinds of action
using namespace ball_height;
constexpr bool is_pass(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
constexpr bool stands_or_goes(int32_t action) { return action == 0 || action == 2 || action == 3; }   // 0x140A6E1E0
inline float off(float a, float b) { return std::fabs(math::turn(a, b)); }

// When he can be at a place of the ball's way, and until when the ball is good to play. 0x140946620, 0x1409469B0
struct Window {
  int32_t first = 0, last = 0;
  bool cut = false;              // the ball leaves the pitch before
};

struct Getting {
  const GetBallSight& s;
  GetBallMemory& m;
  GetBallQuestions& ask;

  const MatchBoard& board() const { return s.board; }
  const BallPath& ball() const { return s.board.ball; }
  const BoardPlayer& of(int32_t player) const { return s.board.players[static_cast<size_t>(player)]; }
  const GetBallSight::Man& man(int32_t player) const { return s.men[static_cast<size_t>(player)]; }
  const BoardPlayer& he() const { return of(s.player); }
  const PitchMeasures& pitch() const { return s.board.pitch; }
  float rate() const { return s.board.rate; }
  int32_t frames(float seconds) const { return static_cast<int32_t>(rate() * seconds); }
  const Vec3& point(int32_t n) const { return ball().point(n).position; }
  Vec3 step(int32_t n) const { return ball().step(n, rate()); }
  float speed(int32_t n) const { return kmh_from(level(step(n), {}), rate()); }        // 0x140A57650
  bool slower(int32_t n, float kmh) const { return square(per_frame(kmh, rate())) > level_squared(step(n), {}); }
  float moves_to() const { return math::direction_degrees(he().expected); }              // 0x140458740
  int32_t own_side() const { return side_of(s.player); }
  bool in_play() const { return board().phase == 1; }

  int32_t soonest() const { return TrapRules::soonest(*s.runner, rate()); }               // 0x1406B3D60 for a trap,
  int32_t soonest_of(int32_t action) const { return action == kTrap ? soonest() : frames_of(20.0f, rate()); }   // and for a kick (0x14071CA90)
  float top_speed() const { return highest_pace(*s.runner) * 28.0f; }
  int32_t first_other() const { return board().others_of(s.player)[0].player; }
  bool has_wish() const { return wanted_way() >= 0.0f; }

  // The way he wants to go with the ball, -1 without one. 0x140934900
  float wanted_way() const;
  int32_t frames_to(const Vec3& place, int32_t pace, bool looks_elsewhere, bool stops = false) const;   // 0x1406788B0

  // The frame in which the ball is nearest to a place; 0 for one that hardly moves. 0x140944C90
  int32_t frame_at(const Vec3& place) const;
  float reach(int32_t height) const;
  bool in_goal_area(const Vec3& place) const;                                            // 0x14094A3E0
  bool disputed_at_goal() const;                                                         // 0x14094A0E0
  int32_t speed_frame(const Vec3& from, int32_t first, float most, float least) const;   // 0x14094AAF0
  int32_t first_reached(const Vec3& from, float kmh, float room, float height, int32_t first, int32_t to) const;   // 0x14094AE80
  int32_t last_inside(float margin) const;                                               // 0x14094AD90
  int32_t down_in() const;                                                               // 0x14094AC00
  int32_t first_below(float height, int32_t first, int32_t to) const;                    // 0x14094ACD0
  int32_t last_below(float height, int32_t first, int32_t down_to) const;                // 0x14094AD30
  int32_t comes_down(int32_t n) const;                                                   // 0x14094A9D0
  int32_t before(int32_t n, float radius, float height) const;                           // 0x14094AFD0
  int32_t after(int32_t n, float radius, float height) const;                            // 0x14094B070
  int32_t slowed_to(float kmh) const;                                                    // 0x14094AA50
  int32_t first_slower(float kmh) const;                                                 // 0x140A57520
  int32_t easier(int32_t n) const;                                                       // 0x14094B120
  Vec3 met(float kmh, float height, const Vec3& place) const;                            // 0x14094B370
  Vec3 on_his_way() const;                                                               // 0x14094B8D0
  Vec3 met_early(int32_t leaves) const;                                                  // 0x14094B5E0
  int32_t given_at() const;                                                              // 0x14094D840
  int32_t has_it_in(int32_t player) const;                                               // 0x14094D950
  bool before_others(const Vec3& place, float seconds) const;                            // 0x140949E00
  bool touched_longer_ago(float seconds) const;                                          // 0x140949ED0
  int32_t crosses(const Vec3& from, float way) const;                                    // 0x1409344B0
  bool kicks_it_high() const;                                                            // 0x14094A620
  bool first_by(float seconds) const;                                                    // 0x14094A570
  bool own_pass() const;                                                                 // 0x14094A510
  int32_t leaves() const;                                                                // 0x14094B5A0
  Window window(int32_t height, int32_t leaves, bool minds_other = true) const;          // 0x140946620
  Window late_window(int32_t height, int32_t leaves) const;                              // 0x1409469B0
};

// The routes. Each works out its frame and says what he goes by; false: it is not the one he takes.
void run(Getting& g);                        // 0x140941D50, get_ball_run.cpp; always his if no other is
bool stop(Getting& g);                       // 0x140936200
bool aside(Getting& g);                      // 0x1409343E0 with 0x140935920 and 0x1409358B0
bool opponent(Getting& g);                   // the same with 0x140942F80
void forget_stop(GetBallMemory& m);          // 0x140921E20
void forget_aside(GetBallMemory& m);
void forget_opponent(GetBallMemory& m);      // 0x140921EF0
// What else the rules ask of a route.
bool may_stop(Getting& g);                   // 0x1409360E0
bool plan_stop(Getting& g);                  // 0x140936530
bool has_time_aside(const Getting& g);       // 0x140935740
void way_to_opponent(Getting& g);            // 0x140943990
std::optional<GetBallMemory::Plan> plan_to(Getting& g, const Vec3& place);   // 0x140939C60: how he would run there

}  // namespace pes::match::getting
