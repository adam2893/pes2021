// Data test of the match drawn with the original's models (env PES_DATA = the Data folder; skips with 77 if unset). Two teams play the same match twice, one of them is
// turned into a scene after every frame. The ball and ten places of every body in the scene lie within 1 mm of the match's own state, and both matches stay the same.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "match/pitch_math.h"
#include "match_cli.h"
#include "match_scene.h"

using namespace pes;
using namespace pes::platform;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main() {
  const char* game = std::getenv("PES_DATA");
  if (!game) return std::puts("skipped: PES_DATA is not set"), 77;
  constexpr int kFrames = 1200;   // some 22 seconds: duels, falls and passes
  const Controlled usual;   // abilities as the program gives them: two players without any strength make the rule of their push divide 0 by 0
  Practice seen(game, usual.traits, 7), alone(game, usual.traits, 7);
  for (Practice* p : {&seen, &alone}) p->place_teams(trial_sheets(), usual.traits, usual.keeper_traits, false);
  MatchScene match(game);
  const scene::Rig& rig = match.rig();   // its joints 3, 4, 6 and 7: left knee and foot, right knee and foot

  float worst = 0, ball_off = 0;
  size_t compared = 0, lifted = 0;
  for (int n = 0; n < kFrames; ++n) {
    seen.frame(Pad{}), alone.frame(Pad{});
    const uint64_t before = checksum(seen.state());
    match.of(seen, n / 200 % 2 == 1);
    CHECK(checksum(seen.state()) == before);
    const MatchState& state = seen.state();
    for (int p = 0; p < kPlayers; ++p) {
      const auto* bones = match.bones_of(p);
      CHECK(bones && bones->size() == rig.bones());
      if (!bones) continue;
      const PlayerBody& body = state.bodies[size_t(p)];
      const Stance& s = body.stance;   // the engine's own, which its rules use
      const std::pair<size_t, Vec3> places[] = {{anim::kPelvis, s.pelvis}, {anim::kBelly, s.belly}, {anim::kChest, s.chest}, {anim::kHead, s.head}, {anim::kLeftHand, s.left_hand}, {anim::kRightHand, s.right_hand},
                                                {4, s.left_foot}, {7, s.right_foot}, {3, s.left_knee}, {6, s.right_knee}};
      for (const auto& [joint, at] : places) {
        const size_t bone = size_t(rig.bone_of_joint(joint));
        const auto& rest = rig.skeleton().bones[bone].rest;
        const scene::Point drawn = scene::moved((*bones)[bone], {rest[0][3], rest[1][3], rest[2][3]});
        const Vec3 wanted = body.shown.at + math::turned(at, body.shown.facing);
        const float off = math::length(Vec3{drawn.x, drawn.y, drawn.z} - wanted);
        ++compared;
        // A leg whose sole would be in the ground is bent when he is drawn, as in the original (scene/player.h): then its foot is higher than in the match, never lower.
        const size_t foot = joint == 3 || joint == 4 ? 4 : joint == 6 || joint == 7 ? 7 : 0;
        if (off > 0.001f && foot) {
          const auto& sole = rig.skeleton().bones[size_t(rig.bone_of_joint(foot))].rest;
          const float up = scene::moved((*bones)[size_t(rig.bone_of_joint(foot))], {sole[0][3], sole[1][3], sole[2][3]}).y - (body.shown.at.y + (foot == 4 ? s.left_foot : s.right_foot).y);
          CHECK(up > 0 && up < 0.15f);
          ++lifted;
        } else if (!std::isfinite(off)) CHECK(!"a place that is no number"); else worst = std::max(worst, off);
      }
    }
    const auto& ball = match.ball().bones.at(0);
    ball_off = std::max(ball_off, math::length(Vec3{ball[0][3], ball[1][3], ball[2][3]} - state.ball.now.position));
  }
  CHECK(compared == size_t(kFrames) * kPlayers * 10);
  CHECK(worst < 0.001f);
  CHECK(lifted < compared / 20);
  CHECK(ball_off < 1e-5f);
  CHECK(checksum(seen.state()) == checksum(alone.state()));
  std::printf("%d frames, %zu places at most %.4f mm off, %zu of legs on the ground, ball %.4f mm; state %016llx, alone %016llx\n", kFrames, compared, double(worst) * 1000, lifted, double(ball_off) * 1000,
              static_cast<unsigned long long>(checksum(seen.state())), static_cast<unsigned long long>(checksum(alone.state())));
  return failures != 0;
}
