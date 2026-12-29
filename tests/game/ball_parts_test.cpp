// The ball against moving parts of a body, and the rules which parts it flies through. Needs no game data.
#include <cmath>
#include <cstdio>

#include "match/ball_collision.h"
#include "match/ball_parts.h"
#include "match/player_move_rules.h"

using namespace pes::match;

namespace {
int fails = 0;
#define CHECK(x) ((x) ? void() : void((std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x), ++fails)))

// A shin that stands on the pitch, 5 cm thick and 40 cm long, at `x`.
BodyPart shin(float x, float x_before) {
  BodyPart part{.part = 2, .player = 5, .radius = 0.05f, .half = 0.15f};
  part.before = {{x_before, 0.2f, 0}, {}}, part.now = {{x, 0.2f, 0}, {}};
  return part;
}

void contacts() {
  constexpr float kRate = 54.0f;
  const Vec3 ball{0, 0.11f, 0}, rolled{0.3f, 0.11f, 0};
  const auto touched = [&](const Vec3& to, BodyPart part) { return find_body_contacts(ball, to, std::span(&part, 1), kRate); };
  const auto hit = touched(rolled, shin(0.3f, 0.3f));
  CHECK(hit.size() == 1 && hit[0].part == 2 && hit[0].player == 5 && hit[0].normal.x < -0.99f && pes::math::length(hit[0].velocity) == 0);
  CHECK(touched({0.1f, 0.11f, 0}, shin(0.3f, 0.3f)).empty());               // it stops 4 cm before him
  const auto run_into = touched(ball, shin(0.1f, 0.4f));                      // the leg comes to a ball that lies there
  CHECK(run_into.size() == 1 && std::fabs(run_into[0].velocity.x + 0.3f * 60 / kRate) < 1e-4f);   // per frame, but the physics take 60 of them for a second
  CHECK(touched(ball, shin(0.4f, 0.4f)).empty());
  for (const uint8_t state : {2, 3, 7, 8}) {
    BodyPart part = shin(0.3f, 0.3f);
    part.state = state;
    CHECK(touched(rolled, part).empty());
  }
  // Two parts at once: the last one of the list first, one contact each.
  BodyPart both[] = {shin(0.3f, 0.3f), shin(0.3f, 0.3f)};
  both[1].part = 1;
  const auto two = find_body_contacts(ball, rolled, both, kRate);
  CHECK(two.size() == 2 && two[0].part == 1 && two[1].part == 2);
}

void starts() {
  constexpr uint32_t kChestBelly = 1u << 8 | 1u << 7, kAll = BallParts::kLegs | BallParts::kArms | BallParts::kTrunk;
  const auto after = [](const PartsAtStart& s) { BallParts parts; switch_at_start(parts, s); return parts; };
  CHECK(after({.action = 7}).through == kAll && after({.action = 18}).through == kAll && after({.action = 2}).through == 0);
  CHECK(after({.action = 8, .technique = 2}).through == kAll);
  CHECK(after({.action = 8, .technique = 7}).through == (BallParts::kLegs | BallParts::kArms));
  CHECK(after({.action = 10, .technique = 0}).through == (kAll & ~kChestBelly));
  CHECK(after({.action = 8, .type = 15, .technique = 2}).through == (kAll | 1));
  CHECK(after({.action = 8, .technique = 2, .runs_up = true}).through == (BallParts::kLegs | BallParts::kArms));
  CHECK(after({.action = 8, .technique = 7, .runs_up = true, .has_ball = true}).through == kAll);
}

void touches_forgotten() {
  constexpr int kMe = 5, kOther = 16;
  const auto after = [](int by, int32_t kind, int32_t frames_ago, int32_t action) {
    MoveMatch match{.frame = 1000, .rate = 54.0f};
    match.touch_frame = 1000 - frames_ago, match.touch_player = by, match.touch_kind = kind;
    BallParts parts{.through = BallParts::kArms, .takes = 0x0E};
    forget_after_touch(parts, kMe, action, match);
    return parts;
  };
  CHECK(after(kMe, 6, 0, 4).through == BallParts::kArms && after(kMe, 6, 0, 4).takes == 0x0E);           // his own touch: let_go_after_touch
  CHECK(after(kMe, 6, 1, 4).takes == 0x0E);
  CHECK(after(kOther, 6, 1, 4).through == 0 && after(kOther, 6, 1, 4).takes == 0);                       // another one's: he is solid for it at once
  CHECK(after(kOther, 6, 6, 4).through == BallParts::kArms && after(kOther, 6, 6, 4).takes == 0);        // and later plays it no longer
  CHECK(after(kOther, 6, 11, 4).takes == 0x0E);
  CHECK(after(kOther, 6, 1, 20).through == BallParts::kArms);                                            // who keeps the ball away lets it pass
  CHECK(after(kOther, 11, 1, 4).through == BallParts::kArms && after(kOther, 11, 4, 4).through == 0);    // a slide's touch: three frames later
  CHECK(after(kMe, 13, 1, 4).takes == 0 && after(kMe, 13, 2, 4).takes == 0x0E);                          // it only hit somebody
}

// The ball leaves through what he has played it with.
void own_touch() {
  const auto through = [](int32_t action, int32_t duel_step = 0, int32_t technique = 0) {
    BallParts parts{.takes = 0x0E};
    let_go_after_touch(parts, action, duel_step, technique);
    CHECK((parts.takes & parts.through) == 0);
    return parts.through;
  };
  constexpr uint32_t kLegs = BallParts::kLegs, kArms = BallParts::kArms, kTrunk = BallParts::kTrunk;
  CHECK(through(4) == (kLegs | kArms) && through(7) == (kLegs | kArms | kTrunk) && through(13) == kLegs);
  CHECK(through(8, 0, 1) == (kLegs | kArms | kTrunk) && through(8, 0, 2) == kLegs);
  CHECK(through(56) == (kArms | kTrunk) && through(58) == (kLegs | kArms));
  CHECK(through(72, 14) == (kLegs | kArms) && through(72, 3) == 0 && through(2) == 0);
}
}  // namespace

int main() {
  contacts(), starts(), touches_forgotten(), own_touch();
  std::printf("ball parts: %s\n", fails ? "FAILED" : "passed");
  return fails != 0;
}
