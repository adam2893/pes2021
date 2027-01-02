// The port of a man who goes and gets the ball (get_ball.h), with the situation packed by get_ball_live.py. What he asks of his own movement is answered with the original's own answers; a question that the
// original did not ask is counted.
#include <cmath>
#include <cstring>
#include <span>
#include <stdexcept>
#include <vector>

#include "match/get_ball.h"
#include "port_memory.h"

using namespace pes::match;
namespace {
struct Asked : GetBallQuestions {
  struct To { float x, z; int32_t pace, looks, stops, known; float seconds; int32_t on_the_way; };
  struct Ahead { int32_t action, pace, after; float way, height; int32_t frame; float kick_way; int32_t known; Vec3 offset; };
  std::vector<To> tos;
  std::vector<Ahead> aheads;
  int32_t others = 0;
  std::optional<ReachTime> to(const ReachQuestion& q) override {
    for (const To& t : tos) {
      if (t.x != q.place.x || t.z != q.place.z || t.pace != q.pace || (t.looks != 0) != q.looks_elsewhere || (t.stops != 0) != q.stops) continue;
      return t.known ? std::optional<ReachTime>({.seconds = t.seconds, .on_the_way = t.on_the_way != 0}) : std::nullopt;
    }
    ++others;
    return std::nullopt;
  }
  std::optional<Vec3> ahead(int32_t action, const AheadQuestion& q) override {
    for (const Ahead& a : aheads) {
      if (a.action != action || a.pace != q.pace || a.after != q.pace_after || a.way != q.way || a.height != q.height || a.frame != q.frame || a.kick_way != q.kick_way) continue;
      return a.known ? std::optional<Vec3>(a.offset) : std::nullopt;
    }
    ++others;
    return std::nullopt;
  }
};
}  // namespace

// Blocks: the pitch's measures, the ball, the distances that the match keeps, the rest of the sight, the questions and answers, what he keeps, the answer.
void run_get_ball(std::span<const PortBlock> b) {
  BallPath path;
  ball_path(Memory(b[1], false), path);
  const PitchMeasures pitch = pitch_measures(b[0]);
  MatchBoard board{.ball = path, .pitch = pitch};
  board.kept = Packed(b[2]).next<KeptDistances>();
  Packed in(b[3]), questions(b[4]);
  const auto number = [&] { return in.next<int32_t>(); };
  const auto real = [&] { return in.next<float>(); };
  const auto place = [&] { return in.next<Vec3>(); };
  GetBallSight s{.board = board};
  for (BoardPlayer& p : board.players) {
    p.place = place(), p.step = place(), p.expected = place(), p.aim = place(), p.facing = real(), p.gait = number(), p.action = number(), p.played = number(), p.touch = number(), p.work = number();
    p.height_cm = number(), p.jump = number(), p.kmh = real(), p.ball_way = real(), p.meets_ball = place(), p.newest_meeting = place(), p.soon = number(), p.meets_in = number();
  }
  for (GetBallSight::Man& m : s.men) m.plays = number() != 0, m.work_before = number(), m.contests = number() != 0, m.kind = static_cast<GetBallKind>(number());
  s.sends_to = in.next<std::array<float, 22>>();
  for (auto& side : board.arrivals) for (Arrival& a : side) a.player = number(), a.frames = real();
  board.owner = number(), board.next = number(), board.next_place = place(), board.phase = number(), board.frame = number(), board.restart.kind = number(), board.restart.side = number();
  s.player = number(), s.up = number(), s.side_has_ball = number() != 0, s.first_other = number(), s.sent_other = number(), s.other_keeper = number();
  s.touch.kind = number(), s.touch.side = number(), s.touch.frame = number(), s.touch.receiver = number(), s.since = number(), s.ball_way = real();
  Runner runner;
  runner.body = real(), runner.speed = static_cast<uint8_t>(number()), runner.acceleration = static_cast<uint8_t>(number()), runner.defence = static_cast<uint8_t>(number());
  runner.short_energy = static_cast<uint8_t>(number()), runner.work = number();
  s.runner = &runner;
  s.at_run = place(), s.at_run_in = number(), s.next_action = number(), s.next_way = real(), s.next_kick = number(), s.kick_work = number(), s.kick_way = real();
  s.ordered = number() != 0, s.ordered_to = place(), s.hurries = number() != 0, s.body_facing = real(), s.runs_to = real(), s.mean_step = place(), s.body_size = real(), s.stops = place();
  s.way = in.next<WayPlan>(), s.ball_out = number() != 0, s.ball_collided = number() != 0;
  if (in.left() != 0) throw std::runtime_error("the sight has another size");

  Asked asked;
  asked.tos.resize(questions.next<uint32_t>());
  for (Asked::To& t : asked.tos) t = questions.next<Asked::To>();
  asked.aheads.resize(questions.next<uint32_t>());
  for (Asked::Ahead& a : asked.aheads) a = questions.next<Asked::Ahead>();

  auto memory = Packed(b[5]).next<GetBallMemory>();
  const GetBallOrder order = get_ball(s, memory, asked);
  memory.order.free = true;                  // the original says it to this frame alone
  struct Answer {
    GetBallMemory memory;
    Vec3 target, looks_at, second;
    int32_t pace, action;
    float speed;
    int32_t early, style;
    float wanted;
    int32_t others;
  } answer{memory, order.target, order.looks_at, order.second, order.pace, order.action, order.speed, order.early, order.style, order.wanted, asked.others};
  Memory(b[6], true)(0, answer);
}
