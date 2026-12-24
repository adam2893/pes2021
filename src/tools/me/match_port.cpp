#include "match_port.h"

#include <cstring>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "match/ball_contacts.h"
#include "match/set_piece.h"
#include "match/shot.h"

namespace {
using namespace pes::match;

// One description of a structure of the original serves both directions.
class Memory {
 public:
  Memory(const PortBlock& block, bool store, size_t base = 0) : block_(block), store_(store), base_(base) {}
  Memory at(size_t offset) const { return {block_, store_, base_ + offset}; }
  bool stores() const { return store_; }

  template <typename T>
  void operator()(size_t offset, T& value) const {
    static_assert(std::is_trivially_copyable_v<T>);
    if (base_ + offset + sizeof value > block_.size) throw std::runtime_error("block too small");
    if (store_) std::memcpy(block_.data + base_ + offset, &value, sizeof value);
    else std::memcpy(&value, block_.data + base_ + offset, sizeof value);
  }
  // A value that the original keeps in another integer type.
  template <typename Original, typename T>
  void as(size_t offset, T& value) const {
    Original o = static_cast<Original>(value);
    (*this)(offset, o);
    if (!store_) value = static_cast<T>(o);
  }
  void bit(size_t offset, int number, bool& value) const {
    uint32_t all = 0;
    at(0).read(offset, all);
    if (store_) (*this)(offset, all = (all & ~(1u << number)) | static_cast<uint32_t>(value) << number);
    else value = (all >> number & 1) != 0;
  }
  template <typename T>
  void read(size_t offset, T& value) const { Memory(block_, false, base_)(offset, value); }

 private:
  PortBlock block_;
  bool store_;
  size_t base_;
};

void ball_state(const Memory& m, BallState& s) {
  m(0, s.position), m(12, s.velocity), m(24, s.angular_momentum), m(36, s.launch_direction), m(40, s.no_spin_time);
  m(44, s.no_spin_sequence), m(116, s.no_spin), m(117, s.no_spin_kind), m.as<int32_t>(120, s.surface), m(124, s.rotation);
}

void ball_path(const Memory& m, BallPath& p) {
  m(0, p.peak), m(12, p.slow_place), m(24, p.peak_height), m(28, p.drops.position), m(64, p.drops.frames), m(76, p.drop_on_pitch);
  m(80, p.bounces.position), m(116, p.bounces.frames), m(128, p.bounced), m(130, p.slow_frames), m(132, p.frames), m(136, p.points);
  m(10144, p.note.aim), m(10156, p.note.second), m(10548, p.note.attached);
  m(10140, p.holder), m(10141, p.surface), m(10568, p.velocity);
}

void ball(const Memory& m, Ball& b) {
  m(4, b.last_position), m(16, b.last_velocity), m(28, b.phase), m(32, b.spin_rate);
  ball_state(m.at(100), b.now), ball_state(m.at(368), b.path_end);
  m(36, b.note.aim), m(48, b.note.second), m(676, b.note.attached), m(84, b.goal_contact);
  m.as<int32_t>(64, b.kick_shield), m(80, b.recent_contact), m(68, b.last_player), m(664, b.cause), m(648, b.kicker);
  m(652, b.body_player), m(656, b.body_detail), m(657, b.hit), m(658, b.touched_body), m(659, b.resting), m(672, b.special_action);
  m.bit(660, 0, b.new_path), m.bit(660, 1, b.moved), m.bit(660, 2, b.collided), m.bit(660, 3, b.hit_goal), m.bit(660, 4, b.kicked);
}

struct World {
  BallConstants constants;
  BallWorld world;
};
World world(const PortBlock& section, const PortBlock& rate, const PortBlock& mode) {
  World w{decode_ball_constants({section.data, section.size}), {}};
  uint16_t match_mode = 0;
  Memory(rate, false)(0, w.world.steps_per_second), Memory(mode, false)(0, match_mode);
  w.world.raised_pitch = match_mode == 10;
  return w;
}

using Blocks = std::span<const PortBlock>;

// Blocks of the ball's functions: ball.o section, frame rate, match mode, then as named.
void run_path(Blocks b, void (*run)(BallState&, BallPath&, const BallConstants&, const BallWorld&)) {  // state, path
  const World w = world(b[0], b[1], b[2]);
  BallState s;
  BallPath p;
  ball_state({b[3], false}, s), ball_path({b[4], false}, p);
  run(s, p, w.constants, w.world);
  ball_state({b[3], true}, s), ball_path({b[4], true}, p);
}

void run_advance(Blocks b) {  // ball object, path, arguments (step, controlled)
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  float step = 0;
  uint32_t controlled = 0;
  uint8_t holder = 0;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  Memory(b[3], false)(72, holder), Memory(b[5], false)(0, step), Memory(b[5], false)(4, controlled);
  advance_ball(o, p, w.constants, w.world, step, controlled != 0, holder);
  ball({b[3], true}, o), ball_path({b[4], true}, p);
}

// The part of a kick record that tells how the body met the ball.
void body_contact(const Memory& m, BodyContact& c) {
  m(236, c.deflection), m(240, c.body_normal), m(252, c.body_velocity), m(264, c.spin_transfer), m(268, c.real_kick_only);
}

void run_launch(Blocks b) {  // new state, kick record (empty: none), path, place, velocity, spin, arguments (real)
  const World w = world(b[0], b[1], b[2]);
  BodyContact contact;
  BallPath p;
  Vec3 from, velocity, spin;
  uint32_t real = 0;
  const bool touched = b[4].size != 0;
  if (touched) body_contact({b[4], false}, contact);
  ball_path({b[5], false}, p);
  Memory(b[6], false)(0, from), Memory(b[7], false)(0, velocity), Memory(b[8], false)(0, spin), Memory(b[9], false)(0, real);
  BallState s = launch_ball(from, velocity, spin, touched ? &contact : nullptr, real != 0, p, w.constants, w.world);
  ball_state({b[3], true}, s);
}

void run_no_spin(Blocks b) {  // state, arguments (match frame)
  BallState s;
  uint32_t frame = 0;
  ball_state({b[0], false}, s), Memory(b[1], false)(0, frame);
  prepare_no_spin(s, frame);
  ball_state({b[0], true}, s);
}

void kick_record(const Memory& m, KickRecord& r) {
  m(0, r.kind), m(4, r.shot_kind), m(8, r.receiver), m(16, r.asked_bend), m.as<uint8_t>(21, r.flag_21), m.as<uint8_t>(23, r.chip), m(22, r.low_loft), m(32, r.note.aim), m(44, r.note.second), m(272, r.note.attached), m.as<uint8_t>(81, r.clears_opponent), m(84, r.flatness);
  m(88, r.method), m(92, r.rise), m(96, r.most_arrival_speed), m(100, r.frames), m(104, r.arrival_height), m(108, r.final_rise), m(112, r.most_speed);
  m(116, r.bounce_frames), m(120, r.bounces), m.as<uint8_t>(121, r.rising_arrival);
  m(124, r.least_start_speed), m(128, r.most_start_speed), m(132, r.least_rise), m(136, r.most_rise), m(140, r.arrival_speed);
  m(144, r.fixed_speed), m(148, r.fixed_least_rise), m(152, r.fixed_most_rise), m(156, r.given_velocity);
  m(168, r.shot_most_speed), m(172, r.shot_least_speed), m(176, r.shot_arrival_speed), m(180, r.shot_rise), m(184, r.shot_least_rise), m(188, r.shot_height);
  m(196, r.lob_peak), m(200, r.lob_least_speed), m(204, r.lob_most_speed), m(208, r.drop_frames);
  m.as<int32_t>(216, r.has_roll), m(220, r.roll), m.as<int32_t>(224, r.has_side_spin), m(228, r.side_spin), m(232, r.spin_about_flight);
  m.as<uint8_t>(56, r.no_spin), m(57, r.no_spin_kind), m.bit(269 - 1, 8, r.touches), m.bit(269 - 1, 9, r.contested);
  body_contact(m, r.contact);
}

void run_solve(Blocks b) {  // record, path, receiver's height (cm), kicker's properties, velocity, spin
  const World w = world(b[0], b[1], b[2]);
  KickRecord record;
  BallPath p;
  uint8_t height = 0;
  uint32_t properties = 0;
  kick_record({b[3], false}, record), ball_path({b[4], false}, p);
  KickSetting setting{p, w.constants, w.world};
  Memory(b[5], false)(0, height), Memory(b[6], false)(0, properties);
  setting.receiver_height = static_cast<float>(height) / 100.0f;
  setting.low_lofted_pass = (properties & 0x20000) != 0;
  setting.weighted_pass = (properties & 0x2000) != 0;
  Kick kick = solve_kick(record, setting);
  Memory(b[7], true)(0, kick.velocity), Memory(b[8], true)(0, kick.spin);
}

void run_touches(Blocks b) {  // ball object, path, 22 records, 22 players, match (frame, first team, late touches, last touch)
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  std::array<KickRecord, kPlayers> kicks;
  std::array<PlayerAtBall, kPlayers> players;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  for (size_t i = 0; i < kicks.size(); ++i) {
    kick_record(Memory(b[5], false).at(288 * i), kicks[i]);
    const Memory m = Memory(b[6], false).at(32 * i);
    PlayerAtBall& player = players[i];
    uint8_t height = 0;
    uint32_t properties = 0;
    m.as<uint8_t>(0, player.may_touch), m(1, height), m(2, player.state), m(3, player.action), m(4, player.action_variant);
    m(6, player.action_frame), m(8, player.action_contact), m(12, properties), m(16, player.x), m(20, player.z), m(24, player.squad_place);
    player.height = static_cast<float>(height) / 100.0f;
    player.low_lofted_pass = (properties & 0x20000) != 0, player.weighted_pass = (properties & 0x2000) != 0;
  }
  TouchSetting setting{p, w.constants, w.world, kicks, players, {}};
  const Memory m(b[7], false);
  m(0, setting.match_frame), m.as<int32_t>(4, setting.first_team), m.as<int32_t>(8, setting.late_touches);
  m(12, setting.last.kind), m(16, setting.last.team), m(20, setting.last.squad_place), m(24, setting.last.frame);
  take_touches(o, setting);
  ball({b[3], true}, o);
}

void run_rebuild(Blocks b) {  // ball object, path, pitch dimensions, situation (phase, play), restart step
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  PitchSituation pitch;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  Memory(b[5], false)(0, pitch.half_length), Memory(b[5], false)(4, pitch.half_width);
  Memory(b[6], false)(0, pitch.phase), Memory(b[6], false)(4, pitch.play), Memory(b[7], false)(0, pitch.restart_step);
  rebuild_path(o, p, w.constants, w.world, pitch);
  ball({b[3], true}, o), ball_path({b[4], true}, p);
}

void run_place(Blocks b) {  // ball object, place, rotation
  Ball o;
  Vec3 position;
  Quaternion rotation;
  ball({b[0], false}, o), Memory(b[1], false)(0, position), Memory(b[2], false)(0, rotation);
  place_ball(o, position, rotation);
  ball({b[0], true}, o);
}

void run_begin(Blocks b) {  // ball object
  Ball o;
  ball({b[0], false}, o);
  begin_ball_frame(o);
  ball({b[0], true}, o);
}

// The shakes as the original keeps them for the presentation: four heights, then four pushes.
void store(const std::optional<Shake>& s, const PortBlock& block) {
  if (!s) return;
  Shake shake = *s;
  Memory(block, true)(4u * shake.which, shake.height), Memory(block, true)(16 + 12u * shake.which, shake.push);
}

// Ball object, path, pitch measures, contacts (60 bytes each), limbs of 22 players (parts 7, 8, 3, 6), arguments (match runs, holder, his action),
// shakes of the corner flags and of the goals.
void run_contacts(Blocks b) {
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  GoalFrame goal;
  std::vector<Contact> contacts(b[6].size / 60);
  std::array<Limbs, kPlayers> limbs;
  int32_t runs = 0, holder = 0, action = 0;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  const Memory g(b[5], false), a(b[8], false);
  g(0, goal.line), g(8, goal.half_width), g(12, goal.height), g(60, goal.bar_thickness), g(64, goal.post_thickness);
  for (size_t i = 0; i < contacts.size(); ++i) {
    const Memory m(b[6], false, 60 * i);
    Contact& c = contacts[i];
    m(2, c.player), m(4, c.kind), m(5, c.part), m(6, c.state), m(8, c.gap), m(12, c.place), m(24, c.normal), m(36, c.on_object), m(48, c.velocity);
  }
  for (size_t i = 0; i < limbs.size(); ++i) {
    const Memory m(b[7], false, 64 * i);
    m(0, limbs[i].part7), m(16, limbs[i].part8), m(32, limbs[i].part3), m(48, limbs[i].part6);
  }
  a(0, runs), a(4, holder), a(8, action);
  const Shakes shakes = resolve_contacts(o, {p, w.world, goal, contacts, limbs, runs != 0, holder, static_cast<uint8_t>(action)});
  ball({b[3], true}, o);
  store(shakes.corner_flag, b[9]), store(shakes.goal, b[10]);
}

void set_piece_command(const Memory& c, SetPieceCommand& command, uint8_t& flags) {
  uint8_t technique = 0;
  c(0, command.direction), c(4, command.lift), c(8, command.power), kick_record(c.at(12), command.wish), c(316, command.curl), c(324, command.forward), c(329, technique), c(332, flags);
  command.low = technique == 3, command.no_spin = (flags & 4) != 0;
}

void set_piece_setting(const Memory& live, const Memory& a, SetPieceSetting& s) {
  uint64_t skills = 0;
  live(42, s.taker.kicking_power), live(32, s.taker.place_kicking), live(33, s.taker.curl), live(14, s.taker.free_kick_style), live(64, skills);
  s.taker.outside_curler = (skills & 0x8000) != 0, s.taker.no_spin_skill = (skills & 0x100) != 0, s.taker.dipping_skill = (skills & 0x200000000) != 0;
  a(0, s.attacks), a.as<int32_t>(4, s.goal_kick), a(8, s.match_frame), a(12, s.spot), a(24, s.set_kicking_power), a.as<int32_t>(28, s.goal_kick_backspin);
  a.as<int32_t>(36, s.taker.left_footed), a.as<int32_t>(40, s.taker.number_1624);
}

// Kick record, command (336 bytes), path, pitch measures, taker's live data (72 bytes), arguments (half attacked, goal kick, frame, spot, set kicking
// power, backspin of goal kicks, direct, left-footed, player 1624).
void run_set_piece(Blocks b, bool spin_only) {
  const World w = world(b[0], b[1], b[2]);
  KickRecord record;
  SetPieceCommand command;
  BallPath p;
  Pitch pitch;
  kick_record({b[3], false}, record), ball_path({b[5], false}, p);
  const Memory c(b[4], false), g(b[6], false), live(b[7], false), a(b[8], false);
  uint8_t flags = 0;
  int32_t direct = 0;
  set_piece_command(c, command, flags);
  g(0, pitch.goal_line), g(4, pitch.half_width), g(24, pitch.area_line), g(28, pitch.area_half_width);
  SetPieceSetting s{p, w.world, pitch, {}, {}};
  set_piece_setting(live, a, s), a(32, direct);
  if (spin_only) set_piece_spin(record, command, direct != 0, s);
  else record = launch_set_piece(command, direct != 0, s);
  kick_record({b[3], true}, record);
}

// Velocity, spin, command (336 bytes), path, pitch measures, generator word, arguments (group of kick types, place kicking, left-footed).
void run_set_piece_error(Blocks b) {
  const World w = world(b[0], b[1], b[2]);
  Vec3 velocity, spin;
  SetPieceCommand command;
  BallPath p;
  GoalFrame goal;
  MatchRandom random;
  ball_path({b[6], false}, p);
  Memory(b[3], false)(0, velocity), Memory(b[4], false)(0, spin), Memory(b[8], false)(0, random.state);
  const Memory c(b[5], false), g(b[7], false), a(b[9], false);
  c(4, command.lift), c(8, command.power);
  g(0, goal.line), g(8, goal.half_width), g(12, goal.height), g(60, goal.bar_thickness), g(64, goal.post_thickness);
  SetPieceErrorSetting s{.path = p, .constants = w.constants, .world = w.world, .goal = goal};
  a.as<int32_t>(0, s.size), a(4, s.place_kicking), a.as<int32_t>(8, s.left_footed);
  add_set_piece_error(velocity, spin, command, s, random);
  Memory(b[3], true)(0, velocity), Memory(b[4], true)(0, spin), Memory(b[8], true)(0, random.state);
}

// What the four functions of a kick in open play read of the player, packed by port_check.py: the player, his command, his decision about the spin.
struct OpenKick {
  explicit OpenKick(Blocks b) : w(world(b[0], b[1], b[2])), kick{{path, w.world}, pitch} {
    const Memory k(b[3], false), g(b[5], false);
    KickAbilities& a = kicker.abilities;
    uint8_t skills = 0;
    int32_t strength = 0;
    k(0, kicker.motion.type), k(2, kicker.motion.height_step), k(3, kicker.motion.zone), k(4, kicker.motion.swing), k(5, kicker.clip_request), k(6, kicker.clip), k(8, kicker.action);
    k.as<uint8_t>(12, kicker.with_left), k.as<uint8_t>(13, kicker.clip_known), k(16, kicker.position), k(28, kicker.last_position), k(40, kicker.run), k(52, kicker.run_direction);
    k(56, kicker.facing), k(60, kicker.facing_at_kick), k(64, kicker.approach), k(68, kicker.turned_from), k(72, kicker.turned_share);
    k(76, a.heading), k(77, a.curl), k(78, a.weak_foot), k(79, a.strength), k(80, a.kicking_power), k.as<uint8_t>(81, a.left_footed), k(82, skills);
    a.long_shot_skill = (skills & 0x80) != 0;
    k(84, kick.speed.aim), k(96, kick.speed.power), k.as<int32_t>(100, kick.speed.special_action), k(104, strength);
    if (strength >= 0) kick.speed.opponent_strength = static_cast<uint8_t>(strength);
    k(108, kick.attacks), k(112, kick.goal_distance), k(116, kick.asked_bend), k.as<uint8_t>(120, kick.cross), k(121, kick.clip_part), k(122, kick.bend), k(124, kick.limb);
    std::vector<uint8_t> whole(kPathSize);
    if (b[4].size != kPathStart + kPathSize - kPathEnd) throw std::runtime_error("the short path has another size");
    std::memcpy(whole.data(), b[4].data, kPathStart), std::memcpy(whole.data() + kPathEnd, b[4].data + kPathStart, kPathSize - kPathEnd);
    ball_path({{whole.data(), whole.size()}, false}, path);
    g(0, pitch.goal_line), g(4, pitch.half_width), g(24, pitch.area_line), g(28, pitch.area_half_width);
    g(0, goal.line), g(8, goal.half_width), g(12, goal.height), g(60, goal.bar_thickness), g(64, goal.post_thickness);
    Memory(b[6], false)(0, random.state), Memory(b[7], false)(0, flags);
    kicker.with_the_ball = (flags & kWithTheBall) != 0;
  }
  void finish(Blocks b, bool with_the_ball) {
    if (with_the_ball) flags |= kWithTheBall;
    Memory(b[6], true)(0, random.state), Memory(b[7], true)(0, flags);
  }
  static constexpr uint32_t kWithTheBall = 0x200000;
  static constexpr size_t kPathSize = 10608, kPathStart = 256, kPathEnd = 10136;  // a kick gets the path without most of its places

  World w;
  BallPath path;
  Pitch pitch;
  GoalFrame goal;
  Kicker kicker;
  KickSpinSetting kick;
  MatchRandom random;
  uint32_t flags = 0;
};

void run_rise_limits(Blocks b) {  // open kick, least, most
  OpenKick o(b);
  RiseLimits limits = rise_limits(o.kicker, o.path, o.w.world);
  o.finish(b, false), Memory(b[8], true)(0, limits.least), Memory(b[9], true)(0, limits.most);
}

void run_kick_speed(Blocks b) {  // open kick, least, most
  OpenKick o(b);
  SpeedLimits limits;
  Memory(b[8], false)(0, limits.least), Memory(b[9], false)(0, limits.most);
  KickSpeed speed = kick_speed(o.kicker, limits, o.kick.speed, o.random);
  o.finish(b, speed.with_the_ball), Memory(b[8], true)(0, speed.limits.least), Memory(b[9], true)(0, speed.limits.most);
}

void run_kick_spin(Blocks b) {  // open kick, spin
  OpenKick o(b);
  KickSpin spin = kick_spin(o.kicker, o.kick, o.random);
  o.finish(b, spin.with_the_ball), Memory(b[8], true)(0, spin.spin);
}

std::vector<ShotOpponent> shot_opponents(const PortBlock& b) {  // 32 bytes each
  std::vector<ShotOpponent> opponents(b.size / 32);
  for (size_t i = 0; i < opponents.size(); ++i) {
    const Memory m(b, false, 32 * i);
    m(0, opponents[i].position), m(12, opponents[i].velocity), m(24, opponents[i].distance_squared), m.as<int32_t>(28, opponents[i].goalkeeper);
  }
  return opponents;
}

void shot_constants(const Memory& t, ShotConstants::Kind& k) {
  t(0, k.gauge_max), t(24, k.gauge_mid), t(48, k.gauge_min), t(72, k.rise_gauge_max), t(76, k.rise_gauge_min), t(80, k.rise_rate);
}

void run_decode_shot_constants(Blocks b) {  // section, the two parts of the game's own copy that shots read
  ShotConstants c = decode_shot_constants({b[0].data, b[0].size});
  shot_constants({b[1], true}, c.controlled), shot_constants({b[2], true}, c.normal);
}

void run_kick_zone(Blocks b) {  // angle, type of kick, the ball's way, result
  float angle = 0, ball_from = 0;
  int32_t type = 0;
  Memory(b[0], false)(0, angle), Memory(b[1], false)(0, type), Memory(b[2], false)(0, ball_from);
  int32_t zone = kick_zone(angle, type, ball_from);
  Memory(b[3], true)(0, zone);
}

void run_blocked_share(Blocks b) {  // ball, aim, distance, opponents, frame rate, result
  Vec3 ball, aim;
  float distance = 0, rate = 0;
  Memory(b[0], false)(0, ball), Memory(b[1], false)(0, aim), Memory(b[2], false)(0, distance), Memory(b[4], false)(0, rate);
  float share = blocked_share(ball, aim, distance, shot_opponents(b[3]), rate);
  Memory(b[5], true)(0, share);
}

// Open kick, record, command (336 bytes), the shot's constants as the game keeps them, live data and arguments as for a set piece, facts (style
// flags, state of the movement, distances to keeper and goal, may move the aim, distance rule), opponents (32 bytes each).
void run_shoot(Blocks b) {
  OpenKick o(b);
  SetPieceCommand command;
  SetPieceSetting set_piece{o.path, o.w.world, o.pitch, {}, {}};
  ShotConstants tuning;
  uint8_t command_flags = 0;
  set_piece_command({b[9], false}, command, command_flags), set_piece_setting({b[11], false}, {b[12], false}, set_piece);
  shot_constants({b[10], false, 32}, tuning.controlled), shot_constants({b[10], false, 132}, tuning.normal);
  const std::vector<ShotOpponent> opponents = shot_opponents(b[14]);
  ShotSetting s{.kick = o.kick, .ball = o.w.constants, .goal = o.goal, .tuning = tuning, .set_piece = set_piece, .command = command, .opponents = opponents};
  const Memory f(b[13], false);
  uint32_t style = 0;
  int32_t state = 0;
  float keeper = 0;
  f(0, style), f(4, state), f(8, keeper), f(12, s.distance_to_goal), f.as<int32_t>(16, s.may_move_aim), f.as<int32_t>(20, s.distance_rule);
  s.style = {.controlled = (style & 0x800) != 0, .like_free_kick = (style & 0x1000) != 0, .bounces_at_keeper = (style & 0x4000) != 0, .low = (style & 0x8000) != 0,
             .no_spin = (style & 0x20000) != 0, .chip = (command_flags & 0x20) != 0, .flag_1 = (command_flags & 1) != 0};
  s.keeps_level_speed = state == 4;
  if (keeper >= 0) s.keeper_distance = keeper;
  Shot shot = shoot(o.kicker, s, o.random);
  o.finish(b, shot.with_the_ball), kick_record({b[8], true}, shot.record);
}

struct Entry {
  size_t blocks;
  void (*run)(Blocks);
};
const std::map<std::string, Entry> kFunctions{
    {"predict_path", {5, [](Blocks b) { run_path(b, predict_path); }}},
    {"extend_path", {5, [](Blocks b) { run_path(b, extend_path); }}},
    {"advance_ball", {6, run_advance}},
    {"launch_ball", {10, run_launch}},
    {"prepare_no_spin", {2, run_no_spin}},
    {"solve_kick", {9, run_solve}},
    {"take_touches", {8, run_touches}},
    {"rebuild_path", {8, run_rebuild}},
    {"place_ball", {3, run_place}},
    {"begin_ball_frame", {1, run_begin}},
    {"resolve_contacts", {11, run_contacts}},
    {"launch_set_piece", {9, [](Blocks b) { run_set_piece(b, false); }}},
    {"set_piece_spin", {9, [](Blocks b) { run_set_piece(b, true); }}},
    {"add_set_piece_error", {10, run_set_piece_error}},
    {"rise_limits", {10, run_rise_limits}},
    {"kick_speed", {10, run_kick_speed}},
    {"kick_spin", {9, run_kick_spin}},
    {"shoot", {15, run_shoot}},
    {"kick_zone", {4, run_kick_zone}},
    {"blocked_share", {6, run_blocked_share}},
    {"decode_shot_constants", {3, run_decode_shot_constants}},
};
}  // namespace

const char* match_port_call(const char* function, const PortBlock* blocks, size_t count) {
  static std::string error;
  try {
    const auto found = kFunctions.find(function);
    if (found == kFunctions.end()) throw std::runtime_error("no such function");
    if (count != found->second.blocks) throw std::runtime_error("wrong number of blocks");
    found->second.run({blocks, count});
    return nullptr;
  } catch (const std::exception& e) {
    error = std::string(function) + ": " + e.what();
    return error.c_str();
  }
}
