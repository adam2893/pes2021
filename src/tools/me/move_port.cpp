// The rules of movement on the original's memory layout. Blocks: match_port.h.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "anim/animation_data.h"
#include "match/ball_ahead.h"
#include "match/action_groups.h"
#include "match/ball_pick_up.h"
#include "match/keeper_play.h"
#include "match/arm_reach.h"
#include "match/keeper_move.h"
#include "match/kick_clips.h"
#include "match/kick_situation.h"
#include "match/next_play.h"
#include "match/player_contacts.h"
#include "match/player_dribble.h"
#include "match/match_frame.h"
#include "match/move_tables.h"
#include "match/player_frame.h"
#include "match/player_frame_release.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_tackle.h"
#include "match/player_kick.h"
#include "match/player_move.h"
#include "match/player_move_rules.h"
#include "match/player_table_dribble_rules.h"
#include "match/reaction_time.h"
#include "match/player_trap.h"
#include "match/ball_plans.h"
#include "match/possession.h"
#include "match/reach_time.h"
#include "match/skill_choice.h"
#include "match/trap_order.h"
#include "match/trap_rules.h"
#include "match/trap_touch.h"
#include "pc/exe_tables.h"
#include "port_memory.h"
#include "vfs/vfs.h"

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

namespace {
using namespace pes::match;
using Blocks = std::span<const PortBlock>;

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
  r.as<uint8_t>(1513, o.keeper_quick_start);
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
  match.pitch.penalty_area_x = number(), match.pitch.penalty_area_half_width = number(), match.pitch.goal_area_x = number(), match.play_place = f.next<Vec3>(), match.rate = number();
  match.ball_owner = whole(), match.ball_way = number(), match.touch_kind = whole(), match.touch_player = whole(), match.touch_frame = whole(), match.dead_until = whole(), match.ball_velocity = f.next<Vec3>(), match.before_touch = f.next<Vec3>();
  s.player = whole(), s.runner = runner(f), s.runner.energy = static_cast<uint8_t>(whole()), s.height = number(), s.action = whole(), s.clip_frames = whole(), s.speed_class = whole(), s.playing_pace = number();
  s.goalkeeper = flag(), s.covers = flag(), s.settled = flag(), s.active = flag(), s.by_user = flag(), s.last_action = whole(), s.foot = whole(), s.blends_slowly = flag();
  s.kmh = number(), s.frames_left = number(), s.attack_side = number(), s.last_line = number(), s.team_has_ball = flag(), s.gets_pass = flag(), s.to_line = number();
  s.action_frames = whole(), s.physical = static_cast<uint8_t>(whole()), s.balance = static_cast<uint8_t>(whole());
  s.heads_for = f.next<Vec3>(), s.recent_step = f.next<Vec3>(), s.left_foot = f.next<Vec3>(), s.right_foot = f.next<Vec3>(), s.head = f.next<Vec3>();
  for (MoveNeighbour& n : s.players) {
    n.position = f.next<Vec3>(), n.step = f.next<Vec3>(), n.facing = number(), n.way = number(), n.kmh = number(), n.gait = whole(), n.work = whole(), n.action = whole(), n.clip = whole();
    n.head = number(), n.action_way = number(), n.action_counts = flag(), n.physical = static_cast<uint8_t>(whole()), n.holds_up = flag();
  }
  for (MoveOpponent& n : s.opponents) n.player = whole(), n.distance_squared = number(), n.way = number(), n.down = flag();
  s.contact.player = whole(), s.contact.push = f.next<Vec3>(), s.contact.pushes = flag();
  s.goalkeeper = flag(), s.unlimited = flag(), s.wanted = flag(), before.lean = f.next<std::array<float, 2>>(), s.kept = f.next<KeptDistances>();
  if (f.left() >= sizeof s.run_frames) s.run_frames = f.next<std::array<int32_t, 4>>();
  else s.run_frames.fill(s.clip_frames);   // made-up situations: every clip has played as long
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

// The action's own data and what it keeps in the action object.
void dribble_memory(const Memory& own, const Memory& a, DribbleMemory& d) {
  own.as<uint8_t>(8, d.pace), own.as<uint8_t>(9, d.next_pace), own.as<uint8_t>(10, d.looks), own.as<uint8_t>(11, d.series), own(12, d.strength), own(16, d.way), own(20, d.look_at);
  own(33, d.spin_at), own(34, d.touched), own.as<uint8_t>(35, d.swapped), own(40, d.turn), own.as<uint8_t>(44, d.avoided), own(48, d.play_speed), own(56, d.high_frame);
  own.as<uint8_t>(60, d.ball_high), own(64, d.step_way), own(68, d.new_facing), own(72, d.bend), own(76, d.bend_from), own(77, d.bend_to), own.as<uint8_t>(890, d.begun_with_manner);
  a.as<uint8_t>(9308, d.step), a.as<uint8_t>(9309, d.step_before), a.as<int8_t>(9311, d.turn_class), a(3044, d.asked_way), a(3052, d.goal_way);
  a(9340, d.way_before_step), a(9976, d.touch_place), a(10276, d.long_touch_rest);
}
DribbleOrder dribble_order(const Memory& r, int32_t kind) {
  DribbleOrder o;
  o.kind = kind;
  r(4, o.work), r(20, o.look_at), r(32, o.target), r(80, o.looks), r(100, o.manner), r.as<uint8_t>(1475, o.long_touch), r.as<uint8_t>(1476, o.chases), r(1484, o.highest), r(1488, o.wait), r(1508, o.speed), r(2116, o.next);
  return o;
}

// Writes values one after the other, each optional one behind a flag.
class Row {
 public:
  explicit Row(const PortBlock& block) : memory_(block, true) {}
  template <typename T>
  void put(T value) { memory_(at_, value), at_ += sizeof(T); }
  template <typename T>
  void maybe(const std::optional<T>& value) { put<int32_t>(value.has_value()), put(value.value_or(T{})); }

 private:
  Memory memory_;
  size_t at_ = 0;
};
// A player about to kick. Blocks: 0 to 6 as for the movement, 7 the command (336 bytes), 8 to 10 the sections of the passes and the shot, 11 more facts, 12 the
// pitch's measures.
struct GivenKick : Given {
  explicit GivenKick(Blocks b);
  GroundPassConstants ground;
  LoftedPassConstants lofted;
  ShotConstants shot;
  KickOrder kick;
  KickView view{.around = s, .ground = ground, .lofted = lofted, .shot = shot};
};

GivenKick::GivenKick(Blocks b) : Given(b) {
  path.velocity = match.ball_velocity;
  const auto section = [&](size_t i) { return std::span<const uint8_t>(b[i].data, b[i].size); };
  ground = decode_ground_pass_constants(section(8)), lofted = decode_lofted_pass_constants(section(9)), shot = decode_shot_constants(section(10));
  kick_command(Memory(b[7], false), kick.command);
  Packed f(b[11]);
  const auto whole = [&] { return f.next<int32_t>(); };
  const auto flag = [&] { return f.next<int32_t>() != 0; };
  const auto place = [&]() -> std::optional<Vec3> {
    const bool there = f.next<int32_t>() != 0;
    const Vec3 at = f.next<Vec3>();
    return there ? std::optional(at) : std::nullopt;
  };
  kick.action = whole(), kick.aim_kind = whole(), kick.look_at = f.next<Vec3>(), kick.ignores_opponents = flag(), kick.dives = flag();
  KickAbilities& a = view.abilities;
  for (uint8_t* v : {&a.finishing, &a.low_pass, &a.lofted_pass, &a.heading, &a.curl, &a.weak_foot, &a.strength, &a.kicking_power}) *v = static_cast<uint8_t>(whole());
  a.left_footed = flag(), view.weak_foot_use = static_cast<uint8_t>(whole()), a.skills = f.next<uint64_t>();
  view.help.by_user = flag(), view.help.level = whole();
  if (const float distance = f.next<float>(); distance >= 0) view.keeper_distance = distance;
  view.others_touch_in = whole(), view.pushed_from = place(), view.known_bend = static_cast<Bend>(whole());
  const int32_t trap = whole();   // the kind of movement of action 72
  view.dribbles_past = s.action == 72 && ((trap >= 1 && trap <= 3) || (trap >= 7 && trap <= 10)), view.dribbles_past_early = view.dribbles_past && trap != 10;
  view.glide_extra = place(), view.runs_up = flag(), view.run_up_facing = f.next<float>(), view.power_before = f.next<float>(), view.first_frame = whole(), view.singled_out = flag();
  match.pitch = pitch_measures(b[12]);
  if (is_open_play_kick(s.action)) {
    if (const auto touches = s.animation.info.touches.of(before.clip); !touches.empty()) {
      const int32_t rest = pes::anim::match_frames(touches[0].frame, 1.0f, match.rate) - s.clip_frames - 1;
      if (rest >= 0) view.touch_ahead = rest;
    }
  }
}

void situation(const Memory& r, KickSituation& k) {
  r(0, k.action), r.as<int32_t>(4, k.wish), r(8, k.look_turn), r(12, k.power), r.as<uint8_t>(16, k.may_begin), r.as<uint8_t>(17, k.cross), r.as<uint8_t>(18, k.as_aimed), r.as<uint8_t>(19, k.chip);
  r(20, k.shot_kmh), r(24, k.length), r(28, k.bend), r(32, k.receiver), r(36, k.asked_speed), r.as<uint8_t>(40, k.low_cross), r.as<uint8_t>(41, k.with_backspin), r.as<uint8_t>(42, k.clears_opponent);
  r.as<int32_t>(44, k.in_run), r(48, k.kmh), r(52, k.own_step), r.as<int32_t>(64, k.foot), r.as<uint8_t>(68, k.right_footed), r.as<int8_t>(69, k.attacks);
  r.as<uint8_t>(76, k.pushed), r(80, k.push_side), r.as<uint8_t>(84, k.weak_foot), r.as<uint8_t>(85, k.flicks), r.as<uint8_t>(86, k.opponent_close);
  r.as<uint8_t>(87, k.ignores_opponents), r.as<uint8_t>(88, k.dives), r.as<uint8_t>(89, k.exact_frame), r.as<uint8_t>(90, k.owner), r.as<uint8_t>(91, k.head_low), r.as<uint8_t>(92, k.past);
  r.as<uint8_t>(93, k.runs_up), r.as<uint8_t>(94, k.way_free), r(96, k.run_up_facing), r(100, k.aim), r(112, k.distance), r(116, k.direction), r(120, k.turn);
  r(124, k.ball_kmh), r(128, k.ball_kmh_relative), r(132, k.ball_kmh_at_touch), r(136, k.ball_kmh_relative_at_touch), r(140, k.ball_way), r(144, k.ball_way_side);
  r.as<uint8_t>(148, k.ball_moves), r.as<uint8_t>(149, k.ball_to_own_goal), r(152, k.ball), r(164, k.ball_side), r(176, k.to_ball), r(180, k.to_ball_side), r.as<uint8_t>(184, k.ball_passes);
  r(188, k.opponent), r(192, k.opponent_at), r(204, k.opponent_side), r(216, k.opponent_step), r(228, k.opponent_distance), r(232, k.opponent_way), r(236, k.opponent_turn), r(240, k.opponent_then);
  r(252, k.opponent_to_ball), r(256, k.opponent_facing), r(260, k.others_touch_in), r.as<uint8_t>(264, k.squeezed), r(268, k.first_frame);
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

// The arm that reaches for an opponent. Beside the blocks of a movement: what the facts leave out, the memory of the arm, what it asks of the body.
void run_arm(Blocks b) {
  Given g(b);
  Packed f(b[7]);
  ArmSituation a{.around = g.s, .place = g.before.position, .step = f.next<Vec3>(), .facing = g.before.facing, .way = f.next<float>(), .state = g.before.state, .run_set = g.before.memory.run_set,
                 .clip = g.before.clip, .mirrored = g.before.mirrored};
  a.touch = f.next<int32_t>(), a.ball_use = f.next<int32_t>(), a.style = f.next<int32_t>(), a.head = f.next<int32_t>() != 0 ? 0.5f : 1.8f;
  g.s.goalkeeper = f.next<int32_t>() != 0;
  const bool keeper = f.next<int32_t>() != 0;
  const int32_t other = f.next<int32_t>();
  if (keeper) g.match.goalkeepers[0] = other;
  for (MoveNeighbour& n : g.s.players) n.asked_way = f.next<float>();
  ArmReach arm;
  const Memory m(b[8], true);
  Memory(b[8], false).as<int32_t>(0, arm.use), Memory(b[8], false)(4, arm.clip), Memory(b[8], false)(8, arm.mirrored), Memory(b[8], false)(12, arm.seconds), Memory(b[8], false)(16, arm.until);
  ArmStep step = reach_with_arm(arm, a, g.random);
  m.as<int32_t>(0, arm.use), m(4, arm.clip), m(8, arm.mirrored), m(12, arm.seconds), m(16, arm.until);
  Memory(b[9], true).as<int32_t>(0, step.begins), Memory(b[9], true)(4, step.ends_in);
  Memory(b[4], true)(0, g.random.state);
}

namespace {
// What the action object keeps of a goalkeeper's own movement.
void keeper_memory(const Memory& a, KeeperMovement& k) {
  a(13220, k.phase), a(13224, k.last_frame), a(13228, k.began), a(13232, k.hold), a.as<uint8_t>(13240, k.turns), a(13244, k.turn_goal), a(13248, k.way), a(13256, k.kmh);
  a.as<uint8_t>(13260, k.turned), a.as<uint8_t>(13261, k.linked), a(13264, k.fits_until), a(13268, k.clip), a(13270, k.clip_before), a(13272, k.seconds), a(13276, k.seconds_before);
  a(13280, k.direction), a(13282, k.direction_before), a(13284, k.gait), a(13286, k.gait_before), a(13288, k.changed), a.as<uint8_t>(13292, k.ahead_only), a(13296, k.waited);
  a(13300, k.drift), a.as<uint8_t>(13312, k.paced), a(13336, k.idle_clip), a.as<uint8_t>(13356, k.moves), a(13496, k.link_kind);
}
}  // namespace

// Blocks: the action object, what the estimate looks at besides, the results.
void run_reach_time(Blocks b) {
  Packed f(b[1]);
  MoveConstants constants;
  MoveMatch match;
  BallPath path;
  MoveSituation s{animation(), constants, match, path};
  PlayerMovement p;
  const Memory a(b[0], false);
  motion(a, p), a(13540, p.clip_ends_at);
  s.player = f.next<int32_t>(), s.runner = runner(f), match.rate = f.next<float>(), s.playing_pace = f.next<float>();
  match.pitch.goal.line = f.next<float>(), match.pitch.half_width = f.next<float>();
  const Vec3 step = f.next<Vec3>(), told = f.next<Vec3>();
  s.action = f.next<int32_t>(), s.clip_frames = f.next<int32_t>();
  const int32_t touch = f.next<int32_t>();
  const bool touched_last = f.next<int32_t>() != 0;
  const Reacher he{.around = s, .motion = p, .step = step, .own_step = told, .touch = touch, .touched_last = touched_last, .since_touch = f.next<int32_t>()};
  ReachQuestion q;
  q.place = f.next<Vec3>(), q.pace = f.next<int32_t>(), q.looks_elsewhere = f.next<int32_t>() != 0, q.stops = f.next<int32_t>() != 0, q.then_faces = f.next<Vec3>();
  const TackleConstants tackles{.enter_speed = f.next<float>(), .near_cut = f.next<int32_t>()};
  const auto time = time_to_reach(he, q);
  Row out(b[2]);
  out.put(time ? time->seconds : 0.0f), out.put<int32_t>(time && time->on_the_way), out.put<int32_t>(time.has_value());
  out.put(TrapRules::soonest(s.runner, match.rate)), out.put(soonest_tackle(step, p.facing, tackles, match.rate));
}

// A goalkeeper's own way of moving. Blocks 0 to 6 as for the movement, 7 what else it looks at, 8 the pitch's measures. The step of the clip is given; results
// tell for which clip and second it was asked.
void run_keeper_move(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity;
  g.match.pitch = pitch_measures(b[8]);
  KeeperMovement k;
  keeper_memory(Memory(b[0], false), k);
  Packed f(b[7]);
  const auto whole = [&] { return f.next<int32_t>(); };
  KeeperView v;
  v.is_goalkeeper = whole() != 0, v.rival_arrives = f.next<float>(), v.ball_distance = f.next<float>(), v.ball_way = f.next<float>(), g.match.touch_restart = whole(), whole();
  v.in_play = whole() != 0, v.frames_of_play = whole(), v.taker = whole(), v.taker_action = whole(), v.taker_frame = whole(), v.taker_touch = whole(), v.has_way = whole() != 0;
  v.foot_led = whole() != 0, v.gait = whole();
  const Vec3 step = f.next<Vec3>();
  std::vector<KeeperView::Playing> clips(static_cast<size_t>(whole()));
  for (auto& c : clips) c.clip = whole(), c.mirrored = whole() != 0, c.seconds = f.next<float>();
  v.clips = clips;
  int32_t asked_clip = -1;
  float asked_seconds = 0;
  v.step_of = [&](int32_t clip, float seconds) { return asked_clip = clip, asked_seconds = seconds, step; };

  const KeeperFrame frame = move_keeper(g.order, g.before, g.s, v, k, g.random);
  Row out(b[5]);
  out.put<int32_t>(k.moves), out.maybe(frame.speed_class);
  const MoveResult r = frame.result.value_or(MoveResult{});
  const ClipStart c = r.clip.value_or(ClipStart{});
  out.put<int32_t>(r.clip.has_value()), out.put<int32_t>(c.clip), out.put<int32_t>(c.mirrored), out.put(c.fade), out.put(c.speed), out.put(c.from);
  const auto spin = r.spin.value_or(BodyOrder::Spin{});
  out.maybe(r.facing), out.put<int32_t>(r.spin.has_value()), out.put(spin.to), out.put<int32_t>(spin.frames), out.put<int32_t>(spin.with_clip), out.put<int32_t>(r.ends_spin);
  out.maybe(r.step), out.maybe(r.clip_speed), out.put(asked_clip), out.put(asked_seconds), out.put(g.before.lean);
  const Memory object(b[0], true);
  keeper_memory(object, k);
  motion(object, g.before);
  Memory(b[4], true)(0, g.random.state);
}

namespace {
// What a player with the ball has beside the facts of the movement.
void more_of_dribble(Packed& f, Given& g, DribbleSituation& s) {
  const auto whole = [&] { return f.next<int32_t>(); };
  DribbleAbilities& a = s.abilities;
  for (uint8_t* v : {&a.dribbling, &a.ball_control, &a.tight_possession, &a.speed, &a.acceleration, &a.physical, &a.weak_foot_use, &a.weak_foot}) *v = static_cast<uint8_t>(whole());
  a.left_footed = whole() != 0, a.style = static_cast<uint8_t>(whole()), a.lifts = whole() != 0;
  for (int n = 0; n < 3; ++n) f.next<Vec3>();  // his last step and its means, which the port takes from elsewhere
  s.clip_seconds = f.next<float>(), s.touch = whole(), s.touch_counts = whole() != 0, s.pace = f.next<float>(), s.to_goal = f.next<float>(), s.action_frames = whole();
  for (int32_t& v : s.frames_since) v = whole();
  s.crossfades = whole() != 0;
  const bool glides = whole() != 0;
  s.since_dodge = whole(), s.number = static_cast<uint32_t>(whole()), s.steps_on_ball = whole() != 0;
  if (const Vec3 extra = f.next<Vec3>(); glides) s.glide_extra = extra;
  g.match.pitch.goal.line = f.next<float>(), g.match.pitch.half_width = f.next<float>();
  s.clip_speed = f.next<float>();
  for (MoveNeighbour& n : g.s.players) n.lunges = whole() != 0;
}
// What a frame with the ball asks for, one value after the other.
void dribble_results(Row& out, const DribbleResult& r) {
  out.put<int32_t>(r.missing), out.put<int32_t>(r.touches), out.put<int32_t>(r.ends_spin), out.put<int32_t>(r.ends_glide);
  const ClipStart c = r.clip.value_or(ClipStart{});
  out.put<int32_t>(r.clip.has_value()), out.put<int32_t>(c.clip), out.put<int32_t>(c.mirrored), out.put(c.fade), out.put(c.speed), out.put(c.from), out.put<int32_t>(c.start);
  out.put(static_cast<int32_t>(c.run_set)), out.put(c.run_phase);
  const auto spin = r.spin.value_or(BodyOrder::Spin{});
  out.put<int32_t>(r.spin.has_value()), out.put(spin.to), out.put<int32_t>(spin.frames), out.put<int32_t>(spin.long_way);
  const auto glide = r.glide.value_or(BodyOrder::Glide{});
  out.put<int32_t>(r.glide.has_value()), out.put(glide.to), out.put<int32_t>(glide.frames), out.put(glide.first), out.put(glide.last), out.put<int32_t>(glide.settle);
  out.maybe(r.facing), out.maybe(r.pace), out.maybe(r.shown_clip), out.maybe(r.leaves_for), out.maybe(r.touch), out.maybe(r.clip_speed), out.put<int32_t>(r.meets), out.put<int32_t>(r.kick.has_value());
}
}  // namespace

namespace {
// The memory of a dribble by the table: the action's own data and what the action object keeps of it.
void table_memory(const Memory& own, const Memory& a, TableDribbleMemory& m, DribbleMemory& d) {
  a.as<uint8_t>(9308, m.step), a.as<uint8_t>(9309, m.step_before), a.as<uint8_t>(2761, m.shown_as);
  a.as<int8_t>(9311, d.turn_class), a(3044, d.asked_way), a(3052, d.goal_way), a(9340, d.way_before_step), a(9976, d.touch_place), a(15000, d.meant_way);
  own.as<int16_t>(1640, m.row), own.as<int16_t>(1500, m.clip), own.as<uint8_t>(1502, m.touch), own.as<uint8_t>(1503, m.mirrored), own(1508, m.play_speed);
  own(1648, m.start_frame), own(1732, m.since), own.as<uint8_t>(1707, m.counts_as_standing), own.as<int16_t>(1446, m.frames), own.as<int16_t>(1652, m.frames_to_touch), own(1440, m.turn), own(1584, m.facing), own(1616, m.ball), own(1628, m.place);
  own(1672, m.from), own(1676, m.to), own(1664, m.asked_from), own(1668, m.asked_to), own(1680, m.pace), own(1644, m.ball_kmh);
  TableWish& w = m.wish;
  own.as<uint8_t>(1591, w.begins), own(1592, w.way), own(1596, w.facing), own(1600, w.kind), own.as<uint8_t>(1604, w.faces), own.as<uint8_t>(1605, w.slides);
  own.as<uint8_t>(1606, w.more_ways), own.as<uint8_t>(1607, w.by_skill), own.as<uint8_t>(1608, w.to_place), own.as<uint8_t>(1609, w.feints), own(1612, w.looks);
  own.as<uint8_t>(1589, m.turns_itself), own.as<uint8_t>(1655, m.foot_follows), own.as<uint8_t>(1656, m.other_foot), own.as<uint8_t>(1657, m.reaches_far);
  own.as<uint8_t>(1658, m.may_leave_early), own.as<uint8_t>(1659, m.keeps_facing), own.as<uint8_t>(1660, m.way_was_cut), own(1684, m.last_way);
  own(1688, m.way_at_touch), own(1692, m.facing_at_touch), own(1700, m.trick_way), own(1736, m.trick), own(1728, m.bent);
  own.as<uint8_t>(1704, m.feints_now), own.as<uint8_t>(1705, m.by_skill), own.as<uint8_t>(1706, m.feints), own.as<uint8_t>(1708, m.has_stopped), own.as<uint8_t>(1709, m.keeps_row);
  own.as<uint8_t>(1710, m.leaves_late), own.as<uint8_t>(1711, m.holds_on), own.as<uint8_t>(1712, m.may_change), own.as<uint8_t>(1713, m.with_ball);
  own.as<uint8_t>(1714, m.goes_along), own.as<uint8_t>(1715, m.follows_ball), own.as<uint8_t>(1716, m.waits), own.as<int8_t>(8, m.turns_at);
}
// A wish as the search gets it.
TableWish table_wish(const Memory& r, bool begins) {
  TableWish w;
  r(0, w.way), r(4, w.facing), r(8, w.kind), r(20, w.looks);
  r.as<uint8_t>(12, w.faces), r.as<uint8_t>(13, w.slides), r.as<uint8_t>(14, w.more_ways), r.as<uint8_t>(15, w.by_skill), r.as<uint8_t>(16, w.to_place), r.as<uint8_t>(17, w.feints);
  w.begins = begins;
  return w;
}
TableOrder table_order(const Memory& request, const MoveOrder& move, const DribbleOrder& ball) {
  TableOrder order{move, ball};
  request.as<uint8_t>(1505, order.slides), request.as<uint8_t>(1506, order.more_ways), request(1492, order.asked_way), request(1500, order.next_way);
  return order;
}
// From more facts and the action object.
void table_situation(Packed& f, const Memory& a, Given& g, TableSituation& t) {
  const auto flag = [&] { return f.next<int32_t>() != 0; };
  t.ball_to_him = f.next<float>(), t.ball_distance = f.next<float>(), t.touch_part = f.next<int32_t>(), t.since_start = f.next<int32_t>(), t.in_action = flag(), t.ways_of_late = f.next<float>();
  t.asked_way = f.next<float>(), t.way_before = f.next<float>(), t.gait = f.next<int32_t>(), t.trunk = f.next<Vec3>(), t.foot = f.next<Vec3>(), t.head = f.next<Vec3>();
  t.skill_waits = flag(), t.other_skill_waits = flag(), t.feint_waits = flag(), t.command_waits = flag(), t.trick = f.next<int32_t>(), t.trick_way = f.next<float>();
  t.skill_leads_on = flag(), t.crosses_over = flag();
  g.match.pitch.goal_area_half_width = f.next<float>();
  a.as<uint8_t>(t.in_action ? 2762 : 2760, t.other_action);   // the numbers; the other rules get the kinds
  t.played = g.s.clip_frames, t.seconds = t.dribble.clip_seconds, t.touch = t.dribble.touch, t.glide_extra = t.dribble.glide_extra;
}
}  // namespace

// One frame with the ball. Blocks: as for the movement (0 the action object, 1 the request, 2 the facts, 3 the ball's path, 4 the generator, 5 the
// results, 6 the section "freemove.o"), 7 the action's own data, 8 the section "dribble.o", 9 more facts, 10 for the kick that the ball takes, 11 the facts of the
// dribble by the table, 12 that action's own data, 13 whether there is a trap for a high ball; behind it what it was asked for: whether, aim, pace after it, kind, height.
void run_dribble(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity;
  DribbleMemory d;
  dribble_memory(Memory(b[7], false), Memory(b[0], false), d);
  int32_t kind = 0;
  Memory(b[0], false).as<uint8_t>(2761, kind);
  const DribbleOrder order = dribble_order(Memory(b[1], false), kind);
  const DribbleConstants constants = decode_dribble_constants({b[8].data, b[8].size});
  DribbleSituation s{.around = g.s, .constants = constants};
  Packed f(b[9]), more(b[11]);
  more_of_dribble(f, g, s);
  TableDribbleMemory m;
  table_memory(Memory(b[12], false), Memory(b[0], false), m, d);
  const TableOrder table_asked = table_order(Memory(b[1], false), g.order, order);
  TableSituation t{.dribble = s};
  table_situation(more, Memory(b[0], false), g, t);
  const TableEntry entry{table_asked, m, t};
  s.table = &entry;
  int32_t has_trap = 0;
  Memory(b[13], false)(0, has_trap);
  Row traps(b[13]);
  traps.put(has_trap);
  const std::function<bool(const TrapOrder&)> begins_trap = [&](const TrapOrder& o) {
    traps.put<int32_t>(true), traps.put(o.aim), traps.put(o.pace_after), traps.put(o.kind), traps.put(o.highest);
    return has_trap != 0;
  };
  s.begins_trap = &begins_trap;

  const DribbleResult r = dribble(order, d, g.before, s, g.random);
  Row out(b[5]);
  dribble_results(out, r);
  if (KickRecord kick = r.kick.value_or(KickRecord{}); r.kick) {
    kick_record(Memory(b[0], true).at(9672), kick);
    kick = dribbled_kick(kick, d.series, g.s.player, g.before.position, g.path, g.match.ball_way, g.match.rate), kick_record(Memory(b[10], true), kick);
  }
  const Memory object(b[0], true);
  table_memory(Memory(b[12], true), object, m, d), dribble_memory(Memory(b[7], true), object, d);   // the step, kept in one place for all actions, as this action left it
  Memory(b[4], true)(0, g.random.state);
}

namespace {
// What such a dribble asks for besides: his way in this frame, and his feet.
void feet_and_way(Row& out, const DribbleResult& r) {
  out.maybe(r.step), out.maybe(r.leads), out.put<int32_t>(r.feet.lets_go);
  const auto starts = r.feet.starts.value_or(FeetOrder::Start{});
  out.put<int32_t>(r.feet.starts.has_value()), out.put<int32_t>(starts.swings), out.put(starts.spot);
  const auto meets = r.feet.meets.value_or(FeetOrder::Meeting{});
  out.put<int32_t>(r.feet.meets.has_value()), out.put(meets.ball), out.put(meets.facing), out.put(meets.touch), out.put<int32_t>(meets.takes_spot);
}
}  // namespace

// The dribble by the table of movements. Blocks 0 to 10 as for a dribble, 7 the action's own data, 11 more facts, 12 what is to run: 0 the search (a wish of 24 bytes,
// whether he begins, whether he goes on, the frames left), 1 a frame, 2 the begin (TableBegin), 3 a row of the table, 4 whether an action may take over.
void run_table(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity;
  TableDribbleMemory m;
  DribbleMemory d;
  table_memory(Memory(b[7], false), Memory(b[0], false), m, d);
  int32_t kind = 0;
  Memory(b[0], false).as<uint8_t>(2761, kind);
  const DribbleOrder ball = dribble_order(Memory(b[1], false), kind);
  const TableOrder order = table_order(Memory(b[1], false), g.order, ball);
  const DribbleConstants constants = decode_dribble_constants({b[8].data, b[8].size});
  DribbleSituation s{.around = g.s, .constants = constants};
  Packed f(b[9]), more(b[11]);
  more_of_dribble(f, g, s);
  TableSituation t{.dribble = s};
  table_situation(more, Memory(b[0], false), g, t);

  Row out(b[5]);
  const Memory asked(b[12], false);
  int32_t what = 0;
  asked(0, what);
  if (what == 3) {   // a row of the table
    int32_t index = 0;
    asked(4, index);
    const auto rows = animation().dribbles.all();
    const pes::anim::DribbleClip r = static_cast<size_t>(index) < rows.size() ? rows[static_cast<size_t>(index)] : pes::anim::DribbleClip{.clip = -1};
    out.put(r.number), out.put(r.clip), out.put<int32_t>(r.mirrored), out.put<int32_t>(r.touch), out.put(r.added_turn), out.put(r.word_5), out.put(r.ball_ahead), out.put(r.ball_kmh);
    out.put<int32_t>(r.other_foot), out.put<int32_t>(r.keeps_facing), out.put<int32_t>(r.pace), out.put<int32_t>(r.use), out.put<int32_t>(r.from), out.put<int32_t>(r.to);
    return;
  }
  if (what == 4) {   // whether another action may take over
    int32_t action = 0;
    asked(4, action), out.put<int32_t>(may_leave_table_dribble(action, order, m, d, g.before, t));
    return;
  }
  if (what == 0) {
    int32_t begins = 0, goes_on = 0, left = 0;
    asked(28, begins), asked(32, goes_on), asked(36, left);
    TableRules rules(table_wish(asked.at(4), begins != 0), m, g.before, t);
    const TableDribbleMemory before = m;
    const TableRules::Found found = rules.look(goes_on != 0, left);
    TableWish w = table_wish(asked.at(4), begins != 0);    // as look() asks for them
    w.from = left > 0 && starts(before.pace) ? TableWish::Look::along : TableWish::Look::judged, w.to = w.faces ? TableWish::Look::across : TableWish::Look::along;
    if (before.feints) w.way = pes::math::wrapped_degrees(before.trick_way);
    TableDribbleMemory kept = before;
    const TableRules::Stances first = TableRules(w, kept, g.before, t).stances();
    out.put<int32_t>(found.found), out.put(found.reason), out.put<int32_t>(found.shown_as());
    out.put(first.from), out.put(first.to), out.put<int32_t>(first.aside);
    for (const TableRules::RowList* list : {&rules.first, &rules.second}) {
      out.put(list->count), out.put<int32_t>(list->mirrored);
      for (int32_t n = 0; n < 20; ++n) out.put(n < list->count ? list->rows[static_cast<size_t>(n)] : -1);
    }
  } else if (what == 1) {
    const DribbleResult r = table_dribble(order, m, d, g.before, t);
    dribble_results(out, r), feet_and_way(out, r);
    if (KickRecord kick = r.kick.value_or(KickRecord{}); r.kick) {
      kick_record(Memory(b[0], true).at(9672), kick);
      kick = dribbled_kick(kick, d.series, g.s.player, g.before.position, g.path, g.match.ball_way, g.match.rate), kick_record(Memory(b[10], true), kick);
    }
  } else {
    TableBegin how;
    asked.as<int32_t>(4, how.stops), asked.as<int32_t>(8, how.stops_at_first), asked(12, how.look_at), asked(24, how.way), asked.as<int32_t>(28, how.also_slow);
    const std::optional<DribbleResult> r = begin_table_dribble(order, how, m, d, g.before, t);
    out.put<int32_t>(r.has_value());
    dribble_results(out, r.value_or(DribbleResult{})), feet_and_way(out, r.value_or(DribbleResult{}));
  }
  table_memory(Memory(b[7], true), Memory(b[0], true), m, d);
  Memory(b[4], true)(0, g.random.state);
}

// What a player about to kick sees, laid out like the original's 276 bytes.
void run_kick_situation(Blocks b) {
  GivenKick g(b);
  KickSituation k = judge_kick(g.kick, g.before, g.view, g.random);
  situation(Memory(b[5], true), k);
  Memory(b[4], true)(0, g.random.state);
}

namespace {
void fit_result(const Memory& r, KickFit& found) {
  r(0, found.type), r(4, found.height), r(8, found.column), r.as<int32_t>(12, found.in_run), r.as<uint8_t>(16, found.mirrored), r(20, found.frames), r(28, found.skipped), r(32, found.reason);
  r(40, found.nearly), r.as<uint8_t>(44, found.nothing_nearly), r(48, found.nearest_squared), r.as<uint8_t>(52, found.second_touch), r.as<uint8_t>(53, found.steady), r(56, found.facing);
  r.as<uint8_t>(220, found.air_tried), r.as<uint8_t>(221, found.again), r.as<uint8_t>(222, found.keeps_up), r(224, found.run_up_clip), r(228, found.run_up_frames), r(232, found.run_up_facing);
  r(236, found.place), r(248, found.aim);
}
void more_of_player(Packed& f, GivenKick& g) {
  const auto whole = [&] { return f.next<int32_t>(); };
  g.view.jump = static_cast<uint8_t>(whole()), g.view.touch_frame = whole(), g.view.touch_is_past = whole() != 0, g.view.number = static_cast<uint32_t>(whole()), g.view.free_kick_style = whole();
  for (MoveNeighbour& n : g.s.players)
    if (const int32_t left = whole(); left != INT32_MIN) n.kicks_in = left;
}
// What only the search over all kicks reads.
void more_of_match(Packed& f, GivenKick& g, const PitchView& pitch) {
  const auto whole = [&] { return f.next<int32_t>(); };
  for (MoveNeighbour& n : g.s.players) n.before_touch = whole() != 0;
  for (MoveNeighbour& n : g.s.players) n.ball_use = static_cast<uint8_t>(whole());
  g.view.goal_squared = f.next<float>(), g.view.to_keeper = whole() != 0, g.view.other_keeper = whole(), g.view.feinted = whole(), g.view.own_tap_in = whole() != 0;
  g.view.pitch = &pitch;
}
// What the action keeps: its own data and its part of the action object.
void kick_plan(const Memory& m, KickPlan& p) {
  m(0, p.place), m(12, p.step_after), m.as<int16_t>(24, p.frames), m(27, p.second_touch), m(28, p.steady), m(29, p.nearly), m(30, p.mirrored), m(32, p.facing), m(36, p.play_speed), m(40, p.skipped);
}
void kick_memory(const Memory& own, const Memory& a, KickMemory& k) {
  own(8, k.aim), own(24, k.power_before), own(28, k.enters), own(32, k.run_up_clip), own(36, k.run_up_frames), own(40, k.run_up_facing), own(44, k.replaces_kick);
  own(45, k.was_replaced), own(48, k.power_taken), own(52, k.frames_final), own(56, k.changes), own(57, k.since_change), own(60, k.begun_in), own(64, k.first_frame), own(68, k.looked_in);
  kick_plan(own.at(72), k.plan);
  a.as<uint8_t>(9305, k.aim_kind), a(9308, k.step), a(9309, k.step_before), a(9310, k.next), a(10066, k.type), a(10068, k.height), a(10069, k.column), a(10070, k.in_run), a(10072, k.look_turn);
  a(10076, k.turned_from), a(10080, k.turned_share), a(10084, k.stance), a(10088, k.run_up_seconds), a(10092, k.most_power), a(9340, k.facing_before), a(9344, k.run), a(3044, k.direction);
  kick_command(a.at(11208), k.command);
}
}  // namespace

// One type of kick for a situation. Blocks: 0 to 12 as before, with the situation in 5; 13 to 20 an open kick; 21 what the search has found so far; 22 the type,
// the feet, whether it may chase and try the other pace, then more of the player.
void run_kick_fit(Blocks b) {
  GivenKick g(b);
  KickSituation k;
  KickFit found;
  situation(Memory(b[5], false), k);
  present_kick(b.subspan(13, 8), g.view);
  fit_result(Memory(b[21], false), found);
  Packed f(b[22]);
  const int32_t type = f.next<int32_t>(), feet = f.next<int32_t>();
  const bool chases = f.next<int32_t>() != 0, other = f.next<int32_t>() != 0;
  more_of_player(f, g);
  uint8_t fits = fit_kick(type, static_cast<KickFoot>(feet), k, found, chases, other, g.before, g.view, g.random);
  const Memory r(b[21], true);
  fit_result(r, found), r(264, fits);
  Memory(b[4], true)(0, g.random.state);
}

// The whole search. Blocks: 0 to 20 as before; 21 the result; 22 more of the player and of the match; 23 the other players.
void run_kick_choice(Blocks b) {
  GivenKick g(b);
  KickSituation k;
  situation(Memory(b[5], false), k);
  present_kick(b.subspan(13, 8), g.view);
  Packed f(b[22]);
  more_of_player(f, g);
  const PitchView pitch = pitch_view(b[23]);
  more_of_match(f, g, pitch);
  KickFit found = choose_kick(k, g.before, g.view, g.random);
  fit_result(Memory(b[21], true), found);
  situation(Memory(b[5], true), k);
  Memory(b[4], true)(0, g.random.state);
}

// 1: a lift begins, 2: one is ended.
void lift(Row& out, const BodyOrder& asked) {
  const LiftOrder begins = asked.lift.value_or(LiftOrder{});
  out.put<int32_t>(asked.lift ? 1 : asked.ends_lift ? 2 : 0), out.put(begins.height), out.put(begins.from), out.put(begins.until), out.put(begins.top), out.put<int32_t>(begins.curved);
}

// The action of a kick: looking for a movement, or one frame. Blocks: 0 to 20 and 22, 23 as for the whole search, with the request in 1 and room for the results in 5; 21 the
// action's own data; 24 which of the two, whether a command comes in this frame, how long the clip has played and how fast, DribbleSituation::frames_since, his step 3/60 s ago.
void run_kick_action(Blocks b) {
  GivenKick g(b);
  present_kick(b.subspan(13, 8), g.view);
  Packed more(b[22]), f(b[24]);
  more_of_player(more, g);
  const PitchView pitch = pitch_view(b[23]);
  more_of_match(more, g, pitch);
  const bool looks = f.next<int32_t>() != 0, commanded = f.next<int32_t>() != 0;
  Memory(b[20], false).bit(0, 29, g.view.now.kicker.short_hop);
  KickMemory k;
  kick_memory(Memory(b[21], false), Memory(b[0], false), k);
  Row out(b[5]);
  KickAround around{.view = g.view, .next = g.order, .work = g.s.runner.work};
  if (looks) {
    if (g.s.action == 4 || g.s.action == 5)
      g.view.dribble_holds = !may_kick_out_of_dribble(static_cast<DribbleStep>(k.step), g.s.animation, g.before.clip, g.s.clip_frames, g.s.match.rate);
    out.put<int32_t>(look_for_kick(g.kick, k, g.before, g.view, g.random));
  } else {
    around.clip_seconds = f.next<float>(), around.clip_speed = f.next<float>(), around.frames_since = f.next<std::array<int32_t, 2>>(), around.earlier_step = f.next<Vec3>();
    const KickResult r = kick_frame(commanded ? &g.kick : nullptr, k, g.before, around, g.random);
    const ClipStart c = r.clip.value_or(ClipStart{});
    const auto spin = r.spin.value_or(BodyOrder::Spin{});
    const auto glide = r.glide.value_or(BodyOrder::Glide{});
    out.put<int32_t>(r.missing);
    out.put<int32_t>(r.clip.has_value()), out.put(c.clip), out.put<int32_t>(c.mirrored), out.put(c.fade), out.put(c.speed), out.put(c.from), out.put(c.start);
    out.put<int32_t>(r.spin.has_value()), out.put(spin.to), out.put(spin.frames), out.put<int32_t>(spin.long_way);
    out.put<int32_t>(r.glide.has_value()), out.put(glide.to), out.put(glide.frames), out.put(glide.first), out.put(glide.last), out.put(glide.slide), out.put(glide.settle), out.put(glide.most_change);
    out.maybe(r.facing), out.maybe(r.way), out.maybe(r.leaves_for), out.maybe(r.speed_class), lift(out, r), out.put<int32_t>(r.meets);
  }
  kick_memory(Memory(b[21], true), Memory(b[0], true), k);
  Memory(b[4], true)(0, g.random.state);
}

namespace {
// The original's choice of a movement for a first touch, 240 bytes.
void trap_choice(const Memory& m, TrapChoice& c) {
  uint8_t placed = c.place.has_value();
  Vec3 place = c.place.value_or(Vec3{});
  m(8, c.kind), m.as<uint8_t>(12, c.from_above_only), m(52, placed), m.as<uint8_t>(14, c.runs_on), m.as<uint8_t>(15, c.from_below), m.as<uint8_t>(16, c.from_above), m(20, c.way_after);
  m.as<uint8_t>(24, c.stops), m.as<uint8_t>(25, c.may_juggle), m.as<int16_t>(28, c.row), m.as<uint8_t>(32, c.mirrored), m(36, c.column), m(40, c.facing), m(44, c.facing), m(48, c.skipped);
  m(56, place), m(68, c.turn), m(72, c.play_speed), m(76, c.faster), m(84, c.step), m(96, c.contact), m(100, c.pace), m(104, c.pace_after), m.as<int32_t>(108, c.comes);
  m(112, c.height), m.as<int32_t>(116, c.left), m(120, c.wanted_turn), m(124, c.turn_through), m(128, c.set), m(132, c.ball_side), m(136, c.ball_position), m(140, c.ball_kmh), m(144, c.aim);
  m(148, c.asked_after), m(152, c.own_step), m(164, c.step_share), m(168, c.highest);
  TrapChoice::Opponent& o = c.opponent;
  m(172, o.player), m(176, o.distance), m(180, o.seconds), m(184, o.side), m(188, o.facing), m(192, o.own_side), m(196, o.position);
  m.as<uint8_t>(208, c.settled), m(212, c.since_touch), m.as<uint8_t>(216, c.own_touch), m.as<uint8_t>(217, c.steady), m.as<uint8_t>(218, c.aimed), m(220, c.list);
  if (!m.stores()) c.place = placed ? std::optional(place) : std::nullopt;
}
void more_of_trap(Packed& f, TrapView& view) {
  const auto whole = [&] { return f.next<int32_t>(); };
  view.ball_control = static_cast<uint8_t>(whole()), view.weak_foot_use = static_cast<uint8_t>(whole()), view.left_footed = whole() != 0, view.skills = f.next<uint64_t>();
  view.number = static_cast<uint32_t>(whole()), view.gait = static_cast<uint8_t>(whole()), view.dribble_class = whole();
  view.usual_dribbling = static_cast<uint8_t>(whole()), view.usual_control = static_cast<uint8_t>(whole()), view.trickster = whole() != 0, view.touch = whole(), view.steered = whole() != 0;
  view.request_mode = whole(), view.clip_seconds = f.next<float>(), view.task = whole(), view.task_variant = whole();
  const bool glides = whole() != 0;
  const float extra_x = f.next<float>(), extra_z = f.next<float>();
  if (glides) view.glide_extra = Vec3{extra_x, 0.0f, extra_z};
  view.flight_kind = whole();
  for (TrapView::Other& o : view.others) {
    for (Vec3& foot : o.feet) foot.x = f.next<float>(), foot.y = f.next<float>(), foot.z = f.next<float>();
    o.frame = whole(), o.touch = whole(), o.blocked = whole() != 0, o.frames_to_ball = whole();
    o.height_cm = static_cast<uint8_t>(whole()), o.jump = static_cast<uint8_t>(whole());
  }
}
// What the request says of a trap.
void trap_order(const Memory& request, TrapOrder& order) {
  request(1860, order.aim), request(1864, order.pace_after), request.as<uint8_t>(1868, order.settled), request.as<uint8_t>(1869, order.keeps), request.as<uint8_t>(1870, order.steady);
  request(1856, order.kind), request(1484, order.highest);
}

// What a trap keeps, from the action's own data and the action object.
void trap_memory(const Memory& own, const Memory& a, TrapMemory& m) {
  own.as<int16_t>(8, m.row), own.as<uint8_t>(10, m.column), own.as<uint8_t>(11, m.pace), own.as<uint8_t>(12, m.pace_after), own.as<uint8_t>(13, m.comes), own(16, m.facing), own(20, m.turns_from);
  own.as<uint8_t>(24, m.height), own(25, m.left), own.as<uint8_t>(26, m.kind), own(28, m.wanted_turn), own(32, m.skipped), own(38, m.placed), own.as<uint8_t>(39, m.spins_at), own(40, m.place), own(52, m.kept);
  own(56, m.runs_on), own(57, m.from_below), own(58, m.from_above), own(61, m.looks_again), own(62, m.undecided), own(64, m.aim_at_begin), own(68, m.aim), own(72, m.turn), own(76, m.play_speed);
  own.as<uint8_t>(81, m.looks_left), own(84, m.touch_way), own(88, m.way_after), own(92, m.step), own(104, m.stops), own.as<uint8_t>(105, m.asked_after), own(106, m.touches), own(108, m.pushed);
  own(120, m.mistake), own(132, m.bad_touch), own.as<uint8_t>(133, m.contact), own(134, m.steady);
  a(9308, m.step_now), a(9309, m.step_before);
}
}  // namespace

namespace {
// What the action that takes the ball is given. Blocks: 0 to 8 and 10 as for the rules (the frame's request in 1), 9 the action's own data, 11 to 13 of the dribble: more facts, its own
// data, the section "dribble.o"; 14 whether the ball was diverted, and what the request says of a trap.
struct GivenTrap {
  Given g;
  TrapConstants constants;
  DribbleConstants dribbling;
  TrapView view{.around = g.s, .constants = constants};
  DribbleSituation with_ball{.around = g.s, .constants = dribbling};
  DribbleOrder next;
  TrapOrder order;
  DribbleMemory last;
  TrapMemory memory;
  TrapAround around{view, with_ball, last, next, order};
  explicit GivenTrap(Blocks b);
};
GivenTrap::GivenTrap(Blocks b) : g(b), constants(decode_trap_constants({b[7].data, b[7].size})), dribbling(decode_dribble_constants({b[13].data, b[13].size})) {
  g.path.velocity = g.match.ball_velocity, g.match.pitch = pitch_measures(b[10]);
  Memory(b[3], false)(80, g.path.bounces.position), Memory(b[3], false)(116, g.path.bounces.frames), Memory(b[3], false)(0, g.path.peak), Memory(b[3], false)(128, g.path.bounced);
  Packed f(b[8]), more(b[11]), asked(b[14]);
  more_of_trap(f, view), more_of_dribble(more, g, with_ball);
  Memory(b[0], false)(9340, view.facing_before);
  view.ball_diverted = asked.next<int32_t>() != 0;

  const Memory request(b[1], false);
  int32_t kind = 0;
  Memory(b[0], false).as<uint8_t>(2761, kind);
  next = dribble_order(request, kind);
  trap_order(request, order);
  dribble_memory(Memory(b[12], false), Memory(b[0], false), last);
  trap_memory(Memory(b[9], false), Memory(b[0], false), memory);
}
}  // namespace

// The touch that sends the ball where he wants it. Blocks: 0 to 14 as for the action; 15 the section "ball.o"; 16 what the body does (TouchBody), his weaker foot, whether he
// never errs; 17 the record of the touch, with the place after it.
void run_trap_touch(Blocks b) {
  GivenTrap t(b);
  Packed f(b[16]);
  TouchBody body{.normal = f.next<Vec3>(), .velocity = f.next<Vec3>()};
  const Vec3 step = f.next<Vec3>();
  if (f.next<int32_t>() != 0) body.glide_step = step;
  body.slide = f.next<int32_t>(), body.settling = f.next<int32_t>(), body.most_change = f.next<float>();
  const float to = f.next<float>();
  if (f.next<int32_t>() != 0) body.turned = to;
  const auto weak_foot = static_cast<uint8_t>(f.next<int32_t>());
  const bool never_errs = f.next<int32_t>() != 0;
  const BallConstants ball = decode_ball_constants({b[15].data, b[15].size});
  const BallWorld world{.steps_per_second = t.g.match.rate};
  auto touch = touch_trapped_ball(t.memory, t.g.before, {t.around, body, ball, world, weak_foot, never_errs}, t.g.random);
  if (!touch) throw std::runtime_error("this kind of trap is not ported");
  KickRecord& kick = touch->kick;
  const Memory r(b[17], true);
  r(0, kick.kind), r(88, kick.method), r(32, kick.note.aim), r(156, kick.given_velocity);
  if (kick.has_roll) {
    r.as<int32_t>(216, kick.has_roll), r(220, kick.roll), r.as<int32_t>(224, kick.has_side_spin), r(228, kick.side_spin), r(232, kick.spin_about_flight), r(296, touch->mistake_size);
    r(264, kick.contact.spin_transfer), r(268, kick.contact.real_kick_only);
    t.memory.mistake = touch->mistake, t.memory.kept = 1.0f - touch->lost;
  }
  trap_memory(Memory(b[9], true), Memory(b[0], true), t.memory);
  Memory(b[4], true)(0, t.g.random.state);
}

// A frame of that action.
void run_trap_action(Blocks b) {
  GivenTrap t(b);
  Given& g = t.g;
  TrapMemory& m = t.memory;
  Memory(b[0], false)(15000, t.last.meant_way);
  TrapResult r = trap_frame(m, g.before, t.around, g.random);
  if (r.meets) finish_touch(m, t.view.touch == static_cast<int32_t>(g.s.animation.info.touches.of(g.before.clip).size()) - 1), r.touch = t.view.touch + 1;   // the ball does not fail him here
  Row out(b[5]);
  const ClipStart c = r.clip.value_or(ClipStart{});
  const auto spin = r.spin.value_or(BodyOrder::Spin{});
  const auto glide = r.glide.value_or(BodyOrder::Glide{});
  out.put<int32_t>(r.missing);
  out.put<int32_t>(r.clip.has_value()), out.put(c.clip), out.put<int32_t>(c.mirrored), out.put(c.fade), out.put(c.speed), out.put(c.from), out.put(c.start);
  out.put<int32_t>(r.spin.has_value()), out.put(spin.to), out.put(spin.frames), out.put<int32_t>(spin.long_way);
  out.put<int32_t>(r.glide.has_value()), out.put(glide.to), out.put(glide.frames), out.put(glide.first), out.put(glide.last), out.put(glide.slide), out.put(glide.settle), out.put(glide.most_change);
  out.maybe(r.facing), out.maybe(r.way), out.maybe(r.leaves_for), out.maybe(r.speed_class), lift(out, r), out.put<int32_t>(r.touches), out.put<int32_t>(r.meets), out.maybe(r.touch);
  trap_memory(Memory(b[9], true), Memory(b[0], true), m);
  Memory a(b[0], true);
  a.as<int8_t>(9311, t.last.turn_class), a(3044, t.last.asked_way), a(9340, t.last.way_before_step), a(9976, t.last.touch_place), a(15000, t.last.meant_way);
  Memory(b[4], true)(0, g.random.state);
}

// A first touch, or one of the rules behind it. Blocks: 0 to 6 as for the movement, 7 the section "trap.o", 8 more facts, 9 the choice, 10 the pitch's measures, 11 which rule and
// what it is given, 12 its results.
void run_trap(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity, g.match.pitch = pitch_measures(b[10]);
  Memory(b[3], false)(80, g.path.bounces.position), Memory(b[3], false)(116, g.path.bounces.frames), Memory(b[3], false)(0, g.path.peak);
  const TrapConstants constants = decode_trap_constants({b[7].data, b[7].size});
  TrapView view{.around = g.s, .constants = constants};
  Packed f(b[8]), asked(b[11]);
  more_of_trap(f, view);
  const TrapRules rules(g.before, view);
  TrapChoice c;
  trap_choice(Memory(b[9], false), c);
  const auto rule = asked.next<int32_t>();
  Row out(b[12]);
  switch (rule) {
    case 0: {
      TrapOrder order;
      order.aim = asked.next<float>(), order.pace_after = asked.next<int32_t>(), order.settled = asked.next<int32_t>() != 0;
      order.stops = c.stops, order.steady = c.steady, order.aimed = c.aimed;
      const float highest = c.highest;
      const int32_t kind = c.kind;
      c = rules.fill(order), c.highest = highest, c.kind = kind;
      break;
    }
    case 1: {
      const pes::anim::Choice clip = rules.clip_of(c);
      out.put(clip.clip), out.put(int32_t{clip.mirrored}), out.put(int32_t{rules.allowed(c, clip)});
      c.turn = rules.rest_of_turn(c, clip);
      out.put(int32_t{rules.turn_is_small(c, clip)}), out.put(int32_t{rules.ball_comes_right(c, clip, 0.0f)}), out.put(int32_t{rules.ball_comes_right(c, clip, 30.0f)});
      break;
    }
    case 2: {
      pes::match::TrapFit found;
      out.put(int32_t{rules.fit(c, found)}), out.put(found.reason), out.put(static_cast<int32_t>(found.verdict));
      out.put(found.miss.x), out.put(found.miss.y), out.put(found.miss.z), out.put(found.contact), out.put(found.turn);
      break;
    }
    case 3: case 4: case 5: {
      const bool pressed = asked.next<int32_t>() != 0;
      TrapRules::Search how{.lowest = asked.next<int32_t>(), .highest = asked.next<int32_t>()};
      pes::match::TrapFit found;
      const auto reason = asked.next<int32_t>(), verdict = asked.next<int32_t>();
      found.reason = reason, found.verdict = static_cast<pes::match::TrapVerdict>(verdict);
      how.sets = {asked.next<int32_t>() != 0, true, asked.next<int32_t>() != 0};
      how.next_column = asked.next<int32_t>() != 0, how.nearest_column = asked.next<int32_t>() != 0;
      how.any_side = asked.next<int32_t>() != 0, how.until_later = asked.next<int32_t>() != 0;
      found.miss.x = asked.next<float>(), found.miss.y = asked.next<float>(), found.miss.z = asked.next<float>();
      out.put(int32_t{rule == 3 ? rules.search(c, how, found) : rule == 4 ? rules.search_further(c, how, pressed, found) : rules.search_fast(c)});
      out.put(found.reason), out.put(static_cast<int32_t>(found.verdict)), out.put(found.miss.x), out.put(found.miss.y), out.put(found.miss.z);
      break;
    }
    case 6: {
      TrapOrder order;
      order.aim = asked.next<float>(), order.pace_after = asked.next<int32_t>(), order.settled = asked.next<int32_t>() != 0, order.highest = asked.next<float>();
      order.stops = c.stops, order.steady = c.steady, order.aimed = c.aimed;
      const pes::match::TrapDecision decision = choose_trap(g.before, view, order);
      if (decision.choice) c = *decision.choice;
      out.put(int32_t{decision.choice.has_value()}), out.put(decision.reason);
      break;
    }
    case 7: {
      const auto action = asked.next<int32_t>();
      pes::match::AheadQuestion q;
      q.pace = asked.next<int32_t>(), q.pace_after = asked.next<int32_t>(), q.way = asked.next<float>(), q.height = asked.next<float>(), q.frame = asked.next<int32_t>(), q.kick_way = asked.next<float>();
      const auto ahead = pes::match::ball_ahead(g.before, view, action, q);
      const pes::match::Vec3 at = ahead.value_or(pes::match::Vec3{});
      out.put(int32_t{ahead.has_value()}), out.put(at.x), out.put(at.y), out.put(at.z);
      break;
    }
    default: throw std::runtime_error("no such rule");
  }
  trap_choice(Memory(b[9], true), c);
}

namespace {
void more_of_skill(Packed& f, SkillView& view) {
  const auto whole = [&] { return f.next<int32_t>(); };
  view.dribbling = static_cast<uint8_t>(whole()), view.ball_control = static_cast<uint8_t>(whole()), view.weak_foot_use = static_cast<uint8_t>(whole()), view.left_footed = whole() != 0;
  view.trickster = whole() != 0, view.skills = f.next<uint64_t>(), view.number = static_cast<uint32_t>(whole()), view.to_goal = f.next<float>(), view.controls = whole();
  view.column = whole(), view.step = whole(), view.touch = whole(), view.frames_left = whole(), view.dribble_class = whole(), view.kick_technique = whole(), view.last_trick = whole();
  const bool handed_over = whole() != 0, stands_still = whole() != 0, turns = whole() != 0;
  if (handed_over) view.hand_over = SkillView::HandOver{stands_still, turns};
  const bool glides = whole() != 0;
  const float extra_x = f.next<float>(), extra_z = f.next<float>();
  if (glides) view.glide_extra = Vec3{extra_x, 0.0f, extra_z};
}
// What a skill move keeps, from the action's own data and the action object.
void skill_memory(const Memory& own, const Memory& a, SkillMemory& m) {
  own(8, m.trick), own(12, m.number), own(16, m.turn), own.as<int32_t>(20, m.pace), own.as<int16_t>(24, m.row), own(27, m.repeats), own.as<uint8_t>(28, m.skipped);
  own.as<int8_t>(29, m.turns_at), own(30, m.has_ball), own(31, m.took_over), own(36, m.draw), own(48, m.play_speed), own(52, m.strength), own(56, m.touch_facing), own(64, m.facing_after), own(68, m.aim);
  a(9308, m.step), a(9309, m.step_before), a.as<int8_t>(9311, m.column);   // the original's own copy (+26) is not read again after the beginning
}
}  // namespace

// Which movement a skill move gets. Blocks: 0 to 6 as for the movement, 7 the section "feint.o", 8 "dribble.o", 9 more facts and what is asked, 10 the pitch's measures, 11 the last
// combination drawn, 12 the result.
void run_skill(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity, g.match.pitch = pitch_measures(b[10]);
  const SkillConstants constants = decode_skill_constants({b[7].data, b[7].size}, {b[8].data, b[8].size});
  SkillView view{.around = g.s, .constants = constants};
  Packed f(b[9]);
  const auto whole = [&] { return f.next<int32_t>(); };
  more_of_skill(f, view);
  SkillOrder order;
  order.command = whole(), order.number = whole(), order.other_side = whole() != 0, order.undirected = whole() != 0, order.aim = f.next<float>(), f.next<float>();  // the second: read by none of the rules
  order.strength = f.next<float>(), order.touch = whole(), order.skip_least = whole(), order.skip_most = whole();
  SkillDraw draw;
  Memory(b[11], false)(0, draw);
  const pes::match::SkillDecision decision = choose_skill(order, g.before, view, draw, g.random);
  Memory(b[11], true)(0, draw), Memory(b[4], true)(0, g.random.state);
  Row out(b[12]);
  const SkillChoice c = decision.choice.value_or(SkillChoice{});
  out.put(int32_t{decision.choice || decision.goes_on}), out.put(decision.reason), out.put(decision.play_speed), out.put(c.trick), out.put(c.number), out.put(c.turn), out.put(static_cast<int32_t>(c.pace));
  out.put(c.row), out.put(c.column), out.put(c.skipped), out.put(c.aim), out.put(c.clip), out.put(int32_t{c.mirrored});
}

// A frame of a skill move. Blocks: 0 to 6 as for the movement (the frame's request in 1), 7 and 8 the sections "feint.o" and "dribble.o", 9 more facts, 10 the pitch's measures, 11 the
// action's own data, 12 what a dribble needs beside, 13 the dribble's own data, 14 the touch as the ball takes it.
void run_skill_action(Blocks b) {
  Given g(b);
  g.path.velocity = g.match.ball_velocity, g.match.pitch = pitch_measures(b[10]);
  const SkillConstants constants = decode_skill_constants({b[7].data, b[7].size}, {b[8].data, b[8].size});
  const DribbleConstants dribbling = decode_dribble_constants({b[8].data, b[8].size});
  SkillView view{.around = g.s, .constants = constants};
  DribbleSituation with_ball{.around = g.s, .constants = dribbling};
  Packed f(b[9]), more(b[12]);
  more_of_skill(f, view), more_of_dribble(more, g, with_ball);
  const Memory request(b[1], false), own(b[11], false), object(b[0], false);
  const DribbleOrder next = dribble_order(request, 18);
  DribbleMemory last;
  dribble_memory(Memory(b[13], false), object, last);
  SkillMemory m;
  skill_memory(own, object, m);
  if (m.step == SkillStep::entering) {        // the choice lies ready
    SkillChoice c;
    float strength = 0;
    own(72, c.trick), own(76, c.number), own(80, c.turn), own.as<int32_t>(84, c.pace), own(88, c.row), own(92, c.column), own(96, c.skipped), own(100, c.aim), own(104, c.clip), own(108, c.mirrored);
    request(2132, strength);
    take_skill(c, strength, m);
  }
  int32_t ordered = 0;
  Memory(b[15], false)(36, ordered);
  const SkillResult r = skill_frame(m, last, g.before, {.view = view, .dribbling = with_ball, .next = next, .asked_again = ordered != 0}, g.random);
  Row out(b[5]);
  const ClipStart c = r.clip.value_or(ClipStart{});
  const auto spin = r.spin.value_or(BodyOrder::Spin{});
  const auto glide = r.glide.value_or(BodyOrder::Glide{});
  out.put<int32_t>(r.missing);
  out.put<int32_t>(r.clip.has_value()), out.put(c.clip), out.put<int32_t>(c.mirrored), out.put(c.fade), out.put(c.speed), out.put(c.from), out.put(c.start);
  out.put<int32_t>(r.spin.has_value()), out.put(spin.to), out.put(spin.frames), out.put<int32_t>(spin.long_way);
  out.put<int32_t>(r.glide.has_value()), out.put(glide.to), out.put(glide.frames), out.put(glide.first), out.put(glide.last), out.put(glide.slide), out.put(glide.settle), out.put(glide.most_change);
  out.maybe(r.facing), out.maybe(r.way), out.maybe(r.leaves_for);
  out.maybe(r.leaves_for ? std::optional(pes::match::speed_class_after(m)) : std::nullopt);
  lift(out, r);
  out.put<int32_t>(r.meets), out.put<int32_t>(r.touches), out.maybe(r.touch), out.put<int32_t>(r.kick.has_value());
  if (KickRecord kick = r.kick.value_or(KickRecord{}); r.kick) {
    kick_record(Memory(b[0], true).at(9672), kick);
    kick = pes::match::skill_kick(kick, g.s.player, g.before.position, g.path, g.match.ball_way, g.match.rate), kick_record(Memory(b[14], true), kick);
  }
  dribble_memory(Memory(b[13], true), Memory(b[0], true), last);
  skill_memory(Memory(b[11], true), Memory(b[0], true), m);
  Memory(b[4], true)(0, g.random.state);
  // A made-up kick for the rule about a ball that somebody else touched: kind, speed, spin, who that was, and the random numbers after it.
  const Memory foreign(b[15], false);
  Kick met;
  int32_t kind = 0, by = 0;
  foreign(0, kind), foreign(4, met.velocity), foreign(16, met.spin), foreign(28, by);
  if (r.kick && pes::match::meet_foreign_ball(met, view, g.before, with_ball.clip_speed, m.trick, last.way_before_step, by, g.random)) kind = 13;
  const Memory after(b[15], true);
  after(0, kind), after(4, met.velocity), after(16, met.spin), after(32, g.random.state);
}

namespace {
// The body as the animation of the original has it: how long the clip has played, whether it is a run, a turn and a glide that go on. A crossfade that
// goes on is not known here.
void body_in_play(const Memory& a, const Memory& animated, PlayerMovement& motion, PlayerBody& body, const pes::anim::AnimationData& data) {
  int32_t runs = 0, runs_too = 0, rows = 0, turn_frames = 0, turned = 0, glides = 0, glided = 0;
  uint8_t mixes = 0, with_clip = 0;
  float played = 0, went_on = 0, share = 0;
  animated(400, runs), animated(404, runs_too), animated(434, mixes), a(1056, rows);
  for (int32_t row = 0, clip = 0; row < rows; ++row)
    if (const Memory at = a.at(852 + 20 * static_cast<size_t>(row)); at(0, clip), clip == motion.clip) {
      at(8, played), at(12, went_on);
      break;
    }
  PlayingClip& now = body.now;
  now = {.clip = motion.clip, .mirrored = motion.mirrored, .time = played * PlayingClip::kTicks, .went_on = went_on, .speed = motion.play_speed, .fade = {.age = 100}};
  if ((runs | runs_too) != 0 && mixes != 0) {
    animated(436, motion.memory.pace);
    now.pace = motion.memory.pace, now.speed = 1.0f;
    now.time = played * pes::anim::kFramesPerSecond / static_cast<float>(data.clips.at(static_cast<size_t>(motion.clip)).frames);
    const auto within = [&](RunSet set) {
      const auto& parts = data.blends.at(static_cast<size_t>(kRunBlend[static_cast<size_t>(set)]));
      return std::any_of(parts.begin(), parts.end(), [&](const auto& part) { return part.clip == motion.clip; });
    };
    now.run_set = motion.memory.run_set;
    for (size_t set = 0; set < kRunBlend.size() && (now.run_set == RunSet::none || !within(now.run_set)); ++set) now.run_set = static_cast<RunSet>(set);
    motion.memory.run_set = now.run_set;
  }
  const auto seen = [&](size_t joint) {
    Vec3 at;
    a(1336 + 12 * joint, at);
    return pes::math::turned(at - motion.position, -motion.facing);
  };
  body.stance = {seen(3), seen(6), seen(10)};
  body.trunk = motion.body_facing;
  const Memory turn = a.at(1232), way = a.at(1064);
  turn.as<int16_t>(12, turned), turn.as<int16_t>(16, turn_frames), turn.as<uint8_t>(36, with_clip), turn(40, body.spin_turn), body.spin_with_clip = with_clip;
  body.spin_frames = body.spin_frame = 0;
  if (turned <= turn_frames && turn_frames > 0) {
    body.spin_frames = turn_frames, body.spin_frame = turned - 1;
    body.spin_from = motion.facing - static_cast<float>(body.spin_frame) * body.spin_turn / static_cast<float>(turn_frames);  // the original counts from where he is
  }
  PlayerBody::Glide& g = body.glide;
  way.as<int16_t>(12, glided), way.as<int16_t>(16, glides), way(48, g.extra.x), way(52, g.extra.z), way(56, g.first.x), way(60, g.first.z), way(64, g.last.x), way(68, g.last.z), way(72, share);
  way.as<int16_t>(0x56, g.settling), way.as<int16_t>(0x58, g.settle);
  g.settle = std::max(g.settle, 0), g.settling = std::max(g.settling, 0);  // -1: none
  way(76, g.now.x), way(80, g.now.z), way.as<int16_t>(84, g.slide), way(100, g.most_change), way(104, g.drag);
  g.middle = g.last + share * (g.first - g.last);
  g.frames = g.frame = 0;
  if (glides > 0 && glided <= glides) g.frames = glides, g.frame = glided - 1;
}
}  // namespace

// How a steered player wants to go on with a ball that he takes. Blocks: for each case what command_check.py packs (TRAPS), the results, the ball's path, the
// pitch, the section "trap.o".
void run_trap_orders(Blocks b) {
  constexpr size_t kGiven = 104;
  MoveMatch match{.rate = 54.0f};
  match.pitch = pitch_measures(b[3]);
  BallPath path;
  ball_path({b[2], false}, path);
  const TrapConstants constants = decode_trap_constants({b[4].data, b[4].size});
  Row out(b[1]);
  for (size_t n = 0; n < b[0].size / kGiven; ++n) {
    Packed in({b[0].data + n * kGiven, kGiven});
    PlayerCommand command;
    command.kind = in.next<CommandKind>(), command.degrees = in.next<int32_t>(), command.strength = in.next<int32_t>();
    PlayerOrder asked;
    asked.action = in.next<int32_t>(), asked.move.speed = in.next<int32_t>();
    if (command.kind != CommandKind::press) asked.stick_way = asked.move.speed != 0 ? pes::math::wrapped_degrees(static_cast<float>(command.degrees)) : -1.0f;
    const int32_t player = in.next<int32_t>(), action = in.next<int32_t>(), to_touch = in.next<int32_t>();
    asked.move.target = in.next<Vec3>();
    PlayerMovement motion;
    motion.position = motion.position_before = in.next<Vec3>(), motion.facing = in.next<float>();
    const int32_t way_speed = in.next<int32_t>();
    match.ball_way = in.next<float>(), path.velocity = in.next<Vec3>(), path.peak_height = in.next<float>();
    match.frame = in.next<int32_t>(), match.touch_frame = in.next<int32_t>(), match.touch_kind = in.next<int32_t>(), match.touch_player = in.next<int32_t>();
    MoveSituation s{animation(), MoveConstants{}, match, path};
    s.player = player, s.action = action, s.runner.work = in.next<int32_t>(), s.attack_side = player < 11 ? 1.0f : -1.0f;
    const TrapOrder order = trap_order({.around = s, .motion = motion, .command = command, .asked = asked, .constants = constants, .frames_to_touch = to_touch, .way_speed = way_speed});
    out.put(order.aim), out.put(order.pace_after);
    out.put<int32_t>(order.settled), out.put<int32_t>(order.steady), out.put<int32_t>(order.aimed), out.put<int32_t>(order.keeps);
  }
}

namespace {
constexpr size_t kBallObject = 704, kBallPath = 10608, kOther = 56;  // sizes in the recordings

// A player as the original's memory has him, for a run of his own from there on. Blocks: the action object, the own data of the dribble, his animation with the size of
// his body behind it, his abilities. `facts`: his last twenty steps; whether it is known how far his waist has turned to see something, by how much and what share of it shows.
PlayerTraits taken_over(MatchState& state, size_t i, const Memory& object, const Memory& own, const Memory& animated, const Memory& abilities, Packed& facts, float rate) {
  const pes::anim::AnimationData& data = animation();
  PlayerMovement& moves = state.motion[i];
  PlayerBody& body = state.bodies[i];
  PlayerAction& action = state.actions[i];
  motion(object, moves), object(13540, moves.clip_ends_at);
  object(13008 + 16, state.random[i].state);
  object.as<uint8_t>(2761, action.kind), object.as<uint8_t>(2763, action.before), object.as<uint8_t>(10266, action.frames), object.as<uint8_t>(9307, action.foot), object.as<int8_t>(9306, action.speed_class), object.as<uint8_t>(9329, action.touch);
  object.as<uint8_t>(10260, action.since_stagger), object.as<uint8_t>(10261, action.since_dodge), object.as<uint8_t>(10262, action.since_duel), object.as<uint8_t>(10263, action.since_tackle), object.as<uint8_t>(10265, action.since_ball_action);
  dribble_memory(own, object, action.dribble), object(15000, action.dribble.meant_way);
  action.kick.since_change = 255;   // the recordings leave it out: as after an earlier kick
  body_in_play(object, animated, moves, body, data);
  for (size_t p = 0; p < 19; ++p) {   // how the parts of his body stand to the ball
    int32_t stands = 0;
    object(9988 + 4 * p, stands);
    if (stands == 12) action.parts.through |= 1u << p;
    if (stands == 2) action.parts.takes |= 1u << p;
  }
  ArmReach& arm = action.arm;
  object(10200, arm.seconds), object(10204, arm.until), object.as<int16_t>(10212, arm.clip), object.as<uint8_t>(10214, arm.mirrored), object.as<uint8_t>(10215, arm.use);
  if (arm.clip >= 0) body.arms = {arm.clip, arm.mirrored, arm.clip == kPassesOver ? PlayerBody::Arms::only_arms : arm.use == ArmUse::idles ? PlayerBody::Arms::with_one_arm : PlayerBody::Arms::upper_body, arm.seconds + 1.0f / rate, std::min((arm.seconds + 1.0f / rate) / 0.25f, 1.0f), 4.0f};   // one that ends is not taken over
  if (arm.clip == kPassesOver) action.caught.passes = static_cast<int32_t>(std::lround(arm.seconds * rate)), arm = {};   // one place in the original
  uint32_t hands = 0;
  object(9312, hands), action.caught.hand = (hands & 0x20) != 0 ? 14 : (hands & 0x40) != 0 ? 18 : 0;
  object.as<int16_t>(9334, action.caught.clip), object.as<uint8_t>(9336, action.caught.hold), object.as<uint8_t>(9337, action.caught.mirrored);
  Stance& stance = body.stance;
  for (const auto& [at, joint] : {std::pair{2872, &stance.belly}, {2884, &stance.left_knee}, {2896, &stance.right_knee}, {2908, &stance.left_foot}, {2920, &stance.right_foot}, {2932, &stance.left_hand},
                                  {2944, &stance.right_hand}, {2956, &stance.head}, {2968, &stance.chest}}) {
    object(static_cast<size_t>(at), *joint);
    *joint = pes::math::turned(*joint - moves.position, -moves.facing);
  }
  for (size_t n = 0; n < body.steps.size(); ++n) body.steps[(body.steps.size() - n) % body.steps.size()] = facts.next<Vec3>();
  if (PlayerBody::Glide& g = body.glide; g.frames == 0 && g.settling > 0) {  // the game has cleared the glide: its last step is one of the last
    const size_t ago = std::min(static_cast<size_t>(g.settle - g.settling), body.steps.size() - 1);
    g.last = body.steps[(body.steps.size() - ago) % body.steps.size()], g.extra = {};
  }

  keeper_memory(object, state.actions[i].keeper);

  PlayerTraits traits;
  Runner& r = traits.runner;
  DribbleAbilities& with_ball = traits.with_ball;
  animated(1020, r.body);  // put there by the tool
  abilities(39, r.speed), abilities(43, r.acceleration), abilities(21, r.defence), object(15128, traits.height), traits.height *= 180.0f;
  if (const int32_t known = facts.next<int32_t>(); known != 0) {
    body.look.turn = facts.next<float>(), body.look.share = facts.next<float>();
  } else {  // the turn of the waist that explains his trunk
    PlayerBody seen = body;
    PlayerMovement held = moves;
    move_body(seen, held, {}, false, {data, r.body, rate});
    body.look.turn = std::clamp(pes::math::turn(pes::math::turn(held.facing, seen.trunk), pes::math::turn(moves.facing, moves.body_facing)) / 0.3f, -112.5f, 112.5f), body.look.share = 1.0f;
  }
  const std::pair<size_t, uint8_t*> values[] = {{23, &with_ball.dribbling}, {24, &with_ball.ball_control}, {25, &with_ball.tight_possession}, {39, &with_ball.speed}, {43, &with_ball.acceleration},
                                                {40, &with_ball.physical}, {53, &with_ball.weak_foot_use}, {38, &with_ball.weak_foot}, {16, &with_ball.style}};
  for (const auto& [at, value] : values) abilities(at, *value);
  abilities.as<uint8_t>(52, with_ball.left_footed), abilities.bit(64, 3, with_ball.lifts), abilities.bit(72, 12, traits.destroyer);
  KickAbilities& kicks = traits.kicking;
  const std::pair<size_t, uint8_t*> of_kicks[] = {{26, &kicks.finishing}, {27, &kicks.low_pass}, {28, &kicks.lofted_pass}, {29, &kicks.heading}, {33, &kicks.curl}, {38, &kicks.weak_foot},
                                                  {40, &kicks.strength}, {42, &kicks.kicking_power}, {44, &traits.jump}, {32, &traits.place_kicking}, {41, &traits.balance}, {30, &traits.ball_winning}, {31, &traits.aggression}, {20, &traits.offensive_awareness}, {21, &traits.defensive_awareness}};
  for (const auto& [at, value] : of_kicks) abilities(at, *value);
  KeeperAbilities& saves = traits.keeping;
  abilities(22, saves.awareness), abilities(34, saves.catching), abilities(35, saves.clearing), abilities(36, saves.reflexes), abilities(37, saves.reach), abilities.bit(64, 30, saves.stops_penalties), abilities.as<uint8_t>(51, saves.left_handed), abilities.bit(72, 19, saves.goes_out), abilities.bit(72, 20, saves.stays_near);
  traits.usual_dribbling = with_ball.dribbling, traits.usual_control = with_ball.ball_control;   // without his form: not recorded
  RunningStyle& style = traits.running;
  abilities(56, style.trunk_with_ball), abilities(57, style.arms_with_ball), abilities(58, style.trunk), abilities(59, style.arms);
  abilities.as<uint8_t>(52, kicks.left_footed), abilities(64, kicks.skills), abilities.as<uint8_t>(14, traits.free_kick_style), abilities.as<uint8_t>(15, traits.penalty_style);

  return traits;
}

void planted(const Memory& a, FootLeads::Planting& s) {
  using Way = FootLeads::Planting::Way;
  int32_t mode = static_cast<int32_t>(s.way) + (s.way == Way::none ? 0 : 7);
  a(13076, mode);
  if (!a.stores()) s.way = mode >= 8 && mode <= 10 ? static_cast<Way>(mode - 7) : Way::none;
  for (size_t n = 0; n < s.feet.size(); ++n) {
    FootLeads::Planting::Foot& foot = s.feet[n];
    a.as<int16_t>(13112 + 2 * n, foot.state), a.as<int16_t>(13116 + 2 * n, foot.frames), a.as<uint8_t>(13120 + n, foot.steps), a(13104 + 4 * n, foot.share);
    a(13092 - 12 * n, foot.place), a(13124 + 24 * n, foot.ankle);
  }
}

// How his feet are led in the middle of a step: `legs` are both HumanLegIk, left and right.
void feet_led(const Memory& a, const Memory& legs, const PlayerMovement& m, float size, float rate, FootLeads& feet) {
  for (size_t n = 0; n < feet.legs.size(); ++n) {
    FootLead& leg = feet.legs[n];
    const Memory at = legs.at(320 * n);
    constexpr float kTicks = 300.0f;
    at(148, leg.state), at(52, leg.length), at(56, leg.age), at(152, leg.weight), at(224, leg.target), at(272, leg.spot), at(288, leg.clip_ankle);
    leg.length *= rate / kTicks, leg.age *= rate / kTicks, leg.clip_ankle = size * leg.clip_ankle;
    a(1336, leg.hip), leg.hip = pes::math::turned(leg.hip - m.position, -m.facing);   // the pelvis: his hips are not among the joints
  }
  uint32_t flags = 0;
  int32_t part = 0;
  a(9312, flags);
  FootLeads::Standing& s = feet.standing;
  a.as<uint8_t>(10392, s.led), s.hurries = (flags & 0x1000000) != 0, a(11140, s.step), a(11144, s.done), a(10408, s.dip);
  for (size_t n = 0; n < s.way.size(); ++n) a(10412 + 36 * n, s.way[n]);
  FootLeads::AtBall& b = feet.at_ball;
  a(10384, part), a.as<int8_t>(10296, b.touch), a.as<uint8_t>(10380, b.swings), a(10388, b.spot), a(10372, b.begins), a(10376, b.weight);
  b.leg = (flags & 0x20000) != 0 && part < 2 ? 1 - part : -1;  // 2 and 3: his hands
  a(10300, b.from), a(10312, b.middle), a(10324, b.goal), a(10336, b.next_goal), a(10348, b.after), a(10360, b.next_after);
  planted(a, feet.planting);
}

}  // namespace

// The feet that nothing leads (plant_check.py). Blocks: 0 the action object, 1 both HumanLegIk, left and right; both are changed; 2 what the port takes from elsewhere.
void run_planting(Blocks b) {
  const Memory object(b[0], false), legs(b[1], false);
  Packed f(b[2]);
  const auto whole = [&] { return f.next<int32_t>(); };
  const float rate = f.next<float>(), model = f.next<float>(), size = f.next<float>();
  const Performer performer{animation(), model, rate, size};
  PlayerMovement moves;
  motion(object, moves);
  PlayerBody body;
  feet_led(object, legs, moves, model, rate, body.feet);
  const bool plays = whole() != 0, fades = whole() != 0, glides = whole() != 0, turns = whole() != 0;
  body.now = {.clip = plays ? moves.clip : whole(), .time = f.next<float>(), .speed = f.next<float>(), .fade = {.seconds = 0.2f, .age = fades ? 1 : 100}};
  if (fades) body.before = {.clip = body.now.clip == 1 ? 2 : 1, .fade = {.age = 100}};
  body.glide.frames = glides, body.spin_frames = turns;
  const auto seen = [&](size_t joint) {
    Vec3 at;
    object(1336 + 12 * joint, at);
    return pes::math::turned(at - moves.position, -moves.facing);
  };
  body.stance.pelvis = seen(0), body.stance.left_foot = seen(3), body.stance.right_foot = seen(6);
  object(764, body.steps[0]);
  body.steps.fill(body.steps[0]);
  BodyOrder asked;
  asked.feet.at_rest = whole() != 0, asked.feet.with_ball = whole() != 0;
  lead_feet(body, moves, asked, performer);
  planted(Memory(b[0], true), body.feet.planting);
  for (size_t n = 0; n < 2; ++n) {
    FootLead& leg = body.feet.legs[n];
    const Memory at = Memory(b[1], true).at(320 * n);
    at(148, leg.state), at(152, leg.weight), at(224, leg.target), at(272, leg.spot);
  }
}

namespace {

// The other players of one frame, where they were recorded; `is` tells who runs by himself.
void place_others(MatchState& state, const uint8_t* frame, const auto& is) {
  for (size_t p = 0; p < state.motion.size(); ++p) {
    if (is(p)) continue;
    const Memory other({const_cast<uint8_t*>(frame) + p * kOther, kOther}, false);
    PlayerMovement& m = state.motion[p];
    Vec3 step;
    other(0, m.facing), other(8, m.position), other(32, step), other(48, state.actions[p].kind), other(52, m.clip);
    m.position_before = m.position - step, state.bodies[p].now.clip = m.clip;
    if (state.actions[p].kind == 2) m.state = pes::math::length(step) > 0.02f ? MoveState::running : MoveState::standing;   // not in the recording; told from how fast he goes
  }
}
// The step he is in, as the original keeps it in one place for all actions.
int32_t step_shown(const PlayerAction& a, const PlayerMovement& m) {
  if (a.by_table) return static_cast<int32_t>(a.table.step);
  if (a.kind == 16 || a.kind == 17) return a.stagger.step;
  if (a.kind == kTackles) return a.tackle.step;
  if (pes::match::slides(a.kind)) return a.slide.step;
  if (a.kind == kDuel) return a.duel.step;
  if (saves_or_picks_up(a.kind)) return a.save.step;
  if (a.kind == 4) return static_cast<int32_t>(a.dribble.step);
  if (a.kind == 7) return static_cast<int32_t>(a.trap.step_now);
  return is_open_play_kick(a.kind) ? static_cast<int32_t>(a.kick.step) : static_cast<int32_t>(m.state);
}
}  // namespace

// One player followed from a frame of the original on: from what its memory holds when a command arrives. The port moves the ball, too, unless there is a
// recorded one for each frame; the other players stand where they were recorded. Blocks: the action object, the own data of the dribble, his animation, the ball object, its
// path, his abilities, a command (kind, message) for each frame, facts (frame of the match and of the last touch, the ball's owner, the player, his last
// ten steps; whether it is known how far his waist has turned to see something, by how much and what share of it shows), the pitch, the sections "ball.o",
// "freemove.o" and "dribble.o", the results, 22 players for each frame.
void run_follow(Blocks b) {
  const pes::anim::AnimationData& data = animation();
  const Memory object(b[0], false), abilities(b[5], false);
  auto state = std::make_unique<MatchState>();
  Packed facts(b[7]);
  MoveMatch match{.frame = facts.next<int32_t>(), .rate = 54.0f};
  match.goalkeepers = {0, 11};   // of the recorded matches
  state->control.touch_frame = facts.next<int32_t>(), state->control.owner = facts.next<int32_t>();
  const int32_t player = facts.next<int32_t>();
  const size_t i = static_cast<size_t>(player);

  PlayerTraits traits = taken_over(*state, i, object, Memory(b[1], false), Memory(b[2], false), abilities, facts, match.rate);
  const Runner& r = traits.runner;
  PlayerMovement& moves = state->motion[i];
  PlayerBody& body = state->bodies[i];
  PlayerAction& action = state->actions[i];
  const bool recorded = b[3].size > kBallObject;
  const auto take_ball = [&](size_t frame) {
    ball(Memory({b[3].data + frame * kBallObject, kBallObject}, false), state->ball);
    ball_path(Memory({b[4].data + frame * kBallPath, kBallPath}, false), state->ball_path.next);
  };
  take_ball(0);
  state->ball_body = state->ball.now.position;
  state->control.touch_player = state->ball.last_player;
  if (on_pitch(state->control.touch_player)) state->history.side = team_of(state->control.touch_player);
  match.pitch = pitch_measures(b[8]);
  const BallConstants constants = decode_ball_constants({b[9].data, b[9].size});
  const MoveConstants moving = decode_move_constants({b[10].data, b[10].size});
  const DribbleConstants dribbling = decode_dribble_constants({b[11].data, b[11].size});
  const GoalNet net(match.pitch);
  const Stadium stadium{constants, match.pitch, net, {}, {.steps_per_second = match.rate}};
  AroundBall around;
  around.situation = {match.pitch.goal.line, match.pitch.half_width, 1, 1, 0};
  for (PlayerAtBall& p : around.players) p.may_touch = false;

  const KickTuning kicking = kick_tuning(b[14]);
  const TrapConstants trapping = decode_trap_constants({b[16].data, b[16].size});
  const SkillConstants skills = decode_skill_constants({b[17].data, b[17].size}, {b[11].data, b[11].size});
  const SkillGestures gestures = decode_skill_gestures({b[18].data, b[18].size}, match.rate);
  const ContactLimits contacts;   // one player alone meets nobody
  PlayerSetting setting{data, moving, dribbling, trapping, skills, constants, stadium.world, kicking, decode_kick_gauge({b[15].data, b[15].size}), gestures, contacts};
  setting.builds[i] = build_of(traits);
  // Of a frame: by the buttons?, kind, degrees, strength, power, flags of the message; the controller; how much the game helps; what he looks at; what his steps keep in view.
  constexpr size_t kCommand = 80;
  Row out(b[12]);
  // The recordings do not tell how his limbs moved. Near the ball they are followed from the first frame on, which begins with a leap: a foot counts as swinging.
  const auto everybody = std::make_unique<std::array<PlayerTraits, kPlayers>>();
  (*everybody)[i] = traits;
  const Cast cast{*everybody, data, match.rate};
  state->limbs[i].ball_squared = level_squared(moves.position, state->ball.now.position), state->limbs[i].followed = state->limbs[i].ball_squared < 14.848f;
  follow_limbs(*state, match, cast);
  for (size_t n = 0; n < b[6].size / kCommand; ++n, ++match.frame) {
    PlayerCommand command;
    Pad pad;
    int32_t steered = 0;
    const Memory now({b[6].data + n * kCommand, kCommand}, false);
    now(0, steered), now(4, command.kind), now(8, command.degrees), now(12, command.strength), now(16, command.power), now(20, command.flags), now(24, pad.buttons);
    now(28, pad.sticks[0].direction), now(32, pad.sticks[0].strength), now(36, pad.sticks[1].direction), now(40, pad.sticks[1].strength), now(44, traits.help.level);
    now(48, state->gazes[i].kind), now(52, state->gazes[i].at), now(64, state->gazes[i].steps_kind), now(68, state->gazes[i].steps_at);
    traits.help.by_user = true;
    if (command.kind == CommandKind::skill) command.skill = std::exchange(command.power, 0), command.other_side = std::exchange(command.flags, 0);
    if (recorded) take_ball(n);
    place_others(*state, b[13].data + n * state->motion.size() * kOther, [&](size_t p) { return p == i; });
    begin_frame(*state);
    settle_possession(*state, match, setting);
    look_ahead(*state, *everybody, match, setting);
    if (n == 0 && steered) state->commands[i].buttons_before = pad.buttons, state->users[player < 11 ? 0 : 1].held.add(pad);
    const PlayerDecision decision = steered ? steer_player(*state, player, pad, traits, match, setting) : command_player(*state, player, command, traits, match, setting);
    const PlayerOrder& order = decision.order;
    renew_plans(*state, *everybody, match, setting);
    settle_side(*state, match);
    const PlayerFrame played = follow_command(*state, player, decision, traits, match, setting);
    follow_limbs(*state, match, cast);
    if (!recorded) {
      around.players[i] = {.may_touch = true, .x = moves.position.x, .z = moves.position.z, .height = traits.height / 100.0f, .action = static_cast<uint8_t>(action.kind)};
      finish_ball_frame(*state, stadium, around);
    }
    out.put(moves.position.x), out.put(moves.position.z), out.put(moves.facing), out.put(action.kind);
    out.put(step_shown(action, moves)), out.put(moves.clip), out.put<int32_t>(moves.mirrored);
    out.put<int32_t>(played.touches), out.put<int32_t>(played.missing), out.put(state->ball.now.position), out.put(length(state->ball.now.velocity));
    out.put(state->ball.now.velocity), out.put(state->ball.now.angular_momentum), out.put(state->ball.note.aim), out.put(moves.memory.pace), out.put(moves.body_facing), out.put(seconds_played(body, moves.clip, {data, r.body, match.rate}));
    const KickPress& press = state->commands[i].kick;
    out.put(order.kick ? order.kick->aim_kind : 0), out.put(order.kick ? order.kick->command.power : 0.0f), out.put(order.kick ? order.kick->command.direction : 0.0f), out.put(press.phase), out.put(press.gauge);
    const KickCommand asked = order.kick ? order.kick->command : KickCommand{};
    out.put<int32_t>(asked.wish.receiver), out.put(asked.wish.note.aim), out.put(asked.wish.note.second), out.put<int32_t>(is_open_play_kick(action.kind) ? action.kick.type : -1);
    for (const int32_t v : {action.foot, action.frames, action.since_stagger, action.since_duel, action.since_tackle, action.since_ball_action}) out.put(v);
    out.put(action.parts.through), out.put(action.parts.takes);
  }
}

// What everybody has in mind of the ball after a frame of the original, from all 22 players as it left them. Blocks: facts of the match, the ball's path, the pitch, the players, the
// sections "freemove.o" and "tackle.o", the results: the next play and the side, and of each player his plan.
void run_look_ahead(Blocks b) {
  constexpr size_t kObject = 15360, kOwn = 1024, kAnimated = 1024, kAbilities = 96, kSteps = 20 * 12 + 4, kPlan = 21 * 4, kHis = kObject + kOwn + kAnimated + kAbilities + kSteps + kPlan;
  const auto state = std::make_unique<MatchState>();
  std::array<PlayerTraits, kPlayers> traits;
  MoveMatch match{.phase = 1, .phase_frames = 1000};
  Packed f(b[0]);
  match.rate = f.next<float>(), match.frame = f.next<int32_t>(), match.goalkeepers = f.next<std::array<int32_t, 2>>();
  state->frame = static_cast<uint32_t>(match.frame);
  state->control = {.owner = f.next<int32_t>(), .touch_player = f.next<int32_t>(), .touch_frame = f.next<int32_t>(), .touch_kind = f.next<int32_t>()};
  state->history.touches[0] = {.player = state->control.touch_player, .frame = state->control.touch_frame, .kind = state->control.touch_kind};
  state->history.touches[1].player = f.next<int32_t>(), state->history.runs[0] = {state->control.owner, f.next<int32_t>()}, state->history.side = f.next<int32_t>();
  KickRecord& kick = state->ball_report.published.kick;
  kick.receiver = f.next<int32_t>(), kick.aim_kind = f.next<int32_t>();
  state->reactions.published = f.next<std::array<int32_t, kPlayers>>();
  for (KeeperPlay& keeper : state->keepers) keeper.hands.handles = f.next<int32_t>();
  state->history.touches[0].cross = f.next<int32_t>();
  state->next_play = f.next<NextPlay>();
  auto& touches = state->history.touches;
  for (size_t n = 2; n < touches.size(); ++n) touches[n].player = f.next<int32_t>(), touches[n].frame = f.next<int32_t>(), touches[n].kind = f.next<int32_t>();
  touches[1].frame = f.next<int32_t>(), touches[1].kind = f.next<int32_t>();
  kick.low_loft = static_cast<uint8_t>(f.next<int32_t>()), state->ball.last_velocity = f.next<Vec3>();
  if (f.next<int32_t>() != 0) state->ball_report.published.cause = FlightCause::Placed;
  match.level = f.next<std::array<int32_t, 2>>();
  const auto same_work = f.next<std::array<int32_t, kPlayers>>();
  ball_path(Memory(b[1], false), state->ball_path.published);
  match.pitch = pitch_measures(b[2]);
  for (size_t i = 0; i < traits.size(); ++i) {
    const auto part = [&](size_t at, size_t length) { return Memory({b[3].data + i * kHis + at, length}, false); };
    constexpr size_t kAfter = kObject + kOwn + kAnimated + kAbilities;
    Packed known(PortBlock{b[3].data + i * kHis + kAfter, kSteps + kPlan});
    traits[i] = taken_over(*state, i, part(0, kObject), part(kObject, kOwn), part(kObject + kOwn, kAnimated), part(kObject + kOwn + kAnimated, kAbilities), known, match.rate);
    PlayerAction& does = state->actions[i];
    does.task_frames = same_work[i];
    if (static_cast<int32_t>(i) == match.goalkeepers[i / 11]) state->keepers[i / 11].task_frames = same_work[i];
    does.task = known.next<int32_t>(), does.pace = known.next<int32_t>(), does.target = known.next<Vec3>();
    part(0, kObject)(2760 + 284, does.trap.way_after), does.kick.direction = does.dribble.asked_way = does.trap.way_after;   // one field of the action's record
    const Vec3 stops = known.next<Vec3>();
    if (static_cast<int32_t>(i) == match.goalkeepers[i / 11]) state->keepers[i / 11].stops = stops;
    BallPlan& plan = state->plans[i];
    plan = {.at = known.next<Vec3>(), .newest = {}, .at_run = known.next<Vec3>()};
    plan.soon = known.next<int32_t>(), plan.how = known.next<int32_t>(), plan.fooled = known.next<int32_t>(), plan.listed = known.next<float>(), plan.newest = known.next<Vec3>(), plan.known = true, plan.stops = stops;
  }
  const MoveConstants moving = decode_move_constants({b[4].data, b[4].size});
  const DribbleConstants dribbling{};
  const TrapConstants trapping{};
  const SkillConstants skills{};
  const BallConstants ball{};
  const KickTuning kicking{};
  const SkillGestures gestures{};
  const ContactLimits limits{};
  PlayerSetting setting{.animation = animation(), .moving = moving, .dribbling = dribbling, .trapping = trapping, .skills = skills, .ball = ball, .world = {}, .kicking = kicking, .gauge = {}, .gestures = gestures,
                        .contacts = limits, .tackling = decode_tackle_constants({b[5].data, b[5].size})};
  for (size_t i = 0; i < traits.size(); ++i) setting.builds[i] = build_of(traits[i]);
  // As look_ahead(), but with the first men that the original names; which ones the port would name is told beside.
  const std::array<int32_t, 2> first = state->next_play.first;
  place_next_play(*state, match, setting);
  list_arrivals(*state, match, setting, keep_ball_distances(*state, match));
  name_first_men(*state, match, setting);
  const std::array<int32_t, 2> named = std::exchange(state->next_play.first, first);
  expect_next_man(*state, match, setting);
  renew_reactions(*state, traits, match, setting);
  renew_plans(*state, traits, match, setting);
  settle_side(*state, match);
  state->next_play.first = named;
  Row out(b[6]);
  out.put(state->next_play), out.put(state->history.side);
  for (const BallPlan& plan : state->plans) out.put(plan);
  out.put(state->reactions.next);
}

// What the original's request says of a save.
void save_order(const Memory& request, int32_t asked, SaveOrder& save) {
  int32_t kind = 0;
  save.kind = static_cast<SaveKind>(asked);
  request(0, kind), request(60, save.meets), request.as<uint8_t>(1906, save.until), request(1897, save.close), request(1898, save.other_close), request(1900, save.late_free);
  request(1902, save.plain), request(1903, save.low_parry), request(1904, save.more_ways);
  request(1892, save.may_hold);
  save.late_block = kind == 72;
}

// Two players followed at once, who may run into each other: each does what the original asked of him. Blocks: the match before each frame (facts, ball, path, pitch, 22
// players; the first frame's counts), the two of them (contact_follow.py, HIS) with one frame more, facts (who they are, whether the port moves the ball, too, who plays and who does as recorded), the results, the sections "ball.o",
// "freemove.o", "dribble.o", those of the kicks, "pes15Test.o", "trap.o", "feint.o", "feintCommand.o", "contact.o", "tackle.o", "pairAnime.o", "sliding.o", "block.o", "gk.o", "goalKick.o";
// what a user tells the first of the two, a goalkeeper, while the ball is in his hands: for each frame kind, degrees, strength, power and flags of a command (empty: no user);
// the distances that the original kept at the start of the recording, with the frames since it last looked at the ball, and the match before each frame from there on (empty: not known);
// how long four bones of each of the two are, metres (empty: as those of a usual player of his height);
// the other twenty, who do as recorded: for each the lengths of his bones, then for each frame, and one more, what HIS has of him without what he was asked (empty: nothing is known but where they are).
void run_contact_follow(Blocks b) {
  constexpr size_t kFacts = 24, kPitch = 72, kMatch = kFacts + kBallObject + kBallPath + kPitch + kPlayers * kOther;
  constexpr size_t kObject = 15360, kOwn = 1024, kAnimated = 1024, kAbilities = 96, kLook = 76, kTrunk = 28, kContact = 84, kState = 104, kLegs = 640, kRequest = 2400;
  constexpr size_t kHis = kObject + kOwn + kAnimated + kAbilities + kLook + kTrunk + kContact + kState + kLegs + kRequest;
  const pes::anim::AnimationData& data = animation();
  auto state = std::make_unique<MatchState>(), published = std::make_unique<MatchState>();
  std::array<PlayerTraits, kPlayers> traits;
  const auto part = [](const PortBlock& block, size_t frame, size_t size, size_t at, size_t length) { return Memory({block.data + frame * size + at, length}, false); };
  Packed facts(b[3]);
  const std::array<int32_t, 2> both = facts.next<std::array<int32_t, 2>>();
  const bool own_ball = facts.next<int32_t>() != 0;
  const int32_t pressing = facts.next<int32_t>();   // 1: whoever presses gets only the button and works out the rest here; 2: with the button to sprint. 3: the goalkeepers decide here on their saves; where they go stays recorded
  const int32_t recorded = facts.next<int32_t>();   // 1 or 2: that one of the two does what he did in the recording; 0: both play
  const int32_t restart = facts.next<int32_t>(), restart_until = facts.next<int32_t>();   // what is taken, and the first frame of play
  const int32_t users = facts.next<int32_t>();   // the first so many of the two
  const int32_t lead = facts.next<int32_t>();    // for so many frames all do as recorded, and the match only builds up what it remembers
  const bool receivers_given = facts.next<int32_t>() != 0;   // to whom he kicks and where that one gets the ball are the original's choice: the next one of his kicks that the recording shows
  MoveMatch match{.rate = 54.0f};
  match.goalkeepers = {0, 11};   // of the recorded matches
  const auto take_ball = [&](const PortBlock& block, size_t at) {
    const Memory m = part(block, 0, 0, at, kFacts);
    m(4, state->control.touch_frame), m(8, state->control.touch_kind), m(12, state->control.owner);
    ball(part(block, 0, 0, at + kFacts, kBallObject), state->ball);
    // The ball keeps its last kicker while it is held: whoever caught it owns it from the same frame on.
    constexpr int32_t kCaught = 8;
    state->control.touch_player = state->control.touch_kind == kCaught && on_pitch(state->control.owner) ? state->control.owner : state->ball.last_player;
  };
  constexpr size_t kOrders = 32, kRun = 12, kRuns = std::tuple_size_v<decltype(BallHistory::runs)> * kRun, kTold = kPlayers * kOrders + kRuns + std::tuple_size_v<decltype(BallHistory::touches)> * kRun;
  const bool knows_orders = b.size() > 24 && b[24].size != 0;   // of all 22: what each one is up to
  const auto take_match = [&](size_t n) {
    part(b[0], n, kMatch, 0, kFacts)(0, match.frame);
    if (static_cast<int32_t>(n) <= lead || !own_ball) {
      take_ball(b[0], n * kMatch);
      if (knows_orders) {   // the ball's last kicker need not be the last whom it touched: it goes off a body
        Packed newest(PortBlock{b[24].data + n * kTold + kPlayers * kOrders + kRuns, kRun});
        const auto [player, frame] = newest.next<std::array<int32_t, 2>>();
        if (frame == state->control.touch_frame && on_pitch(player)) state->control.touch_player = player;
      }
      ball_path(part(b[0], n, kMatch, kFacts + kBallObject, kBallPath), state->ball_path.next);
      if (state->control.touch_frame == match.frame) state->control.touch_part = touched_part(state->ball, state->control);
      state->ball_body = state->ball.now.position;
    }
    place_others(*state, b[0].data + n * kMatch + kMatch - kPlayers * kOther, [&](size_t p) { return static_cast<int32_t>(p) == both[0] || static_cast<int32_t>(p) == both[1]; });
  };
  // Three of all 22 have the finer body, so the others count here. How they hold themselves is not known: their hips are over their places.
  const auto share_finer = [&](std::span<const int32_t> known) {
    for (size_t p = 0; p < kPlayers; ++p)
      if (!std::ranges::count(known, static_cast<int32_t>(p))) state->bodies[p].shown.at = state->motion[p].position, state->bodies[p].shown.facing = state->motion[p].facing;
    share_finer_bodies(*state, {traits, data, match.rate});
  };
  match.pitch = pitch_measures({b[0].data + kFacts + kBallObject + kBallPath, kPitch});
  std::array<PlayerSetting::Build, kPlayers> builds;
  int32_t help = 0;   // with passes, of the user
  if (b[21].size != 0) {
    constexpr size_t kBuilds = sizeof(KeptDistances), kKept = kBuilds + kPlayers * 3 * sizeof(float) + 3 * sizeof(int32_t);
    Packed kept(b[21]);
    state->next_play.waited = kept.next<int32_t>();
    std::memcpy(&state->distances, b[21].data + 4, sizeof(KeptDistances) - sizeof(int32_t)), state->distances.known = true;
    Packed bodies(PortBlock{b[21].data + kBuilds, kKept - kBuilds});
    for (PlayerSetting::Build& his : builds) {
      const Vec3 of = bodies.next<Vec3>();
      his = {.physical = static_cast<uint8_t>(of.x), .jump = static_cast<uint8_t>(of.y), .height = of.z};
    }
    help = bodies.next<int32_t>(), match.level = bodies.next<std::array<int32_t, 2>>();
    for (size_t at = kKept + kMatch; at < b[21].size; at += kMatch) {
      part(b[21], 0, 0, at, kFacts)(0, match.frame);
      take_ball(b[21], at);
      ball_path(part(b[21], 0, 0, at + kFacts + kBallObject, kBallPath), state->ball_path.published);
      place_others(*state, b[21].data + at + kMatch - kPlayers * kOther, [](size_t) { return false; });
      remember_ball(*state, match), keep_goal_ways(*state, match), keep_ball_distances(*state, match);
      state->ball.now.position = state->ball_path.published.point(0).position, share_finer({});
    }
  }
  take_match(0);
  if (on_pitch(state->control.touch_player)) state->history.side = team_of(state->control.touch_player);
  // The recording does not tell for how long he has had the ball: since it began, at least since his last touch.
  if (BallHistory::Run& run = state->history.runs[0]; on_pitch(state->control.owner) && state->control.owner == state->control.touch_player)
    run = {state->control.owner, std::max(run.owner == state->control.owner ? run.frames : 0, match.frame - state->control.touch_frame), match.frame - 1};
  struct Recorded { int32_t player; PortBlock frames, bones; size_t size, at; bool plays; };   // of a frame, and where he begins in it; whether the port moves him from there on
  constexpr size_t kBones = 4 * sizeof(float), kRest = kHis - kRequest, kOthers = kPlayers - 2;
  const auto plays_in = [&](size_t frame, size_t k) { return static_cast<int32_t>(k) != recorded - 1 && static_cast<int32_t>(frame) >= lead; };
  const auto one_of_both = [&](size_t k, size_t frame) {
    return Recorded{both[k], b[1 + k], b[22].size != 0 ? PortBlock{b[22].data + k * kBones, kBones} : PortBlock{}, kHis, 0, plays_in(frame, k)};
  };
  std::vector<Recorded> others;
  if (b.size() > 23 && b[23].size != 0)
    for (int32_t p = 0; p < static_cast<int32_t>(kPlayers); ++p)
      if (p != both[0] && p != both[1])
        others.push_back({p, {b[23].data + kOthers * kBones, b[23].size - kOthers * kBones}, {b[23].data + others.size() * kBones, kBones}, kOthers * kRest, others.size() * kRest, false});
  if (knows_orders) {   // who had the ball and who touched it before
    Packed log(PortBlock{b[24].data + kPlayers * kOrders, kTold - kPlayers * kOrders});
    for (BallHistory::Run& run : state->history.runs) run = {log.next<int32_t>(), log.next<int32_t>(), log.next<int32_t>()};
    for (BallHistory::Touch& touch : state->history.touches) touch.player = log.next<int32_t>(), touch.frame = log.next<int32_t>(), touch.kind = log.next<int32_t>();
  }
  const auto take_over = [&](const Recorded& who, size_t frame) {
    const size_t i = static_cast<size_t>(who.player);
    const bool with_request = who.size == kHis;
    const PlayerBody body_before = state->bodies[i];
    const PlayerMovement moved_before = state->motion[i];
    size_t at = who.at;
    const auto next = [&](size_t length) { return part(who.frames, frame, who.size, std::exchange(at, at + length), length); };
    const Memory object = next(kObject), own = next(kOwn), animated = next(kAnimated), abilities = next(kAbilities), look = next(kLook), trunk = next(kTrunk), contact = next(kContact), acts = next(kState), legs = next(kLegs);
    constexpr size_t kSteps = sizeof(PlayerBody::steps);
    const uint8_t* const his = who.frames.data + frame * who.size + who.at;
    std::vector<uint8_t> earlier(kSteps + 12);   // his last steps, the newest first; how far he has turned to look
    std::memcpy(earlier.data(), his + 44, kSteps), std::memcpy(earlier.data() + kSteps, his + (kObject + kOwn + kAnimated + kAbilities) + 64, 12);
    Packed known(PortBlock{earlier.data(), earlier.size()});
    traits[i] = taken_over(*state, i, object, own, animated, abilities, known, match.rate);
    traits[i].help = {.by_user = (users > 0 && who.player == both[0]) || (users > 1 && who.player == both[1]), .level = help};
    if (traits[i].help.by_user) match.user_setting[i / 11] = MoveMatch::kUsualSetting;
    if (who.bones.size != 0) {   // of chest, head, shoulder and upper arm as he has them
      const Memory lengths(who.bones, false);
      Proportions& his = traits[i].proportions;
      size_t n = 0;
      for (const auto& [part_of, bone] : {std::pair{&his.chest, pes::anim::kChest}, {&his.head, pes::anim::kHead}, {&his.shoulders, pes::anim::kLeftCollar + 1}, {&his.arms, pes::anim::kLeftCollar + 2}}) {
        const pes::anim::Point& usual = data.skeleton[bone].at;
        lengths(4 * n++, *part_of), *part_of /= traits[i].size() * std::sqrt(usual.x * usual.x + usual.y * usual.y + usual.z * usual.z);
      }
    }
    // How he holds himself is not in the recording: as after two seconds of what he does.
    RunningForm& form = state->bodies[i].form;
    form.action = state->actions[i].kind;
    if (with_request) next(kRequest)(88, form.style);
    const Performer him = traits[i].performer(data, match.rate);
    for (int32_t n = 0; n < 2 * static_cast<int32_t>(match.rate); ++n) next_form(form, form_view(state->bodies[i], state->motion[i], him), data.info), form.stance.next_share();
    feet_led(object, legs, state->motion[i], traits[i].runner.body, match.rate, state->bodies[i].feet);
    // Heels and toes, which meet the other one's legs, are not in the recording: they stand to the ankle as the port's own pose of the same clips has them.
    PlayerBody posed = frame == 0 ? state->bodies[i] : body_before;
    PlayerMovement moved = frame == 0 ? state->motion[i] : moved_before;
    move_body(posed, moved, {}, false, him);
    Stance& now = state->bodies[i].stance;
    now.left_heel = posed.stance.left_heel - posed.stance.left_foot + now.left_foot, now.left_toes = posed.stance.left_toes - posed.stance.left_foot + now.left_foot;
    now.right_heel = posed.stance.right_heel - posed.stance.right_foot + now.right_foot, now.right_toes = posed.stance.right_toes - posed.stance.right_foot + now.right_foot;
    Trunk& body = state->bodies[i].capsule;
    trunk(0, body.middle), trunk(12, body.turned);
    ContactMemory& met = state->contacts[i];
    contact.as<int16_t>(0, met.other), contact.as<uint8_t>(81, met.pushed), contact(4, met.place), contact(44, met.depth), contact(48, met.away), contact(60, met.shift), contact(72, met.frame), acts(92, met.room), object(0x2820, met.balance), object(9356, met.carried);
    PlayerAction& does = state->actions[i];   // what the other one looks at
    if (frame == 0) does.style = state->motion[i].memory.now.style;   // the order's own is not recorded
    if (knows_orders) {
      Packed told(PortBlock{b[24].data + frame * kTold + i * kOrders, kOrders});
      const int32_t task = told.next<int32_t>();
      if (frame != 0) does.task_frames = task == does.task ? does.task_frames + 1 : 0;
      does.task = task, does.pace = told.next<int32_t>(), does.target = told.next<Vec3>();
      const Vec3 aim = told.next<Vec3>();
      if (!who.plays && does.kind == kTackles) does.tackle.aim = aim;
      if (!who.plays && pes::match::slides(does.kind)) does.slide.aim = aim;
    }
    if (!who.plays) does.kick.direction = does.trap.way_after = does.dribble.asked_way;   // one field of the original
    int32_t shown_step = 0;
    uint32_t marks = 0;
    object.as<int8_t>(9308, shown_step);
    acts(8, marks), acts.as<uint8_t>(46, does.duel.held_frames), acts.as<uint8_t>(47, does.duel.leant_frames);
    // Of a tackle, a slide, a save or a stagger, no more than the step is recorded. That is enough for the other one to look at; who plays himself begins it anew.
    const bool looked_at = !who.plays;
    if (does.kind == kDuel) does.duel.step = shown_step;
    if (looked_at && does.kind == kTackles) does.tackle.step = shown_step, does.tackle.missed = marks >> 9 & 1, acts.as<uint8_t>(68, does.tackle.kind);   // where he means to meet the ball (record +100) is only in what all are up to
    if (looked_at && pes::match::slides(does.kind)) does.slide.step = shown_step, does.slide.missed = marks >> 9 & 1;
    if (looked_at && saves_or_picks_up(does.kind)) does.save.step = shown_step;
    if (looked_at && does.kind == 7) {   // the pace after a trap shows in his gait
      uint8_t gait = 0;
      object.as<uint8_t>(2824, gait), does.trap.pace_after = gait == 5 ? 0 : 3;
    }
    if (looked_at && (does.kind == 16 || does.kind == 17)) does.stagger.step = shown_step, acts.as<uint8_t>(61, does.stagger.by[does.kind == 17]);
    if (does.kind == 20) acts.as<uint8_t>(42, does.surprise.kind);
    state->bodies[i].pelvis_before = state->motion[i].position;
    if (state->actions[i].caught.hand != 0) state->held_ball = {.player = who.player, .held = true, .place = {state->ball.now.position, state->ball.now.rotation}};
  };
  for (size_t k = 0; k < both.size(); ++k) take_over(one_of_both(k, 0), 0);
  for (const Recorded& who : others) take_over(who, 0);
  const BallConstants constants = decode_ball_constants({b[5].data, b[5].size});
  const MoveConstants moving = decode_move_constants({b[6].data, b[6].size});
  const DribbleConstants dribbling = decode_dribble_constants({b[7].data, b[7].size});
  const GoalNet net(match.pitch);
  const Stadium stadium{.ball = constants, .pitch = match.pitch, .net = net, .world = {.steps_per_second = match.rate}, .surface = state->ball_path.next.surface};
  const KickTuning kicking = kick_tuning(b[8]);
  const TrapConstants trapping = decode_trap_constants({b[10].data, b[10].size});
  const SkillConstants skills = decode_skill_constants({b[11].data, b[11].size}, {b[7].data, b[7].size});
  const SkillGestures gestures = decode_skill_gestures({b[12].data, b[12].size}, match.rate);
  const ContactLimits limits = decode_contact_limits({b[13].data, b[13].size});
  for (const int32_t who : both) builds[static_cast<size_t>(who)] = build_of(traits[static_cast<size_t>(who)]);
  const PlayerSetting setting{data, moving, dribbling, trapping, skills, constants, stadium.world, kicking, decode_kick_gauge({b[9].data, b[9].size}), gestures, limits, decode_tackle_constants({b[14].data, b[14].size}), decode_slide_constants({b[16].data, b[16].size}), decode_duel_constants({b[15].data, b[15].size}), decode_dodge_constants({b[14].data, b[14].size}, {b[9].data, b[9].size}), decode_press_constants({b[9].data, b[9].size}), decode_block_constants({b[17].data, b[17].size}), decode_save_constants({b[18].data, b[18].size}), decode_hand_reach({b[18].data, b[18].size}, {b[19].data, b[19].size}), builds};
  AroundBall around;
  around.situation = {match.pitch.goal.line, match.pitch.half_width, 1, 1, 0};
  for (PlayerAtBall& p : around.players) p.may_touch = false;
  Row out(b[4]);
  std::array<PlayerOrder, 2> worked_out;
  struct Told { int32_t kind, degrees, strength, power, flags; };
  constexpr int32_t kInHands = 8;   // BallControl::touch_kind
  // Of a recorded kick whom it is for, as far as the recording holds the one who kicks: everybody goes by it from the touch on.
  const auto tell_whom_for = [&](const Recorded& who, size_t n) {
    if (who.player != state->control.touch_player) return;
    KickRecord& kick = state->ball_report.next.kick;
    kick.receiver = kNoPlayer, kick.aim_kind = 0;
    const Memory he = part(who.frames, n, who.size, who.at, kObject);
    uint8_t does = 0;
    if (he(2761, does); !is_open_play_kick(does)) return;
    KickCommand command;
    kick_command(he.at(11208), command), he.as<uint8_t>(9305, kick.aim_kind), kick.receiver = command.wish.receiver;
  };
  for (size_t n = 0; n < b[0].size / kMatch; ++n) {
    take_match(n);
    if (state->control.touch_frame == match.frame && (static_cast<int32_t>(n) <= lead || !own_ball)) {
      for (size_t k = 0; k < both.size(); ++k) tell_whom_for(one_of_both(k, n), n);
      for (const Recorded& who : others) tell_whom_for(who, n);
    }
    const bool waits = static_cast<int32_t>(n) < restart_until;
    match.phase = waits ? 2 : 1, match.restart = waits ? restart : 0, match.phase_frames = 1000;
    const auto plays = [&](size_t k) { return plays_in(n, k); };
    for (size_t k = 0; k < both.size(); ++k)
      if (!plays(k) || static_cast<int32_t>(n) == lead) take_over(one_of_both(k, n), n);
    for (const Recorded& who : others) take_over(who, n);
    begin_frame(*state);
    state->frame = static_cast<uint32_t>(match.frame);
    const bool plays_ball = own_ball && static_cast<int32_t>(n) >= lead;
    around.last_touch = last_touch_of(*state);
    if (plays_ball) settle_possession(*state, match, setting);
    else remember_ball(*state, match);
    look_ahead(*state, traits, match, setting);
    std::array<PlayerDecision, 2> decisions;
    std::array<bool, 2> commanded{};   // by a user, whom the port heard itself
    const auto decide = [&](size_t k) {
      const size_t i = static_cast<size_t>(both[k]), at = kObject + kOwn + kAnimated + kAbilities;
      const Memory request = part(b[1 + k], n, kHis, kHis - kRequest, kRequest), look = part(b[1 + k], n + 1, kHis, at, kLook);  // as he looks after this frame
      int32_t steps_see = 0, nothing = 0;
      look(0, steps_see), look(60, nothing), look(28, state->gazes[i].steps_at), look(40, state->gazes[i].at);
      using Kind = decltype(state->gazes[i].kind);
      state->gazes[i].kind = static_cast<Kind>(nothing == 11 ? 2 : 1), state->gazes[i].steps_kind = static_cast<Kind>(steps_see != 0);
      PlayerOrder& order = (decisions[k] = {}).order;
      int32_t covering = 0;  // of his team
      part(b[0], n, kMatch, 16, 8)(i < kPlayers / 2 ? 0 : 4, covering);
      order.move = move_order(request);
      Vec3 stood;   // sent to where he is: that is a way of no length, whatever the port's place is off by
      part(b[1 + k], n, kHis, 0, kObject)(8, stood);
      if (order.move.target.x == stood.x && order.move.target.z == stood.z) order.move.target = state->motion[i].position;
      if (pressing != 0 && order.move.kind == kPress) {
        decisions[k] = command_player(*state, both[k], {.kind = CommandKind::press, .flags = pressing - 1}, traits[i], match, setting);
        order.covers = covering == both[k], worked_out[k] = order, commanded[k] = true;
        return;
      }
      order.action = order.move.kind == 3 || state->control.owner == both[k] ? 4 : 2, request(80, order.looks), request(100, order.manner), request.as<uint8_t>(1476, order.chases);
      constexpr int32_t kNoTrap = 5;
      int32_t asked = 0;
      bool by_himself = false;   // the port finds that out itself
      request.as<uint8_t>(1876, by_himself), request(4, asked), order.tackles = asked == kTackles && !by_himself, order.slides = pes::match::slides(asked);
      worked_out[k] = order;
      int32_t pace_after = kNoTrap;
      request(1864, pace_after);
      if (pace_after != kNoTrap) {  // asked for a trap or in one, whatever he is asked for (0x1409F4A30)
        trap_order(request, order.trap.emplace());
        float faced = 0;
        part(b[1 + k], n, kHis, 0, kObject)(32, faced);
        if (order.trap->aim == faced) order.trap->aim = state->motion[i].facing;  // his own front, which here has gone its own way in the last digits
      }
      if (saves(asked)) save_order(request, asked, order.save.emplace());
      bool gives_up = false, leaves = false;
      request(1893, gives_up), request(2148, leaves), order.leaves_save = gives_up || leaves;
      if (asked == 3 || asked == kPicksUp) order.action = asked;
      if (plays_from_hands(asked)) {
        ReleaseOrder& release = order.release.emplace();
        release.kick.action = asked, release.may_stop = leaves, kick_command(request.at(1516), release.kick.command);
        request(asked == kPunt ? 1920 : 1916, release.style);
      }
      if (is_open_play_kick(asked)) {
        KickOrder& kick = order.kick.emplace();
        kick.action = asked, kick.aim_kind = order.move.kind, kick.look_at = order.move.target, kick_command(request.at(1516), kick.command);
      }
      const bool keeps_goal = match.goalkeepers[static_cast<size_t>(team_of(both[k]))] == both[k];
      const bool has_ball = state->control.owner == both[k], in_hands = keeps_goal && has_ball && state->control.touch_kind == kInHands;   // with the ball at his feet a goalkeeper plays like the others
      const bool told = k == 0 && (n + 1) * sizeof(Told) <= b[20].size && (!keeps_goal || has_ball);
      if (pressing == 3 && !told && keeps_goal) {
        const PlayerDecision own = keeper_order(*state, both[k], traits, match, setting);
        const int32_t recorded_kind = order.move.kind;
        order.save = own.order.save, order.leaves_save = own.order.leaves_save;
        if (!order.save && saves(asked)) order.action = 3;
        KeeperPlay& mind = state->keepers[static_cast<size_t>(team_of(both[k]))];
        const bool bends = own.order.action == kPicksUp || own.order.action == kGetsReady;
        if (bends) order.action = own.order.action, order.shot_in = own.order.shot_in;
        if (!order.save && !bends) mind.move = order.move;
        worked_out[k] = own.order, worked_out[k].action = own.order.save ? static_cast<int32_t>(own.order.save->kind) : own.order.action;
        if (own.order.kick) order.kick = own.order.kick, order.kick_found = own.order.kick_found, worked_out[k].action = own.order.kick->action;
        if (order.save || bends || order.kick) order.move = own.order.move;
        else order.move.kind = recorded_kind;
      }
      if (told) {
        Told t{};
        Memory(b[20], false)(n * sizeof(Told), t);
        const PlayerCommand command{.kind = static_cast<CommandKind>(t.kind), .degrees = t.degrees, .strength = t.strength, .power = t.power, .flags = t.flags};
        decisions[k] = in_hands ? keeper_order(*state, both[0], traits, match, setting, &command) : command_player(*state, both[0], command, traits[i], match, setting);
        commanded[k] = !in_hands;
        if (std::optional<KickOrder>& kick = decisions[k].order.kick; receivers_given && kick)
          for (size_t later = n + 1; later < b[1].size / kHis && later < n + 40; ++later) {
            const Memory he = part(b[1], later, kHis, 0, kObject);
            uint8_t does = 0;
            he(2761, does);
            if (!is_open_play_kick(does)) continue;
            KickCommand theirs;
            kick_command(he.at(11208), theirs);
            kick->command.wish.receiver = theirs.wish.receiver, kick->command.wish.note = theirs.wish.note, kick->command.wish.asked_speed = theirs.wish.asked_speed;
            break;
          }
        worked_out[k] = order;
        if (order.release) worked_out[k].action = order.release->kick.action, worked_out[k].move.target = order.release->kick.command.wish.note.aim;
      }
      order.covers = covering == both[k];
    };
    const auto looks_on = [&](size_t k) { return static_cast<int32_t>(n) < lead && k == 0 && (n + 1) * sizeof(Told) <= b[20].size; };   // what his user told him is known, and with it what the others see him do
    for (size_t k = 0; k < both.size(); ++k) if (plays(k) || looks_on(k)) decide(k);
    renew_plans(*state, traits, match, setting);
    settle_side(*state, match);
    settle_claims(*state, match, setting);
    *published = *state;
    for (size_t p = 0; others.empty() && p < kPlayers; ++p)   // the others have no bodies here
      if (static_cast<int32_t>(p) != both[0] && static_cast<int32_t>(p) != both[1]) published->bodies[p].now.clip = -1;
    const PlayerContacts contacts(*published, traits, match, setting);
    PlayersInTurn turns(*state);
    for (size_t k = 0; k < both.size(); ++k) {
      if (!plays(k)) continue;
      const size_t i = static_cast<size_t>(both[k]);
      const std::optional<StaggerSituation> hit = contacts.judge(both[k]);
      if (commanded[k]) follow_command(*state, both[k], decisions[k], traits[i], match, setting, hit ? &*hit : nullptr);
      else move_player_frame(*state, both[k], decisions[k].order, traits[i], match, setting, hit ? &*hit : nullptr);
      turns.acted(both[k], *published);
    }
    turns.all_acted();
    const auto arrives = [&](const Recorded& who) {   // whoever does as recorded meets the others where this frame has brought him, before the push of the contact that is judged now
      const size_t i = static_cast<size_t>(who.player);
      const ContactMemory memory = state->contacts[i];
      take_over(who, n + 1);
      if (const ContactMemory& met = state->contacts[i]; met.pushed != 0) state->motion[i].position = state->motion[i].position - Vec3{met.shift.x, 0, met.shift.z};
      state->contacts[i] = memory;
    };
    std::vector<int32_t> played;
    for (size_t k = 0; k < both.size(); ++k)
      if (plays(k)) {
        played.push_back(both[k]);
      } else {
        arrives(one_of_both(k, n));
        PlayerAction& does = state->actions[static_cast<size_t>(both[k])];
        const MoveOrder& told = decisions[k].order.move;
        if (looks_on(k) && !knows_orders) does.task_frames = does.task == told.kind ? does.task_frames + 1 : 0, does.task = told.kind, does.target = told.target, does.pace = told.speed;
      }
    for (const Recorded& who : others) arrives(who);
    contacts.push(*state);
    const auto finer_now = state->finer_body;
    share_finer(played);   // of a recorded one no more is known than of the others
    const auto finer_next = state->finer_body;
    if (plays_ball) {
      state->finer_body = finer_now;
      for (size_t p = 0; p < kPlayers; ++p)
        if (static_cast<int32_t>(p) != both[0] && static_cast<int32_t>(p) != both[1]) state->bodies[p].now.clip = -1;
      const std::vector<BodyPart> rods = contacts.rods(*state);
      around.rods = rods;
      for (const int32_t who : both) {
        const size_t i = static_cast<size_t>(who);
        around.players[i] = player_at_ball(*state, i, traits[i], setting, match.rate);
        around.limbs[i] = limbs_of(state->bodies[i]);
        around.hips[i] = hips_of(state->bodies[i], traits[i].performer(setting.animation, match.rate));
      }
      finish_ball_frame(*state, stadium, around);
    }
    state->finer_body = finer_next;
    for (const int32_t who : both) {
      const size_t i = static_cast<size_t>(who);
      const PlayerMovement& m = state->motion[i];
      const PlayerAction& a = state->actions[i];
      const ContactMemory& met = state->contacts[i];
      out.put(m.position.x), out.put(m.position.z), out.put(m.facing), out.put(a.kind);
      out.put(step_shown(a, m)), out.put(m.clip), out.put(int32_t{m.mirrored});
      out.put(met.pushed), out.put(met.other), out.put(met.depth), out.put(met.shift.x), out.put(met.shift.z), out.put(state->bodies[i].capsule.middle);
      out.put(seconds_played(state->bodies[i], m.clip, {data, traits[i].runner.body, match.rate})), out.put(m.play_speed);
      const Stance& stance = state->bodies[i].stance;
      for (const Vec3& joint : {stance.left_hand, stance.right_hand, stance.chest, stance.head, stance.belly, stance.left_knee, stance.right_knee, stance.left_foot, stance.right_foot}) out.put(m.position + pes::math::turned(joint, m.facing));
      out.put(static_cast<int32_t>(a.arm.use)), out.put(a.arm.clip);
      out.put(a.parts.through), out.put(a.parts.takes), out.put(state->ball.now.position), out.put(state->random[i].state);
      const PlayerOrder& given = worked_out[who == both[0] ? 0 : 1];
      out.put(given.move.kind), out.put(given.action), out.put(given.move.target), out.put(given.move.speed), out.put(given.move.style), out.put(state->next_play.place);
      const BallControl& control = state->control;
      out.put(control.touch_frame), out.put(control.touch_kind), out.put(control.owner);
    }
  }
}
