// What a match needs from the game's files, and the smallest match there is: one player on an empty pitch with a ball.
#pragma once

#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match/match_frame.h"
#include "match/player_frame.h"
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
inline constexpr PitchMeasures kPitch{{52.56f, 3.66f, 2.44f, 0.12f, 0.12f}, 34.06f, 47.06f, 9.16f, 36.14f, 20.12f, 2.5f, 54.32031f, 54.43359f, 9.15f};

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

// One player whom a user steers. Nobody else, no referee: a ball that leaves the pitch rolls on until somebody places it again.
class Practice {
 public:
  static constexpr int kPlayer = 7;
  static constexpr float kRate = 54.0f;   // frames per second, as in every match seen so far

  Practice(const std::string& data_dir, const PlayerTraits& traits, uint32_t seed);
  Practice(const Practice&) = delete;
  Practice& operator=(const Practice&) = delete;

  void set_player(const PlayerTraits& traits) { traits_ = traits; }
  void place_player(const Vec3& place, float facing);   // standing
  void place_ball(const Vec3& place, bool his = false);
  PlayerFrame frame(const Pad& pad, PlayerOrder* order = nullptr);
  const MatchState& state() const { return *state_; }
  void restore(const MatchState& state) { *state_ = state; }
  const Ground& ground() const { return ground_; }
  const anim::AnimationData& animation() const { return animation_; }

 private:
  PlayerTraits traits_;
  vfs::Vfs files_;
  const Tuning player_tuning_, match_tuning_;
  const anim::AnimationData animation_;
  const MoveConstants moving_;
  const DribbleConstants dribbling_;
  const TrapConstants trapping_;
  const SkillConstants skills_;
  const SkillGestures gestures_;
  const KickTuning kicking_;
  Ground ground_;
  const PlayerSetting setting_;
  const MoveMatch match_;                 // what never changes; the frame is the state's
  const std::unique_ptr<MatchState> state_;
};

}  // namespace pes::platform
