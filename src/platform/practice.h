// What a match needs from the game's files, and the smallest match there is: one player with a ball, and an opponent and a goalkeeper if they are asked for.
#pragma once

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match/match_frame.h"
#include "match/player_contacts.h"
#include "match/player_frame.h"
#include "match/ball_plans.h"
#include "match/possession.h"
#include "match/setup_teams.h"
#include "match/team_play.h"
#include "vfs/vfs.h"

namespace pes::platform {

using namespace match;

// The constant files of the match: named sections, one per source file of the game.
class Tuning {
 public:
  Tuning(const vfs::Vfs& files, const std::string& name);
  std::span<const uint8_t> operator[](const std::string& section) const { return sections_.at(section); }

 private:
  std::vector<uint8_t> bytes_;
  std::map<std::string, std::span<const uint8_t>> sections_;
};

// Two formations to try the teams with, a 4-3-3 and a 4-2-3-1 with everything in the middle of its range.
// placeholder: no club's own; until the match gets the game plans of a career.
std::array<TeamSheet, 2> trial_sheets();

// The game's measures of a pitch of 105 by 68 metres to the last digit (read in a running match; where it keeps them is not established).
inline constexpr PitchMeasures kPitch{{52.5599976f, 3.66f, 2.44f, 0.12f, 0.12f}, 34.0599976f, 47.0599976f, 9.16f, 36.14f, 20.1199989f, 2.5f, 54.3203125f, 54.4335938f, 9.15f, 41.5599976f};

KickTuning kick_tuning(const Tuning& match, const Tuning& player);

// The pitch with its goals, and nobody else on it.
class Ground {
 public:
  Ground(const vfs::Vfs& files, const Tuning& match, const PitchMeasures& measures);
  Ground(const Ground&) = delete;
  Ground& operator=(const Ground&) = delete;

  void place_ball(MatchState& state, const Vec3& place);

  const PitchMeasures pitch;
  const BallConstants ball;

 private:
  const GoalNet net_;
  std::vector<Solid> solids_;

 public:
  const Stadium stadium{ball, pitch, net_, solids_, {.steps_per_second = 54}};  // as in every match seen so far
  AroundBall around;
};

// One player whom a user steers, and perhaps an opponent and the goalkeeper of the goal that he attacks. No referee: a ball that leaves the pitch rolls on until somebody places it again.
// placeholder: the opponent decides nothing. He stands, or goes where the second user steers him, until the computer players come (slice D).
// placeholder: the goalkeeper decides by himself, but with the ball in his hands he only walks up until a user tells him what to do with it (keeper_play.h).
//
// Or two whole teams (place_teams). Whoever is not at the ball keeps his place in the team's shape (team_play.h). Each side has one man at the ball: who has it, or gets it next, or is the first at it.
// With the computer he decides by himself what to do with the ball (TeamsInFrame::plays_ball).
// placeholder: a user has always that man of his side, and with the computer he runs straight to a ball that is nobody's and goes for the opponent who has it; until slice D has the decisions of the
// players without the ball and the change from one to another.
// placeholder: no throw-in, corner, goal kick or kick-off. Two seconds after the ball has left the pitch both teams stand where they began, and the ball lies in the middle; until the restarts (slice E).
class Practice {
 public:
  static constexpr int kPlayer = 7, kOpponent = 18, kKeeper = 11;
  static constexpr float kRate = 54.0f;   // frames per second, as in every match seen so far
  static constexpr int32_t kLevel = 500;  // of the computer: 0 to 600; as in the recorded match

  Practice(const std::string& data_dir, const PlayerTraits& traits, uint32_t seed);
  Practice(const Practice&) = delete;
  Practice& operator=(const Practice&) = delete;

  void set_player(const PlayerTraits& traits) { traits_[kPlayer] = traits; }
  void place_player(const Vec3& place, float facing);   // standing
  void place_opponent(const Vec3& place, float facing, const PlayerTraits& traits);
  void place_keeper(const Vec3& place, float facing, const PlayerTraits& traits);
  void place_ball(const Vec3& place, bool his = false);
  // Everybody on his place in the shape of his team, the ball in the middle of the pitch. `user`: somebody plays the first side; or else the computer plays both.
  // placeholder: all play as well as `traits` says, and the ball is simply there; until the match gets the teams of a career and a kick-off.
  void place_teams(const std::array<TeamSheet, 2>& sheets, const PlayerTraits& traits, const PlayerTraits& keeper, bool user);
  // The same with the teams of a match. Nobody stands on a place that the match leaves empty.
  void place_teams(const MatchTeams& teams, bool user);
  bool has_teams() const { return sheets_.has_value(); }
  // The player waits at the penalty mark for the user's kick, and the goalkeeper, if there is one, on his line. From the touch on it is play as always.
  void place_penalty();
  // `second`: the user of the other side. He steers the opponent, and the goalkeeper while that one has the ball.
  PlayerFrame frame(const Pad& pad, PlayerOrder* order = nullptr, const Pad* second = nullptr);
  // With one controller for both: it has the goalkeeper while the ball is his, and the player otherwise.
  PlayerFrame frame_for_one(const Pad& pad, PlayerOrder* order = nullptr);
  int user_keeper() const { return sheets_ ? 0 : kKeeper; }   // the goalkeeper whom the user has while the ball is his
  bool keeper_has_ball() const { return plays(user_keeper()) && state_->control.owner == user_keeper(); }
  // Who is at the ball for each side: with a user the man he steers. 255: nobody. `second`: a user steers the other side, too.
  std::array<int32_t, 2> men_at_ball(bool second = false) const;
  const MatchState& state() const { return *state_; }
  void restore(const MatchState& state) { *state_ = state; }
  bool plays(int player) const { return present_[static_cast<size_t>(player)]; }
  const Ground& ground() const { return ground_; }
  Performer performer(int player) const { return traits_.at(static_cast<size_t>(player)).performer(animation_, kRate); }   // his build, for whoever draws him
  const anim::AnimationData& animation() const { return animation_; }

 private:
  void place(int player, const Vec3& place, float facing, const PlayerTraits& traits);
  void begin_play();   // of two teams
  MoveMatch match_now(const std::array<const Pad*, 2>& users) const;

  std::array<PlayerTraits, kPlayers> traits_;
  vfs::Vfs files_;
  const Tuning player_tuning_, match_tuning_, team_tuning_;
  const anim::AnimationData animation_;
  const MoveConstants moving_;
  const DribbleConstants dribbling_;
  const TrapConstants trapping_;
  const SkillConstants skills_;
  const SkillGestures gestures_;
  const KickTuning kicking_;
  const ContactLimits contacts_;
  const TeamTuning team_;
  Ground ground_;
  std::optional<std::array<TeamSheet, 2>> sheets_;   // none: no teams
  std::array<bool, kPlayers> named_{};    // who belongs to the teams
  bool user_ = true;                      // somebody plays the first side
  int32_t level_ = kLevel;                // of the computer
  PlayerSetting setting_;                 // its builds change with the players
  MoveMatch match_;                       // what never changes; the frame is the state's
  const std::unique_ptr<MatchState> state_;
  const std::unique_ptr<MatchState> published_;  // as everybody sees it during a frame
  std::array<bool, kPlayers> present_{};
};

}  // namespace pes::platform
