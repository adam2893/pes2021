// Two players run into each other, with made-up places: how deep their trunks overlap and how far one is pushed. No game data; the original's own results are in match_port.
#include <cmath>
#include <cstdio>

#include "match/body_push.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
bool near(float a, float b) { return std::fabs(a - b) <= 1e-5f; }
constexpr float kHalf = 0.70710678f;
const pes::anim::Rotation kUpright{}, kAlongX{0, 0, -kHalf, kHalf};
}  // namespace

int main() {
  const Trunk him{{0, 1, 0}, kUpright};
  const auto side = overlap({{0.5f, 1.1f, 0}, kUpright}, him);
  CHECK(side && near(side->depth, 0.31f) && near(side->away.x, 1) && near(side->away.y, 0) && near(side->away.z, 0));
  CHECK(!overlap({{0.9f, 1, 0}, kUpright}, him));
  // One stands over the other: the ends of the lines count.
  const auto over = overlap({{0, 2.2f, 0}, kUpright}, him);
  CHECK(over && near(over->depth, 0.21f) && near(over->away.y, 1));
  // One lies across: his line, 0.3 to each side, passes the other's at 0.6.
  const auto across = overlap({{0.2f, 1, 0.6f}, kAlongX}, him);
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
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
