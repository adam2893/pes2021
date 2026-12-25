// A copy of the state of a match is a snapshot (criterion A-10 of docs/me/slice-a.md): matches that start from equal states stay equal in every
// frame, also when another match runs in between, and a state that is put back gives the same match again. Made-up tuning values, no game data.
#include <cstdio>
#include <vector>

#include "match/match_frame.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
constexpr int kFrames = 240;

BallConstants made_up_constants() {
  BallConstants c;
  c.air_resist_normal = 1;
  c.drag_speed_max = 100, c.drag_speed_min = 60;
  c.magnus_rate = 0.04f;
  c.bound_rate = {0.5f, 0.6f, 0.7f, 0.5f, 0.5f, 0.5f};
  c.friction_roll_rate_max.fill(0.9f), c.friction_roll_rate_min.fill(0.9f), c.friction_roll_rate_stop.fill(0.9f);
  c.friction_roll_speed_max.fill(20), c.friction_roll_speed_min.fill(5), c.friction_roll_speed_stop.fill(1);
  c.grounder_prob.fill(1), c.grounder_speed = 1000;
  c.stop_speed = 0.2f;
  c.roll_to_speed_max_roll = 8;
  return c;
}

const BallConstants kConstants = made_up_constants();
const PitchMeasures kPitch{{52.5f, 3.66f, 2.44f, 0.12f, 0.12f}, 34, 47, 9.16f, 36, 20.16f, 2.5f, 54.3f, 54.4f, 9.15f};
const GoalNet kNet(kPitch);
// Boards across the way of the ball, 6 m from the middle.
const std::vector<Solid> kBoards{{ContactKind::Surroundings, {make_face({Vec3{6, 0, -5}, Vec3{6, 3, -5}, Vec3{6, 3, 5}, Vec3{6, 0, 5}}), make_face({Vec3{6, 0, 5}, Vec3{6, 3, 5}, Vec3{6, 3, -5}, Vec3{6, 0, -5}})}}};
const Stadium kStadium{kConstants, kPitch, kNet, kBoards, {.steps_per_second = 54}};

// Every 60 frames a player kicks the ball as his generator says.
void play_frame(MatchState& s) {
  AroundBall around;
  around.situation = {kPitch.goal.line, kPitch.half_width, 1, 1, 0};
  for (int i = 0; i < kPlayers; ++i) around.players[static_cast<size_t>(i)] = {.squad_place = i, .x = static_cast<float>(i), .height = 1.8f};
  begin_frame(s);
  if (s.frame % 60 == 1) {
    KickRecord& kick = s.kicks[s.frame / 60];
    MatchRandom& random = s.random[s.frame / 60];
    kick.touches = true, kick.method = KickMethod::Given;
    kick.given_velocity = {0.15f + static_cast<float>(random.below(100)) * 0.001f, 0.04f, static_cast<float>(random.either_way(100)) * 0.0002f};
    kick.has_side_spin = true, kick.side_spin = 3;
  }
  finish_ball_frame(s, kStadium, around);
}

MatchState at_kick_off(uint32_t seed) {
  MatchState s;
  for (uint32_t i = 0; i < kPlayers; ++i) s.random[i] = {seed + i};
  AroundBall around;
  around.in_scene = Vec3{0, kBallRadius, 0};
  begin_frame(s);
  finish_ball_frame(s, kStadium, around);
  return s;
}

std::vector<uint64_t> play(MatchState& s, int frames) {
  std::vector<uint64_t> sums;
  for (int i = 0; i < frames; ++i) play_frame(s), sums.push_back(checksum(s));
  return sums;
}
}  // namespace

int main() {
  const MatchState start = at_kick_off(1);
  MatchState first = start;
  const std::vector<uint64_t> sums = play(first, kFrames);

  bool boards = false, moved = false;                     // the match must contain what the test is about
  MatchState watched = start;
  for (int i = 0; i < kFrames; ++i) {
    play_frame(watched);
    boards |= watched.ball.hit_goal || watched.ball.now.velocity.x < 0;
    moved |= pes::math::length(watched.ball.now.position) > 5;
    if (i > 0) CHECK(sums[static_cast<size_t>(i)] != sums[static_cast<size_t>(i) - 1]);
  }
  CHECK(boards && moved);

  MatchState second = start, other = at_kick_off(2);      // side by side with another match: nothing outside the state
  bool apart = false;
  for (const uint64_t sum : sums) {
    play_frame(other), play_frame(second);
    CHECK(checksum(second) == sum);
    apart |= checksum(other) != sum;
  }
  CHECK(apart);

  MatchState third = start;                               // a snapshot in the middle, put back over a match that went on
  play(third, 100);
  const MatchState snapshot = third;
  play(third, 77);
  third = snapshot;
  const std::vector<uint64_t> rest = play(third, kFrames - 100);
  CHECK(std::vector<uint64_t>(sums.begin() + 100, sums.end()) == rest);

  MatchState changed = start;                             // the smallest change shows
  changed.random[21].state ^= 1;
  CHECK(checksum(changed) != checksum(start));

  std::printf("match_state: %d frames, %s\n", kFrames, fails ? "FAILED" : "passed");
  return fails != 0;
}
