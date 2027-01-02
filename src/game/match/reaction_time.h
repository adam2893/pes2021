// How long a player needs before he can answer to what has happened to the ball: a time that every touch sets anew and that then runs down.
// Source: PES2021.exe 1.01.00, 0x140502190 (once a frame), 0x1404FDD20 (a kick, a deflection) and 0x140502A3D with 0x140503430 (a touch of somebody who dribbles or does a skill move; for all but
// goalkeepers a kick, too).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (reaction_time_check.py), but for what the comments name as left out.
#pragma once

#include <array>
#include <cstdint>

#include "match/match_board.h"
#include "match/match_state.h"
#include "match/save_choice.h"

namespace pes::match {

struct PlayerTraits;

// What is the same for everybody in a frame.
struct ReactionScene {
  const MatchBoard& board;
  const BallHistory& history;
  const SaveConstants& constants;
  std::array<float, 2> attack_side{1, -1};
  std::array<int32_t, 2> level{};            // MoveMatch::level
  std::array<int32_t, 2> first{kNoPlayer, kNoPlayer};   // NextPlay::first
  int32_t plays_next = kNoPlayer;            // NextPlay::player
  int32_t receiver = kNoPlayer;              // of the last touch, if it was a pass
  bool high = false;                         // the last touch is a pass through the air, but for a low cross;
  bool cross = false;                        // and it is a cross
  bool ball_placed = false;                  // FlightCause::Placed
  Vec3 ball_before;                          // Ball::last_velocity
  std::array<bool, 2> helped{};              // a user plays the side, with a setting up to 2 (MoveMatch::user_setting)
  std::array<bool, 2> expects_cross{}, expects_through_pass{};   // it has the marks 11 and 12 on the common board (meanings probable, by what they speed up)
  struct AtBall {
    int32_t trap = 0;                        // kind of his trap
    bool touches_now = false;                // his movement comes to its next touch in this frame: mark 19 of his action
    float turns_to = 0, leaves_to = 0;       // where his skill move takes the ball, above 180: not known; where he then goes
  };
  std::array<AtBall, 22> at_ball;
};

struct ReactionView {
  int32_t player = 0;
  int32_t left = 0;                          // what he still had to wait for
  bool goalkeeper = false, user = false;     // a user steers him
  bool dips = false;                         // shot_dips(), or the shot's record has one of the marks 13, 14, 15 and 17
  int32_t offensive_awareness = 40, defensive_awareness = 40, gk_awareness = 40;   // 40 to 99
  int32_t waited = 0;                        // match frames that his work has been the same
  int32_t follows = kNoPlayer;               // the opponent whom he looks after
  bool intercepts = false;                   // Skill::Interception
  int32_t shuts_out = kNoPlayer, set_on = kNoPlayer;   // the opponent to whom he closes the way of the ball, and the one on whom his team is set
};

// The time that is left after this frame, match frames.
// shortcut: all eleven are on the pitch.
// shortcut: a man who looks after an opponent by the plan, or by one of the instructions 13 and 14, reacts sooner still (0x1408C50A0, 0x140A63950); add that when the match knows the sheets of the teams.
// shortcut: a direct free kick has a rule of its own in the frame after it (0x1404FC0D0); add it with the restarts (slice E).
// Left out: a time for somebody who had stopped the ball and loses it, which a switch in the game's own data turns off (pes15Test.o, number 9).
int32_t next_reaction(const ReactionScene& scene, const ReactionView& view);

// Of all players, once a frame after place_next_play(): MatchState::reactions, handed out at the start of the next frame.
// shortcut: where a skill move takes the ball before its touch is not published; they then see only where it goes afterwards.
void renew_reactions(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
