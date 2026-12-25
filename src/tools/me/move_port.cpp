// The rules of movement on the original's memory layout. Blocks: match_port.h.
#include <cstdlib>
#include <memory>
#include <string>

#include "anim/animation_data.h"
#include "match/player_frame.h"
#include "match/player_move.h"
#include "match/player_move_rules.h"
#include "pc/exe_tables.h"
#include "port_memory.h"
#include "vfs/vfs.h"

namespace {
using namespace pes::match;
using Blocks = std::span<const PortBlock>;

const pes::anim::AnimationData& animation() {
  static const auto data = [] {
    const char* game = std::getenv("PES_DATA");
    if (!game) throw std::runtime_error("PES_DATA is not set");
    pes::vfs::Vfs files;
    files.mount_game(game);
    return pes::anim::load_animation_data(files, pes::platform::read_clip_names(std::string(game) + "/../PES2021.exe"));
  }();
  return data;
}

void gait(const Memory& m, Gait& g) { m.as<uint8_t>(0, g.exact), m(4, g.speed), m(8, g.style), m(12, g.speed_class), m(16, g.direction); }

// The kept values, from the action object at 10096 on; the working copy has them at other places.
void memory(const Memory& a, MoveMemory& m) {
  a(10096, m.turn_rest), a(10100, m.goal), a(10104, m.drift), a(10108, m.time), a(10112, m.limit);
  gait(a.at(10120), m.now), gait(a.at(10140), m.before);
  a(10160, m.foot), a.as<int8_t>(10161, m.run_set), a(10164, m.pace);
  a(10168, m.start_way), a(10172, m.start_seconds), a(10176, m.stop_way), a(10180, m.stop_seconds), a(10184, m.change_way), a(10188, m.change_seconds);
  a(10192, m.clip_time), a(10196, m.fade), a(14156, m.steer), a(14160, m.turn_scale);
}
void working(const Memory& w, MoveMemory& m) {
  w(92, m.turn_rest), w(96, m.goal), w(100, m.drift), w(104, m.time), w(108, m.limit);
  gait(w.at(112), m.now), gait(w.at(132), m.before);
  w(152, m.foot), w.as<int8_t>(320, m.run_set), w(296, m.pace);
  w(156, m.start_way), w(160, m.start_seconds), w(164, m.stop_way), w(168, m.stop_seconds), w(172, m.change_way), w(176, m.change_seconds);
  w(180, m.clip_time), w(184, m.fade);
}

void motion(const Memory& a, PlayerMovement& p) {
  a(8, p.position), a(20, p.position_before), a(32, p.facing), a(40, p.body_facing), a(3052, p.way);
  a.as<int8_t>(9308, p.state), a.as<int8_t>(9309, p.state_before), a.as<int16_t>(2784, p.clip), a.as<uint8_t>(9330, p.mirrored), a(9320, p.play_speed);
  int32_t spins = p.spins ? 2 : 0;
  a(1240, spins), p.spins = spins == 2;
  memory(a, p.memory);
}

MoveOrder move_order(const Memory& r) {
  MoveOrder o;
  int32_t look = 0;
  r(0, o.kind), r(20, o.look_at), r(32, o.target), r(84, look), r(88, o.style), r(92, o.speed), r(96, o.gesture), r(1480, o.kmh);
  o.look_elsewhere = look == 1 || look == 2, o.steers_back = look == 2;
  r.as<uint8_t>(1477, o.exact), r.as<uint8_t>(1468, o.early_turn), r(1469, o.sharp), r(1470, o.quick_start), r(1471, o.quick_start_2), r(1472, o.quick_start_3);
  r.as<uint8_t>(104 + 4, o.route_points);
  if (o.route_points) r(104 + 12 * (static_cast<size_t>(o.route_points) + 1), o.route_end);
  return o;
}

Runner runner(Packed& f) {
  Runner r;
  r.body = f.next<float>(), r.speed = f.next<uint8_t>(), r.acceleration = f.next<uint8_t>(), r.defence = f.next<uint8_t>(), r.short_energy = f.next<uint8_t>(), r.work = f.next<int32_t>();
  return r;
}

// What the movement of one player is given. Blocks: the action object, the request, the facts, the ball's path, a random generator, the results
// (laid out like the original's working copy), the section "freemove.o".
struct Given {
  PlayerMovement before;
  MoveOrder order;
  BallPath path;
  MoveConstants constants;
  MoveMatch match;
  MoveSituation s{animation(), constants, match, path};
  MatchRandom random;
  explicit Given(Blocks b);
};

Given::Given(Blocks b) {
  motion(Memory(b[0], false), before);
  order = move_order(Memory(b[1], false));
  Memory(b[3], false)(136, path.points);
  constants = decode_move_constants(std::span(b[6].data, b[6].size));
  Memory(b[4], false)(0, random.state);
  Packed f(b[2]);
  const auto whole = [&] { return f.next<int32_t>(); };
  const auto flag = [&] { return f.next<int32_t>() != 0; };
  const auto number = [&] { return f.next<float>(); };
  match.phase = whole(), match.frame = whole(), match.phase_frames = whole(), match.restart = whole(), match.scene = whole();
  match.restart_waits = flag(), match.wet = flag(), match.ball_dead = flag(), match.staged = flag(), match.relaxed_except = whole();
  match.half_length = number(), match.half_width = number(), match.area_line = number(), match.play_place = f.next<Vec3>(), match.rate = number();
  match.ball_owner = whole(), match.ball_way = number(), match.touch_kind = whole(), match.touch_player = whole(), match.touch_frame = whole(), match.dead_until = whole(), match.ball_velocity = f.next<Vec3>(), match.touch_velocity = f.next<Vec3>();
  s.player = whole(), s.runner = runner(f), s.runner.energy = static_cast<uint8_t>(whole()), s.height = number(), s.action = whole(), s.clip_frames = whole(), s.speed_class = whole(), s.playing_pace = number();
  s.takes_kick = flag(), s.covers = flag(), s.settled = flag(), s.active = flag(), s.runs_on = flag(), s.last_action = whole(), s.foot = whole(), s.blends_slowly = flag();
  s.kmh = number(), s.frames_left = number(), s.attack_side = number(), s.last_line = number(), s.team_defends = flag(), s.gets_pass = flag(), s.to_line = number(), s.own_goal = number(), s.other_goal = number();
  s.frames_since_ball = whole(), s.physical = static_cast<uint8_t>(whole()), s.balance = static_cast<uint8_t>(whole());
  s.heads_for = f.next<Vec3>(), s.recent_step = f.next<Vec3>(), s.left_foot = f.next<Vec3>(), s.right_foot = f.next<Vec3>(), s.head = f.next<Vec3>();
  for (MoveNeighbour& n : s.players) {
    n.position = f.next<Vec3>(), n.step = f.next<Vec3>(), n.facing = number(), n.way = number(), n.kmh = number(), n.work = whole(), n.action = whole(), n.clip = whole();
    n.action_value = number(), n.action_way = number(), n.action_counts = flag(), n.physical = static_cast<uint8_t>(whole()), n.holds_up = flag();
  }
  for (MoveOpponent& n : s.opponents) n.player = whole(), n.distance_squared = number(), n.way = number(), n.down = flag();
  s.contact.player = whole(), s.contact.push = f.next<Vec3>(), s.contact.pushes = flag();
  s.goalkeeper = flag(), s.unlimited = flag(), s.wanted = flag(), before.lean = f.next<std::array<float, 2>>();
}

// What a frame asks of the body, into the working copy.
void requests(const Memory& w, const MoveResult& r) {
  uint8_t is = r.clip.has_value();
  w(188, is);
  if (r.clip) {
    ClipStart c = *r.clip;
    w(192, c.clip), w.as<uint8_t>(196, c.mirrored), w(200, c.fade), w(212, c.speed), w(204, c.from), w(216, c.start), w.as<int32_t>(220, c.run_set), w(316, c.run_phase);
  }
  w(224, is = r.state.has_value());
  if (r.state) {
    MoveState state = *r.state;
    w.as<int32_t>(228, state);
  }
  w(232, is = r.facing.has_value());
  if (r.facing) {
    float to = *r.facing;
    w(236, to);
  }
  w(240, is = r.spin.has_value());
  if (r.spin) {
    auto spin = *r.spin;
    w(244, spin.to), w(248, spin.frames), w.as<uint8_t>(252, spin.long_way);
  }
  w(408, is = r.ends_spin);
}
}  // namespace

// The parts one by one: the request and one state.
void run_move(Blocks b) {
  Given g(b);
  MoveRules rules(g.order, g.before, g.s, g.random);
  const Memory w(b[5], true);
  w(4, rules.to_target), w(12, rules.to_look), w(16, rules.running), w(28, rules.look_side), w(48, rules.target_index), w(52, rules.look_index), w(68, rules.target_distance);
  w(72, rules.route_distance), w(60, rules.sharp);
  w(36, rules.want);
  float turn = rules.turn, target_side = rules.target_side;
  int32_t turn_index = rules.turn_index;
  w(24, turn), w(20, target_side), w(32, turn_index);
  // The rest of the request block is written before the step on purpose: the step changes the angles while it chooses, and nobody reads them afterwards.
  rules.step();
  w(400, rules.want);
  working(w, rules.m);
  const MoveResult& r = rules.result;
  requests(w, r);
  float way = r.way.value_or(g.before.way);
  w(404, way);
  Memory(b[4], true)(0, g.random.state);
}

// The whole frame.
void run_move_frame(Blocks b) {
  Given g(b);
  requests(Memory(b[5], true), move_player(g.order, g.before, g.s, g.random));
  motion(Memory(b[0], true), g.before);
  Memory(b[5], true)(308, g.before.lean);
  Memory(b[4], true)(0, g.random.state);
}

// One player followed from a frame of the original on: his action object as it was then; traits, the ball, the frame rate and the pitch; a pad for each
// frame. Writes place, facing, state, clip and pace of each frame. Everybody else is left out, and of his body only the present clip is known.
void run_follow(Blocks b) {
  const pes::anim::AnimationData& data = animation();
  Packed around(b[1]), pads(b[2]);
  auto state = std::make_unique<MatchState>();
  const int player = 7;
  motion(Memory(b[0], false), state->motion[player]);
  PlayerTraits traits;
  Runner& r = traits.runner;
  r.body = around.next<float>(), r.speed = around.next<uint8_t>(), r.acceleration = around.next<uint8_t>(), r.defence = around.next<uint8_t>();
  r.short_energy = r.energy = around.next<uint8_t>(), traits.height = around.next<float>();
  state->ball.now.position = around.next<Vec3>();
  state->ball_path.published.points.fill({state->ball.now.position});
  Memory(b[0], false)(13008 + 16, state->random[player].state);
  MoveMatch match{.half_length = 52.5f, .half_width = 34.0f, .area_line = 36.0f, .rate = around.next<float>()};
  const MoveConstants constants = decode_move_constants({b[3].data, b[3].size});
  start_clip(state->bodies[player], {.clip = state->motion[player].clip, .mirrored = state->motion[player].mirrored, .fade = 0}, 0, {data, r.body, match.rate});
  for (size_t at = 0; at < b[4].size; at += 28, ++match.frame) {
    steer_player_frame(*state, player, pads.next<Pad>(), traits, match, {data, constants});
    const PlayerMovement& p = state->motion[player];
    float values[] = {p.position.x, p.position.z, p.facing, p.memory.pace};
    int32_t numbers[] = {static_cast<int32_t>(p.state), p.clip, p.mirrored};
    Memory(b[4], true)(at, values), Memory(b[4], true)(at + 16, numbers);
  }
}
