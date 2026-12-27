// The match with a steered player is one state (criterion B-10 of docs/me/slice-b.md): put back in the middle of a dribble, a trap, a kick or a skill move,
// it goes on bit for bit, whatever was played in between. The scenes are the examples in docs/me. Needs PES_DATA (the game's Data folder); 77 without it.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match_cli.h"
#include "practice.h"

using namespace pes::platform;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
constexpr int kEvery = 45, kAstray = 20;
constexpr int32_t kShot = 10;   // PlayerAction::kind

void scene(const std::string& data, const std::string& name) {
  const Controlled c = parse_control(std::string(SOURCE_DIR) + "/docs/me/" + name + "-example.txt");
  Pad pad;
  std::vector<Pad> pads;
  for (int32_t frame = 0; frame < c.frames; ++frame) {
    if (const auto now = c.pads.find(frame); now != c.pads.end()) pad = now->second;
    pads.push_back(pad);
  }
  Practice first(data, c.traits, c.seed), second(data, c.traits, c.seed);
  set_up(first, c), set_up(second, c);
  std::array<int, 32> frames_in{};
  size_t frame = 0, equal = 0;
  int apart = 0, restored = 0, wants = 0, shots = 0, played = 1;
  for (const Pad& now : pads) {
    if (frame % kEvery == kEvery - 1) {
      const auto snapshot = std::make_unique<MatchState>(second.state());
      const Pad other{Pad::shoot | Pad::sprint, {Stick{static_cast<float>(frame * 37 % 360), 1.0f}, Stick{}}};
      for (int i = 0; i < kAstray; ++i) second.frame(other);
      apart += checksum(second.state()) != checksum(*snapshot);
      second.restore(*snapshot), ++restored;
    }
    const int32_t action = first.state().actions[Practice::kPlayer].kind, clip = first.state().motion[Practice::kPlayer].clip;
    first.frame(now), second.frame(now);
    // A hard shot keeps him to the end of its movement (0x14071CAC0), whatever the stick asks for.
    if (action == kShot && first.state().actions[Practice::kPlayer].kind != kShot) {
      CHECK(played >= pes::anim::match_frames(first.animation().info.ends.at(clip).blend_out, 1.0f, Practice::kRate));
      ++shots;
    }
    played = first.state().motion[Practice::kPlayer].clip == clip ? played + 1 : 1;
    equal += checksum(first.state()) == checksum(second.state()), ++frame;
    wants += first.state().commands[Practice::kPlayer].wants_ball != 0;
    ++frames_in[static_cast<size_t>(first.state().actions[Practice::kPlayer].kind) % frames_in.size()];
  }
  std::printf("%s: %zu of %zu frames equal, put back %d times; frames moving %d, with the ball %d, taking it %d, kicking %d, in a skill move %d\n", name.c_str(), equal, frame, restored, frames_in[2] + frames_in[3],
              frames_in[4], frames_in[7], frames_in[8] + frames_in[9] + frames_in[10], frames_in[18]);
  CHECK(equal == frame && apart == restored && restored > 0);
  // From the first frame of a kick button until the kick is done he wants the ball; not after it, and not without a button.
  std::printf("  wants the ball for %d frames\n", wants);
  CHECK((wants > 0) == (name == "shoot") && first.state().commands[Practice::kPlayer].wants_ball == 0);
  CHECK((shots > 0) == (name == "shoot"));
  auto changed = std::make_unique<MatchState>(first.state());
  changed->motion[Practice::kPlayer].position.x += 1e-5f;   // the check can fail
  CHECK(checksum(*changed) != checksum(first.state()));
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  if (data == nullptr) return std::puts("skipped: PES_DATA is not set"), 77;
  for (const char* name : {"control", "dribble", "trap", "shoot", "skill"}) scene(data, name);
  std::printf("practice: %s\n", fails ? "FAILED" : "passed");
  return fails != 0;
}
