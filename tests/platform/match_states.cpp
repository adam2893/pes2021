// The fingerprint of the match's whole state after every frame of a recording (docs/me/control-example.txt): match_states <Data folder> <recording>...
// Two systems or two compilers calculate alike when their outputs are equal; src/tools/windows/states_diff.py names the first frame that differs.
#include <cstdio>
#include <exception>

#include "match_cli.h"

using namespace pes::platform;

int main(int argc, char** argv) try {
  if (argc < 3) return std::puts("match_states <Data folder> <recording>..."), 2;
  for (int i = 2; i < argc; ++i) {
    const Controlled c = parse_control(argv[i]);
    Practice practice(argv[1], c.traits, c.seed);
    set_up(practice, c);
    std::printf("recording %d, %d frames\n", i - 1, c.frames);
    Pads pads;
    for (int32_t frame = 0; frame < c.frames; ++frame) {
      if (c.resets.contains(frame)) set_up(practice, c);
      press(c, frame, pads);
      play_frame(practice, c, pads);
      std::printf("%d %016llx\n", frame, static_cast<unsigned long long>(checksum(practice.state())));
    }
  }
  return 0;
} catch (const std::exception& e) {
  return std::fprintf(stderr, "%s\n", e.what()), 1;
}
