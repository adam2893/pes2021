#include "match/setup_traits.h"

namespace pes::match {
namespace {
// Player_GetField's numbers. The match keeps the same values in a block of bytes: ability n of the career stands at byte n + 6, skill n at bit n - 67. The
// original fills height, weight, foot and positions in 0x141F50A40 (read); every byte from 0 to 59 and the skills were compared with the fields of the
// same player for the 22 players of a recorded match, and each equals one field only.
enum Field {
  kDefensiveAwareness = 15, kDribbling = 17, kBallControl, kTightPossession, kFinishing, kLowPass, kLoftedPass, kHeading, kBallWinning, kPlaceKicking = 26, kCurl,
  kWeakFootAccuracy = 32, kSpeed, kPhysicalContact, kBalance, kKickingPower, kAcceleration, kJump, kStrongerFoot = 42, kWeakFootUsage = 44, kHeight = 46,
  kDribblingStyle = 50, kFreeKickStyle = 55,  // named after what the match does with them
  kTrickster = 60, kFirstSkill = 67, kFields = 108
};
}  // namespace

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
  t.ball_winning = of(kBallWinning), t.balance = of(kBalance);
  return t;
}

}  // namespace pes::match
