// Whether a player gets out of the way without having to evade anybody, and how: he lets the ball of a mate go past him, stops himself at the net of a goal, or runs round one of its posts.
// Source: PES2021.exe 1.01.00, 0x140A070E0 with 0x140A072D0, 0x140A07BF0, 0x140A07570 and 0x140A07880 (the ball), 0x140A07DD0 with 0x140A07E40 (the net), 0x140A08340 with 0x140A084D0 (a post); the
// movements 0x14073BD80, 0x1407358E0, 0x140735700 and 0x14073CD80, 0x14073C5D0, 0x140736DE0 and 0x14073D7D0, 0x14073C9C0, 0x1407368D0, 0x140737390 and 0x14073DA40.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (dodge_aside_check.py).
// Not ported: the shoot-out, in which the original keeps the last shooter in the place of the penalty's taker (slice E).
#pragma once

#include <cstdint>
#include <optional>

#include "match/ball_reach.h"
#include "match/match_board.h"
#include "match/player_body.h"

namespace pes::match {

struct BallHistory;

struct AsideSituation {
  const MatchBoard& board;
  const anim::AnimationData& animation;
  int32_t player = 0;
  ReachStart from;                       // how he stands now
  float kmh = 0;                         // of his last step
  int32_t behind_line = 0;               // behind_goal_line()
  bool steered = false;                  // by a user
  float side = 1;                        // where his team attacks: 1 or -1
  int32_t goalkeeper = kNoPlayer;        // of his team
  int32_t possession = 2;                // BallHistory::side
  int32_t first = kNoPlayer;             // NextPlay::first of his team
  int32_t had_ball = kNoPlayer;          // the newest of BallHistory::runs
  int32_t penalty_taker = kNoPlayer;     // penalty_taker_at_ball()
  struct Touch {                         // the newest one
    int32_t kind = 0, player = kNoPlayer, frame = 0;
    bool scores = false;                 // flies_into_goal() after it
    int32_t receiver = kNoPlayer;        // of a pass
  } touch;
};

struct Aside {
  enum From : int32_t { ball = 1, net = 2, post = 3 } from = ball;   // Dodge::style
  int32_t row = 0, column = 9, clip = -1;                            // of the clip table
  bool mirrored = false;
  float turn = 0;                        // at the net: by how much he turns when he comes off it
  Vec3 at;                               // the ball, the place in the net or the post that he has at the touch of his clip
  std::optional<Vec3> looks_at;          // out of the way of the ball: he turns his back to it as seen from here instead of to its flight
};
std::optional<Aside> lets_ball_pass(const AsideSituation& situation);
std::optional<Aside> stops_at_net(const AsideSituation& situation);
std::optional<Aside> rounds_post(const AsideSituation& situation);

struct AsideStart {
  BodyOrder::Glide glide;
  std::optional<BodyOrder::Spin> spin;   // round a post: only once the clip begins to turn (turns_late)
};
AsideStart start_aside(const AsideSituation& situation, const Aside& aside);
bool turns_late(int32_t clip);           // round a post

// It is closer to him than it flies in three tenths of a second: only then he looks.
bool ball_comes_near(const KeptDistances& kept, const BallPath& ball, int32_t player, float rate);
// Who has taken a penalty, until somebody else touches the ball. 0x140457070
int32_t penalty_taker_at_ball(const BallHistory& history);
// The ball flies between the posts by itself. 0x140A18510; not ported: its other way to say so, by what the ball has met already (0x140A51CB0).
bool flies_into_goal(const BallPath& ball, const PitchMeasures& pitch);

}  // namespace pes::match
