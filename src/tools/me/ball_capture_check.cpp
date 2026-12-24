// The ported ball against a recorded match. Input: the shipped ball.o section and, per recorded frame, the state of the ball's simulation
// (made by src/tools/me/ball_states.py from the recordings of src/tools/vm/me_record.ps1, or from a run of replay_frames.py).
// Three checks, all bit for bit:
// - Step: between two frames the game appends a few steps to the ball's path. The port must give the next recorded state after 1 to 4
//   steps.
// - Flight: a kick or a touch replaces the path. From the recorded launch the port computes the whole path of about 250 steps; its end
//   must be the recorded state.
// - Seen: in the frames after a launch the ball stands where that path puts it, with the velocity and rotation the match works with.
// A few samples hold the ball of the next frame already: the recorder read them while that frame was computed. They are counted apart.
// The game rounds the rotation once more (see_ball) in a later step of the frame. So the recorder can read it before that, and the recorded
// launch rotation is not always the one the path was computed with: such a flight is off by the last digit, and is counted apart.
// Frames that fit neither are counted by kind; a ball that is carried (no velocity, above the ground) follows a player, not this code.
// One frame is known to differ: a goalkeeper lets go of the ball, and another step of the match sets its state. Any other difference fails.
// usage: ball_capture_check [states.bin [<prefix>]]; default $PES_PRIVATE/me/session1/ball/frames.bin, skips (77) without it.
//        With <prefix> the port's ball is written as a run, <prefix>_m<match>_000.bin, for match_report.py.
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "match/ball_motion.h"

using namespace pes::match;
using Words = std::array<uint32_t, 35>;  // the part of the state the original functions use

static BallState state_of(const Words& w) {
  BallState s;
  const auto f = [&](size_t i) { return std::bit_cast<float>(w[i]); };
  const auto v = [&](size_t i) { return Vec3{f(i), f(i + 1), f(i + 2)}; };
  s.position = v(0), s.velocity = v(3), s.angular_momentum = v(6), s.no_spin_time = f(10);
  for (size_t i = 0; i < s.no_spin_sequence.size(); ++i) s.no_spin_sequence[i] = v(11 + 3 * i);
  s.no_spin = (w[29] & 0xFF) != 0, s.surface = w[30], s.rotation = {f(31), f(32), f(33), f(34)};
  return s;
}

// 0 = equal; otherwise a bit per group that differs: 1 position, 2 velocity, 4 spin, 8 timer or flag, 16 rotation
static int difference(const BallState& a, const BallState& b) {
  const auto same = [](float x, float y) { return std::bit_cast<uint32_t>(x) == std::bit_cast<uint32_t>(y); };
  const auto equal = [&](const Vec3& x, const Vec3& y) { return same(x.x, y.x) && same(x.y, y.y) && same(x.z, y.z); };
  return !equal(a.position, b.position) | !equal(a.velocity, b.velocity) << 1 | !equal(a.angular_momentum, b.angular_momentum) << 2 |
         (a.no_spin != b.no_spin || !same(a.no_spin_time, b.no_spin_time)) << 3 |
         !(same(a.rotation.x, b.rotation.x) && same(a.rotation.y, b.rotation.y) && same(a.rotation.z, b.rotation.z) &&
           same(a.rotation.w, b.rotation.w)) << 4;
}

template <class T>
static bool same(const T& a, const T& b) { return std::memcmp(&a, &b, sizeof a) == 0; }
static bool last_digit(const Quaternion& a, const Quaternion& b) {
  return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z) + std::fabs(a.w - b.w) < 2e-6f;
}

// Writes the port's ball in the format of the recordings (src/tools/me/recording.py): two windows, each frame as the difference to the last.
class Run {
 public:
  explicit Run(const std::string& path) : out_(path, std::ios::binary) {
    const std::string header = "ball.object+100 24 0\nball.object+224 16 0\n";
    const auto size = static_cast<uint32_t>(header.size());
    out_.write("H", 1).write(reinterpret_cast<const char*>(&size), 4) << header;
  }
  void add(uint32_t frame, const BallSeen& ball) {
    static_assert(sizeof(BallSeen) == 40);
    std::array<uint32_t, 10> now{}, delta{};
    std::memcpy(now.data(), &ball, sizeof ball);
    for (size_t i = 0; i < now.size(); ++i) delta[i] = now[i] ^ last_[i];
    last_ = now;
    const std::array<char, 10> stable_no_time{0, 1};
    out_.write("F", 1).write(reinterpret_cast<const char*>(&frame), 4).write(stable_no_time.data(), 10).write(reinterpret_cast<const char*>(delta.data()), 40);
  }

 private:
  std::ofstream out_;
  std::array<uint32_t, 10> last_{};
};

constexpr std::pair<uint32_t, uint32_t> kReleased{0, 1183};  // match, frame

int main(int argc, char** argv) {
  const char* root = std::getenv("PES_PRIVATE");
  if (argc < 2 && !root) return std::puts("skipped: PES_PRIVATE is not set"), 77;
  const std::string path = argc > 1 ? argv[1] : std::string(root) + "/me/session1/ball/frames.bin";
  std::ifstream in(path, std::ios::binary);
  if (!in && argc < 2) return std::printf("skipped: %s is not there\n", path.c_str()), 77;
  const std::vector<char> b{std::istreambuf_iterator<char>(in), {}};
  uint32_t n = 0;
  if (b.size() < 4) return std::puts("no input"), 2;
  std::memcpy(&n, b.data(), 4);
  if (n > b.size() - 4) return std::puts("input is truncated"), 2;
  const BallConstants constants = decode_ball_constants({reinterpret_cast<const uint8_t*>(b.data()) + 4, n});
  struct Row { uint32_t match, frame; float rate; Words words, now; };
  static_assert(sizeof(Row) == 292);
  std::vector<Row> rows((b.size() - 4 - n) / sizeof(Row));
  std::memcpy(rows.data(), b.data() + 4 + n, rows.size() * sizeof(Row));

  std::map<uint32_t, std::map<std::string, size_t>> tally;
  std::map<int, size_t> kinds;
  size_t shown = 0, equal = 0, unexpected = 0, seen = 0, off_by_a_digit = 0;
  std::vector<BallState> course;  // of the last launch
  uint32_t launched_at = 0;
  Vec3 before_path;
  std::map<uint32_t, Run> runs;
  // The ball in frame c on the path of the last launch.
  const auto look = [&](const Row& c, std::map<std::string, size_t>& t) {
    const size_t k = c.frame - launched_at - 1;
    if (k >= course.size()) return course.clear();
    const BallSeen ball = see_ball(k == 0 ? before_path : course[k - 1].position, course[k], c.rate);
    const BallState now = state_of(c.now);
    if (argc > 2) runs.try_emplace(c.match, std::string(argv[2]) + "_m" + std::to_string(c.match) + "_000.bin").first->second.add(c.frame, ball);
    if (k + 1 < course.size() && same(course[k + 1].position, now.position) && !same(ball.position, now.position))
      return void(++t["read during the next frame"]);
    if (!same(ball.position, now.position) || !same(ball.velocity, now.velocity)) {
      ++t["SEEN DIFFERENT"], ++unexpected;
      if (shown++ < 25) std::printf("match %u frame %u: the ball is not where the flight from frame %u puts it\n", c.match, c.frame, launched_at);
      return course.clear();
    }
    ++seen;
    if (same(ball.rotation, now.rotation)) ++t["EQUAL seen"];
    else if (same(course[k].rotation, now.rotation)) ++t["EQUAL seen, rotation not yet rounded"];
    else if (last_digit(ball.rotation, now.rotation)) ++t["EQUAL seen, last digit of the rotation"], ++off_by_a_digit;
    else ++t["SEEN DIFFERENT, rotation"], ++unexpected;
  };
  for (size_t i = 1; i < rows.size(); ++i) {
    const Row &a = rows[i - 1], &c = rows[i];
    if (a.match != c.match) continue;
    auto& t = tally[a.match];
    if (c.frame != a.frame + 1) { ++t["not consecutive"], course.clear(); continue; }
    const BallState want = state_of(c.words);
    if (a.words == c.words) { ++t["state unchanged"], look(c, t); continue; }
    BallState s = state_of(a.words);
    const bool moving = s.velocity.x != 0 || s.velocity.y != 0 || s.velocity.z != 0;
    int steps = 0, first = 0;
    while (++steps <= 4) {
      step_ball(s, constants, 1.0f / a.rate);
      const int d = difference(s, want);
      if (steps == 1) first = d;
      if (d == 0) break;
    }
    if (steps <= 4) { equal += moving, ++t[(moving ? "EQUAL moving, steps " : "EQUAL at rest, steps ") + std::to_string(steps)], look(c, t); continue; }
    course.clear();
    BallState launch = state_of(c.now);
    launch.no_spin_time = 0;
    int flight = 0;
    for (const bool launched : {true, false}) {
      const std::vector<BallState> flown = simulate_ball(launch, constants, c.rate, launched, 260);
      for (int k = 200; k < 260 && flight == 0; ++k)
        if ((difference(flown[static_cast<size_t>(k)], want) & 15) == 0) flight = k + 1;
      if (flight == 0) continue;
      const Quaternion& end = flown[static_cast<size_t>(flight) - 1].rotation;
      const bool exact = same(end, want.rotation);
      if (!exact && !last_digit(end, want.rotation)) ++unexpected;
      ++t[std::string("EQUAL flight") + (launched ? ", launch step" : "") + ", steps " + std::to_string(flight) + (exact ? "" : ", last digit of the rotation")];
      course = flown, launched_at = c.frame, before_path = launch.position;
      break;
    }
    if (flight != 0) continue;
    if (want.velocity.x == 0 && want.velocity.y == 0 && want.velocity.z == 0) { ++t["carried"]; continue; }
    ++t["DIFFERENT"], ++kinds[first];
    unexpected += std::pair{a.match, a.frame} != kReleased;
    const BallState before = state_of(a.words);
    if (shown++ < 25)
      std::printf("match %u frame %u: differs (groups %d) at (%.3f %.3f %.3f), next (%.3f %.3f %.3f)\n", a.match, a.frame, first,
                  before.position.x, before.position.y, before.position.z, want.position.x, want.position.y, want.position.z);
  }
  for (const auto& [m, t] : tally)
    for (const auto& [k, v] : t) std::printf("match %u: %-40s %zu\n", m, k.c_str(), v);
  for (const auto& [k, v] : kinds) std::printf("groups that differ %d: %zu\n", k, v);
  std::printf("moving steps equal %zu, frames seen equal %zu, unexpected differences %zu\n", equal, seen, unexpected);
  if (off_by_a_digit * 20 > seen) return std::puts("the last digit of the rotation is wrong too often: the rounding itself differs"), 1;
  return equal == 0 || seen == 0 || unexpected != 0;
}
