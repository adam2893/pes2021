// The port of a man who waits until he can react (wait_to_react.h), with the situation packed by wait_live.py.
#include <array>
#include <span>
#include <stdexcept>

#include "match/wait_to_react.h"
#include "port_memory.h"

using namespace pes::match;

// Blocks: the ball, the distances that the match keeps, the rest of the sight, what he keeps, the answer.
void run_wait_to_react(std::span<const PortBlock> b) {
  BallPath path;
  ball_path(Memory(b[0], false), path);
  const PitchMeasures pitch;
  MatchBoard board{.ball = path, .pitch = pitch};
  board.kept = Packed(b[1]).next<KeptDistances>();
  Packed in(b[2]);
  const auto number = [&] { return in.next<int32_t>(); };
  const auto real = [&] { return in.next<float>(); };
  const auto place = [&] { return in.next<Vec3>(); };
  const int32_t player = number();
  BoardPlayer& he = board.players[static_cast<size_t>(player)];
  he.place = place(), he.step = place(), he.expected = place(), he.aim = place(), he.looks_at = place(), he.meets_ball = place();
  he.facing = real(), he.ball_way = real(), he.gait = number(), he.action = number();
  board.frame = number(), board.owner = number();
  const int32_t since = number(), had_it = number(), receiver = number();
  const bool plays_now = number() != 0;
  const int32_t task = number(), next_task = number(), task_frames = number();
  const Vec3 covers = place();
  const bool keeps_eyes = number() != 0;
  std::array<BallHistory::Touch, 8> touches;
  for (BallHistory::Touch& t : touches) t.kind = number(), t.player = number(), t.frame = number();
  const auto way = in.next<WayPlan>();
  if (in.left() != 0) throw std::runtime_error("the sight has another size");

  auto memory = Packed(b[3]).next<WaitMemory>();
  const WaitOrder order = wait_to_react({.board = board, .player = player, .since = since, .had_it = had_it, .touches = touches, .receiver = receiver, .plays_now = plays_now, .way = way, .task = task,
                                         .next_task = next_task, .task_frames = task_frames, .covers = covers, .keeps_eyes = keeps_eyes}, memory);
  struct Answer { WaitMemory memory; WaitOrder order; } answer{memory, order};
  Memory(b[4], true)(0, answer);
}
