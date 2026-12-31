// What a match needs from the game's files, and the smallest match there is: one player with a ball, and an opponent and a goalkeeper if they are asked for.
#pragma once

#include <array>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match/match_frame.h"
#include "match/player_contacts.h"
#include "match/player_frame.h"
#include "match/ball_plans.h"
#include "match/possession.h"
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

// The game's measures of a pitch of 105 by 68 metres (seen in a running match; where it keeps them is not established).
inline constexpr PitchMeasures kPitch{{52.56f, 3.66f, 2.44f, 0.12f, 0.12f}, 34.06f, 47.06f, 9.16f, 36.14f, 20.12f, 2.5f, 54.32031f, 54.43359f, 9.15f, 41.56f};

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
  // The player waits at the penalty mark for the user's kick, and the goalkeeper, if there is one, on his line. From the touch on it is play as always.
  void place_penalty();
  // `second`: the user of the other side. He steers the opponent, and the goalkeeper while that one has the ball.
  PlayerFrame frame(const Pad& pad, PlayerOrder* order = nullptr, const Pad* second = nullptr);
  // With one controller for both: it has the goalkeeper while the ball is his, and the player otherwise.
  PlayerFrame frame_for_one(const Pad& pad, PlayerOrder* order = nullptr);
  bool keeper_has_ball() const { return plays(kKeeper) && state_->control.owner == kKeeper; }
  const MatchState& state() const { return *state_; }
  void restore(const MatchState& state) { *state_ = state; }
  bool plays(int player) const { return present_[static_cast<size_t>(player)]; }
  const Ground& ground() const { return ground_; }
  const anim::AnimationData& animation() const { return animation_; }

 private:
  static constexpr std::array kAll{kPlayer, kKeeper, kOpponent};
  void place(int player, const Vec3& place, float facing, const PlayerTraits& traits);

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
  Ground ground_;
  PlayerSetting setting_;                 // its builds change with the players
  MoveMatch match_;                       // what never changes; the frame is the state's
  const std::unique_ptr<MatchState> state_;
  const std::unique_ptr<MatchState> published_;  // as everybody sees it during a frame
  std::array<bool, kPlayers> present_{};
};

}  // namespace pes::platform
