#include "match/setup_traits.h"

namespace pes::match {
namespace {
// Player_GetField's numbers. The match keeps the same values in a block of bytes: ability n of the career stands at byte n + 6, skill n at bit n - 67. The
// original fills height, weight, foot and positions in 0x141F50A40 (read); every byte from 0 to 59 and the skills were compared with the fields of the
// same player for the 22 players of a recorded match, and each equals one field only. Byte 51 is 0 for all 22: that it is the stronger hand, the one field left, is probable.
enum Field {
  kOffensiveAwareness = 14, kDefensiveAwareness, kGkAwareness, kDribbling, kBallControl, kTightPossession, kFinishing, kLowPass, kLoftedPass, kHeading, kBallWinning, kAggression, kPlaceKicking, kCurl,
  kGkCatching, kGkClearing, kGkReflexes, kGkReach, kWeakFootAccuracy, kSpeed, kPhysicalContact, kBalance, kKickingPower, kAcceleration, kJump, kStrongerFoot = 42, kStrongerHand, kWeakFootUsage, kHeight = 46,
  kDribblingStyle = 50, kTrunkWithBall, kArmsWithBall, kTrunk, kArms, kFreeKickStyle, kPenaltyStyle,  // named after what the match does with them
  kPlayingStyle = 59,
  kTrickster = 60, kFirstSkill = 67, kFields = 108
};
// Of kPlayingStyle. The match has a bit for each: 76, 83 and 84 of the skills, compared with the same 22 players.
constexpr int kDestroyer = 9, kOffensiveGoalkeeper = 16, kDefensiveGoalkeeper = 17;
// What decides how the computer plays him (Abilities::computer_styles), by the bit: equal for the same 22 players.
constexpr std::array<int, 7> kComputerStyles{60, 62, 61, 65, 63, 66, 64};
}  // namespace

uint32_t style_bits(int style) {
  // By the number in his data. 14 of the 21 were seen in the recorded match; the others follow from the order of the game's own list and from the roles they count in.
  constexpr std::array<int8_t, 22> kBits{-1, 0, 1, 2, 5, 8, 9, 10, 11, 12, 15, 16, 17, 3, 4, 14, 19, 20, 6, 7, 13, 18};
  return style >= 0 && static_cast<size_t>(style) < kBits.size() && kBits[static_cast<size_t>(style)] >= 0 ? 1u << kBits[static_cast<size_t>(style)] : 0;
}

PlayerTraits traits_of(const SetupPlayer& player) {
  const auto of = [&](int field) { return static_cast<uint8_t>(player.fields[static_cast<size_t>(field)]); };
  PlayerTraits t;
  t.number = player.id;
  t.height = static_cast<float>(of(kHeight));
  t.runner = {.body = t.height / 180.0f, .speed = of(kSpeed), .acceleration = of(kAcceleration), .defence = of(kDefensiveAwareness)};
  uint64_t skills = 0;
  for (int f = kFirstSkill; f < kFields; ++f) skills |= static_cast<uint64_t>(of(f) != 0) << (f - kFirstSkill);
  t.kicking = {.finishing = of(kFinishing), .low_pass = of(kLowPass), .lofted_pass = of(kLoftedPass), .heading = of(kHeading), .curl = of(kCurl), .weak_foot = of(kWeakFootAccuracy),
               .strength = of(kPhysicalContact), .kicking_power = of(kKickingPower), .left_footed = of(kStrongerFoot) != 0, .skills = skills};
  t.with_ball = {.dribbling = of(kDribbling), .ball_control = of(kBallControl), .tight_possession = of(kTightPossession), .speed = of(kSpeed), .acceleration = of(kAcceleration),
                 .physical = of(kPhysicalContact), .weak_foot_use = of(kWeakFootUsage), .weak_foot = of(kWeakFootAccuracy), .left_footed = of(kStrongerFoot) != 0, .style = of(kDribblingStyle),
                 .lifts = t.kicking.has(Skill::Sombrero)};
  t.jump = of(kJump), t.free_kick_style = of(kFreeKickStyle), t.place_kicking = of(kPlaceKicking);
  t.usual_dribbling = of(kDribbling), t.usual_control = of(kBallControl), t.trickster = of(kTrickster) != 0;
  t.ball_winning = of(kBallWinning), t.aggression = of(kAggression), t.balance = of(kBalance), t.offensive_awareness = of(kOffensiveAwareness), t.defensive_awareness = of(kDefensiveAwareness);
  t.keeping = {.awareness = of(kGkAwareness), .catching = of(kGkCatching), .clearing = of(kGkClearing), .reflexes = of(kGkReflexes), .reach = of(kGkReach), .stops_penalties = t.kicking.has(Skill::PenaltySaver),
               .left_handed = of(kStrongerHand) != 0, .goes_out = of(kPlayingStyle) == kOffensiveGoalkeeper, .stays_near = of(kPlayingStyle) == kDefensiveGoalkeeper};
  t.destroyer = of(kPlayingStyle) == kDestroyer, t.penalty_style = of(kPenaltyStyle);
  t.playing_style = style_bits(of(kPlayingStyle));
  for (size_t n = 0; n < kComputerStyles.size(); ++n) t.computer_styles |= static_cast<uint32_t>(of(kComputerStyles[n]) != 0) << n;
  t.running = {.trunk_with_ball = of(kTrunkWithBall), .arms_with_ball = of(kArmsWithBall), .trunk = of(kTrunk), .arms = of(kArms)};
  return t;
}

}  // namespace pes::match
