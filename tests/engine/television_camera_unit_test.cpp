// The television camera on a made-up pitch. The expected numbers follow from the rules that were read, not from a picture of the original.
#include <cmath>
#include <cstdio>

#include "scene/television_camera.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes::scene;
using Play = TelevisionCamera::Play;

static bool is(float a, float b, float off = 1e-3f) { return std::abs(a - b) < off; }
// Where a place stands in the picture, from the middle, as a share of half its height.
static float across(const Camera& c, const Point& p) {
  const float dx = c.target.x - c.eye.x, dy = c.target.y - c.eye.y, dz = c.target.z - c.eye.z, flat = std::hypot(dx, dz), length = std::hypot(flat, dy);
  const float x = p.x - c.eye.x, y = p.y - c.eye.y, z = p.z - c.eye.z;
  return (x * -dz + z * dx) / flat / ((x * dx + y * dy + z * dz) / length) / std::tan(c.angle * 0.00872664626f);
}

int main() {
  // At the start: behind the near touchline, turned after what it looks at, the angle with the slider's height in the middle.
  Play play;
  TelevisionCamera camera;
  const Camera first = camera.follow(play);
  CHECK(is(first.target.x, 0) && is(first.target.y, 0.5f) && is(first.target.z, 0));
  CHECK(is(first.eye.x, 0) && is(first.eye.y, 21) && is(first.eye.z, 70));
  CHECK(is(first.angle, 14.41f * 1.2f) && first.nearest == 25);
  for (int i = 0; i < 200; ++i) camera.follow(play);
  CHECK(is(camera.camera().target.x, 0) && is(camera.camera().angle, first.angle));  // nothing moves, nothing drifts

  // It goes after the ball slowly and without a jerk, never past the edge, and turns with 0.39 of the way.
  float before = 0, speed = 0, jerk = 0, quickest = 0;
  for (int i = 0; i < 600; ++i) {
    play.ball_step = {play.ball.x < 30 ? 0.15f : 0, 0, 0}, play.ball.x += play.ball_step.x;
    const Camera& c = camera.follow(play);
    const float now = c.target.x - before;
    jerk = std::max(jerk, std::abs(now - speed)), quickest = std::max(quickest, now), speed = now, before = c.target.x;
    CHECK(is(c.eye.x, c.target.x * 0.39f) && std::isfinite(c.angle));
  }
  const float edge = play.half_length + 3 - (play.half_length + 3 - 46.72f) * camera.camera().angle / 14.41f;
  CHECK(before > 20 && before <= edge + 0.01f);
  CHECK(jerk < 0.25f && quickest < 0.6f);
  camera.jump(), play.ball = {-52, 0, 30};
  CHECK(camera.follow(play).target.x < -30);  // at once

  // A team-mate ahead is brought into the picture, and the picture widens for him; an opponent's goalkeeper far away is not.
  const auto settled = [](Play p) {
    TelevisionCamera c;
    for (int i = 0; i < 900; ++i) p.frames = uint32_t(i), c.follow(p);
    return c.camera();
  };
  play = {}, play.side = 0, play.men[3] = {true, {1, 0, 0}};
  const Camera alone = settled(play);
  play.men[9] = {true, {18, 0, 4}};
  const Camera both = settled(play);
  CHECK(both.target.x > alone.target.x + 1);
  CHECK(std::abs(across(both, {18, 0, 4})) < 16 / 9.0f && std::abs(across(both, {})) < 16 / 9.0f);
  play.men[9].there = false, play.men[11] = {true, {51, 0, 0}};
  CHECK(is(settled(play).target.x, alone.target.x));
  // The other way round for the other side: as in a mirror.
  Play mirrored = {};
  mirrored.side = 1, mirrored.men[14] = {true, {-1, 0, 0}}, mirrored.men[20] = {true, {-18, 0, 4}};
  const Camera there = settled(mirrored);
  CHECK(is(there.target.x, -both.target.x, 0.05f) && is(there.target.z, both.target.z, 0.05f) && is(there.angle, both.angle, 0.05f));

  // The settings: nearer with the zoom, higher, and with the highest angle the eye stays where it is and only turns.
  play = {}, play.ball = {20, 0, 0};
  const auto stands = [&play](int zoom, int height, int angle) { TelevisionCamera c({zoom, height, angle}); return c.follow(play); };
  CHECK(is(stands(10, 3, 6).eye.z, 50) && is(stands(10, 3, 6).eye.y, 15) && is(stands(0, 3, 6).eye.z, 74) && is(stands(2, 3, 6).eye.z, 70));
  CHECK(is(stands(2, 10, 6).eye.y, 24.5f) && is(stands(2, 0, 6).eye.y, 19.6f));
  CHECK(is(stands(2, 3, 10).eye.x, 0) && is(stands(2, 3, 0).eye.x, stands(2, 3, 0).target.x) && stands(2, 3, 0).eye.x > 1);

  std::printf("%s\n", failures ? "television_camera_unit: failed" : "television_camera_unit: ok");
  return failures != 0;
}
