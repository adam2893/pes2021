// The port of what the computer's goalkeeper does with the ball in his hands (keeper_hands.h), with the situation packed by hands_live.py.
#include <vector>

#include "match/keeper_hands.h"
#include "walk_port.h"

using namespace pes::match;

// Blocks: the six of the situation (WalkScene), the question, the answer, the sections gk.o and goalKick.o.
void run_hands(std::span<const PortBlock> b) {
  const WalkScene scene(b.first<6>());
  Packed in(b[6]);
  const auto number = [&] { return in.next<int32_t>(); };
  const HandReach reach = decode_hand_reach({b[8].data, b[8].size}, {b[9].data, b[9].size});
  HandsSight v{.around = scene.sight, .reach = reach, .player = number()};
  v.held_frames = number(), v.throws_far = number() != 0, v.low_punts = number() != 0, v.counters = number() != 0;
  v.heights = in.next<std::array<int32_t, kShapeMen>>();
  for (bool& asks : v.asks) asks = number() != 0;
  auto plan = in.next<HandsPlan>();
  std::vector<PlannedPass> plays(static_cast<size_t>(number()));
  for (PlannedPass& play : plays) play = in.next<PlannedPass>();
  v.plans = plays;
  int32_t work = play_from_hands(v, plan);
  const Memory out(b[7], true);
  out(0, work), out(4, plan);
}
