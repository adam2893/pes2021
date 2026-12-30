// Where the ball is played next, as all players see it: a little ahead of whoever has it, where a pass is meant to go, or the place where somebody gets to it; and who is expected to have it
// next while nobody has it.
// Source: PES2021.exe 1.01.00, 0x1404626A0 for play that runs, and 0x140A4D350; 0x140457070 (its part from 0x140457290: who is about to have the ball); 0x140461420 with 0x140461C10.
// fidelity: equal to the original's functions (next_play_check.py) for given times of arrival and places where the players mean to meet the ball (ball_plans.h). shortcut: the original's
// tactics name the first of each side at the ball (0x1404F0E50 out of a list with weights, 0x14045E0D0), here it is the first by the times of arrival; and it knows more of a player who goes
// for the ball (whether he gives it up). Both come with the decisions (slice D). Not ported: restarts, scenes, traps that let the ball by (kind 3) or are given up.
#pragma once

#include <array>
#include <span>

#include "match/match_board.h"
#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

// The first frame of the path in which the ball is as far from where it is now as this place is; 249, or the frame it lands in, when it does not get that far or goes elsewhere.
int32_t frames_to_pass(const BallPath& path, const Vec3& place);
// The point of the path nearest to a place, over the ground. 0x140A4D340, 0x140A54910
int32_t nearest_frame(const BallPath& path, const Vec3& place);

// What the two rules need beyond the picture of the pitch.
struct NextPlayView {
  NextPlay last;                             // the answer of the last frame
  int32_t since = 0, touch_kind = 0, touch_side = 2;   // the last touch: frames ago, MoveMatch::touch_kind, whose
  int32_t receiver = kNoPlayer;              // whom a pass is meant for
  Vec3 pass_to{0.0f, -1.0f, 0.0f};           // and where, KickNote::second; y below 0: nowhere
  int32_t run_frames = 0;                    // since the ball has its owner, or has none (BallHistory::Run)
  int32_t side_has = 2;                      // BallHistory::side
  std::array<int32_t, 2> goalkeepers{kNoPlayer, kNoPlayer};
};
NextPlay played_next(const MatchBoard& board, const NextPlayView& v);        // place and player
void note_holder(NextPlay& next, const MatchBoard& board, int32_t since_touch);   // holder and awaited, once place and player are known
int32_t next_at_ball(const MatchBoard& board, const NextPlayView& v);        // NextPlay::expected
// The first of a side who can use the ball; a goalkeeper leaves it to a man of his who goes for it unless he is there clearly sooner.
int32_t first_who_can(const MatchBoard& board, size_t side, int32_t goalkeeper);

// Once a frame, after the ownership is settled: where it is played next and who is about to have it; then, with the times of arrival renewed, whom everybody expects to have it.
void place_next_play(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);
void expect_next_man(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);
// NextPlay::first, by the times of arrival: a stand-in, since the original's tactics name them and often name nobody (slice D). expect_next_man() then takes the first by these same times, so they are named anew before it asks.
void name_first_men(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
