// Two players run into each other, with made-up places: how deep their trunks overlap, how far one is pushed, and which contact of a leg he keeps. No game data; the original's own results are in match_port.
#include <cmath>
#include <cstdio>

#include "match/body_push.h"
#include "match/contact_record.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
bool near(float a, float b) { return std::fabs(a - b) <= 1e-5f; }
constexpr float kHalf = 0.70710678f;
const pes::anim::Rotation kUpright{}, kAlongX{0, 0, -kHalf, kHalf};
}  // namespace

int main() {
  const Rod him = rod({{0, 1, 0}, kUpright});
  const auto side = overlap(rod({{0.5f, 1.1f, 0}, kUpright}), him);
  CHECK(side && near(side->depth, 0.31f) && near(side->away.x, 1) && near(side->away.y, 0) && near(side->away.z, 0));
  CHECK(!overlap(rod({{0.9f, 1, 0}, kUpright}), him));
  // One stands over the other: the ends of the lines count.
  const auto over = overlap(rod({{0, 2.2f, 0}, kUpright}), him);
  CHECK(over && near(over->depth, 0.21f) && near(over->away.y, 1));
  // One lies across: his line, 0.3 to each side, passes the other's at 0.6.
  const auto across = overlap(rod({{0.2f, 1, 0.6f}, kAlongX}), him);
  CHECK(across && near(across->depth, 0.21f) && near(across->away.z, 1));

  BodyInContact own, other;
  own.strength = other.strength = 70;
  const TrunkContact mate{other, {0.1f, {1, 0, 0}}};
  const auto mates = pushed_by(own, std::span(&mate, 1), false, 60);
  CHECK(mates && near(mates->x, 0.05f));
  other.team = 1;
  const TrunkContact opponent{other, {0.41f, {1, 0, 0}}}, light{other, {0.3f, {1, 0, 0}}};
  const auto pushed = pushed_by(own, std::span(&opponent, 1), false, 60);
  CHECK(pushed && near(pushed->x, 0.05f));  // 0.31 of it is allowed
  CHECK(!pushed_by(own, std::span(&light, 1), false, 60));

  // A leg that brushes his does not count, a slider's does; the foot is told as its shin, and the last one stays although the first is deeper.
  const auto leg = [](int32_t own_part, int32_t other_part, float depth, bool reaches) { return BodyTouch{4, own_part, other_part, {depth, {}, {}}, reaches, reaches}; };
  ContactRecord legs(false);
  legs.on_leg(leg(2, 3, 0.005f, false));
  CHECK(legs.met().other == kNoPlayer && legs.met().legs == 0);
  legs.on_leg(leg(3, 6, 0.05f, true)), legs.on_leg(leg(5, 2, 0.005f, true));
  CHECK(legs.met().other == 4 && legs.met().part == 5 && legs.met().other_part == 2 && legs.met().legs == 5 && near(legs.met().depth, 0.465f));
  // Two plain bodies: shins count from 10 cm on.
  ContactRecord shins(false);
  BodyTouch shin = leg(2, 5, 0.08f, false);
  shin.both_plain = true;
  shins.on_leg(shin);
  CHECK(shins.met().other == kNoPlayer && shins.met().legs == 0);
  shin.with.depth = 0.12f, shins.on_leg(shin);
  CHECK(shins.met().other == 4 && shins.met().part == 2 && shins.met().other_part == 5 && near(shins.met().depth, 0.58f));
  // Trunks that press on each other leave no room for legs.
  ContactRecord press(false);
  press.on_trunk({4, kTrunkPart, kTrunkPart, {0.5f, {}, {}}}), press.on_leg(leg(2, 2, 0.2f, false));
  CHECK(press.met().part == kTrunkPart && near(press.met().depth, 0.5f));

  // He is set back by half his way when he runs into somebody, 10 km/h at most, and not at all below 0.1 m a frame. In a contact that lasts his share of the push decides.
  RunIntoSomebody runs{.pelvis_before = {0, 1, 0}, .pelvis = {0, 1, 0.12f}};
  CHECK(near(set_back(runs, 54).z, -10.0f / (3.6f * 54.0f)) && set_back(runs, 54).x == 0);
  CHECK(near(set_back(runs, 30).z, -0.06f));
  runs.pelvis.z = 0.09f;
  CHECK(set_back(runs, 54).z == 0);
  runs.pelvis.z = 0.15f, runs.share = 0.3f;
  CHECK(near(set_back(runs, 54).z, -0.045f));
  runs.action = 4;
  CHECK(set_back(runs, 54).z == 0);
  runs.action = 13, runs.frame = 5, runs.touch = 9;
  CHECK(set_back(runs, 54).z == 0);
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
