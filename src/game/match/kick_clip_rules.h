// The rules behind kick_clips.h, for the kick_clips*.cpp files only. Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include <array>
#include <optional>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/kick_clips.h"

namespace pes::match {

// Why nothing fits (KickFit::reason), as far as the search asks for it.
enum KickMiss : int32_t {
  kSideways = 3,
  kTooSlow = 4, kTooClose = 5, kTooFast = 6,          // he would have to go faster ahead, backwards, slower
  kSidewaysTooSlow = 10, kSidewaysTooClose = 11, kSidewaysTooFast = 12,
  kNoClip = 7, kNearlyFits = 14,
  kUntried = 17
};

class KickRules {
 public:
  KickRules(const KickSituation& situation, const PlayerMovement& motion, const KickView& view, MatchRandom& random);
  bool fit(int32_t type, KickFoot feet, KickFit& found, bool may_chase, bool other_pace) const;  // 0x140829E80
  void come_near(KickFit& found) const;   // the end of 0x140831EA0: a movement that only comes near a ball about to leave the pitch
  bool runs_offside(int32_t receiver) const;                                                       // 0x1408386D0

  // The clip of a movement that was found: its row in the clip table, -1 without one, and the clip for this player.
  bool has_clip(int32_t row, int32_t column) const { return row >= 0 && animation.choices.at(row, column).clip >= 0; }
  int32_t row_of(int32_t action, int32_t type, int32_t height, bool in_run, float look_turn, bool left) const;
  int32_t clip_of(int32_t row, int32_t column, bool left) const;
  bool touch_in_jump(int32_t clip) const;
  // How far a jump goes beyond the one of the clip, up or down, for a ball that the clip has at `made_for`. 0x14071C910
  float jumps_further(int32_t clip, int32_t type, int32_t height, bool in_run, float ball, float made_for) const;

 private:
  enum class Next : uint8_t { side, frame, stop, give_up, found };
  struct Search;       // the values of one call of `fit`
  struct Meeting;      // one frame at which the ball might be touched

  const KickSituation& k;
  const PlayerMovement& p;
  const KickView& view;
  const MoveSituation& s;
  const anim::AnimationData& animation;
  MatchRandom& random;
  Vec3 last_step, own_step;     // his last step on the pitch, without and with what a way that replaces the clips' adds to it
  bool in_kick;

  float rate() const { return s.match.rate; }
  float body() const { return s.height / 180.0f; }
  int32_t frames(float of_60) const { return frames_of(of_60, rate()); }
  Vec3 ball_at(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  float kmh(float per_frame) const { return kmh_from(1.0f, rate()) * per_frame; }
  bool touched_last() const { return s.match.touch_player == s.player; }
  const MoveNeighbour* opponent() const { return k.opponent >= 0 && k.opponent <= 21 ? &s.players[static_cast<size_t>(k.opponent)] : nullptr; }
  ReachStart start() const { return {p.position, p.facing, own_step, body(), rate()}; }

  int32_t touch_frame(int32_t clip) const;
  int32_t last_height(int32_t type) const;

  int32_t may_skip(int32_t type, int32_t column, int32_t height) const;
  bool height_fits(int32_t clip, int32_t type, int32_t height, float ball) const;
  int32_t height_for(int32_t type, int32_t part, int32_t& column, bool left, const Vec3& ball, int32_t frames, float turn) const;
  bool direction_allowed(int32_t type, int32_t column, bool left, const Vec3& ball, int32_t total, int32_t& reason) const;
  bool clip_allowed(int32_t type, int32_t clip, int32_t height, bool mirrored, const Vec3& ball, const Vec3& ball_step, float turn) const;
  float turns_by(int32_t type, int32_t clip, float turn, int32_t column, bool left) const;
  bool keeps_pace(int32_t type, int32_t column, int32_t height, int32_t clip, int32_t frames) const;
  BallReach reach_for(const Meeting& m, float turn_limit) const;
  bool escapes(const Meeting& m, const BallReach& reach) const;
  bool least_miss(const Meeting& m, const KickFit& found, bool reaches, bool chases, bool escaping, const Vec3& place, float& squared) const;

  Search begin(int32_t type, KickFoot feet, KickFit& found, bool may_chase) const;
  Next at_frame(Search& search, int32_t late) const;
  Next with_foot(Search& search, Meeting& m, bool left) const;
  void find_way_to_ball(Search& search, const Meeting& m, bool left) const;
  bool with_other_pace(const Search& search) const;
};

// The direction of a column of the clip table, seen by a player who kicks with the right foot. 0x140833C00
float column_angle(int32_t column, bool left);
int32_t rank_of_reason(int32_t reason);                      // 0x140837F30
int32_t better_reason(int32_t present, int32_t other);       // 0x140839760

}  // namespace pes::match
