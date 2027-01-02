#include "match_port.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "outdated_board.h"
#include "port_memory.h"
#include "match/ball_contacts.h"
#include "match/ball_frame.h"
#include "match/foot_contact.h"
#include "match/ground_pass.h"
#include "match/lofted_pass.h"
#include "match/match_frame.h"
#include "match/kick_bend.h"
#include "match/kick_break.h"
#include "match/running_form.h"
#include "match/save_change.h"
#include "match/save_rise.h"
#include "match/kick_buttons.h"
#include "match/kick_order.h"
#include "match/player_command.h"
#include "match/body_push.h"
#include "match/contact_judge.h"
#include "match/contact_record.h"
#include "match/contact_reach.h"
#include "match/stagger_end.h"
#include "match/stagger_start.h"
#include "match/surprise_choice.h"
#include "match/block_choice.h"
#include "match/dodge_aside.h"
#include "match/dodge_choice.h"
#include "match/duel_hands.h"
#include "match/duel_run.h"
#include "match/duel_start.h"
#include "match/ease_off.h"
#include "match/tackle_choice.h"
#include "match/tackle_touch.h"
#include "match/through_pass.h"
#include "match/player_contacts.h"
#include "match/kick_choice.h"
#include "match/kick_error.h"
#include "match/ball_meeting.h"
#include "match/ball_pick_up.h"
#include "match/ball_plans.h"
#include "match/clearance_way.h"
#include "match/next_play.h"
#include "match/possession.h"
#include "match/press.h"
#include "match/restart_aim.h"
#include "match/penalty_kick.h"
#include "match/restart_kicks.h"
#include "match/self_tackle.h"
#include "match/take_ball.h"
#include "match/set_piece.h"
#include "match/shot.h"
#include "match/skill_order.h"
#include "match/slide_aim.h"
#include "match/keeper_mind.h"
#include "match/hands_law.h"
#include "match/high_ball.h"
#include "match/keeper_out.h"
#include "match/keeper_after_catch.h"
#include "match/keeper_claim.h"
#include "match/keeper_ready.h"
#include "match/keeper_place.h"
#include "match/keeper_press.h"
#include "match/keeper_run.h"
#include "match/keeper_sends.h"
#include "match/keeper_work.h"
#include "match/way_plan.h"
#include "match/action_groups.h"
#include "match/reaction_time.h"
#include "match/save_choice.h"
#include "match/save_start.h"
#include "match/save_clips.h"
#include "match/save_hands.h"
#include "match/save_judge.h"
#include "match/save_kick.h"
#include "match/save_request.h"
#include "match/save_ways.h"
#include "match/save_touch.h"
#include "match/save_trial.h"
#include "match/save_step.h"
#include "match/slide_choice.h"
#include "match/slide_touch.h"

namespace {
using namespace pes::match;

void deviation(const Memory& m, KickDeviation& d) { m(0, d.turned), m(4, d.raised), m(8, d.faster), m(12, d.off_centre); }

void ball_state(const Memory& m, BallState& s) {
  m(0, s.position), m(12, s.velocity), m(24, s.angular_momentum), m(36, s.launch_direction), m(40, s.no_spin_time);
  m(44, s.no_spin_sequence), m(116, s.no_spin), m(117, s.no_spin_kind), m.as<int32_t>(120, s.surface), m(124, s.rotation);
}

}  // namespace

void ball_path(const Memory& m, BallPath& p) {
  m(0, p.peak), m(12, p.slow_place), m(24, p.peak_height), m(28, p.drops.position), m(64, p.drops.frames), m(76, p.drop_on_pitch);
  m(80, p.bounces.position), m(116, p.bounces.frames), m(128, p.bounced), m(130, p.slow_frames), m(132, p.frames), m(136, p.points);
  m(10144, p.note.aim), m(10156, p.note.second), deviation(m.at(10548), p.note.deviation);
  m(10140, p.holder), m(10141, p.surface), m(10568, p.velocity);
}

void ball(const Memory& m, Ball& b) {
  m(4, b.last_position), m(16, b.last_velocity), m(28, b.phase), m(32, b.spin_rate);
  ball_state(m.at(100), b.now), ball_state(m.at(368), b.path_end);
  m(36, b.note.aim), m(48, b.note.second), deviation(m.at(676), b.note.deviation), m(84, b.goal_contact);
  m.as<int32_t>(64, b.kick_shield), m(80, b.recent_contact), m(68, b.last_player), m(72, b.holder), m(60, b.goal_side), m(636, b.line_place), m(668, b.keeper), m(664, b.cause), m(648, b.kicker);
  m(652, b.body_player), m(656, b.body_detail), m(657, b.hit), m(658, b.touched_body), m(659, b.resting), m(672, b.special_action);
  m.bit(660, 0, b.new_path), m.bit(660, 1, b.moved), m.bit(660, 2, b.collided), m.bit(660, 3, b.hit_goal), m.bit(660, 4, b.kicked);
}

namespace {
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
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  Memory(b[5], false)(0, step), Memory(b[5], false)(4, controlled);
  advance_ball(o, p, w.constants, w.world, step, controlled != 0);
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

}  // namespace

void kick_record(const Memory& m, KickRecord& r) {
  m(0, r.kind), m(4, r.shot_kind), m(8, r.receiver), m(28, r.asked_speed), m(16, r.asked_bend), m.as<uint8_t>(20, r.holds), m.as<uint8_t>(21, r.flag_21), m.as<uint8_t>(23, r.chip), m(22, r.low_loft), m(32, r.note.aim), m(44, r.note.second), deviation(m.at(272), r.note.deviation), m.as<uint8_t>(80, r.with_backspin), m.as<uint8_t>(81, r.clears_opponent), m(84, r.flatness);
  m(88, r.method), m(92, r.rise), m(96, r.most_arrival_speed), m(100, r.frames), m(104, r.arrival_height), m(108, r.final_rise), m(112, r.most_speed);
  m(116, r.bounce_frames), m(120, r.bounces), m.as<uint8_t>(121, r.rising_arrival);
  m(124, r.least_start_speed), m(128, r.most_start_speed), m(132, r.least_rise), m(136, r.most_rise), m(140, r.arrival_speed);
  m(144, r.fixed_speed), m(148, r.fixed_least_rise), m(152, r.fixed_most_rise), m(156, r.given_velocity);
  m(168, r.shot_most_speed), m(172, r.shot_least_speed), m(176, r.shot_arrival_speed), m(180, r.shot_rise), m(184, r.shot_least_rise), m(188, r.shot_height), m.as<uint8_t>(192, r.low_cross);
  m(196, r.lob_peak), m(200, r.lob_least_speed), m(204, r.lob_most_speed), m(208, r.drop_frames);
  m.as<int32_t>(216, r.has_roll), m(220, r.roll), m.as<int32_t>(224, r.has_side_spin), m(228, r.side_spin), m(232, r.spin_about_flight);
  m(60, r.aim_kind), m(64, r.action), m(68, r.of_action), m(76, r.kick_type), m.as<uint8_t>(56, r.no_spin), m(57, r.no_spin_kind), m.bit(269 - 1, 8, r.touches), m.bit(269 - 1, 9, r.contested);
  body_contact(m, r.contact);
}

namespace {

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

// 22 records, 22 players, match (frame, first team, late touches, last touch).
struct Touches {
  explicit Touches(Blocks b) {
    for (size_t i = 0; i < kicks.size(); ++i) {
      kick_record(Memory(b[0], false).at(288 * i), kicks[i]);
      const Memory m = Memory(b[1], false).at(32 * i);
      PlayerAtBall& player = players[i];
      uint8_t height = 0;
      uint32_t properties = 0;
      m.as<uint8_t>(0, player.may_touch), m(1, height), m(2, player.action), m(3, player.limb), m(4, player.trick);
      m(6, player.action_frame), m(8, player.action_contact), m(12, properties), m(16, player.x), m(20, player.z), m(24, player.squad_place);
      player.height = static_cast<float>(height) / 100.0f;
      player.low_lofted_pass = (properties & 0x20000) != 0, player.weighted_pass = (properties & 0x2000) != 0;
    }
    const Memory m(b[2], false);
    m(0, frame), m.as<int32_t>(4, first_team), m.as<int32_t>(8, late), m(12, last.kind), m(16, last.team), m(20, last.squad_place), m(24, last.frame);
  }
  TouchSetting setting(const BallPath& path, const World& w) const { return {path, w.constants, w.world, kicks, players, last, frame, first_team, late}; }

  std::array<KickRecord, kPlayers> kicks;
  std::array<PlayerAtBall, kPlayers> players;
  LastTouch last;
  uint32_t frame = 0;
  int first_team = 0;
  bool late = false;
};

void run_touches(Blocks b) {  // ball object, path, touches
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  const Touches touches(b.subspan(5));
  take_touches(o, touches.setting(p, w));
  ball({b[3], true}, o);
}

PitchSituation pitch_situation(Blocks b) {  // pitch measures, situation (phase, play), restart step
  PitchSituation pitch;
  Memory(b[0], false)(0, pitch.half_length), Memory(b[0], false)(4, pitch.half_width);
  Memory(b[1], false)(0, pitch.phase), Memory(b[1], false)(4, pitch.play), Memory(b[2], false)(0, pitch.restart_step);
  return pitch;
}

void run_rebuild(Blocks b) {  // ball object, path, pitch measures, situation, restart step
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  rebuild_path(o, p, w.constants, w.world, pitch_situation(b.subspan(5)));
  ball({b[3], true}, o), ball_path({b[4], true}, p);
}

}  // namespace

// The sections of the game's files one after the other, each with its size in front.
KickTuning kick_tuning(const PortBlock& block) {
  size_t at = 0;
  const auto next = [&] {
    uint32_t size = 0;
    Memory(block, false, at)(0, size);
    const std::span<const uint8_t> section(block.data + at + 4, size);
    at += 4 + size;
    return section;
  };
  KickTuning t;
  t.ground = decode_ground_pass_constants(next()), t.lofted = decode_lofted_pass_constants(next()), t.cross = decode_cross_constants(next());
  t.through = decode_through_pass_constants(next()), t.shot = decode_shot_constants(next()), t.penalty = decode_penalty_constants(next());
  t.throw_in = decode_throw_in_constants(next());
  return t;
}
PitchMeasures pitch_measures(const PortBlock& b) {
  PitchMeasures p;
  const Memory m(b, false);
  m(0, p.goal.line), m(4, p.half_width), m(8, p.goal.half_width), m(12, p.goal.height), m(16, p.goal_area_x), m(20, p.goal_area_half_width);
  m(24, p.penalty_area_x), m(28, p.penalty_area_half_width), m(36, p.net_height), m(52, p.net_back_at_top), m(56, p.net_back_at_ground);
  m(60, p.goal.bar_thickness), m(64, p.goal.post_thickness), m(68, p.middle), m(32, p.penalty_mark_x);
  return p;
}

namespace {
// The report lies in the same block as the path. Of its flags the first one, a new path, is always gone by then.
void ball_report(const Memory& m, BallReport& r) {
  m(10136, r.area), m(10168, r.out_at), m(10180, r.out_from), m(10192, r.out_on_line), kick_record(m.at(10204), r.kick), m(10508, r.kicker), m(10512, r.body_player);
  m(10516, r.body_detail), m(10517, r.hit), m(10518, r.touched_body), m(10519, r.resting), m(10524, r.cause), m(10528, r.keeper), m.as<uint32_t>(10532, r.special_action);
  m.bit(10520, 1, r.moved), m.bit(10520, 2, r.collided), m.bit(10520, 3, r.hit_goal), m.bit(10520, 4, r.kicked);
  m(10564, r.heading), m(10580, r.last_position), m(10592, r.last_velocity);
}

void run_net(Blocks b) {  // rate, pitch measures, motion, side, whether the net was met
  float rate = 0;
  GoalNet::Motion motion;
  GoalSide side{};
  Memory(b[0], false)(0, rate), Memory(b[2], false)(0, motion), Memory(b[3], false)(0, side);
  bool met = GoalNet(pitch_measures(b[1])).touch(motion, side, rate);
  Memory(b[2], true)(0, motion), Memory(b[4], true)(0, met);
}

void run_goal_line(Blocks b) {  // ball object, path, pitch measures
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  BallReport report;
  ball({b[3], false}, o), ball_path({b[4], false}, p), ball_report({b[4], false}, report);
  const PitchMeasures pitch = pitch_measures(b[5]);
  follow_goal_line(o, p, report, pitch, GoalNet(pitch), w.world.steps_per_second);
  ball({b[3], true}, o);
}

// Ball object, path as published, touches, path for the next frame, pitch measures, situation, restart step, surface, place in the hands
// (whether, place, rotation), place in a scene (whether, place).
void run_ball_frame(Blocks b, void (*run)(Ball&, BallPath&, BallReport&, const BallFrameSetting&)) {
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath published, next;
  BallReport report;
  ball({b[3], false}, o), ball_path({b[4], false}, published), ball_path({b[8], false}, next), ball_report({b[8], false}, report);
  const Touches touches(b.subspan(5, 3));
  const TouchSetting touch = touches.setting(published, w);
  const PitchMeasures pitch = pitch_measures(b[9]);
  const PitchSituation situation = pitch_situation(b.subspan(9, 3));
  BallFrameSetting setting{touch, pitch, situation};
  uint8_t in_hands = 0;
  uint32_t in_scene = 0;
  Memory(b[12], false)(0, setting.surface), Memory(b[13], false)(0, in_hands), Memory(b[14], false)(0, in_scene);
  if (in_hands) Memory(b[13], false)(4, setting.in_hands.emplace());
  if (in_scene) Memory(b[14], false)(4, setting.in_scene.emplace());
  run(o, next, report, setting);
  ball({b[3], true}, o), ball_path({b[8], true}, next), ball_report({b[8], true}, report);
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

std::vector<Contact> contacts(const PortBlock& b) {  // 60 bytes each
  std::vector<Contact> out(b.size / 60);
  for (size_t i = 0; i < out.size(); ++i) {
    const Memory m(b, false, 60 * i);
    Contact& c = out[i];
    m(2, c.player), m(4, c.kind), m(5, c.part), m(6, c.state), m(8, c.gap), m(12, c.place), m(24, c.normal), m(36, c.object_place), m(48, c.velocity);
  }
  return out;
}

// The ball's way and the frame rate, parts of bodies (whole numbers kind, part, player; radius, half the length, place and rotation before and now),
// and the contacts found (their number, then 60 bytes each).
void run_body_contacts(Blocks b) {
  Packed way(b[0]), given(b[1]);
  const Vec3 from = way.next<Vec3>(), to = way.next<Vec3>();
  const float rate = way.next<float>();
  std::vector<BodyPart> parts(b[1].size / 80);
  for (BodyPart& p : parts) {
    p.kind = static_cast<ContactKind>(given.next<int32_t>()), p.part = static_cast<uint8_t>(given.next<int32_t>()), p.player = static_cast<int16_t>(given.next<int32_t>());
    p.state = static_cast<uint8_t>(given.next<int32_t>());
    p.radius = given.next<float>(), p.half = given.next<float>(), p.before = given.next<BodyPart::Place>(), p.now = given.next<BodyPart::Place>();
  }
  std::vector<Contact> met = find_body_contacts(from, to, parts, rate);
  int32_t count = static_cast<int32_t>(met.size());
  Memory(b[2], true)(0, count);
  for (size_t i = 0; i < met.size(); ++i) {
    const Memory m(b[2], true, 4 + 60 * i);
    Contact& c = met[i];
    m(2, c.player), m(4, c.kind), m(5, c.part), m(6, c.state), m(8, c.gap), m(12, c.place), m(24, c.normal), m(36, c.object_place), m(48, c.velocity);
  }
}

std::array<Limbs, kPlayers> limbs(const PortBlock& b) {  // of 22 players (parts 7, 8, 3, 6)
  std::array<Limbs, kPlayers> out;
  for (size_t i = 0; i < out.size(); ++i) {
    const Memory m(b, false, 64 * i);
    m(0, out[i].part7), m(16, out[i].part8), m(32, out[i].part3), m(48, out[i].part6);
  }
  return out;
}

// Ball object, path, pitch measures, contacts (60 bytes each), limbs of 22 players (parts 7, 8, 3, 6), arguments (match runs, holder, his action),
// shakes of the corner flags and of the goals.
void run_contacts(Blocks b) {
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  GoalFrame goal;
  int32_t runs = 0, holder = 0, action = 0;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  const Memory g(b[5], false), a(b[8], false);
  g(0, goal.line), g(8, goal.half_width), g(12, goal.height), g(60, goal.bar_thickness), g(64, goal.post_thickness);
  a(0, runs), a(4, holder), a(8, action);
  const Shakes shakes = resolve_contacts(o, {p, w.world, goal, contacts(b[6]), limbs(b[7]), runs != 0, holder, static_cast<uint8_t>(action)});
  ball({b[3], true}, o);
  store(shakes.corner_flag, b[9]), store(shakes.goal, b[10]);
}

// A whole frame of the ball. Ball object and its next path before the frame, pace and whether a player has the ball, contacts, limbs, arguments
// of the contacts (match runs, holder, his action), path and report as published, touches, then as in run_ball_frame from the pitch on.
// Goals, boards and stands from the game's files as they lie in private-reference/me/collision.
std::vector<Solid> load_solids(const std::string& directory) {
  std::vector<Solid> solids;
  for (const auto& [file, kind] : {std::pair{"goal_l", ContactKind::Goal}, {"goal_r", ContactKind::Goal}, {"bill_lg_belgium", ContactKind::Boards}, {"stand_st042", ContactKind::Surroundings}}) {
    std::ifstream in(directory + "/" + file + ".geom", std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    solids.push_back(make_solid(kind, pes::geom::parse(bytes)));
  }
  return solids;
}

// With two more blocks (where the search for obstacles starts, the directory of the collision files) the port finds goals, boards and stands itself.
void run_whole_frame(Blocks b) {
  const World w = world(b[0], b[1], b[2]);
  const auto state = std::make_unique<MatchState>();
  ball({b[3], false}, state->ball), ball_path({b[4], false}, state->ball_path.next), ball_report({b[4], false}, state->ball_report.next);
  Memory(b[8], false).as<int32_t>(24, state->held_ball.held);
  begin_frame(*state);
  ball_path({b[9], false}, state->ball_path.published), ball_report({b[9], false}, state->ball_report.published);
  AroundBall around;
  uint32_t controlled = 0, in_scene = 0;
  uint8_t in_hands = 0;
  int32_t scene = 0, stopped = 0, hidden = 0;
  Memory(b[5], false)(0, around.pace), Memory(b[5], false)(4, controlled);
  const std::vector<Contact> bodies = contacts(b[6]);
  around.bodies = bodies, around.controlled = controlled != 0, around.limbs = limbs(b[7]);
  const Memory more(b[8], false);
  more(4, around.holder), more.as<int32_t>(12, around.play_step), more(16, scene), more(20, stopped), more(28, hidden);
  around.scene_moves_ball = scene != 0, around.stopped = stopped != 0, around.ball_hidden = hidden != 0;
  const Touches touches(b.subspan(10));
  state->kicks = touches.kicks, state->frame = touches.frame;
  around.players = touches.players, around.last_touch = touches.last, around.first_team = touches.first_team, around.late_touches = touches.late;
  const PitchMeasures pitch = pitch_measures(b[13]);
  around.situation = pitch_situation(b.subspan(13));
  const GoalNet net(pitch);
  Stadium stadium{w.constants, pitch, net, {}, w.world};
  if (b.size() > 20) {
    static const std::vector<Solid> solids = load_solids({reinterpret_cast<const char*>(b[20].data), b[20].size});
    stadium.solids = solids;
    Memory(b[19], false)(0, state->ball_body);
  }
  Memory(b[16], false)(0, stadium.surface), Memory(b[17], false)(0, in_hands), Memory(b[18], false)(0, in_scene);
  state->held_ball.held = in_hands != 0;
  Memory(b[17], false)(4, state->held_ball.place);
  if (in_scene) Memory(b[18], false)(4, around.in_scene.emplace());
  finish_ball_frame(*state, stadium, around);
  ball({b[3], true}, state->ball), ball_path({b[4], true}, state->ball_path.next), ball_report({b[4], true}, state->ball_report.next);
  if (b.size() > 20) Memory(b[19], true)(0, state->ball_body);
}

}  // namespace

void kick_command(const Memory& c, KickCommand& command) {
  uint8_t flags = 0;
  c(0, command.direction), c(4, command.lift), c(8, command.power), kick_record(c.at(12), command.wish), c(316, command.curl), c(324, command.forward), c(329, command.loft), c(330, command.through), c(332, flags);
  command.as_aimed = (flags & 1) != 0, command.no_spin = (flags & 4) != 0, command.chip = (flags & 0x20) != 0, command.turned = (flags & 0x10) != 0;
}

namespace {

void set_piece_setting(const Memory& live, const Memory& a, SetPieceSetting& s) {
  uint64_t skills = 0;
  live(42, s.taker.kicking_power), live(32, s.taker.place_kicking), live(33, s.taker.curl), live(14, s.taker.free_kick_style), live(64, skills);
  s.taker.outside_curler = (skills & 0x8000) != 0, s.taker.knuckle_shot = (skills & 0x100) != 0, s.taker.dipping_shot = (skills & 0x200000000) != 0;
  a(0, s.attacks), a.as<int32_t>(4, s.goal_kick), a(8, s.match_frame), a(12, s.spot), a(24, s.set_kicking_power), a.as<int32_t>(28, s.goal_kick_backspin);
  a.as<int32_t>(36, s.taker.left_footed), a.as<int32_t>(40, s.taker.number_1624);
}

// Kick record, command (336 bytes), path, pitch measures, taker's live data (72 bytes), arguments (half attacked, goal kick, frame, spot, set kicking
// power, backspin of goal kicks, direct, left-footed, player 1624).
void run_set_piece(Blocks b, void (*kick)(KickRecord&, const KickCommand&, bool, const SetPieceSetting&)) {
  const World w = world(b[0], b[1], b[2]);
  KickRecord record;
  KickCommand command;
  BallPath p;
  Pitch pitch;
  kick_record({b[3], false}, record), ball_path({b[5], false}, p);
  const Memory c(b[4], false), g(b[6], false), live(b[7], false), a(b[8], false);
  int32_t direct = 0;
  kick_command(c, command);
  g(0, pitch.goal_line), g(4, pitch.half_width), g(24, pitch.area_line), g(28, pitch.area_half_width);
  SetPieceSetting s{p, w.world, pitch, {}, {}};
  set_piece_setting(live, a, s), a(32, direct);
  kick(record, command, direct != 0, s);
  kick_record({b[3], true}, record);
}

// Velocity, spin, command (336 bytes), path, pitch measures, generator word, arguments (group of kick types, place kicking, left-footed).
void run_set_piece_error(Blocks b) {
  const World w = world(b[0], b[1], b[2]);
  Vec3 velocity, spin;
  KickCommand command;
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
    a.skills = skills;
    k(84, kick.speed.aim), k(96, kick.speed.power), k.as<int32_t>(100, kick.speed.special_action), k(104, strength);
    if (strength >= 0) kick.speed.opponent_strength = static_cast<uint8_t>(strength);
    k(108, kick.attacks), k(112, kick.goal_distance), k(116, kick.asked_bend), k.as<uint8_t>(120, kick.cross), k(121, kick.clip_touches), k(122, kick.bend), k(124, kick.limb);
    std::vector<uint8_t> whole(kPathSize);
    if (b[4].size != kPathStart + kPathSize - kPathEnd) throw std::runtime_error("the short path has another size");
    std::memcpy(whole.data(), b[4].data, kPathStart), std::memcpy(whole.data() + kPathEnd, b[4].data + kPathStart, kPathSize - kPathEnd);
    ball_path({{whole.data(), whole.size()}, false}, path);
    g(0, pitch.goal_line), g(4, pitch.half_width), g(24, pitch.area_line), g(28, pitch.area_half_width), g(16, pitch.goal_area_line), g(20, pitch.goal_area_half_width);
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

}  // namespace
void present_kick(Blocks b, KickView& view) {
  const OpenKick o(b);
  const KickSpeedSetting& speed = o.kick.speed;
  view.now = {o.kicker, speed.aim, speed.power, o.kick.asked_bend, 255, false, o.kick.limb, speed.special_action, speed.opponent_strength};
  view.goal_distance = o.kick.goal_distance, view.world = o.w.world, view.known_bend = o.kick.bend;
}
namespace {

// What the error of a kick asks beyond that, packed by port_check.py.
struct ErrorKick : OpenKick {
  ErrorKick(Blocks b, const PortBlock& facts) : OpenKick(b), error{kick} {
    const Memory f(facts, false);
    KickAbilities& a = kicker.abilities;
    int32_t duel = -1, challenged = 0;
    f(0, a.finishing), f(1, a.low_pass), f(2, a.lofted_pass), f(3, kicker.state), f(4, kicker.stance), f(8, a.skills), f(16, kicker.run_kmh), f(20, kicker.run_effort);
    f.as<uint8_t>(24, kicker.short_hop), f.as<uint8_t>(25, error.to_goalkeeper), f(28, error.stick_direction), f(32, error.pace);
    f.as<uint8_t>(36, error.exact_direction), f.as<uint8_t>(37, error.aimed_at_height), f.as<uint8_t>(38, error.by_user), f.as<uint8_t>(39, error.assisted);
    f(40, duel), f(44, challenged);
    if (duel >= 0) error.duel_strength = static_cast<uint8_t>(duel);
    if (challenged) {
      KickErrorSetting::Challenger& c = error.challenger.emplace();
      f(48, c.strength), f.as<uint8_t>(49, c.jostles), f(50, c.frames_since), f(52, c.distance);
    }
    for (size_t i = 0; i < error.opponents.size(); ++i) {
      const Memory o(facts, false, 56 + 20 * i);
      int32_t present = 0;
      o(0, present);
      if (!present) continue;
      NearbyOpponent& n = error.opponents[i].emplace();
      o(4, n.distance_squared), o(8, n.direction), o(12, n.facing), o(16, n.doing), o(17, n.state), o.as<uint8_t>(18, n.goalkeeper);
    }
    error.goal_half_width = goal.half_width, error.goal_height = goal.height;
  }
  KickErrorSetting error;
};

void run_kick_ability(Blocks b) {  // open kick, error facts, result
  ErrorKick o(b, b[8]);
  float ability = kick_ability(o.kicker, o.kick);
  Memory(b[9], true)(0, ability);
}

void run_kick_pressure(Blocks b) {  // open kick, error facts, result
  ErrorKick o(b, b[8]);
  float pressure = kick_pressure(o.kicker, o.kick, o.error.opponents);
  Memory(b[9], true)(0, pressure);
}

void run_kick_error_size(Blocks b) {  // open kick, error facts, velocity; direction, height, speed, mishit, share, touch
  ErrorKick o(b, b[8]);
  Vec3 velocity;
  Memory(b[9], false)(0, velocity);
  ErrorSize size = kick_error_size(o.kicker, velocity, o.error, o.random);
  o.finish(b, size.with_the_ball);
  for (int i = 0; ErrorRange* range : {&size.direction, &size.height, &size.speed}) {
    const Memory m(b[10 + i++], true);
    m(0, range->limit), m(4, range->chance), m(8, range->width);
  }
  Memory(b[13], true)(0, size.mishit), Memory(b[14], true)(0, size.share), Memory(b[15], true)(0, size.touch);
}

std::optional<Stumble> stumble(const Memory& f) {
  std::optional<Stumble> out;
  int32_t stumbles = 0;
  if (f(0, stumbles); stumbles) {
    Stumble& s = out.emplace();
    f(4, s.clip), f.as<uint8_t>(6, s.clip_known), f(7, s.clip_touches), f(8, s.pace);
  }
  return out;
}

void spoil(Blocks b, bool wrapped) {  // open kick, error facts, record, velocity, spin, aim, stumble
  ErrorKick o(b, b[8]);
  PlannedKick plan;
  uint8_t no_spin_kind = 3;
  Memory(b[9], false)(57, no_spin_kind), Memory(b[10], false)(0, plan.velocity), Memory(b[11], false)(0, plan.spin), Memory(b[12], false)(0, plan.aim);
  plan.no_spin = no_spin_kind != 3;
  const LosesBalance stumbles = [stumbled = stumble({b[b.size() - 1], false})](Mishit) { return stumbled; };
  FootKick foot;
  foot.spoiled = true;
  const Memory r(b[9], true);
  if (wrapped) {
    Touch touch;
    uint8_t number = 0;
    int32_t flags = 0;
    Memory(b[13], false)(0, number), Memory(b[7], false)(0, flags);
    touch = {number, (flags & 0x80) != 0};
    foot = kick_with_foot(o.kicker, plan, o.error, touch, stumbles, o.random);
    number = static_cast<uint8_t>(foot.next_touch);
    Memory(b[13], true)(0, number);
    if (foot.pass) r(4, *foot.pass);
  } else {
    foot.kick = add_kick_error(o.kicker, plan, o.error, stumbles, o.random);
  }
  SpoiledKick& kick = foot.kick;
  o.finish(b, kick.with_the_ball);
  if (!kick.no_spin) no_spin_kind = 3;
  if (foot.spoiled) r(57, no_spin_kind), deviation(r.at(272), kick.deviation);
  Memory(b[10], true)(0, kick.velocity), Memory(b[11], true)(0, kick.spin);
}
void run_add_kick_error(Blocks b) { spoil(b, false); }
void run_kick_with_foot(Blocks b) { spoil(b, true); }  // before the stumble: number of the touch

void run_strike(Blocks b) {  // velocity, spin, turn, tilt, power, offset; ball's velocity and spin
  FootStroke s;
  Memory(b[0], false)(0, s.velocity), Memory(b[1], false)(0, s.spin), Memory(b[2], false)(0, s.turn), Memory(b[3], false)(0, s.tilt), Memory(b[4], false)(0, s.power);
  Memory(b[5], false)(0, s.offset.side), Memory(b[5], false)(4, s.offset.up);
  StruckBall ball = strike(s);
  Memory(b[6], true)(0, ball.velocity), Memory(b[7], true)(0, ball.spin);
}

void run_offset_limit(Blocks b) {  // path, movement (type, height step, swing, zone), pace; limit
  const World w = world(b[0], b[1], b[2]);
  BallPath path;
  ball_path({b[3], false}, path);
  std::array<int32_t, 4> m{};
  float pace = 0;
  Memory(b[4], false)(0, m), Memory(b[5], false)(0, pace);
  const KickMotion motion{static_cast<int16_t>(m[0]), static_cast<int8_t>(m[1]), static_cast<int8_t>(m[3]), static_cast<int8_t>(m[2])};
  BallOffset limit = offset_limit(motion, path, w.world, pace);
  Memory(b[6], true)(0, limit.side), Memory(b[6], true)(4, limit.up);
}

void run_limit_spoiled_kick(Blocks b) {  // open kick, error facts, velocity
  ErrorKick o(b, b[8]);
  Vec3 velocity;
  Memory(b[9], false)(0, velocity);
  LimitedKick kick = limit_spoiled_kick(o.kicker, velocity, o.error, o.random);
  o.finish(b, kick.with_the_ball), Memory(b[9], true)(0, kick.velocity);
}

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

// The game's own copy, in the three parts around the values for tests.
void pass_constants(const Memory& windows, const Memory& test, const Memory& rest, GroundPassConstants& c) {
  windows(0, c.angle_for_dist_max), windows(4, c.angle_for_dist_min), windows(8, c.dist_max), windows(12, c.dist_min);
  windows(16, c.receive_add_max), windows(20, c.receive_add_min), windows(24, c.receive_dec_max), windows(28, c.receive_dec_min), test.as<uint8_t>(0, c.gauge_manual_test);
  rest(0, c.lob), rest(28, c.gauge_max), rest(32, c.gauge_min), rest(36, c.manual_rate_strong), rest(52, c.manual_rate_weak), rest(68, c.manual_para_max_add);
  rest(72, c.manual_threshold), rest(76, c.para_max_speed_rate), rest(80, c.para_min_speed_rate), rest(84, c.assist_level), rest(88, c.receive_speed);
}
GroundPassConstants pass_constants(const PortBlock& copy) {
  GroundPassConstants c;
  pass_constants({copy, false, 8}, {copy, false, 56}, {copy, false, 60}, c);
  return c;
}

void run_decode_pass_constants(Blocks b) {  // section, the three parts
  GroundPassConstants c = decode_ground_pass_constants({b[0].data, b[0].size});
  pass_constants({b[1], true}, {b[2], true}, {b[3], true}, c);
}

// What the rules about the way of a pass ask: pitch, frame rate, ball, arguments (kicker, receiver or low pass, flag), target.
struct Lane {
  explicit Lane(Blocks b) : pitch(pitch_view(b[0])) {
    const Memory a(b[3], false);
    Memory(b[1], false)(0, rate), Memory(b[2], false)(0, path.points[0].position), a(0, kicker), a(4, receiver), a.as<int32_t>(8, flag), Memory(b[4], false)(0, target);
  }
  PitchView pitch;
  float rate = 0;
  BallPath path;
  int32_t kicker = 0, receiver = 0;
  bool flag = false;
  Vec3 target;
};

void run_interception_risk(Blocks b) {  // lane, distance, from, more, result
  const Lane l(b);
  Vec3 from;
  float distance = 0, more = 0;
  Memory(b[5], false)(0, distance), Memory(b[6], false)(0, from), Memory(b[7], false)(0, more);
  float risk = interception_risk(l.pitch, l.kicker, l.receiver, l.target, distance, from, more, l.rate);
  Memory(b[8], true)(0, risk);
}

void run_lane_test(Blocks b, bool (*test)(const Lane&, Blocks)) {  // lane, result, then what the test needs
  const Lane l(b);
  bool result = test(l, b);
  Memory(b[5], true)(0, result);
}

void run_kick_bend(Blocks b) {  // lane, result, the pitch's measures; the lane's flag: cross, 2 a low one
  const Lane l(b);
  const Memory a(b[3], false);
  PitchView pitch = l.pitch;
  pes::anim::AnimationData animation;
  MoveConstants constants;
  MoveMatch match;
  match.rate = l.rate, match.pitch = pitch_measures(b[6]);
  BallPath path = l.path;
  MoveSituation s{.animation = animation, .constants = constants, .match = match, .ball = path, .player = l.kicker};
  PlayerMovement p;
  GroundPassConstants ground;
  LoftedPassConstants lofted;
  ShotConstants shot;
  KickView view{.around = s, .ground = ground, .lofted = lofted, .shot = shot};
  view.pitch = &pitch;
  int32_t flags = 0, wish = 0;
  bool weighted = false;
  a(8, flags), a(12, wish), a(16, p.position), a(28, p.facing), a(32, s.kmh), a(36, s.attack_side), a.as<int32_t>(40, weighted), a(44, view.other_keeper);
  a(48, path.points[1].position), a(60, pitch.teams[0].lines.offside), a(64, pitch.teams[1].lines.offside), a(68, s.kept.squared), a(156, s.kept.goals[s.attack_side > 0].from);
  if (weighted) view.abilities.skills = uint64_t{1} << static_cast<int>(Skill::WeightedPass);
  auto bend = static_cast<int32_t>(kick_bend(view, p, {l.target, static_cast<KickWish>(wish), flags != 0, flags == 2, l.receiver}));
  Memory(b[5], true)(0, bend);
}

void run_pass_rise(Blocks b) {  // open kick, error facts, arguments (lofted, distance), constants, near, far, least, most
  ErrorKick o(b, b[8]);
  const Memory a(b[9], false);
  bool lofted = false;
  float distance = 0;
  a.as<int32_t>(0, lofted), a(4, distance);
  PassRise rise = pass_rise(o.kicker, o.kick, lofted, distance, pass_constants(b[10]), o.random);
  o.finish(b, false);
  Memory(b[11], true)(0, rise.near), Memory(b[12], true)(0, rise.far), Memory(b[13], true)(0, rise.least_rise), Memory(b[14], true)(0, rise.most_rise);
}

void run_receive_speed(Blocks b) {  // open kick, error facts, pitch, constants, arguments (kicker, receiver, adjusts, manual, level, distances), target, from, result
  ErrorKick o(b, b[8]);
  PassReceiving p;
  const Memory a(b[11], false);
  a(0, p.kicker), a(4, p.receiver), a.as<int32_t>(8, p.adjusts), a.as<int32_t>(12, p.manual), a.as<int32_t>(16, p.assist_level), a(20, p.aimed), a(24, p.gauge);
  Memory(b[12], false)(0, p.target), Memory(b[13], false)(0, p.from);
  float kmh = receive_speed(o.kicker, o.kick, pitch_view(b[9]), p, pass_constants(b[10]));
  Memory(b[14], true)(0, kmh);
}

// Open kick, record, command (336 bytes), the shot's constants as the game keeps them, live data and arguments as for a set piece, facts (style
// flags, state of the movement, distances to keeper and goal, may move the aim, distance rule), opponents (32 bytes each).
// A chip shot gets the constants as the section in the game's file.
void run_shoot(Blocks b, bool chip) {
  OpenKick o(b);
  KickCommand command;
  SetPieceSetting set_piece{o.path, o.w.world, o.pitch, {}, {}};
  ShotConstants tuning;
  kick_command({b[9], false}, command), set_piece_setting({b[11], false}, {b[12], false}, set_piece);
  if (chip) tuning = decode_shot_constants({b[10].data, b[10].size});
  else shot_constants({b[10], false, 32}, tuning.controlled), shot_constants({b[10], false, 132}, tuning.normal);
  const std::vector<ShotOpponent> opponents = shot_opponents(b[14]);
  ShotSetting s{.kick = o.kick, .ball = o.w.constants, .goal = o.goal, .tuning = tuning, .set_piece = set_piece, .command = command, .opponents = opponents};
  const Memory f(b[13], false);
  uint32_t style = 0;
  int32_t state = 0;
  float keeper = 0;
  f(0, style), f(4, state), f(8, keeper), f(12, s.distance_to_goal), f.as<int32_t>(16, s.may_move_aim), f.as<int32_t>(20, s.distance_rule);
  s.style = {.controlled = (style & 0x800) != 0, .like_free_kick = (style & 0x1000) != 0, .bounces_at_keeper = (style & 0x4000) != 0, .low = (style & 0x8000) != 0,
             .no_spin = (style & 0x20000) != 0};
  s.keeps_level_speed = state == 4;
  if (keeper >= 0) s.keeper_distance = keeper;
  KickChoice shot = (chip ? chip_shot : shoot)(o.kicker, s, o.random);
  o.finish(b, shot.with_the_ball), kick_record({b[8], true}, shot.record);
}

void receiver_motion(const Memory& r, PlayerMotion& m) {
  r(4, m.kmh), r(8, m.direction), r.as<uint8_t>(12, m.runs), r.as<uint8_t>(13, m.in_special_action), r.as<uint8_t>(14, m.sprints), r(16, m.frames), r(20, m.may_leave), r(24, m.step_when_leaving);
}

// Open kick, error facts, pitch, constants, command (336 bytes), arguments (kicker, nearest mate, by a user, assist level, set play, rolls only,
// distance of the receiver), movement of the receiver (his number first), record.
void run_ground_pass(Blocks b) {
  ErrorKick o(b, b[8]);
  PitchView pitch = pitch_view(b[9]);
  const GroundPassConstants tuning = pass_constants(b[10]);
  KickCommand command;
  const Memory a(b[12], false), r(b[13], false);
  int32_t receiver = 0;
  kick_command({b[11], false}, command), r(0, receiver);
  if (on_pitch(receiver)) receiver_motion(r, pitch.players[static_cast<size_t>(receiver)].motion);
  GroundPassSetting s{.kick = o.kick, .pitch = pitch, .goal = o.goal, .tuning = tuning, .command = command};
  a(0, s.kicker), a.as<int32_t>(4, s.to_nearest_mate), a.as<int32_t>(8, s.help.by_user), a(12, s.help.level), a.as<int32_t>(16, s.set_play), a.as<int32_t>(20, s.rolls_only);
  a(24, s.receiver_distance_squared);
  KickChoice pass = ground_pass(o.kicker, s, o.random);
  o.flags &= ~0x2000000u;
  o.finish(b, pass.with_the_ball), kick_record({b[14], true}, pass.record);
}

// The game's own copy, from its byte 44 on.
void lofted_pass_constants(const Memory& m, LoftedPassConstants& c) {
  m(0, c.usual.dist_max), m(4, c.high.dist_max), m(8, c.usual.dist_min), m(12, c.high.dist_min), m(16, c.usual.far_good), m(20, c.usual.far_poor);
  m(24, c.far_by_skill), m(28, c.high.far), m(32, c.usual.near_good), m(36, c.usual.near_poor), m(40, c.near_by_skill), m(44, c.high.near);
  m(48, c.gauge_max), m(52, c.gauge_min), m(56, c.gauge_curve), m(60, c.manual_rate_max), m(76, c.manual_rate_strong), m(92, c.manual_rate_weak);
  m(108, c.manual_para_max_add), m(112, c.manual_threshold), m(116, c.assist_level);
}
void run_decode_lofted_pass_constants(Blocks b) {  // section, copy
  LoftedPassConstants c = decode_lofted_pass_constants({b[0].data, b[0].size});
  lofted_pass_constants({b[1], true}, c);
}

// Open kick, error facts, pitch, constants, command (336 bytes), live data and arguments as for a set piece, facts (kicker, by a user, help level,
// to the own goalkeeper, set play, least power), record.
void run_lofted_pass(Blocks b) {
  ErrorKick o(b, b[8]);
  const PitchView pitch = pitch_view(b[9]);
  LoftedPassConstants tuning;
  KickCommand command;
  SetPieceSetting set_piece{o.path, o.w.world, o.pitch, {}, {}};
  lofted_pass_constants({b[10], false}, tuning), kick_command({b[11], false}, command), set_piece_setting({b[12], false}, {b[13], false}, set_piece);
  LoftedPassSetting s{.kick = o.kick, .pitch = pitch, .tuning = tuning, .set_piece = set_piece, .command = command};
  const Memory f(b[14], false);
  f(0, s.kicker), f.as<int32_t>(4, s.help.by_user), f(8, s.help.level), f.as<int32_t>(12, s.to_goalkeeper), f.as<int32_t>(16, s.set_play), f(20, s.least_power);
  KickChoice pass = lofted_pass(o.kicker, s, o.random);
  o.finish(b, pass.with_the_ball), kick_record({b[15], true}, pass.record);
}

void run_cross(Blocks b) {  // open kick, error facts, command, section of the constants as in the game's file, place of the player, record
  ErrorKick o(b, b[8]);
  KickCommand command;
  Vec3 place;
  kick_command({b[9], false}, command), Memory(b[11], false)(0, place);
  KickChoice pass = cross(o.kicker, place, o.kick, command, decode_cross_constants({b[10].data, b[10].size}), o.random);
  o.finish(b, pass.with_the_ball), kick_record({b[12], true}, pass.record);
}

// Open kick, error facts, pitch, the constants (section of the through pass as in the game's file, the game's copies of the other two), command,
// arguments (kicker, by a user), record.
void run_through_pass(Blocks b) {
  ErrorKick o(b, b[8]);
  const PitchView pitch = pitch_view(b[9]);
  const ThroughPassConstants tuning = decode_through_pass_constants({b[10].data, b[10].size});
  const GroundPassConstants ground = pass_constants(b[11]);
  LoftedPassConstants lofted;
  KickCommand command;
  lofted_pass_constants({b[12], false}, lofted), kick_command({b[13], false}, command);
  ThroughPassSetting s{.kick = o.kick, .pitch = pitch, .tuning = tuning, .ground = ground, .lofted = lofted, .command = command};
  Memory(b[14], false)(0, s.kicker), Memory(b[14], false).as<int32_t>(4, s.by_user);
  KickChoice pass = through_pass(o.kicker, s, o.random);
  o.finish(b, pass.with_the_ball), kick_record({b[15], true}, pass.record);
}

void run_clearance(Blocks b) {  // open kick, error facts, command, receiver's height (cm), record
  ErrorKick o(b, b[8]);
  KickCommand command;
  uint8_t height = 0;
  kick_command({b[9], false}, command), Memory(b[10], false)(0, height);
  const KickSetting solving{o.path, o.w.constants, o.w.world, static_cast<float>(height) / 100.0f, o.kicker.abilities.has(Skill::LowLoftedPass), (o.kicker.abilities.skills & 0x2000) != 0};
  KickChoice kick = clearance(o.kicker, o.kick, command, solving, o.random);
  o.finish(b, kick.with_the_ball), kick_record({b[11], true}, kick.record);
}

void run_push(Blocks b) {  // place, command, frame rate, record
  Vec3 from;
  KickCommand command;
  float rate = 0;
  Memory(b[0], false)(0, from), kick_command({b[1], false}, command), Memory(b[2], false)(0, rate);
  KickRecord record = push(from, command, rate);
  kick_record({b[3], true}, record);
}

void run_penalty(Blocks b) {  // record, command (336 bytes), kicking power, ball, pitch measures, section of the constants as in the game's file, frame rate
  KickRecord record;
  KickCommand command;
  uint8_t kicking_power = 0;
  Vec3 ball;
  float goal_height = 0, rate = 0;
  kick_record({b[0], false}, record), kick_command({b[1], false}, command);
  Memory(b[2], false)(0, kicking_power), Memory(b[3], false)(0, ball), Memory(b[4], false)(12, goal_height), Memory(b[6], false)(0, rate);
  penalty(record, command, kicking_power, ball, goal_height, decode_penalty_constants({b[5].data, b[5].size}), rate);
  kick_record({b[0], true}, record);
}

// One user, frame after frame: buttons, sticks and whether his player has the ball; the messages.
void run_commands(Blocks b) {
  Packed in(b[0]);
  CommandMemory memory;
  for (size_t at = 0; at < b[1].size; at += 8) {
    const Pad pad = in.next<Pad>();
    const PlayerCommand c = command_from(pad, in.next<int32_t>() != 0, memory);
    uint32_t message[] = {static_cast<uint32_t>(c.kind), static_cast<uint32_t>(c.degrees) | static_cast<uint32_t>(c.strength) << 9 | static_cast<uint32_t>(c.close) << 16 | static_cast<uint32_t>(c.flags) << 25};
    Memory(b[1], true)(at, message);
  }
}
// The same with whether he may be told to turn; what the sprint button says while the sticks rest.
void run_stops(Blocks b) {
  Packed in(b[0]);
  PadHistory held;
  int32_t faces_ahead = false;
  for (size_t at = 0; at < b[1].size; at += 4) {
    held.add(in.next<Pad>());
    const bool turns = in.next<int32_t>() != 0;
    CommandKind said = stop_command_from(held, turns, 54.0f, faces_ahead).kind;
    Memory(b[1], true)(at, said);
  }
}
// What a player faces who is told to stop: command, whether he has the ball, facing, place, side, the way to its goal. Results: the point, looks, look_elsewhere, action. The ball's path.
void run_faces(Blocks b) {
  Packed in(b[0]);
  BallPath path;
  ball_path(Memory(b[2], false), path);
  for (size_t at = 0; at < b[1].size; at += 24) {
    PlayerOrder asked{.action = 4};
    const auto kind = static_cast<CommandKind>(in.next<int32_t>());
    const bool with_ball = in.next<int32_t>() != 0;
    PlayerMovement motion;
    motion.facing = in.next<float>(), motion.position = in.next<Vec3>();
    const float side = in.next<float>();
    face_while_stopping(asked, kind, with_ball, motion, side, in.next<float>(), path);
    Memory(b[1], true)(at, asked.move.look_at);
    int32_t rest[] = {asked.looks, asked.move.look_elsewhere, asked.action};
    Memory(b[1], true)(at + 12, rest);
  }
}
// One user, frame after frame: buttons, sticks, his player's facing, then as int32: left-footed, ball near, stands, the short commands only, action, frames
// since the touch; the commands for skill moves (kind, degrees, number, side) and how far back the next search looks; feintCommand.o; feint.o; dribble.o.
// Input: number, side, way, strength, facing, place, the way to the goal, whether he has a way, its end, the user's setting, frame. Result: number, side, undirected, aim.
void run_skill_orders(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 16) {
    SkillCommand command{.number = in.next<int32_t>()};
    command.other_side = in.next<int32_t>() != 0, command.direction = in.next<float>(), command.strength = in.next<float>();
    SkillAsker who;
    who.facing = in.next<float>(), who.place = in.next<Vec3>(), who.goal_way = in.next<float>();
    const bool goes = in.next<int32_t>() != 0;
    const Vec3 end = in.next<Vec3>();
    if (goes) who.on_way_to = end;
    who.controls = in.next<int32_t>(), who.frame = in.next<int32_t>();
    SkillOrder order = skill_order(command, who);
    int32_t asked[] = {order.number, order.other_side, order.undirected};
    Memory out(b[1], true);
    out(at, asked), out(at + 12, order.aim);
  }
}
void run_gestures(Blocks b) {
  Packed in(b[0]);
  UserInput user;
  const SkillGestures gestures = decode_skill_gestures({b[2].data, b[2].size}, 54.0f);
  const SkillConstants constants = decode_skill_constants({b[3].data, b[3].size}, {b[4].data, b[4].size});
  for (size_t at = 0; at < b[1].size; at += 24) {
    user.held.add(in.next<Pad>());
    SkillMoment moment{.facing = in.next<float>()};
    moment.left_footed = in.next<int32_t>() != 0, moment.ball_near = in.next<int32_t>() != 0, moment.stands = in.next<int32_t>() != 0, moment.one_stick = in.next<int32_t>() != 0;
    moment.action = in.next<int32_t>(), moment.frames_since_touch = in.next<int32_t>();
    const PlayerCommand c = skill_command_from(user.held, gestures, moment, constants, user.search).value_or(PlayerCommand{});
    int32_t said[] = {static_cast<int32_t>(c.kind), c.degrees, c.skill, c.other_side, user.search.frames, user.search.frames_steps_on};
    Memory(b[1], true)(at, said);
  }
}
// One user whose player has the ball, frame after frame: buttons, sticks, place (x, z), facing, side, action with its frame and touch, whether an order
// waits, frames since the last touch; the commands to kick; pitch; the seconds of the gauge.
void run_kick_buttons(Blocks b) {
  Packed in(b[0]);
  KickPress press;
  uint32_t before = 0;
  PadHistory held;
  const PitchMeasures pitch = pitch_measures(b[2]);
  const KickGauge gauge = decode_kick_gauge({b[3].data, b[3].size});
  for (size_t at = 0; at < b[1].size; at += 20) {
    const Pad pad = in.next<Pad>();
    const float x = in.next<float>(), z = in.next<float>();
    KickMoment moment{.owner = true, .may_kick = true, .facing = in.next<float>()};
    const float side = in.next<float>();
    moment.forward = side * x, moment.crosses = crosses_from({x, 0, z}, side, pitch);
    moment.action = in.next<int32_t>(), moment.clip_frames = in.next<int32_t>(), moment.touch_frame = in.next<int32_t>();
    const int32_t more = in.next<int32_t>();   // 1: an order waits, 2: his skill move is not the pretended kick, 4: a goalkeeper with the ball in his hands, 8: after a stretched save
    moment.frames_since_touch = in.next<int32_t>();
    moment.waits = (more & 1) != 0, moment.pretends = moment.action == kSkillMove && (more & 2) == 0;
    held.add(pad);
    moment.in_hands = (more & 4) != 0, moment.stretched = (more & 8) != 0, moment.lets_go = held.pressed_twice(Pad::sprint), moment.attack = side > 0.0f ? 90.0f : 270.0f;
    const PlayerCommand c = kick_command_from(pad, moment, gauge, 54.0f, press, before);
    before = pad.buttons;
    int32_t said[] = {static_cast<int32_t>(c.kind), c.degrees, c.strength, c.power, c.flags};
    Memory(b[1], true)(at, said);
  }
}
// Commands to kick, each on its own: task, direction, stick, power, flags, the player's place, facing, whether he has the ball, side, where the ball is played next; the ball; pitch;
// opponents (place, place in 0.22 s); the aim and the second aim.
void run_kick_orders(Blocks b) {
  Packed in(b[0]);
  Vec3 ball;
  Memory(b[1], false)(0, ball);
  const PitchMeasures pitch = pitch_measures(b[2]);
  std::vector<KickSide::Opponent> opponents(b[3].size / 24);
  Packed those(b[3]);
  for (KickSide::Opponent& o : opponents) o.place = those.next<Vec3>(), o.soon = those.next<Vec3>();
  for (size_t at = 0; at < b[4].size; at += 24) {
    AskedKick asked{.task = in.next<int32_t>()};
    asked.direction = in.next<float>(), asked.stick = in.next<float>(), asked.power = in.next<float>(), asked.flags = in.next<int32_t>();
    const Vec3 place = in.next<Vec3>();
    const float facing = in.next<float>();
    const bool owner = in.next<int32_t>() != 0;
    const float side = in.next<float>(), to_goal = in.next<float>();
    KickNote note = order_kick(asked, {place, ball, facing, owner, side, to_goal, pitch, in.next<Vec3>(), opponents}).order.command.wish.note;
    Memory(b[4], true)(at, note.aim), Memory(b[4], true)(at + 12, note.second);
  }
}
// One player, frame after frame: message, his place, style; what the movement rules are asked for.
void run_orders(Blocks b) {
  Packed in(b[0]);
  CommandMemory memory;
  for (size_t at = 0; at < b[1].size; at += 32) {
    const auto kind = in.next<CommandKind>();
    const auto packed = in.next<uint32_t>();
    const PlayerCommand command{kind, static_cast<int32_t>(packed & 0x1FF), static_cast<int32_t>(packed >> 9 & 0x7F), (packed >> 16 & 1) != 0};
    const Commanded player{.place = in.next<Vec3>()};
    const auto style = in.next<int32_t>();   // is given: style_at() is not part of this
    const PlayerOrder order = order_from(command, player, memory);
    int32_t numbers[] = {order.action, order.move.kind, order.move.look_elsewhere, style, order.move.speed};
    float values[] = {order.move.target.x, order.move.target.z, order.move.kmh};
    Memory(b[1], true)(at, numbers), Memory(b[1], true)(at + 20, values);
  }
}
// Where he is and where he is sent, against where he gets; pitch.
void run_borders(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Vec3)) {
    const Vec3 from = in.next<Vec3>();
    Vec3 end = kept_out_of_goals(from, in.next<Vec3>(), pitch);
    Memory(b[1], true)(at, end);
  }
}
// Two players in contact and the frame rate, against the share of the push that the first one takes.
void next_body(Packed& in, BodyInContact& p) {
  int32_t n[10];
  for (int32_t& v : n) v = in.next<int32_t>();
  p = {static_cast<Footing>(n[0]), n[1], n[2], n[3], n[4] != 0, n[5] != 0, n[6] != 0, n[7] != 0, n[8] != 0, n[9] != 0};
  p.radius = in.next<float>();
  p.step.x = in.next<float>(), p.step.z = in.next<float>(), p.shifted.x = in.next<float>(), p.shifted.z = in.next<float>();
  p.expected = p.step;
}
void run_shares(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(float)) {
    BodyInContact own, other;
    next_body(in, own), next_body(in, other);
    float share = share_of_push(own, other, in.next<float>());
    Memory(b[1], true)(at, share);
  }
}
// Whoever runs into somebody: himself and the other as for the share, whether they met in the frame before, his action, frame, touch, footing, where his
// pelvis was and is, his size, frame rate, against how far he is set back.
void run_set_back(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Vec3)) {
    BodyInContact own, other;
    next_body(in, own), next_body(in, other);
    const bool met = in.next<int32_t>() != 0;
    RunIntoSomebody him{.action = in.next<int32_t>(), .frame = in.next<int32_t>(), .touch = in.next<int32_t>(), .footing = static_cast<Footing>(in.next<int32_t>())};
    him.pelvis_before = in.next<Vec3>(), him.pelvis = in.next<Vec3>(), him.size = in.next<float>();
    const float rate = in.next<float>();
    if (met) him.share = share_of_push(own, other, rate);
    Vec3 back = set_back(him, rate);
    Memory(b[1], true)(at, back);
  }
}
// Two players who run into each other: own, other, the meeting, his pose, frame rate, against the result.
Collider next_collider(Packed& in) {
  int32_t n[24];
  for (int32_t& v : n) v = in.next<int32_t>();
  Collider c{.action = n[0], .action_before = n[1], .clip = n[2], .frame = n[3], .touch = n[4], .last_touch = n[5], .jumps_from = n[6], .lands = n[7], .limb = n[8], .phase = n[9], .duel_frames = n[10], .duel_form = n[11],
             .brought_down_by = n[12], .stagger_side = n[13], .work = n[14], .strength = n[15], .reaches = n[16] != 0, .lunges = n[17] != 0, .let_go = n[18] != 0, .held = n[19] != 0, .in_air = n[20] != 0, .still_mixing = n[21] != 0,
             .keeper = n[22] != 0, .owns_ball = n[23] != 0};
  c.facing = in.next<float>(), c.speed = in.next<float>(), c.head = in.next<float>();
  c.place = in.next<Vec3>(), c.run = in.next<Vec3>(), c.reaches_to = in.next<Vec3>();
  return c;
}
void run_notice(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    const Collider other = next_collider(in);
    Collision met{.depth = in.next<float>()};
    met.touched = in.next<int32_t>() != 0, met.pushed = in.next<int32_t>() != 0, met.shift = in.next<Vec3>();
    met.bent[0] = in.next<float>(), met.bent[3] = in.next<float>();
    int32_t result = notices_collision(other, met, in.next<int32_t>() != 0);
    Memory(b[1], true)(at, result);
  }
}
void run_reach(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 8) {
    const Collider own = next_collider(in), other = next_collider(in);
    Reach r{.hands = {in.next<Vec3>(), in.next<Vec3>()}};
    r.tackles = in.next<int32_t>() != 0, r.pulls = in.next<int32_t>() != 0, r.nimble = in.next<int32_t>() != 0, r.since_stagger = in.next<int32_t>(), r.own_speed = in.next<float>();
    for (Vec3* v : {&r.foot_3, &r.foot_6, &r.belly, &r.chest, &r.head, &r.step, &r.ball_next, &r.ball_later}) *v = in.next<Vec3>();
    const Upset upset = reached_by(own, other, r, in.next<float>());
    int32_t kind = upset.kind == Upset::Kind::kNone ? 0 : upset.kind == Upset::Kind::kStagger ? 88 : 89, cause = upset.cause;
    Memory(b[1], true)(at, kind), Memory(b[1], true)(at + 4, cause);
  }
}
void run_stagger(Blocks b) {
  Packed in(b[0]);
  Memory out(b[1], true);
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  for (size_t at = 0; at < b[1].size; at += 84) {
    StaggerSituation s{.own = next_collider(in), .other = next_collider(in)};
    s.has_other = flag(), s.falls = flag(), s.cause = in.next<int32_t>();
    s.met.own_part = in.next<int32_t>(), s.met.shin_3 = flag(), s.met.shin_6 = flag(), s.met.pushed = flag(), s.met.place = in.next<Vec3>(), s.met.towards_other = in.next<float>();
    for (Vec3* v : {&s.from, &s.shift, &s.last_step, &s.earlier_step, &s.other_step, &s.other_head, &s.centre, &s.other_centre, &s.foot_3, &s.foot_6, &s.head}) *v = in.next<Vec3>();
    s.size = in.next<float>(), s.gait = in.next<int32_t>(), s.frames_moving = in.next<int32_t>(), s.clip_touch = in.next<int32_t>();
    s.other_swapped = flag(), s.other_marked = flag(), s.other_near_ground = flag(), s.other_touched = in.next<int32_t>(), s.other_speed = in.next<float>();
    s.ball_part = in.next<int32_t>(), s.ball_way = in.next<float>(), s.ball_near = flag(), s.ball_at_hips = {flag(), flag()}, s.last_other_duels = flag(), s.recovery = in.next<int32_t>();
    s.slow_fade = in.next<float>(), s.low = flag(), s.marked_60 = flag(), s.blocks_with_14 = flag(), s.match_frame = in.next<int32_t>(), s.rate = in.next<float>();
    MatchRandom random{in.next<uint32_t>()};
    StaggerStart start = begin_stagger(s, animation(), random);
    int32_t mirrored = start.mirrored, turns = start.turns ? frames_of(12, s.rate) : 0;
    out(at, start.row), out(at + 4, start.clip), out(at + 8, mirrored), out(at + 12, start.speed), out(at + 16, start.fade), out(at + 20, turns), out(at + 24, start.turns_to), out(at + 28, random.state);
    Blow& blow = start.blow;
    int32_t by_ball = blow.by_ball;
    out(at + 32, blow.speed_class), out(at + 36, blow.place), out(at + 40, by_ball), out(at + 44, blow.how), out(at + 48, blow.closing_speed), out(at + 52, blow.relative), out(at + 56, blow.cause);
    out(at + 60, blow.side), out(at + 64, blow.height), out(at + 68, blow.own_speed), out(at + 72, blow.draw), out(at + 76, start.side), out(at + 80, start.lands);
  }
}
void run_upset(Blocks b) {
  Packed in(b[0]);
  Memory out(b[1], true);
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  for (size_t at = 0; at < b[1].size; at += 4) {
    KickMemory kick;
    Interrupted now{.action = in.next<int32_t>(), .clip = in.next<int32_t>(), .frame = in.next<int32_t>(), .step = in.next<int32_t>(), .kick = &kick};
    kick.step = static_cast<KickStep>(now.step), kick.type = static_cast<int16_t>(in.next<int32_t>()), kick.height = static_cast<int8_t>(in.next<int32_t>());
    now.in_the_air = flag(), now.dives = flag(), now.reaches_with = in.next<int32_t>(), now.marked_60 = flag(), now.marked_100 = flag(), now.held = flag(), now.free_from = in.next<int32_t>();
    const bool falls = flag();
    now.pushed_depth = in.next<float>(), now.head = in.next<float>(), now.size = in.next<float>();
    const float rate = in.next<float>();
    int32_t may = may_be_upset(now, falls, animation().info, rate);
    out(at, may);
  }
}
void run_recovery(Blocks b) {
  Packed in(b[0]);
  Memory out(b[1], true);
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  for (size_t at = 0; at < b[1].size; at += 8) {
    Recovery r{.falls = flag(), .clip = in.next<int32_t>(), .frame = in.next<int32_t>(), .by_player = flag(), .place = in.next<int32_t>(), .play_stopped = flag(), .pushed_depth = in.next<float>()};
    r.at = in.next<Vec3>(), r.target = in.next<Vec3>(), r.ball_soon = in.next<Vec3>(), r.facing = in.next<float>(), r.way_from_ball = in.next<float>(), r.other_owns_ball = flag();
    r.recovery = in.next<int32_t>(), r.work = in.next<int32_t>(), r.near_ground = flag(), r.knees = {in.next<float>(), in.next<float>()}, r.size = in.next<float>();
    const float rate = in.next<float>();
    int32_t leaves = r.falls ? may_leave_fall(r, animation().info, rate) : may_leave_stagger(r, animation().info, rate);
    const int32_t step = in.next<int32_t>(), action = in.next<int32_t>();
    int32_t gives_way = gives_way_to({r.falls, step == 2, r.clip, r.frame}, action, animation().info, rate);
    out(at, leaves), out(at + 4, gives_way);
  }
}
void run_ball_blow(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    Collider own{.action = in.next<int32_t>(), .frame = in.next<int32_t>(), .jumps_from = in.next<int32_t>(), .lands = in.next<int32_t>()};
    own.keeper = in.next<int32_t>() != 0, own.facing = in.next<float>();
    BallBlow ball{.velocity = in.next<Vec3>()};
    ball.part = in.next<int32_t>(), ball.at_hips[0] = in.next<int32_t>() != 0, ball.at_hips[1] = in.next<int32_t>() != 0, ball.ball_use = in.next<int32_t>();
    int32_t result = staggers_from_ball(own, ball);
    Memory(b[1], true)(at, result);
  }
}
void run_at_hips(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 8) {
    const Hips hips{in.next<Vec3>(), in.next<Quaternion>(), in.next<float>()};
    std::array<Contact, 6> contacts;
    for (Contact& c : contacts) c.player = 5, c.part = static_cast<uint8_t>(in.next<int32_t>()), c.place = in.next<Vec3>();
    const std::array<bool, 2> touched = at_hips(contacts, 5, hips);
    for (size_t side = 0; side < 2; ++side) {
      int32_t result = touched[side];
      Memory(b[1], true)(at + 4 * side, result);
    }
  }
}
void run_contact_kind(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    const int32_t part = in.next<int32_t>(), action = in.next<int32_t>();
    int32_t kind = kind_of_contact(part, action, in.next<int32_t>());
    Memory(b[1], true)(at, kind);
  }
}
void run_balance(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    const Collider own{.action = in.next<int32_t>(), .strength = in.next<int32_t>(), .facing = in.next<float>()}, other{.action = in.next<int32_t>(), .strength = in.next<int32_t>(), .facing = in.next<float>()};
    Collision met{.pushed = in.next<int32_t>() != 0};
    met.towards_other = in.next<float>(), met.from_other = in.next<float>();
    const Vec3 own_step = in.next<Vec3>(), other_step = in.next<Vec3>();
    const auto before = in.next<int32_t>();
    int32_t after = next_balance(before, own, other, met, own_step, other_step, in.next<float>());
    Memory(b[1], true)(at, after);
  }
}
TackleBody next_tackle_body(Packed& in) {
  TackleBody b{.action = in.next<int32_t>(), .frame = in.next<int32_t>(), .touch = in.next<int32_t>()};
  b.clip = in.next<int32_t>(), b.gait = in.next<int32_t>(), b.work = in.next<int32_t>();
  b.facing = in.next<float>(), b.way = in.next<float>(), b.kmh = in.next<float>(), b.second_way = in.next<float>(), b.kick_way = in.next<float>();
  b.place = in.next<Vec3>(), b.step = in.next<Vec3>(), b.expected = in.next<Vec3>();
  return b;
}
struct TackleResult {
  int32_t found, row, column, mirrored, frames, cut, who, distance, kind, reason;
  float turn, play_speed, spare;
  Vec3 ball, tried, ball_step, place, change;
};
void tackle_calls(Blocks b, bool pressed) {
  Packed in(b[0]);
  const TackleConstants constants = decode_tackle_constants({b[2].data, b[2].size});
  for (size_t at = 0; at < b[1].size; at += sizeof(TackleResult)) {
    BallPath ball;
    TackleSituation s{.animation = animation(), .ball = ball, .constants = constants, .own = next_tackle_body(in), .other = next_tackle_body(in)};
    s.who = in.next<int32_t>(), s.owner = in.next<int32_t>(), s.kind = in.next<int32_t>(), s.pressing = in.next<int32_t>() != 0, s.charges = in.next<int32_t>() != 0;
    s.owner_place = in.next<Vec3>();
    if (s.owner > 21) s.owner_place.reset();
    s.body = in.next<float>(), s.rate = in.next<float>(), s.ball_way = in.next<float>(), s.ball_moves = in.next<int32_t>() != 0;
    s.frame = in.next<int32_t>(), s.last_touch = in.next<int32_t>(), s.ball_winning = static_cast<uint8_t>(in.next<int32_t>()), s.aggression = static_cast<uint8_t>(in.next<int32_t>());
    s.aggressive = in.next<int32_t>(), s.steered = in.next<int32_t>() != 0, s.pace = in.next<int32_t>();
    for (size_t i = 0; i < 40; ++i) ball.points[i].position = in.next<Vec3>();
    Tackle t;
    const float sends = pressed ? in.next<float>() : 0.0f;
    const bool found = pressed ? may_tackle_by_himself(s, sends, [beside = in.next<float>()](float half_width) { return beside < half_width; }, t) : choose_tackle(s, t);
    TackleResult r{found, t.row, t.column, t.mirrored, t.frames, t.cut, t.who, t.distance, t.kind, t.reason, t.turn, t.play_speed, t.spare, t.ball, t.tried, t.ball_step, t.place, t.change};
    Memory(b[1], true)(at, r);
  }
}
void run_tackle(Blocks b) { tackle_calls(b, false); }
void run_pressed_tackle(Blocks b) { tackle_calls(b, true); }
struct SlideResult {
  int32_t row, column, clip, mirrored, frames, keeps_ball, reason;
  float play_speed, turn, turn_limit;
  Vec3 aim, place, change;
};
void run_slide(Blocks b) {
  Packed in(b[0]);
  const SlideConstants constants = decode_slide_constants({b[2].data, b[2].size});
  for (size_t at = 0; at < b[1].size; at += sizeof(SlideResult)) {
    SlideSituation s{.animation = animation(), .constants = constants};
    for (int32_t* v : {&s.who, &s.owner, &s.action, &s.other_action}) *v = in.next<int32_t>();
    s.keeps_ball = in.next<int32_t>() != 0, s.left_footed = in.next<int32_t>() != 0, s.ball_winning = static_cast<uint8_t>(in.next<int32_t>());
    for (float* v : {&s.body, &s.rate, &s.ball_way, &s.from_ball, &s.other_goal_way}) *v = in.next<float>();
    for (SlideBody* p : {&s.own, &s.other}) p->facing = in.next<float>(), p->way = in.next<float>(), p->place = in.next<Vec3>(), p->step = in.next<Vec3>();
    for (Vec3* v : {&s.aim, &s.target, &s.ball, &s.ball_velocity, &s.ball_velocity_before}) *v = in.next<Vec3>();
    const Slide f = choose_slide(s);
    SlideResult r{f.row, f.column, f.clip, f.mirrored, f.frames, f.keeps_ball, f.reason, f.play_speed, f.turn, f.turn_limit, f.aim, f.place, f.change};
    Memory(b[1], true)(at, r);
  }
}
void run_slide_aim(Blocks b) {
  struct Result {
    int32_t at_ball, keeps;
    Vec3 aim;
  };
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Result)) {
    BallPath ball;
    SlideAimSituation s{.animation = animation(), .ball = ball};
    SlideOpponent him;
    for (int32_t* v : {&him.action, &him.frame, &him.touch}) *v = in.next<int32_t>();
    him.asked_way = in.next<float>(), him.goal_way = in.next<float>(), him.place = in.next<Vec3>(), him.step = in.next<Vec3>();
    const bool present = in.next<int32_t>() != 0, owns = in.next<int32_t>() != 0;
    const auto work = in.next<int32_t>();
    s.ball_moves = in.next<int32_t>() != 0, s.moves = in.next<int32_t>() != 0, s.runs = in.next<int32_t>() != 0, s.ball_winning = static_cast<uint8_t>(in.next<int32_t>());
    s.ball_way = in.next<float>(), s.from_ball = in.next<float>(), s.own_goal_way = in.next<float>(), s.touch_seen = in.next<float>(), s.rate = in.next<float>();
    s.place = in.next<Vec3>(), s.target = in.next<Vec3>();
    for (size_t i = 0; i < 40; ++i) ball.points[i].position = in.next<Vec3>();
    const bool there = present && is_at_ball(him, s.place, work, ball, s.rate);
    s.player = present ? &him : nullptr, s.opponent = owns || there ? s.player : nullptr, s.nobody = !there;
    const SlideAim aim = aim_slide(s);
    Result r{there, aim.keeps_ball, aim.place};
    Memory(b[1], true)(at, r);
  }
}
DuelBody next_duel_body(Packed& in) {
  DuelBody b;
  for (int32_t* v : {&b.player, &b.action, &b.duel_step, &b.kind, &b.work, &b.clip, &b.frame, &b.touch, &b.gait, &b.ball_use, &b.asked, &b.before, &b.closed_frames, &b.contact, &b.close_frames, &b.physical_contact}) *v = in.next<int32_t>();
  for (bool* v : {&b.in_contact, &b.chest_up, &b.falls, &b.nearest, &b.first_at_ball, &b.mirrored}) *v = in.next<int32_t>() != 0;
  for (float* v : {&b.facing, &b.body_facing, &b.pushed_way, &b.ball_way, &b.ball_distance, &b.way}) *v = in.next<float>();
  for (Vec3* v : {&b.place, &b.step, &b.right_foot, &b.left_foot, &b.hand, &b.other_hand, &b.belly, &b.expected, &b.target}) *v = in.next<Vec3>();
  return b;
}
// A made-up duel: the two, the ball's path and the opponents around.
struct MadeUpDuel {
  BallPath ball;
  DuelConstants constants;
  std::array<DuelBody, 11> others;
  DuelSituation s{.ball = ball, .constants = constants};
  explicit MadeUpDuel(Packed& in) {
    for (bool& v : constants.by_itself) v = in.next<int32_t>() != 0;
    constants.touches = 1;
    s.wanted = in.next<Vec3>();
    s.own = next_duel_body(in), s.other = next_duel_body(in);
    for (DuelBody& o : others) o.player = in.next<int32_t>(), o.ball_way = in.next<float>(), o.place = in.next<Vec3>(), o.step = in.next<Vec3>();
    s.others = others;
    s.owner = in.next<int32_t>(), s.last_touch = in.next<int32_t>(), s.pressed = in.next<int32_t>() != 0, s.hurries = in.next<int32_t>() != 0;
    s.since_duel = in.next<int32_t>(), s.body = in.next<float>();
    s.rate = in.next<float>(), s.half_length = in.next<float>(), s.half_width = in.next<float>(), s.half_goal = in.next<float>();
    ball.velocity = in.next<Vec3>(), ball.drops.frames[0] = in.next<int32_t>(), ball.drops.position[0] = in.next<Vec3>();
    for (BallPoint& p : ball.points) p.position = in.next<Vec3>();
  }
};
void run_duel_start(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 8) {
    const MadeUpDuel duel(in);
    int32_t way = 0;
    auto step = static_cast<int32_t>(first_duel_step(duel.s, way));
    Memory(b[1], true)(at, step), Memory(b[1], true)(at + 4, way);
  }
}
void run_duel_may(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    const bool lets_go = in.next<int32_t>() != 0;
    int32_t may = may_begin_duel(MadeUpDuel(in).s, lets_go);
    Memory(b[1], true)(at, may);
  }
}
// Whether a kick or a tackle lets go of him for a duel.
void run_duel_lets_go(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    KickMemory kick;
    const auto clip = in.next<int32_t>();
    kick.step = static_cast<KickStep>(in.next<int32_t>()), kick.type = static_cast<int16_t>(in.next<int32_t>()), kick.height = static_cast<int8_t>(in.next<int32_t>());
    const auto until_touch = in.next<int32_t>(), in_the_air = in.next<int32_t>();
    int32_t may = may_duel_in_kick(kick, animation(), clip, until_touch, in_the_air != 0, in.next<float>());
    Memory(b[1], true)(at, may);
  }
}
struct DuelMoveResult { int32_t step, clip, mirrored; float fade; int32_t flag; uint32_t random; Vec3 place; };
// which: 0 leaning in at the beginning, 1 while he does it, 2 getting between or shielding in this step.
void run_duel_move(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(DuelMoveResult)) {
    const auto which = in.next<int32_t>(), step = in.next<int32_t>(), frames = in.next<int32_t>();
    MatchRandom random{in.next<uint32_t>()};
    const MadeUpDuel duel(in);
    bool flag = false;
    Vec3 place;
    DuelMove move;
    if (which < 2) {
      place = leaning_place(duel.s, flag);
      move = leaning_move(duel.s, place, which == 0, random);
    } else {
      bool there = false;
      place = step == 6 ? place_between(duel.s, frames, there) : place_shielding(duel.s, frames, there);
      move = shielding_move(duel.s, animation(), place, static_cast<DuelStep>(step), flag);
    }
    DuelMoveResult r{static_cast<int32_t>(move.step), move.clip, move.mirrored, move.fade, flag, random.state, place};
    Memory(b[1], true)(at, r);
  }
}
struct DuelRuns { int32_t over, step, clip, mirrored; float speed, fade; int32_t led; Vec3 to; int32_t turns; float facing; int32_t missed; uint32_t random; };
void run_duel_run(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(DuelRuns)) {
    MatchRandom random{in.next<uint32_t>()};
    DuelNow now;
    now.touches = in.next<int32_t>(), now.since_touch = in.next<int32_t>(), now.touch_kind = in.next<int32_t>(), now.reaction = in.next<int32_t>(), now.play_speed = in.next<float>(), now.in_play = in.next<int32_t>() != 0;
    const auto goes = in.next<Vec3>();
    const MadeUpDuel duel(in);
    if (duel.s.other.action != 16 && duel.s.other.action != 17) now.standing = duel.s.other;
    if (duel.s.own.contact == duel.s.other.player) now.touched = duel.s.other;
    DuelRuns r{};
    const DuelOutcome f = run_duel(duel.s, now, animation(), random, [&](const Vec3& to, const std::optional<DuelMove>&) { r.led = 1, r.to = to; return goes; });
    r.over = f.over;
    if (f.starts) r.step = static_cast<int32_t>(f.starts->step), r.clip = f.starts->clip, r.mirrored = f.starts->mirrored, r.speed = f.starts->play_speed, r.fade = f.starts->fade;
    r.turns = f.facing.has_value(), r.facing = f.facing.value_or(0.0f), r.missed = f.missed, r.random = random.state;
    Memory(b[1], true)(at, r);
  }
}
struct DuelAway { Vec3 to; int32_t frames; Vec3 first, last; float turned; int32_t turns_for; float way; Vec3 ball; };
struct DuelHand { int32_t holds; Vec3 to; };
void run_duel_hands(Blocks b) {
  Packed in(b[0]);
  const auto trunk = [&] {
    const auto belly = in.next<Vec3>(), head = in.next<Vec3>();
    return HoldingTrunk{belly, head, in.next<float>()};
  };
  for (size_t at = 0; at < b[1].size;) {
    HoldSituation s;
    s.own = trunk(), s.other = trunk();
    for (HoldSituation::Hand& hand : s.hands) hand.holds = in.next<int32_t>() != 0, hand.collar = in.next<Vec3>(), hand.now = in.next<Vec3>(), hand.led = in.next<Vec3>();
    s.step = in.next<Vec3>(), s.rate = in.next<float>();
    for (const std::optional<Vec3>& to : hold_opponent(s)) {
      DuelHand hand{to.has_value(), to.value_or(Vec3{})};
      Memory(b[1], true)(at, hand);
      at += sizeof(DuelHand);
    }
  }
}
void run_duel_away(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(DuelAway)) {
    const int32_t clip = in.next<int32_t>();
    const bool mirrored = in.next<int32_t>() != 0;
    ReachStart from;
    from.position = in.next<Vec3>(), from.facing = in.next<float>(), from.step = in.next<Vec3>(), from.body = in.next<float>(), from.rate = in.next<float>();
    BallPath path{};
    for (size_t n = 0; n < 64; ++n) path.points[n].position = in.next<Vec3>();
    const auto wanted = in.next<Vec3>();
    const float way = in.next<float>();
    const Breakaway r = breakaway(animation(), clip, mirrored, from, path);
    DuelAway out{r.glide.to, r.glide.frames, r.glide.first, r.glide.last, r.spin.to, r.spin.frames, r.way, breakaway_touch(way, from.position, path.point(1).position, wanted, from.rate)};
    Memory(b[1], true)(at, out);
  }
}
struct DuelBegins { int32_t step, way, clip, mirrored; float speed, fade; uint32_t random; };
void run_duel_begin(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(DuelBegins)) {
    const auto destination = in.next<Vec3>();
    MatchRandom random{in.next<uint32_t>()};
    const MadeUpDuel duel(in);
    int32_t way = 0;
    first_duel_step(duel.s, way);
    const DuelMove move = begin_duel(duel.s, destination, animation(), random);
    DuelBegins r{static_cast<int32_t>(move.step), way, move.clip, move.mirrored, move.play_speed, move.fade, random.state};
    Memory(b[1], true)(at, r);
  }
}
// Whether somebody spoils a kick (kick_break_check.py).
void run_kick_break(Blocks b) {
  Packed in(b[0]);
  const MoveConstants constants;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const auto real = [&] { return in.next<float>(); };
  const auto place = [&] { return in.next<Vec3>(); };
  for (size_t at = 0; at < b[1].size; at += 4) {
    BallPath ball{};
    MoveMatch match;
    MoveSituation s{animation(), constants, match, ball};
    KickSpoilers o;
    PlayerMovement p;
    KickMemory k;
    for (size_t i = 0; i < s.players.size(); ++i) {
      MoveNeighbour& n = s.players[i];
      KickSpoiler& he = o.players[i];
      n.action = number(), he.frame = number(), he.touch = number(), he.limb = number(), he.in_hands = flag(), he.too_late = flag();
      n.facing = real(), s.kept.squared[i] = real(), n.position = place(), n.step = place(), he.aim = place(), he.left_foot = place(), he.right_foot = place();
    }
    s.player = number(), s.action = number(), p.clip = number(), p.mirrored = flag(), s.clip_frames = number();
    const int32_t touch = number();
    k.step = static_cast<KickStep>(number()), k.type = static_cast<int16_t>(number()), k.height = static_cast<int8_t>(number());
    const bool has_movement = flag();
    o.limb = number();
    const bool has_limb = flag();
    o.in_the_air = flag(), s.attack_side = static_cast<float>(number());
    k.run_up_seconds = real(), k.plan.skipped = real(), s.height = real(), s.head.y = real(), o.pelvis.y = real();
    p.position = place(), p.position_before = place(), p.facing = real();
    if (const Vec3 limb = place(); has_limb) o.limb_at = limb;
    o.contact.carried = place(), o.contact.other = number(), o.contact.pushed = number(), o.contact.legs = number(), o.contact.depth = real(), o.to_other = real();
    match.frame = number(), match.touch_frame = number(), match.touch_player = number(), match.touch_kind = number(), match.goalkeepers = {number(), number()}, match.rate = real();
    for (MoveOpponent& one : s.opponents) one.player = number(), one.distance_squared = real(), one.way = real();
    for (size_t n = 0; n < 64; ++n) ball.points[n].position = place();
    auto result = static_cast<int32_t>(kick_break({s, k, p, o, touch, has_movement}));
    Memory(b[1], true)(at, result);
  }
}
struct RiseResult { int32_t clip, mirrored; float from, speed, fade; int32_t ends_spin, frames; float to; Vec3 place; };
// Which movement takes over from the one a goalkeeper gets up in (save_rise_check.py).
void run_save_rise(Blocks b) {
  Packed in(b[0]);
  const MoveConstants constants;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const auto real = [&] { return in.next<float>(); };
  const auto place = [&] { return in.next<Vec3>(); };
  for (size_t at = 0; at < b[1].size; at += sizeof(RiseResult)) {
    BallPath ball{};
    MoveMatch match;
    MoveSituation s{animation(), constants, match, ball};
    PlayerMovement p;
    ContactMemory met;
    RiseSituation r{.around = s, .motion = p, .contact = met};
    const int32_t which = number();
    s.player = number(), p.clip = number(), p.mirrored = flag(), r.left = number(), s.clip_frames = number();
    r.kind = static_cast<SaveKind>(number()), r.holds = flag(), r.turns = flag(), r.changed = flag(), r.run_over = flag();
    match.frame = number(), match.phase = number(), match.ball_dead = flag();
    r.seconds = real(), p.play_speed = real(), s.kmh = real(), r.gk_awareness = number(), p.position = place(), p.facing = real(), r.size = real(), match.pitch.goal.line = real();
    for (Vec3* v : {&r.step, &r.target, &r.pelvis_moved, &r.belly, &r.left_hand, &r.right_hand, &r.left_foot, &r.right_foot, &s.head, &s.head_before, &ball.velocity}) *v = place();
    match.rate = real(), s.kept.squared[static_cast<size_t>(s.player)] = real(), s.kept.from_ball[static_cast<size_t>(s.player)] = real();
    match.ball_owner = number(), met.other = number(), met.frame = number(), number(), number(), r.to_other = real(), real();
    for (MoveOpponent& o : s.opponents) o.player = number(), o.distance_squared = real(), o.way = real(), s.players[static_cast<size_t>(o.player)].position = place();
    for (size_t n = 0; n < 64; ++n) ball.points[n].position = place();
    const Rise rise = which == 2 ? for_loose_ball(r) : Rise{.clip = which == 0 ? when_challenged(r) : when_run_over(r)};
    const ClipStart clip = rise.clip.value_or(ClipStart{.fade = 0, .speed = 0});
    RiseResult result{clip.clip, clip.mirrored, clip.from, clip.speed, clip.fade, rise.ends_spin, 0, 0, p.position + rise.shift};
    if (rise.spin) result.frames = rise.spin->frames, result.to = rise.spin->to;
    Memory(b[1], true)(at, result);
  }
}
struct ChangeResult {
  int32_t clip, mirrored;
  float from, speed, fade, clip_speed;
  int32_t spin_frames;
  float spin_to;
  int32_t glide_frames;
  Vec3 to, first, last;
  float height;
  std::array<int32_t, 3> lift;
  std::array<int32_t, 3> ends;
  std::array<int32_t, 3> keeps;
  int32_t again;
  uint32_t random;
};
// What a goalkeeper changes in a save while it runs (save_change_check.py).
void run_save_change(Blocks b) {
  Packed in(b[0]);
  const MoveConstants constants;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const auto real = [&] { return in.next<float>(); };
  const auto place = [&] { return in.next<Vec3>(); };
  for (size_t at = 0; at < b[1].size; at += sizeof(ChangeResult)) {
    BallPath ball{};
    MoveMatch match;
    MoveSituation s{animation(), constants, match, ball};
    PlayerMovement p;
    SaveMemory save;
    ContactMemory met;
    ChangeSituation c{.around = s, .motion = p, .save = save, .contact = met};
    const int32_t which = number();
    const bool after = flag();
    s.player = number(), c.kind = static_cast<SaveKind>(number()), p.clip = number(), p.mirrored = flag(), s.clip_frames = number(), match.frame = number();
    match.touch_kind = number(), match.touch_player = number(), match.touch_frame = number(), c.penalty = flag();
    for (int32_t* v : {&save.wanted.reach, &save.wanted.height, &save.wanted.depth, &save.began, &save.touched, &save.start.touch, &save.start.whole, &save.before.frames, &save.late_block, &save.from_ground,
                       &save.out_of_run, &save.hurries, &save.aimed_anew, &save.turned_once}) *v = number();
    c.leaves_save = flag(), c.holds = flag(), met.other = number(), met.frame = number(), match.ball_owner = number();
    c.at_ball.frame = number(), c.at_ball.touch = number(), c.opponent_time = number(), c.leaves_in = number(), c.calm = flag();
    MatchRandom random{in.next<uint32_t>()};
    c.seconds = real(), c.touch = real(), c.play_speed = real(), p.play_speed = real(), s.kmh = real(), c.size = real(), p.facing = real(), match.rate = real(), s.attack_side = real();
    s.kept.squared[static_cast<size_t>(s.player)] = real();
    save.opponent_near = number();
    for (Vec3* v : {&p.position, &save.meets, &save.start.hands, &save.start.place, &c.last_step, &c.recent_step, &c.pelvis, &c.belly, &c.chest, &c.head, &c.pelvis_moved, &ball.velocity}) *v = place();
    save.start.turn = real(), save.start.facing_before = real(), s.kept.from_ball[static_cast<size_t>(s.player)] = real();
    c.at_ball.body_facing = real(), c.at_ball.to_keeper = real(), c.to_other = real();
    match.pitch.goal.line = real(), match.pitch.half_width = real(), match.pitch.goal.half_width = real(), match.pitch.goal.height = real();
    for (MoveOpponent& o : s.opponents) {
      o.player = number();
      MoveNeighbour& his = s.players[static_cast<size_t>(o.player)];
      his.action = number(), o.distance_squared = real(), o.way = real(), his.kmh = real(), his.position = place(), his.step = place();
      o.down = his.action == 16 || his.action == 17;
    }
    MoveNeighbour& own = s.players[static_cast<size_t>(s.player)];
    own.position = p.position, own.facing = p.facing, own.step = place();
    for (BallPoint& point : ball.points) point.position = place();
    c.at_ball.player = at_ball(s), c.ahead = {.player = ahead_of(s, p.facing), .frame = c.at_ball.frame, .touch = c.at_ball.touch};
    const SaveChange change = which == 0 ? aims_anew(c) : which == 1 ? scoops_anew(c) : which == 2 ? saves_again(c, after, random) : pulls_out(c) ? pulled_out(c, random) : SaveChange{};
    const ClipStart clip = change.clip.value_or(ClipStart{.fade = 0, .speed = 0});
    ChangeResult result{clip.clip, clip.mirrored, clip.from, clip.speed, clip.fade, change.clip_speed.value_or(-1.0f), 0, 0, 0, {}, {}, {}, 0, {}, {change.ends_spin, change.ends_glide, change.ends_lift},
                        {save.aimed_anew != 0 || change.aimed_anew, save.hurries != 0 || change.hurries, save.turned_once != 0 || change.turned_once}, change.saves_again, random.state};
    if (change.spin) result.spin_frames = change.spin->frames, result.spin_to = change.spin->to;
    if (change.glide) result.glide_frames = change.glide->frames, result.to = change.glide->to, result.first = change.glide->first, result.last = change.glide->last;
    if (change.lift) result.height = change.lift->height, result.lift = {change.lift->from, change.lift->until, change.lift->top};
    Memory(b[1], true)(at, result);
  }
}
struct LiftResult { int32_t lifts; float height; int32_t from, until, top; };
// How far he goes up or down in a save (save_lift_check.py).
void run_save_lift(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(LiftResult)) {
    const auto kind = static_cast<SaveKind>(in.next<int32_t>());
    SaveStart start{.clip = in.next<int32_t>(), .mirrored = in.next<int32_t>()};
    SaveClass wanted;
    for (int32_t* v : {&wanted.reach, &wanted.height, &wanted.depth, &start.touch, &start.jumps_from, &start.lands}) *v = in.next<int32_t>();
    start.place.y = in.next<float>(), start.hands.y = in.next<float>(), start.reaches = in.next<int32_t>();
    const auto body = in.next<float>();
    const auto lift = lift_in_save(kind, wanted, start, animation().info, body, in.next<float>());
    LiftResult result{lift.has_value(), 0, 0, 0, 0};
    if (lift) result = {1, lift->height, lift->from, lift->until, lift->top};
    Memory(b[1], true)(at, result);
  }
}
// The user's aim, the place of the taker and his strike, as penalty_kick_check.py writes them.
void run_penalty_aim(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 12) {
    const auto number = [&] { return in.next<float>(); };
    const Stick stick{.direction = number(), .strength = number()};
    const float side = number();
    GoalFrame goal;
    PenaltyConstants constants;
    for (float* v : {&goal.line, &goal.half_width, &goal.height, &goal.bar_thickness, &goal.post_thickness, &constants.aim_from_bar, &constants.aim_from_post}) *v = number();
    Vec3 aim = penalty_aim(stick, side, goal, constants);
    Memory(b[1], true)(at, aim);
  }
}
void run_penalty_stand(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(PenaltyStand)) {
    PenaltyTaker taker{.number = in.next<uint32_t>(), .style = in.next<int32_t>()};
    taker.left_footed = in.next<int32_t>() != 0;
    const auto body = in.next<float>();
    const auto ball = in.next<Vec3>();
    PenaltyStand stand = penalty_stand(animation(), taker, body, ball, in.next<float>());
    Memory(b[1], true)(at, stand);
  }
}
struct StrikeResult { int32_t reaches, clip, touch; Vec3 place, last; float facing, way; };
void run_penalty_strike(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(StrikeResult)) {
    KickCommand command{.direction = in.next<float>(), .power = in.next<float>()};
    command.wish.note.aim = in.next<Vec3>();
    command.through = static_cast<uint8_t>(in.next<int32_t>());
    const auto style = in.next<int32_t>(), mirrored = in.next<int32_t>();
    const auto ball = in.next<Vec3>();
    ReachStart from{.position = in.next<Vec3>(), .facing = in.next<float>()};
    from.step = in.next<Vec3>(), from.body = in.next<float>(), from.rate = in.next<float>();
    const PenaltyStrike to = penalty_strike(animation(), command, style, ball, from, mirrored != 0);
    StrikeResult result{};
    if (to.reaches) result = {1, to.clip, to.touch, to.place, to.last_step, to.facing, to.way};
    Memory(b[1], true)(at, result);
  }
}
void run_in_the_air(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    PlayerMovement motion;
    PlayerAction action;
    action.kind = in.next<int32_t>(), motion.clip = in.next<int32_t>(), action.dodge.style = in.next<int32_t>(), action.stagger.place = in.next<int32_t>();
    if (action.kind == kTableDribble) action.kind = 4, action.by_table = true;
    const auto frame = in.next<int32_t>();
    int32_t result = is_in_the_air(animation().info, motion, action, frame, in.next<float>());
    Memory(b[1], true)(at, result);
  }
}
DodgeBody next_dodge_body(Packed& in) {
  DodgeBody b;
  for (int32_t* v : {&b.player, &b.action, &b.work, &b.frame, &b.touch, &b.may_leave, &b.gait, &b.ball_use, &b.limb}) *v = in.next<int32_t>();
  for (bool* v : {&b.near_ground, &b.falls, &b.reaches_out, &b.keeper, &b.first_at_ball}) *v = in.next<int32_t>() != 0;
  for (float* v : {&b.facing, &b.kick_way, &b.way, &b.kmh, &b.ball_distance}) *v = in.next<float>();
  for (Vec3* v : {&b.place, &b.step, &b.expected, &b.target, &b.belly, &b.head, &b.right_foot, &b.left_foot, &b.aim}) *v = in.next<Vec3>();
  return b;
}
struct DodgeResult { int32_t row, mirrored, style; uint32_t random; };
void run_dodge(Blocks b) {
  Packed in(b[0]);
  const DodgeConstants constants = decode_dodge_constants({b[2].data, b[2].size}, {b[3].data, b[3].size});
  for (size_t at = 0; at < b[1].size; at += sizeof(DodgeResult)) {
    BallPath ball;
    DodgeSituation s{.animation = animation(), .ball = ball, .constants = constants, .own = next_dodge_body(in), .other = next_dodge_body(in)};
    ContactMemory& c = s.contact;
    c.other = in.next<int32_t>(), c.pushed = in.next<int32_t>(), c.part = in.next<int32_t>(), c.other_part = in.next<int32_t>(), c.depth = in.next<float>(), c.place = in.next<Vec3>(), c.away = in.next<Vec3>();
    s.owner = in.next<int32_t>(), s.turns_sharply = in.next<int32_t>() != 0, s.loses_ball = in.next<int32_t>() != 0, s.fastest = in.next<int32_t>() != 0;
    s.goes = in.next<float>(), s.own_goal_way = in.next<float>(), s.balance = static_cast<uint8_t>(in.next<int32_t>());
    s.body = in.next<float>(), s.rate = in.next<float>(), in.next<float>(), s.frame = in.next<int32_t>(), s.reaction = in.next<int32_t>();
    MatchRandom random{in.next<uint32_t>()};
    ball.velocity = in.next<Vec3>();
    for (BallPoint& p : ball.points) p.position = in.next<Vec3>();
    const Dodge d = choose_dodge(s, random);
    DodgeResult r{d.row, d.mirrored, d.style, random.state};
    if (d.row == kNoDodgeRow) r.mirrored = r.style = 0;
    Memory(b[1], true)(at, r);
  }
}
struct BlockResult { int32_t blocks; Vec3 aim; int32_t loose, row, column, clip, mirrored, touch, cut, pace; float turn; uint32_t random; };
void run_block(Blocks b) {
  Packed in(b[0]);
  const BlockConstants constants = decode_block_constants({b[2].data, b[2].size});
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(BlockResult)) {
    BallPath ball{};
    KeptDistances kept;
    std::array<BlockPlayer, 22> players;
    for (BlockPlayer& p : players) {
      for (int32_t* v : {&p.action, &p.frame, &p.touch, &p.began, &p.ball_use}) *v = in.next<int32_t>();
      p.feints = in.next<int32_t>() != 0, p.let_go = in.next<int32_t>() != 0;
      p.facing = in.next<float>(), p.kick_way = in.next<float>(), p.place = in.next<Vec3>(), p.expected = in.next<Vec3>();
    }
    BlockSituation s{.animation = animation(), .ball = ball, .constants = constants, .pitch = pitch, .players = players, .kept = kept};
    s.player = in.next<int32_t>();
    for (int32_t& p : s.opponents) p = in.next<int32_t>();
    for (int32_t* v : {&s.owner, &s.goalkeeper, &s.touch_kind, &s.touch_team}) *v = in.next<int32_t>();
    s.step = in.next<Vec3>(), s.recent_step = in.next<Vec3>();
    const bool has_target = in.next<int32_t>() != 0;
    if (const Vec3 target = in.next<Vec3>(); has_target) s.target = target;
    s.gait = in.next<int32_t>(), s.work = in.next<int32_t>(), s.steered = in.next<int32_t>() != 0, s.defensive_awareness = static_cast<uint8_t>(in.next<int32_t>()), s.height = in.next<float>();
    s.side = in.next<float>(), s.own_ball = in.next<int32_t>() != 0, s.close_only = in.next<int32_t>() != 0, s.awaited = in.next<int32_t>() != 0;
    for (int32_t* v : {&s.phase, &s.frame, &s.touch_frame, &s.run_frames}) *v = in.next<int32_t>();
    s.rate = in.next<float>();
    MatchRandom random{in.next<uint32_t>()};
    ball.velocity = in.next<Vec3>();
    for (BallPoint& p : ball.points) p.position = in.next<Vec3>();
    Places places;
    for (size_t p = 0; p < places.size(); ++p) places[p] = players[p].place;
    outdated(kept, places, ball.point(0).position, pitch.goal.line);
    BlockResult r{};
    if (const std::optional<Block> block = choose_block(s, random)) {
      const BlockMove m = block_move(s, *block, random);
      r = {1, block->aim, block->loose, m.row, m.column, m.clip, m.mirrored, m.touch, m.cut, m.pace, m.turn, 0};
    }
    r.random = random.state;
    Memory(b[1], true)(at, r);
  }
}
struct SaveClipResult { int32_t clip, nearest, reach, height, depth; Vec3 off; };
void run_save_clip(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveClipResult)) {
    SaveQuery q{.info = animation().info};
    for (int32_t* v : {&q.group, &q.wanted.reach, &q.wanted.height, &q.wanted.depth, &q.frames}) *v = in.next<int32_t>();
    q.late_block = in.next<int32_t>() != 0, q.flags = in.next<uint32_t>(), q.flags |= static_cast<uint64_t>(in.next<uint32_t>()) << 32;
    q.place = in.next<Vec3>(), q.ball_ahead = in.next<float>(), q.body = in.next<float>(), q.rate = in.next<float>();
    const SavePick p = pick_save(q);
    if (p.clip) q.wanted = {p.clip->reach, p.clip->height, p.clip->depth};
    SaveClipResult r{p.clip ? p.clip->clip : pes::anim::kNoClip, p.nearest, q.wanted.reach, q.wanted.height, q.wanted.depth, p.off};
    Memory(b[1], true)(at, r);
  }
}
StepSituation next_step_situation(Packed& in) {
  StepSituation s{.animation = animation(), .kind = static_cast<SaveKind>(in.next<int32_t>())};
  s.no_steps = in.next<int32_t>() != 0, s.clip = in.next<int32_t>(), s.skill = in.next<int32_t>(), s.frames = in.next<int32_t>(), s.close = in.next<int32_t>() != 0, s.other_close = in.next<int32_t>() != 0;
  for (int32_t* v : {&s.wanted.reach, &s.wanted.height, &s.wanted.depth}) *v = in.next<int32_t>();
  s.flags = in.next<uint32_t>(), s.flags |= static_cast<uint64_t>(in.next<uint32_t>()) << 32;
  for (Vec3* v : {&s.place, &s.step, &s.ball, &s.head, &s.recent_step, &s.from_start, &s.from_turned}) *v = in.next<Vec3>();
  for (float* v : {&s.facing, &s.body_facing, &s.ahead_kmh, &s.aside_kmh, &s.body, &s.half_length, &s.rate, &s.turn, &s.new_facing}) *v = in.next<float>();
  s.begins = s.place, s.begins_facing = s.facing;
  return s;
}
void run_save_step(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(FirstStep)) {
    const StepSituation s = next_step_situation(in);
    const auto available = in.next<int32_t>();
    FirstStep r = first_step(s, available, in.next<int32_t>());
    Memory(b[1], true)(at, r);
  }
}
// What a keeper's situation is made of in the calls of save_check.py. The facts that point elsewhere live here.
struct KeeperCall {
  BallPath ball{};
  SaveConstants constants;
  SaveSituation s{.animation = animation(), .ball = ball, .constants = constants, .seen = {}};
};
void next_save_situation(Packed& in, KeeperCall& call) {
  SaveSituation& s = call.s;
  const auto number = [&] { return in.next<int32_t>(); };
  s.kind = static_cast<SaveKind>(number()), s.until = number(), s.close = number() != 0, s.other_close = number() != 0, s.late_block = number() != 0, s.low_parry = number() != 0;
  s.clip = number(), s.frame = number(), s.near_ground = number() != 0, s.saving = number() != 0, s.reach = number();
  const int32_t marks = number();
  s.on_list = (marks & 1) != 0, s.special = (marks & 2) != 0;
  s.seen.why_not = number(), s.seen.part = number(), s.seen.marked = number() != 0;
  s.match_frames = number(), s.since_touch = number(), s.touch_kind = number(), s.restart = number(), s.own_touch = number() != 0;
  for (Vec3* v : {&s.meets, &s.place, &s.step}) *v = in.next<Vec3>();
  for (float* v : {&s.facing, &s.body_facing, &s.head_at.y, &s.body, &s.ball_flight, &s.from_ball, &s.from_own_goal, &s.own_goal, &s.half_length, &s.goal_half, &s.rate}) *v = in.next<float>();
  s.head_at.x = in.next<float>(), s.seen.place = in.next<Vec3>();
  const bool rival = in.next<float>() != 0.0f;
  s.head_at.z = in.next<float>(), s.head_before = s.head_at;
  const auto runs = in.next<Rival>();
  if (rival) s.rival = runs;
  call.ball.velocity = in.next<Vec3>(), s.touch_place = in.next<Vec3>();
  for (size_t i = 0; i < 80; ++i) call.ball.points[i].position = in.next<Vec3>();
  for (size_t i = 80; i < call.ball.points.size(); ++i) call.ball.points[i].position = call.ball.points[79].position;   // the check lets it lie there
  s.begins = in.next<Vec3>(), s.begins_facing = in.next<float>();
}
void next_save_surroundings(Packed& in, KeeperCall& call) {
  SaveSituation& s = call.s;
  const auto number = [&] { return in.next<int32_t>(); };
  s.now = number(), s.late_free = number() != 0, s.more_ways = number() != 0, s.plain = number() != 0;
  s.clearing = number(), s.reflexes = number(), s.jump = number(), s.catching = number(), s.no_steps = number() != 0, s.mirrored = number() != 0, s.leads = number() != 0;
  s.opponent_time = number(), s.own_time = number();
  const bool owned = number() != 0, near = number() != 0;
  s.stops_penalties = number() != 0;
  const bool attacked = number() != 0;
  call.ball.drops.frames[0] = number();
  s.from_other_goal = in.next<float>();
  if (const Vec3 attacker = in.next<Vec3>(); attacked) s.attacker = attacker;
  s.far_from_ball = in.next<float>(), s.opponent_from_ball = in.next<float>();
  const auto nearest = in.next<float>();
  const auto owner = in.next<SeenOwner>();
  if (near) s.nearest_opponent = nearest;
  if (owned) s.owner = owner;
  s.ball_to_goal = in.next<float>(), s.post = in.next<float>(), s.clip_seconds = in.next<float>(), s.recent_step = in.next<Vec3>(), s.touch_before = in.next<Vec3>();
}
struct SaveSearchResult {
  SaveClass wanted;
  int32_t until;
  uint32_t low, high;
  int32_t manner, second, third, code, step, frames, least, whole, mirrored, clip, touch_frame, cannot, nearest, nearest_touch;
  float height_share, from_flight;
  Vec3 target, from_start, turned, after_step, way;
  float step_facing, wanted_facing, turn;
  Vec3 off;
  float dive_facing, ahead_kmh, aside_kmh;
};
void run_save_search(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveSearchResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    const bool runs_out = in.next<int32_t>() != 0, commits = in.next<int32_t>() != 0;
    const SaveChoice c = find_save(call.s, runs_out, commits);
    SaveSearchResult r{c.wanted, c.until, static_cast<uint32_t>(c.flags), static_cast<uint32_t>(c.flags >> 32), c.manner, c.second, c.third, c.step.code, c.step.clip, c.step.frames, c.step.least,
                       c.step.whole, c.step.mirrored, c.clip, c.touch_frame, c.cannot, c.nearest, c.nearest_touch, c.height_share, c.from_flight, c.target, c.ball_from_start, c.ball_turned,
                       c.ball_after_step, c.step.way, c.step.facing, c.wanted_facing, c.turn, c.off, c.dive_facing, c.ahead_kmh, c.aside_kmh};
    Memory(b[1], true)(at, r);
  }
}
struct SaveStartResult {
  int32_t mirrored, touch, whole, jumps_from, lands, reaches, reason;
  float play_speed, turn, facing_before;
  Vec3 place, hands, own_place, last_step;
};
void run_save_start(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveStartResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    const bool runs_out = in.next<int32_t>() != 0, commits = in.next<int32_t>() != 0;
    const SaveStart v = start_save(call.s, find_save(call.s, runs_out, commits));
    SaveStartResult r{v.mirrored, v.touch, v.whole, v.jumps_from, v.lands, v.reaches, v.reason, v.play_speed, v.turn, v.facing_before, v.place, v.hands, v.own_place, v.last_step};
    Memory(b[1], true)(at, r);
  }
}
struct SaveTrialResult {
  int32_t can, why_not, spare, frames;
  SaveClass wanted;
  int32_t clip, step_clip, steps_first, out_of_run, meets_elsewhere, awkward;
  Vec3 hands, ball;
  float parried_to, speed;
};
void run_save_trial(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveTrialResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    SaveTrialView view{.pitch = pitch};
    view.pelvis = in.next<float>(), view.touch = in.next<int32_t>(), view.holds_ball = in.next<int32_t>() != 0, view.ball_dead = in.next<int32_t>() != 0;
    SaveMemory now{.step = in.next<int32_t>(), .out_of_run = in.next<int32_t>()};
    now.wanted.reach = in.next<int32_t>(), now.meets = in.next<Vec3>();
    if (call.s.saving) call.s.meets_now = could_go_elsewhere(now, call.s.frame, call.s.rate);
    const SaveTrial t = try_save(call.s, view);
    SaveTrialResult r{t.can, t.why_not, t.spare, t.frames, t.wanted, t.clip, t.step_clip, t.steps_first.value_or(false), t.out_of_run, t.meets_elsewhere, t.awkward, t.hands, t.ball, t.parried_to, t.speed};
    Memory(b[1], true)(at, r);
  }
}
void run_ball_pick_up(Blocks b) {
  struct Result { int32_t clip, mirrored, touch; float way; Vec3 place, meets; int32_t refusal; };
  Packed in(b[0]);
  BallPath ball;
  for (size_t at = 0; at < b[1].size; at += sizeof(Result)) {
    PickUpSituation s{.animation = animation(), .ball = ball};
    s.place = in.next<Vec3>(), s.step = in.next<Vec3>(), s.facing = in.next<float>(), s.body = in.next<float>(), s.left_footed = in.next<int32_t>() != 0, s.others_time = in.next<int32_t>(), s.rate = in.next<float>();
    for (size_t i = 0; i < ball.points.size(); ++i) ball.points[i].position = i < 80 ? in.next<Vec3>() : ball.points[79].position;
    ball.velocity = s.rate * (ball.points[1].position - ball.points[0].position);
    const PickUp p = choose_pick_up(s);
    Result r{p.clip, p.mirrored, p.touch, p.way, p.place, p.meets, static_cast<int32_t>(p.refusal)};
    Memory(b[1], true)(at, r);
  }
}
// The picture of the pitch, as board_of of save_judge_check.py packs it.
struct PackedPlayer { Vec3 place, step, aim; float facing; int32_t action, clip, row, played, touch, touched, in_net, work, gait, height_cm, jump; };
struct BoardCall {
  explicit BoardCall(const BallPath& ball, const PitchMeasures& pitch) : board{.ball = ball, .pitch = pitch} {}
  MatchBoard board;
  void next(Packed& in) {
    for (int32_t* v : {&board.owner, &board.next, &board.phase, &board.frame}) *v = in.next<int32_t>();
    board.next_place = in.next<Vec3>();
    for (BoardPlayer& p : board.players) {
      const auto v = in.next<PackedPlayer>();
      p = {.place = v.place, .step = v.step, .expected = expected_step(v.step, v.facing, v.gait, board.rate), .aim = v.aim, .facing = v.facing, .gait = v.gait, .action = v.action, .clip = v.clip, .row = v.row,
           .played = v.played, .touch = v.touch, .touched = v.touched != 0, .in_net = v.in_net != 0, .work = v.work, .height_cm = v.height_cm, .jump = v.jump};
    }
    for (auto& side : board.arrivals) for (Arrival& a : side) a = in.next<Arrival>();
    outdated(board);   // again where the ball comes later
  }
};
SaveJudgeView next_judge_view(Packed& in, const MatchBoard& board, const SaveSituation& s) {
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  SaveJudgeView v{.board = board, .trial = {.pitch = board.pitch}, .sight = {.place = s.place, .facing = s.facing, .body = s.body, .pitch = board.pitch}};
  v.player = number(), v.last = number(), v.thorough = flag(), v.reaction = number(), v.own_touch_last = flag(), v.claims = flag(), v.steered = flag();
  v.asked_gait = number(), v.lets_come = flag(), v.marks.one_height = number(), v.marks.only_low = flag(), v.marks.only_high = flag(), v.marks.holds_line = flag();
  v.marks_before = v.marks;
  v.sight.may_save = flag(), v.sight.behind_line = number(), v.trial.touch = number(), v.trial.holds_ball = flag(), v.trial.ball_dead = flag();
  v.sight.attack_side = in.next<float>(), v.nearest_way = in.next<float>(), v.trial.pelvis = in.next<float>(), v.looks_at = in.next<Vec3>(), v.met_last = in.next<Vec3>();
  return v;
}
struct SaveJudgeResult {
  int32_t catch_frame, catch_meets, close, settled, other_close;
  SaveClass wanted;
  int32_t parry_frame, scoops, parry_settled, under_threat, punch_frame, punch_settled, beaten, beaten_from, others;
};
void run_save_judge(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveJudgeResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const SavePlan p = judge_saves(call.s, view);
    SaveJudgeResult r{p.catching.frame, p.catching.meets, p.catching.close, p.catching.settled, p.catching.other_close, p.catching.wanted, p.parrying.frame, p.parrying.scoops,
                      p.parrying.settled, p.parrying.under_threat, p.punching.frame, p.punching.settled, p.beaten, p.beaten_from, others_first(call.s, view)};
    Memory(b[1], true)(at, r);
  }
}
// Whether somebody tackles by himself, and whether he may take the ball without; self_tackle_check.py.
struct SelfTackleResult { int32_t does, kind, asked, asked_kind; std::array<int32_t, 3> soonest; int32_t takes; };
void run_self_tackle(Blocks b) {
  Packed in(b[0]);
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  TackleConstants tackling = decode_tackle_constants({b[2].data, b[2].size});
  TrapConstants trapping = decode_trap_constants({b[3].data, b[3].size});
  const PitchMeasures pitch = pitch_measures(b[4]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SelfTackleResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    MatchBoard& board = of.board;
    for (BoardPlayer& p : board.players) p.has_way = flag();
    board.kept.squared = in.next<std::array<float, 22>>(), board.kept.from_ball = in.next<std::array<float, 22>>();
    for (auto& goal : board.kept.goals) goal.from = in.next<std::array<float, 22>>();
    board.last_line = in.next<std::array<float, 2>>();
    if (flag()) {   // other rules than the game's own files give
      tackling.running = number(), tackling.at_most_paces = flag(), tackling.at_second_pace = flag();
      trapping.contested.applies = number();
    }
    const auto player = number(), opponent = number(), reaches = number();
    const SelfTackleSituation s{.board = board, .tackling = tackling, .trapping = trapping, .player = player, .opponent = opponent, .steered = flag(), .may_begin = flag(), .pace = number(), .aggressive = number(),
                                .goes = in.next<Vec3>(), .opponent_goes = in.next<Vec3>(), .opponent_ball_use = number(), .ball_way = in.next<float>(), .side = in.next<float>(),
                                .goalkeepers = in.next<std::array<int32_t, 2>>(), .touch_kind = number(), .touched_by = number(), .since_touch = number(), .had = {number(), number(), number()}, .keeper_holds = flag(),
                                .soonest = in.next<std::array<int32_t, 3>>(), .soonest_trap = number(), .meets = {in.next<Vec3>(), flag()}};
    path.velocity = in.next<Vec3>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    SelfTackleResult r{0, 0, 0, 0, {}, 0};
    for (BoardPlayer& p : board.players) p.gave_up = flag();
    BallHistory history;
    history.touches[0] = {.player = s.touched_by, .frame = board.frame - s.since_touch, .kind = s.touch_kind, .restart = number()};
    history.touches[1].kind = number(), history.touches[1].player = number();
    history.runs = {{{s.had.now, s.had.frames, board.frame}, {s.had.before, 0, number()}}};
    const int32_t winning = number();
    const bool claims = flag();
    path.peak_height = in.next<float>();
    r.takes = may_take_ball({.board = board, .history = history, .tackling = tackling, .trapping = trapping, .player = player, .ball_winning = winning, .soonest = s.soonest_trap,
                             .owner_ball_use = s.opponent_ball_use, .ball_way = s.ball_way, .side = s.side, .keeper_holds = s.keeper_holds, .keeper_claims = claims});
    const BoardPlayer& own = board.players[static_cast<size_t>(player)];
    for (int32_t far = 0; far < 3; ++far) r.soonest[static_cast<size_t>(far)] = soonest_tackle(own.step, own.facing, tackling, board.rate, far);
    const auto t = tackles_by_himself(s, [&](int32_t kind, const Vec3& aim) { return r.asked = aim.x == s.meets.at.x && aim.z == s.meets.at.z, r.asked_kind = kind, reaches != 0; });
    if (t) r.does = 1, r.kind = t->kind;
    Memory(b[1], true)(at, r);
  }
}
// Whether somebody gets out of the way of the ball, a net or a post, and how he begins; dodge_aside_check.py.
struct DodgeAsideResult { int32_t does, row, column, mirrored, clip; float turn; int32_t looks; float look_x, look_z; int32_t frames; Vec3 to, first, last; int32_t spins; float spin_to; int32_t spin_frames, scores; };
void run_dodge_aside(Blocks b) {
  Packed in(b[0]);
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(DodgeAsideResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    MatchBoard& board = of.board;
    board.kept.squared = in.next<std::array<float, 22>>(), board.kept.from_ball = in.next<std::array<float, 22>>();
    const int32_t occasion = number(), player = number();
    const BoardPlayer& own = board.players[static_cast<size_t>(player)];
    AsideSituation s{.board = board, .animation = animation(), .player = player, .behind_line = number(), .steered = flag(), .goalkeeper = number(), .possession = number(), .first = number(), .had_ball = number(),
                     .penalty_taker = number(), .touch = {number(), number(), number(), flag(), number()}};
    s.kmh = in.next<float>(), s.side = in.next<float>(), s.from = {own.place, own.facing, own.step, in.next<float>(), board.rate}, path.velocity = in.next<Vec3>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    DodgeAsideResult r{};
    r.scores = flies_into_goal(path, pitch);
    if (const auto a = occasion == 1 ? lets_ball_pass(s) : occasion == 2 ? stops_at_net(s) : rounds_post(s)) {
      const AsideStart start = start_aside(s, *a);
      r.does = 1, r.row = a->row, r.column = a->column, r.mirrored = a->mirrored, r.clip = a->clip, r.turn = a->turn, r.looks = a->looks_at.has_value();
      if (a->looks_at) r.look_x = a->looks_at->x, r.look_z = a->looks_at->z;
      r.frames = start.glide.frames, r.to = start.glide.to, r.first = start.glide.first, r.last = start.glide.last;
      if (start.spin) r.spins = 1, r.spin_to = start.spin->to, r.spin_frames = start.spin->frames;
    }
    Memory(b[1], true)(at, r);
  }
}
// A player's own form of running and the wide stance; running_form_check.py. The angles in the order of the original's layer.
struct RunningFormResult { std::array<float, 25> angles; int32_t stance; Vec3 hips; float apart; };
void run_running_form(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(RunningFormResult)) {
    RunningForm form;
    FormView view;
    view.clip = in.next<int32_t>(), view.clip_frames = in.next<int32_t>();
    const bool runs = in.next<int32_t>() != 0;
    view.arms_busy = in.next<int32_t>() != 0, form.action = in.next<int32_t>(), form.style = in.next<int32_t>(), view.own.left_footed = in.next<int32_t>() != 0;
    const auto pace = in.next<float>(), facing = in.next<float>();
    if (runs) view.pace = pace;
    const auto step = in.next<Vec3>();
    view.turn = std::fabs(pes::math::turn(facing, pes::math::direction_degrees(step))), view.kmh = std::sqrt(step.x * step.x + step.z * step.z) * view.rate * 3.6f;
    const auto own = in.next<std::array<int32_t, 5>>();
    view.own.trunk_with_ball = static_cast<uint8_t>(own[0]), view.own.arms_with_ball = static_cast<uint8_t>(own[1]), view.own.trunk = static_cast<uint8_t>(own[2]);
    view.own.arms = static_cast<uint8_t>(own[3]), view.own.number = static_cast<uint32_t>(own[4]);
    RunningFormResult r{.angles = in.next<std::array<float, 25>>()};
    pes::anim::Bends& bends = form.bends;
    std::array<float*, 25> angles{};
    angles[0] = &bends.hips_back, angles[3] = &bends.belly_back, angles[6] = &bends.chest_back, angles[23] = &bends.neck_back, angles[24] = &bends.head_back;
    for (size_t arm = 0; arm < 2; ++arm) {
      pes::anim::Bends::Arm& a = bends.arms[arm];
      const std::array<float*, 7> its{&a.hand.turned, &a.hand.ahead, &a.hand.up, &a.closed, &a.turned, &a.ahead, &a.up};
      std::copy(its.begin(), its.end(), angles.begin() + 9 + 7 * static_cast<std::ptrdiff_t>(arm));
    }
    bends.turned = r.angles[1];
    for (size_t n = 0; n < angles.size(); ++n) if (angles[n]) *angles[n] = r.angles[n];
    form.stance.state = in.next<LimbLead::State>(), form.hips = in.next<Vec3>(), form.apart = in.next<float>();
    next_form(form, view, animation().info);
    r.angles[1] = r.angles[4] = r.angles[7] = bends.turned;
    for (size_t n = 0; n < angles.size(); ++n) if (angles[n]) r.angles[n] = *angles[n];
    r.stance = static_cast<int32_t>(form.stance.state), r.hips = form.hips, r.apart = form.apart;
    Memory(b[1], true)(at, r);
  }
}
// Whether something that happens to the ball surprises a player, and how; surprise_check.py.
struct SurpriseResult { int32_t lost, surprised; uint32_t after_trial; int32_t does, row, column, clip, mirrored, kind; uint32_t after; };
void run_surprise(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch{};
  for (size_t at = 0; at < b[1].size; at += sizeof(SurpriseResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    MatchBoard& board = of.board;
    for (BoardPlayer& p : board.players) p.ball_way = p.aim.x;
    board.kept.squared = in.next<std::array<float, 22>>(), board.kept.from_ball = in.next<std::array<float, 22>>();
    BallHistory history;
    for (BallHistory::Run& run : history.runs) run.owner = in.next<int32_t>(), run.frames = in.next<int32_t>();
    for (BallHistory::Touch& touch : history.touches) touch.player = in.next<int32_t>(), touch.frame = in.next<int32_t>(), touch.kind = in.next<int32_t>(), touch.changed = in.next<int32_t>();
    const auto [player, owner, other, reaction] = in.next<std::array<int32_t, 4>>();
    std::array<MoveOpponent, 11> opponents;
    SurpriseSituation s{.board = board, .animation = animation(), .history = history, .player = player, .opponents = opponents, .reaction = reaction};
    for (SurpriseSituation::Other& o : s.others) o.trap = in.next<int32_t>(), o.trick = in.next<int32_t>(), o.aim = in.next<Vec3>();
    const BoardPlayer& own = board.players[static_cast<size_t>(player)];
    s.from = {own.place, own.facing, own.step, in.next<float>(), board.rate}, s.kmh = in.next<float>(), s.ball_way = in.next<float>();
    s.recent_step = in.next<Vec3>(), s.left_foot = in.next<Vec3>(), s.right_foot = in.next<Vec3>();
    for (MoveOpponent& o : opponents) o.player = in.next<int32_t>(), o.distance_squared = in.next<float>();
    path.velocity = in.next<Vec3>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    const auto seed = in.next<uint32_t>();
    SurpriseResult r{};
    MatchRandom random{seed};
    r.lost = just_lost_ball(s), r.surprised = is_surprised(s, owner, random), r.after_trial = random.state;
    random.state = seed;
    if (const auto found = choose_surprise(s, other, random)) r.does = 1, r.row = found->row, r.column = found->column, r.clip = found->clip, r.mirrored = found->mirrored, r.kind = found->kind;
    r.after = random.state;
    Memory(b[1], true)(at, r);
  }
}
struct SaveLaterResult { int32_t catches, catch_frame, beaten, meets, parries, parry_frame, punches, punch_frame; };
void run_save_later(Blocks b) {   // as save_judge, then from where
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveLaterResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const auto from = in.next<SaveFrom>();
    const auto waits = in.next<int32_t>(), last = in.next<int32_t>();
    const LaterCatch c = judge_later_catch(call.s, view, from, waits, last);
    const SaveChance parry = judge_later_parry(call.s, view, from, waits, last), punch = judge_later_punch(call.s, view, from, waits, last);
    SaveLaterResult r{c.can, c.frame, c.beaten, c.can || c.frame > 0 ? c.meets : 0, parry.can, parry.frame, punch.can, punch.frame};
    Memory(b[1], true)(at, r);
  }
}
struct SaveWaysResult {
  struct { int32_t can, frame, beaten; } later;
  struct { int32_t can, frame; } tackle, loose;
  int32_t fast, holds;
  struct { int32_t suits, waits; } timing;
  struct { int32_t can, frame, reach; } snap;
  int32_t sees_off, has_it_there;
};
void run_save_ways(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveWaysResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    SaveDecisionView decision{.board = of.board, .player = view.player};
    const auto number = [&] { return in.next<int32_t>(); };
    decision.may_handle = number() != 0, decision.may_pick_up = number() != 0;
    const auto [waits, last, frame, passes, late] = in.next<std::array<int32_t, 5>>();
    KeeperWays ways(call.s, view, decision, false, nullptr);
    const auto later = ways.later_catch(waits, last, false);
    const auto tackle = ways.tackles(), loose = ways.scoops_loose();
    const auto timing = ways.timing(frame);
    const auto snap = ways.snaps(passes != 0);
    SaveWaysResult r{{later.can, later.frame, later.beaten}, {tackle.can, tackle.frame}, {loose.can, loose.can ? loose.frame : -1}, ways.catches_fast(frame), ways.keeps_hold(frame),
                     {static_cast<int32_t>(timing.suits), timing.waits}, {snap.can, snap.frame, snap.reach}, ways.sees_off(late != 0, frame), ways.has_it_there(late != 0 ? 180.0f : 0.0f)};
    Memory(b[1], true)(at, r);
  }
}
struct SaveLateBlockResult { int32_t can, frame, late_free, close, other_close; Vec3 at; };
void run_save_late_block(Blocks b) {   // given as save_ways
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveLateBlockResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const auto late = judge_late_block(call.s, view, in.next<std::array<int32_t, 7>>()[0] != 0);
    SaveLateBlockResult r{};
    if (late.can) r = {1, late.frame, late.block.late_free, late.close, late.block.other_close, late.block.at};
    Memory(b[1], true)(at, r);
  }
}
struct SaveBlockResult { int32_t blocks, can, frame, close; Vec3 meets; int32_t until, close_now, leaves, stage; Vec3 kept; };
void run_save_block(Blocks b) {   // given as save_ways, then his ability 22, whether somebody gets there first by his look of now and by the one before, and of everybody the ways he goes and is sent; and what he was at
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveBlockResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const bool may_handle = in.next<std::array<int32_t, 7>>()[0] != 0;
    call.s.gk_awareness = in.next<int32_t>();
    const auto now = in.next<Beaten>();
    view.beaten_before = in.next<Beaten>();
    for (BoardPlayer& p : of.board.players) p.way = in.next<float>(), p.sent_way = in.next<float>(), p.gave_up = p.touched && kicks_in_play(p.action);
    const SaveBlock block = place_block(call.s, view);
    SaveWork work{.task = KeeperTask::blocks, .stage = in.next<int32_t>(), .meets = in.next<Vec3>()};
    const SaveRequest asks = ask_for_save(call.s, view, {.task = KeeperTask::blocks}, may_handle, 0, {}, work);
    SaveBlockResult r{judge_block(call.s, view, now, may_handle), block.can, block.frame, block.close, block.meets, asks.order->until, asks.order->close, asks.leaves, work.stage, asks.order->meets};
    Memory(b[1], true)(at, r);
  }
}
struct SaveClearResult {
  int32_t can, ahead, makeshift;
  struct { int32_t kind; float direction; } asked[2];
};
void run_save_clear(Blocks b) {   // given as save_ways, then what a look along the flight said, what he was at, and the answers of the two looks for a kick
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveClearResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const auto number = [&] { return in.next<int32_t>(); };
    SaveDecisionView decision{.board = of.board, .player = view.player};
    decision.may_handle = in.next<std::array<int32_t, 7>>()[0] != 0, decision.steered = view.steered;
    decision.from_ball_squared = of.board.kept.squared[static_cast<size_t>(view.player)];
    const auto beaten = in.next<Beaten>();
    decision.kept_work = number(), decision.meant_for = number(), of.board.players[static_cast<size_t>(view.player)].soon = number(), call.s.special = number() != 0;
    const int32_t last = number();
    const auto answers = in.next<std::array<std::array<int32_t, 2>, 2>>();
    SaveClearResult r{};
    const auto kick = [&](const KickOrder& order) -> std::optional<int32_t> {
      const size_t n = order.dives ? 1 : 0;
      r.asked[n] = {order.action, order.command.direction};
      return answers[n][0] != 0 ? std::optional(answers[n][1]) : std::nullopt;
    };
    const auto clears = judge_clearance(call.s, view, decision, beaten, last, kick);
    r.can = clears.can, r.ahead = clears.can && clears.ahead_of_other, r.makeshift = judge_makeshift(call.s, view, kick);
    Memory(b[1], true)(at, r);
  }
}
struct SaveRequestResult {
  int32_t asks, kind, until, close, other_close, may_hold, low_parry, more_ways, late_free, plain, leaves, stage, waits, began;
  Vec3 meets;
};
struct DiveResult { SaveRequestResult save; int32_t hops_on, walks; Vec3 towards, look_at; int32_t waits_there; float way; };
template <typename Result>
void run_requests(Blocks b) {   // as save_ways, then the decision and what he was at; for a penalty also what the match is at and his dive so far
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Result)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call), next_save_surroundings(in, call);
    BoardCall of(call.ball, pitch);
    of.next(in);
    const SaveJudgeView view = next_judge_view(in, of.board, call.s);
    const bool may_handle = in.next<std::array<int32_t, 7>>()[0] != 0;
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    KeeperDecision d{.task = static_cast<KeeperTask>(number())};
    d.frame = number(), d.close = flag(), d.other_close = flag(), d.loose = flag(), d.beaten = flag(), d.beaten_from = number(), d.caught_fast = flag();
    SaveWork work{.task = d.task, .stage = number()};
    work.waits = number(), work.began = number(), work.may_hold = flag();
    const int32_t last_touch = number();
    work.meets = in.next<Vec3>();
    d.late.late_free = flag(), d.late.other_close = flag(), d.late.at = in.next<Vec3>();
    PenaltyDive dive;
    if constexpr (std::is_same_v<Result, DiveResult>) {
      of.board.phase = number(), of.board.restart.kind = number(), of.board.staged = flag(), dive.chipped = flag(), work.waits_there = flag();
      work.way = in.next<float>(), dive.towards = in.next<Vec3>();
    }
    const SaveRequest got = ask_for_save(call.s, view, d, may_handle, last_touch, dive, work);
    const SaveOrder o = got.order.value_or(SaveOrder{});
    SaveRequestResult r{got.order.has_value(), static_cast<int32_t>(o.kind), o.until, o.close, o.other_close, o.may_hold, o.low_parry, o.more_ways, o.late_free, o.plain, got.leaves, work.stage, work.waits,
                        work.began, work.meets};
    if constexpr (std::is_same_v<Result, DiveResult>) {
      const SaveRequest::Walk walk = got.walks.value_or(SaveRequest::Walk{});
      DiveResult dives{r, got.hops_on, got.walks.has_value(), walk.towards, walk.look_at, work.waits_there, work.way};
      Memory(b[1], true)(at, dives);
    } else {
      Memory(b[1], true)(at, r);
    }
  }
}
void run_save_request(Blocks b) { run_requests<SaveRequestResult>(b); }
void run_penalty_dive(Blocks b) { run_requests<DiveResult>(b); }
// The answers that save_decision_check.py has made up, in its order.
class MadeUpWays final : public SaveWays {
 public:
  static constexpr int32_t kTable = 8;
  int32_t last_ = -1, thorough_ = 0;   // of the look
  float asked_there_ = -1;             // of the way to where he guessed
  bool planned_ = false;
  explicit MadeUpWays(Packed& in, bool planned) : planned_(planned) {
    const auto number = [&] { return in.next<int32_t>(); };
    plan_.catching.frame = number(), plan_.catching.meets = number(), plan_.catching.close = number() != 0, plan_.catching.settled = number() != 0, plan_.catching.other_close = number() != 0;
    plan_.parrying.frame = number(), plan_.parrying.scoops = number() != 0, plan_.parrying.settled = number() != 0, plan_.parrying.under_threat = number() != 0;
    plan_.punching.frame = number(), plan_.punching.settled = number() != 0, plan_.beaten = number() != 0, plan_.beaten_from = number();
    for (Snap& a : snap_) a.can = number() != 0, a.frame = number(), a.reach = number();
    for (Way* w : {&loose_, &tackle_, static_cast<Way*>(&late_)}) w->can = number() != 0, w->frame = number();
    late_.close = number() != 0, late_.block.late_free = number() != 0, late_.block.other_close = number() != 0, late_.block.at = in.next<Vec3>();
    blocks_ = number() != 0, picks_up_ = number() != 0;
    for (int32_t& v : numbers_) v = number();
  }
  const SavePlan& plan(int32_t last, bool thorough) override {
    if (!planned_) planned_ = true, last_ = last, thorough_ = thorough;
    return plan_;
  }
  bool planned() const override { return planned_; }
  Later later_catch(int32_t waits, int32_t, bool) override { const int32_t* a = at(5 * kTable + 1 + 3 * (waits % kTable)); return {{a[0] != 0, a[1]}, a[2] != 0}; }
  bool catches_fast(int32_t frame) override { return *at(8 * kTable + 1 + frame % kTable) != 0; }
  bool keeps_hold(int32_t frame) override { return *at(9 * kTable + 1 + frame % kTable) != 0; }
  Timing timing(int32_t frame) override { const int32_t* a = at(10 * kTable + 1 + 2 * (frame % kTable)); return {static_cast<KeeperTask>(a[0]), a[1]}; }
  Snap snaps(bool passes) override { return snap_[passes]; }
  Way scoops_loose() override { return loose_; }
  Way tackles() override { return tackle_; }
  bool blocks() override { return blocks_; }
  Late blocks_late() override { return late_; }
  Clearance clears(int32_t last) override { const int32_t* a = at(2 * (last % kTable)); return {a[0] != 0, a[1] != 0}; }
  bool makeshift(int32_t last) override { return *at(2 * kTable + last % kTable) != 0; }
  bool sees_off(bool late, int32_t frame) override { return *at((late ? 4 : 3) * kTable + frame % kTable) != 0; }
  bool picks_up() override { return picks_up_; }
  bool has_it_there(float way) override { return asked_there_ = way, *at(5 * kTable) != 0; }

 private:
  SavePlan plan_;
  std::array<Snap, 2> snap_;       // without and with a ball that goes past the goal
  Way loose_, tackle_;
  Late late_;
  bool blocks_ = false, picks_up_ = false;
  std::array<int32_t, 12 * kTable + 1> numbers_{};
  const int32_t* at(int32_t i) const { return &numbers_[static_cast<size_t>(i)]; }
};
struct SaveDecisionResult {
  int32_t task, frame, close, other_close, loose, hurried, beaten, beaten_from, first, third, slows, caught_fast, weighed, last, thorough;
  Vec3 at;
};
struct KeeperPenaltyResult { SaveDecisionResult decides; PenaltyGuess guess; uint32_t random; float asked_there; };
// `penalty`: with what else he has to know at one, after the answers.
void run_decisions(Blocks b, bool penalty) {
  Packed in(b[0]);
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += penalty ? sizeof(KeeperPenaltyResult) : sizeof(SaveDecisionResult)) {
    KeeperDecision d;
    d.task = static_cast<KeeperTask>(number()), d.frame = number(), d.close = flag(), d.other_close = flag(), d.loose = flag(), d.hurried = flag(), d.beaten = flag(), d.beaten_from = number();
    d.late.late_free = flag(), d.late.other_close = flag(), d.slows = number(), d.caught_fast = flag(), d.weighed = flag();
    BallPath path;
    MatchBoard board{.ball = path, .pitch = pitch};
    SaveDecisionView v{.board = board};
    v.asked_action = number(), v.reaction = number(), v.may_handle = flag(), v.may_pick_up = flag(), v.user = flag(), v.steered = flag(), v.bound = flag(), v.lets_come = flag();
    board.owner = number(), board.next = number(), board.phase = number();
    const bool planned = flag();
    number();
    v.own_kmh = in.next<float>(), v.from_ball_squared = in.next<float>();
    BoardPlayer& he = board.players[0];
    he.place = in.next<Vec3>(), he.step = in.next<Vec3>(), he.aim = in.next<Vec3>(), path.velocity = in.next<Vec3>(), he.clip = number(), he.work = number();
    for (BoardPlayer& p : board.players) p.action = number(), p.played = number(), p.touch = number();
    for (auto& side : board.arrivals) for (Arrival& a : side) a = in.next<Arrival>();
    MadeUpWays ways(in, planned);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 80 ? in.next<Vec3>() : path.points[79].position;
    KeeperPenaltyResult p{};
    if (penalty) {
      KeeperMindView mind{.asks = v, .touch = {}};
      mind.touch.kind = number(), mind.touch.frame = number(), mind.touch.restart = number(), board.frame = number(), board.restart.taker = number();
      const bool helped = flag();
      MatchRandom random{in.next<uint32_t>()};
      p.guess = in.next<PenaltyGuess>();
      decide_at_penalty(mind, helped, ways, p.guess, random, d);
      p.random = random.state, p.asked_there = ways.asked_there_;
    } else {
      decide_save(v, ways, d);
    }
    SaveDecisionResult r{static_cast<int32_t>(d.task), d.frame, d.close, d.other_close, d.loose, d.hurried, d.beaten, d.beaten_from, d.late.late_free, d.late.other_close, d.slows, d.caught_fast, d.weighed, ways.last_, ways.thorough_, d.late.at};
    if (penalty) p.decides = r, Memory(b[1], true)(at, p);
    else Memory(b[1], true)(at, r);
  }
}
void run_save_decision(Blocks b) { run_decisions(b, false); }
void run_keeper_penalty(Blocks b) { run_decisions(b, true); }
struct KeeperMindResult {
  int32_t task, beaten, beaten_from, begun, one_height, only_low, only_high, holds_line, comes_out, chosen, planned, came, penalties;
  float waits;
};
class MadeUpPlans final : public KeeperPlans {
 public:
  std::array<int32_t, 2> tasks{};            // of `choose`, the first and the second time; -1 leaves the task as it is
  int32_t comes = -1, penalty = -1, chosen = 0, planned = 0, came = 0, penalties = 0;
  bool out = false, others = false;
  float waits = 0;
  static void set(KeeperDecision& d, int32_t task) { if (task >= 0) d.task = static_cast<KeeperTask>(task); }
  void choose(KeeperDecision& d) override { set(d, tasks[chosen++ != 0]); }
  bool others_first() override { return others; }
  void plan_run(SavingRun& run) override { ++planned, run.waits = waits; }
  void comes_out(KeeperDecision& d, KeeperMemory& m) override { ++came, set(d, comes), m.comes_out = out; }
  void at_penalty(KeeperDecision& d) override { ++penalties, set(d, penalty); }
};
// A made-up frame of a goalkeeper, as keeper_mind_check.py writes it.
struct MindCall {
  explicit MindCall(const PitchMeasures& pitch) : board{.ball = path, .pitch = pitch} {}
  MindCall(const MindCall&) = delete;
  BallPath path;
  MatchBoard board;
  SaveDecisionView asks{.board = board};
  KeeperMindView v{.asks = asks, .touch = {}};
  KeeperMemory m;
  MadeUpPlans plans;

  void next(Packed& in) {
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    asks.steered = flag(), asks.bound = flag(), asks.reaction = number(), asks.may_handle = flag();
    board.phase = number(), board.frame = number(), board.owner = number(), board.next = number();
    v.touch.kind = number(), v.touch.side = number(), v.touch.frame = number(), v.touch.restart = number(), v.touch.meant_for = number(), v.touch.marks = in.next<uint32_t>(), v.touch.his = flag();
    v.stands = number(), v.restarts = number(), v.taker = number(), v.no_steps = flag(), v.comes_at_once = flag(), v.busy = flag(), v.keeps_goal = flag(), v.gk_awareness = number();
    m.run.begun = flag(), m.one_height = number(), m.comes_out = flag(), path.bounces.frames[0] = number();
    board.next_place = in.next<Vec3>(), v.touch.place = in.next<Vec3>(), v.trunk_facing = in.next<float>(), v.attack_side = in.next<float>(), asks.from_ball_squared = in.next<float>();
    board.arrivals[1][0] = {14, in.next<float>()}, m.run.waits = in.next<float>(), board.players[0].meets_ball = in.next<Vec3>(), path.velocity = in.next<Vec3>();
    for (int32_t& task : plans.tasks) task = number();
    plans.comes = number(), plans.penalty = number(), plans.out = flag(), plans.others = flag();
    plans.waits = in.next<float>();
    for (BoardPlayer& p : board.players) p.place = in.next<Vec3>(), p.aim = in.next<Vec3>(), p.facing = in.next<float>(), p.action = number(), p.played = number(), p.touch = number(), p.height_cm = number(), p.work = number();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(board);
  }
};
void run_keeper_mind(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperMindResult)) {
    MindCall c(pitch);
    c.next(in);
    const KeeperMemory& m = c.m;
    const MadeUpPlans& plans = c.plans;
    KeeperDecision d;
    d.beaten = true, d.beaten_from = 7;
    decide_keeper(c.v, c.plans, c.m, d);
    KeeperMindResult r{static_cast<int32_t>(d.task), d.beaten, d.beaten_from, m.run.begun, m.one_height, m.only_low, m.only_high, m.holds_line, m.comes_out, plans.chosen, plans.planned, plans.came, plans.penalties, m.run.waits};
    Memory(b[1], true)(at, r);
  }
}
struct WayPlanResult { Vec3 stops; std::array<std::byte, sizeof(WayPlan) - sizeof(float)> way; Vec3 next; WayPoints points; };   // without WayPlan::arrives_by
void run_way_plan(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(WayPlanResult)) {
    WayPlan way = in.way();
    PlayerMovement motion;
    motion.position = in.next<Vec3>(), motion.facing = in.next<float>(), motion.state = static_cast<MoveState>(in.next<int32_t>());
    motion.memory.stop_way = in.next<float>(), motion.memory.time = in.next<float>(), motion.memory.limit = in.next<float>();
    PlayerBody body;
    body.steps[static_cast<size_t>(body.step)] = in.next<Vec3>();
    const Vec3 step = in.next<Vec3>();
    const auto gait = in.next<int32_t>();
    WayWalker he{.place = motion.position, .action = in.next<int32_t>(), .before = in.next<int32_t>(), .work = in.next<int32_t>(), .style = in.next<int32_t>(), .asked = in.next<int32_t>(), .rate = 54.0f};
    he.expected = expected_step(step, motion.facing, gait, he.rate);
    WayWish wish = in.next_without<WayWish>(sizeof(float));
    WayPlanResult r;
    r.stops = he.stops = stop_offset(motion, body, way, he.expected, he.action, he.rate);
    plan_way(way, he, wish);
    std::memcpy(r.way.data(), &way, r.way.size()), r.next = next_point(way), r.points = way_points(way);
    Memory(b[1], true)(at, r);
  }
}
struct KeeperPlaceResult { PlaceMemory m; Vec3 target, look_at; int32_t pace, action, corners; std::array<Vec3, 3> corner; Vec3 asked; int32_t bearing, saving, alone; uint32_t random; };
void run_keeper_place(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  struct Runs : KeeperRuns {
    float frames = 0;
    Vec3 asked;
    float frames_to(const Vec3& place) override { return asked = place, frames; }
  };
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperPlaceResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    for (BoardPlayer& p : of.board.players) p.looks_at = in.next<Vec3>(), p.limb = number(), p.ball_way = in.next<float>(), p.kmh = in.next<float>(), p.way = in.next<float>();
    for (const auto& side : of.board.arrivals) for (const Arrival& a : side) if (is_player(a.player)) of.board.players[static_cast<size_t>(a.player)].soon = static_cast<int32_t>(a.frames);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>();
    KeeperPlaceView v{.board = of.board, .touch = {}};
    v.player = number(), v.attack_side = in.next<float>(), v.gk_awareness = number(), v.goes_out = flag(), v.stays_near = flag(), v.side_has = flag(), v.side_frames = number(), v.phase_frames = number();
    for (bool& p : v.plays) p = flag();
    for (bool& p : v.in_field) p = flag();
    v.last_line = in.next<float>(), v.defence_line = in.next<float>(), v.alone = flag();
    outdated(of.board, v.plays);
    v.touch.kind = number(), v.touch.side = number(), v.touch.frame = number(), v.touch.place = in.next<Vec3>(), v.touch.his = flag();
    v.beaten = flag(), v.beaten_from = number(), v.other_way = flag(), v.looks_at = in.next<Vec3>(), v.style = number(), v.stops = in.next<Vec3>(), v.work = number(), v.work_before = number(), v.hands = flag(), v.held = flag();
    v.way = in.way();
    const NextPlay next{.place = of.board.next_place, .player = number()};
    const Vec3 dribble = in.next<Vec3>();
    Runs runs;
    runs.frames = in.next<float>();
    MatchRandom random{in.next<uint32_t>()};
    PlaceMemory m = in.next<PlaceMemory>();
    of.board.staged = flag(), of.board.restart.kind = number(), of.board.restart.side = number(), of.board.restart.taker = number(), v.touch.restart = number();
    const KeeperPlaceOrder o = keep_place(v, runs, m, random);
    KeeperPlaceResult r{m, o.target, o.look_at, o.pace, o.action, o.corners, o.corner, runs.asked, keeper_bearing(v, o.target), keeper_bearing(v, o.target, true), left_alone(v, next, dribble), random.state};
    Memory(b[1], true)(at, r);
  }
}
struct KeeperOutResult { int32_t task, comes_out, rival, weighed; };
void run_keeper_out(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperOutResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    for (BoardPlayer& p : of.board.players) p.soon = number(), p.meets_in = number(), p.meets_ball = in.next<Vec3>(), p.newest_meeting = in.next<Vec3>(), p.ball_way = in.next<float>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>(), path.drops.frames[0] = number();
    for (int32_t& frame : path.bounces.frames) frame = number();
    SaveDecisionView asks{.board = of.board};
    KeeperMindView mind{.asks = asks, .touch = {}};
    BallHistory history;
    NextPlay next{.place = of.board.next_place};
    KeeperOutView v{.mind = mind, .history = history, .next = next};
    asks.player = number(), asks.steered = flag(), asks.may_handle = flag(), mind.attack_side = in.next<float>(), mind.gk_awareness = number();
    v.goes_out = flag(), v.stays_near = flag(), v.alone = flag(), v.helped = flag(), v.level = number(), v.phase_frames = number();
    mind.touch.kind = number(), mind.touch.side = number(), mind.touch.frame = number(), mind.touch.restart = number(), mind.touch.meant_for = number(), mind.touch.marks = in.next<uint32_t>(), mind.touch.place = in.next<Vec3>();
    for (size_t i = 0; i < 2; ++i) history.touches[i].player = number();
    next.player = number();
    KeeperDecision d;
    KeeperMemory m;
    d.task = static_cast<KeeperTask>(number()), m.comes_out = number(), m.rival = number(), d.beaten = number(), d.beaten_from = number();
    leaves_for_ball(v, d, m);
    KeeperOutResult r{static_cast<int32_t>(d.task), m.comes_out, m.rival, d.weighed};
    Memory(b[1], true)(at, r);
  }
}

struct KeeperPressResult {
  KeeperPressMemory m;
  Vec3 target, look_at;
  int32_t pace, action, corners;
  std::array<Vec3, 3> corner;
  int32_t early_turn, lets_come;
};
void run_keeper_press(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  struct Made : KeeperQuestions {
    Vec3 place;
    float per_metre = 0;
    int32_t least = 0, others = 0;
    int32_t frames_to(const Vec3& to, int32_t pace, bool stops, bool looks_elsewhere) override {
      const double x = to.x - static_cast<double>(place.x), z = to.z - static_cast<double>(place.z);
      return least + static_cast<int32_t>(std::sqrt(x * x + z * z) * per_metre * (6 - pace)) + 5 * stops + 3 * looks_elsewhere;
    }
    bool others_first() override { return others != 0; }
  };
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperPressResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    for (BoardPlayer& p : of.board.players) p.soon = number(), p.meets_ball = in.next<Vec3>(), p.ball_way = in.next<float>(), p.kmh = in.next<float>(), p.glides = number();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>(), path.drops.frames[0] = number();
    for (int32_t& frame : path.bounces.frames) frame = number();
    KeeperPlaceView place{.board = of.board, .touch = {}};
    KeeperPressView v{.place = place};
    place.player = number(), place.attack_side = in.next<float>(), place.alone = flag(), place.beaten = flag(), place.beaten_from = number(), place.other_way = flag(), place.looks_at = in.next<Vec3>();
    place.stops = in.next<Vec3>(), place.way = in.way();
    v.meets = in.next<Vec3>(), v.steered = flag(), v.comes_at_once = flag(), v.may_handle = flag(), v.reaction = number(), v.first_exit = number();
    Made made;
    made.place = of.board.players[static_cast<size_t>(place.player)].place, made.per_metre = in.next<float>(), made.least = number(), made.others = number();
    KeeperPressMemory m = in.next<KeeperPressMemory>();
    const KeeperPressOrder o = press_ball(v, made, m);
    KeeperPressResult r{m, o.target, o.look_at, o.pace, o.action, o.corners, o.corner, o.early_turn, o.lets_come};
    Memory(b[1], true)(at, r);
  }
}
struct KeeperRunResult {
  int32_t lets_past;
  Vec3 target;
  int32_t pace, action;
  Vec3 look_at;
  int32_t eases, high;
  SavingRun run;
  int32_t asked, judged;
  SaveFrom from;
  int32_t waits, last;
};
// A made-up situation of a goalkeeper in a saving run, as keeper_run_check.py writes it: the run with the plan of the frame before, then the plan.
void run_keeper_run(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  struct Made : KeeperRunQuestions {
    Vec3 place;
    float per_metre = 0;
    int32_t least = 0, others = 0, settled = 0, now = 0, can = 0, beaten = 0, meets = 0;   // `can`: a bit for each
    std::array<int32_t, 3> frame{};
    KeeperRunResult r{};
    int32_t frames_to(const Vec3& to, int32_t pace, bool stops, bool looks_elsewhere) override {
      const double x = to.x - static_cast<double>(place.x), z = to.z - static_cast<double>(place.z), far = std::sqrt(x * x + z * z);
      ++r.asked;
      return far > 45.0 ? 0 : least + static_cast<int32_t>(far * per_metre * (6 - pace)) + 5 * stops + 3 * looks_elsewhere;
    }
    bool others_first() override { return others != 0; }
    SavePlan::Catch catches_now(int32_t last) override { r.judged |= 8, r.last = last; return {{.frame = now, .settled = settled != 0}}; }
    SaveChance judge(const SaveFrom& from, int32_t waits, int32_t last, int32_t which) { r.judged |= 1 << which, r.from = from, r.waits = waits, r.last = last; return {(can >> which & 1) != 0, frame[static_cast<size_t>(which)]}; }
    LaterCatch catches(const SaveFrom& from, int32_t waits, int32_t last) override { return {judge(from, waits, last, 0), beaten != 0, meets}; }
    SaveChance punches(const SaveFrom& from, int32_t waits, int32_t last) override { return judge(from, waits, last, 1); }
    SaveChance parries(const SaveFrom& from, int32_t waits, int32_t last) override { return judge(from, waits, last, 2); }
  };
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperRunResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 160 ? in.next<Vec3>() : path.points[159].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>();
    BoardPlayer& he = of.board.players[0];
    KeeperRunView v{.board = of.board, .touch = {}};
    v.attack_side = in.next<float>(), v.way.corners = 1, v.way.pace = number(), v.way.end = he.aim, v.looks_at = in.next<Vec3>(), v.meets = in.next<Vec3>(), v.soon = number(), he.meets_ball = in.next<Vec3>();
    v.touch.kind = number(), v.touch.frame = number(), v.touch.restart = number(), v.dips = number() != 0, v.no_steps = number() != 0;
    SavingRun run = in.next<SavingRun>();
    Made made;
    made.place = he.place, made.r.lets_past = number();
    made.per_metre = in.next<float>(), made.least = number(), made.others = number(), made.settled = number(), made.now = number(), made.can = number(), made.beaten = number(), made.meets = number();
    for (int32_t& f : made.frame) f = number();
    const KeeperPlaceOrder o = saving_run(v, run, made.r.lets_past);
    plan_saving_run(v, made, run);
    KeeperRunResult& r = made.r;
    r.target = o.target, r.pace = o.pace, r.action = o.action, r.look_at = o.look_at, r.eases = run_eases_off(he.place, o.target), r.high = stays_high(of.board, 0), r.run = run;
    Memory(b[1], true)(at, r);
  }
}
struct KeeperWorkResult { int32_t thinks, work; };
void run_keeper_work(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(KeeperWorkResult)) {
    MindCall c(pitch);
    c.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    KeeperWorkView v{.mind = c.v};
    v.tactics = static_cast<KeeperTask>(number());
    const auto decided = static_cast<KeeperTask>(number());
    v.thinks_always = flag(), v.wakes = flag(), v.watchful = flag(), v.claims = flag(), v.throw_over = flag(), v.holds_ball = flag(), v.thought_before = flag();
    BoardPlayer& he = c.board.players[0];
    he.clip = number(), he.gait = number();
    c.board.arrivals[0][0] = {0, in.next<float>()}, he.step = in.next<Vec3>(), he.expected = expected_step(he.step, he.facing, he.gait, c.board.rate);
    KeeperWorkResult r{keeper_thinks(v, c.m), static_cast<int32_t>(keeper_work(v, decided))};
    Memory(b[1], true)(at, r);
  }
}
void run_reaction_time(Blocks b) {   // of the goalkeeper and the ten others of side 0
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  const SaveConstants constants = decode_save_constants({b[3].data, b[3].size});
  constexpr uint32_t kOtherMarks = 1u << 13 | 1u << 14 | 1u << 15 | 1u << 17;
  for (size_t at = 0; at < b[1].size; at += 11 * sizeof(int32_t)) {
    MindCall c(pitch);
    c.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    BallHistory history;
    for (BallHistory::Touch& touch : history.touches) touch.kind = number(), touch.player = number(), touch.frame = number();
    history.touches[0].restart = c.v.touch.restart, history.side = number();
    ReactionScene scene{.board = c.board, .history = history, .constants = constants, .attack_side = {c.v.attack_side, -c.v.attack_side}};
    scene.level[0] = number(), scene.first[1] = number(), scene.plays_next = number(), scene.high = flag(), scene.cross = flag(), scene.ball_placed = flag(), scene.helped[0] = flag(), scene.expects_cross[0] = flag(), scene.expects_through_pass[0] = flag();
    c.path.drops.frames[0] = number(), c.path.bounced = flag(), c.path.note.deviation.off_centre = in.next<float>(), scene.ball_before = in.next<Vec3>();
    const int32_t user = number();
    scene.receiver = number();
    for (size_t p = 0; p < c.board.players.size(); ++p) {
      BoardPlayer& he = c.board.players[p];
      he.gait = number(), he.row = number(), he.touched = flag();
      scene.at_ball[p] = {.trap = number(), .touches_now = flag(), .turns_to = in.next<float>(), .leaves_to = in.next<float>()};
      he.step = in.next<Vec3>(), he.meets_ball = in.next<Vec3>(), he.expected = expected_step(he.step, he.facing, he.gait, c.board.rate);
    }
    std::array<int32_t, 11> left;
    const int32_t set_on = number();
    for (int32_t p = 0; p < 11; ++p) {
      ReactionView v{.player = p, .left = number(), .goalkeeper = p == 0, .user = p == user, .dips = p == 0 && c.v.touch.kind == 5 && (shot_dips(c.v) || (c.v.touch.marks & kOtherMarks) != 0)};
      v.offensive_awareness = number(), v.defensive_awareness = number(), v.gk_awareness = number(), v.waited = number(), v.follows = number(), v.intercepts = flag(), v.shuts_out = number(), v.set_on = set_on;
      left[static_cast<size_t>(p)] = next_reaction(scene, v);
    }
    Memory(b[1], true)(at, left);
  }
}
struct HandsLawResult { int32_t let_go, handles, picks_up; };
void run_hands_law(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(HandsLawResult)) {
    const auto number = [&] { return in.next<int32_t>(); };
    BallHistory history;
    for (BallHistory::Touch& touch : history.touches) touch.kind = number(), touch.player = number(), touch.part = number();
    HandsLaw s{.pitch = pitch, .history = history};
    HandsAllowed allowed;
    s.keeper = number(), s.phase = number(), s.no_steps = number() != 0, allowed.let_go = number(), allowed.handles = number(), allowed.picks_up = number();
    s.attack_side = in.next<float>(), s.place.x = in.next<float>(), s.ball = in.next<Vec3>();
    judge_hands(allowed, s);
    HandsLawResult r{allowed.let_go, allowed.handles, allowed.picks_up};
    Memory(b[1], true)(at, r);
  }
}
struct SaveFlagsResult { uint32_t low, high; float facing, turn; };
void run_save_flags(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveFlagsResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call);
    const auto wanted = in.next<SaveClass>();
    SaveLook look;
    look.from_flight = in.next<float>(), look.ball_kmh = in.next<float>(), look.aside_kmh = in.next<float>(), look.place = in.next<Vec3>();
    const auto marks = in.next<int32_t>();
    look.runs_out = (marks & 1) != 0;
    const uint64_t flags = save_flags(call.s, wanted, look);
    const SaveTurn turn = save_turn(call.s, look.place, flags, (marks & 2) != 0);
    SaveFlagsResult r{static_cast<uint32_t>(flags), static_cast<uint32_t>(flags >> 32), turn.facing, turn.turn};
    Memory(b[1], true)(at, r);
  }
}
struct SaveRulesResult { int32_t height, reach, depth, left, manner; SaveClass settled; uint32_t low, high; };
void run_save_rules(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveRulesResult)) {
    KeeperCall call;
    call.constants = decode_save_constants({b[2].data, b[2].size});
    next_save_situation(in, call);
    SaveChoice c;
    c.wanted = in.next<SaveClass>(), c.manner = in.next<int32_t>(), c.clip = in.next<int32_t>();
    c.flags = in.next<uint32_t>(), c.flags |= static_cast<uint64_t>(in.next<uint32_t>()) << 32;
    const auto free_and_now = in.next<int32_t>();
    call.s.late_free = (free_and_now & 1) != 0, call.s.now = free_and_now >> 1, call.s.reflexes = in.next<int32_t>();
    c.from_flight = in.next<float>(), c.turn = in.next<float>();
    for (Vec3* v : {&c.target, &c.ball_from_start, &c.ball_turned}) *v = in.next<Vec3>();
    const auto ball = in.next<Vec3>();
    const auto kmh = in.next<float>();
    SaveRulesResult r{save_height(ball.y, call.s.body), save_reach(call.s.kind, std::fabs(ball.x), call.s.body, has(c.flags, SaveFlag::slow_aside), has(c.flags, SaveFlag::late_block)),
                      save_depth(call.s.kind, ball.z, c.wanted.height, kmh, call.s.body, c.flags), save_to_left(call.s, c, ball), save_manner(call.s, c.wanted, kmh, c.flags), c.wanted, 0, 0};
    settle_class(call.s, ball, r.settled, c.flags);
    r.low = static_cast<uint32_t>(c.flags), r.high = static_cast<uint32_t>(c.flags >> 32);
    Memory(b[1], true)(at, r);
  }
}
// How far his hips go down in a save; save_check.py crouch.
struct SaveCrouchResult { int32_t stance, of_save; SaveCrouch crouch; float hips; };
void run_save_crouch(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveCrouchResult)) {
    const bool starts = in.next<int32_t>() != 0;
    SaveClass wanted;
    wanted.reach = in.next<int32_t>(), wanted.height = in.next<int32_t>(), wanted.depth = in.next<int32_t>();
    const auto clip = in.next<int32_t>(), touch = in.next<int32_t>(), whole = in.next<int32_t>(), since = in.next<int32_t>();
    RunningForm form;
    form.stance.state = in.next<LimbLead::State>();
    SaveCrouchResult r{.crouch = in.next<SaveCrouch>()};
    form.hips.y = in.next<float>(), form.of_save = in.next<int32_t>();
    if (starts) begin_crouch(r.crouch, wanted, clip, whole / 6 + whole - since - touch);
    go_on(r.crouch), crouch_in_save(form, r.crouch.share > 0 ? std::optional(r.crouch.height) : std::nullopt, 54.0f);
    r.stance = static_cast<int32_t>(form.stance.state), r.of_save = form.of_save, r.hips = form.hips.y;
    Memory(b[1], true)(at, r);
  }
}
struct SaveHandsResult { int32_t leads, begun, as_in_clip, at_chest; float fade, share, change, most; std::array<Vec3, 2> targets; std::array<float, 2> weights; };
void run_save_hands(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveHandsResult)) {
    KeeperCall call;
    next_save_situation(in, call);
    const SaveSituation& of = call.s;
    const auto number = [&] { return in.next<int32_t>(); };
    RecoilSituation save{.kind = of.kind, .clip = number()};
    HandsSituation s{.save = save, .ball = of.ball, .mirrored = number() != 0, .place = of.place, .facing = of.facing, .meets = of.meets};
    save.wanted = in.next<SaveClass>(), save.manner = number();
    s.step = number(), s.since = number(), s.until = number(), s.planned = number(), s.touched = number() != 0, s.arms_way = in.next<SaveRecoil::Arms>(), s.aimed_anew = number() != 0;
    SaveHands h;
    h.begun = number(), h.as_in_clip = number(), h.at_chest = number(), h.share = in.next<float>(), h.change = in.next<float>(), h.most = in.next<float>(), h.misjudged = in.next<float>();
    const pes::anim::Touch touch = animation().info.touches.at(save.clip);
    save.part = s.mirrored ? pes::anim::mirrored_part(touch.part) : touch.part, save.late_block = of.late_block, save.size = of.body, save.rate = of.rate;
    s.touch = static_cast<float>(touch.frame) / 30.0f, save.to_touch = s.touch - in.next<float>();
    save.ball_kmh = kmh_from(pes::math::length(of.ball.step(0, of.rate)), of.rate);
    for (Vec3* v : {&s.hands_then, &s.hands[0], &s.hands[1], &s.chest}) *v = in.next<Vec3>();
    const auto palms = in.next<std::array<float, 4>>();
    const auto holds = in.next<std::array<Vec3, 2>>();
    if (const size_t right = save.part >= 16; (save.part >= 12 && save.part <= 14) || (right && save.part <= 18)) s.palm_above = palms[right], s.holds = holds[right];
    begin_hands(h, s);
    const HandsOrder order = lead_hands(h, s);
    SaveHandsResult r{order.leads[0], h.begun, h.as_in_clip, h.at_chest, order.fade, h.share, h.change, h.most, {}, {}};
    if (order.leads[0]) r.targets = order.targets, r.weights = order.weights;
    Memory(b[1], true)(at, r);
  }
}
struct SaveKickResult {
  int32_t kind;
  KickMethod method;
  int32_t has_roll, has_side_spin, real_only, bounce_frames, bounces, drop_frames;
  SaveWay way;
  Vec3 aim, velocity;
  float roll, side_spin, deflection, spin_transfer;
  std::array<float, 3> lob;
};
void run_save_kick(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveKickResult)) {
    BallPath ball{};
    BallWorld world;
    PitchMeasures pitch;
    SaveKickSituation s{.animation = animation(), .ball = ball, .world = world, .pitch = pitch};
    const auto number = [&] { return in.next<int32_t>(); };
    const auto real = [&] { return in.next<float>(); };
    s.kind = static_cast<SaveKind>(number()), s.clip = number(), s.mirrored = number() != 0, s.part = number(), s.wanted = in.next<SaveClass>(), s.drawn = number() != 0;
    s.catching = number(), s.clearing = number();
    const int32_t gait = number();
    number();
    s.size = real(), s.clip_seconds = real(), s.place = in.next<Vec3>(), s.step = in.next<Vec3>(), s.facing = real(), s.palms = in.next<std::array<Vec3, 2>>();
    s.seen_place = in.next<Vec3>();
    const Vec3 step = in.next<Vec3>();
    s.seen_facing = real(), s.looks_at = in.next<Vec3>(), s.to_own_goal = real(), s.to_other_goal = real(), s.opponent_squared = real();
    s.body_normal = in.next<Vec3>(), s.body_velocity = in.next<Vec3>();
    pitch.goal.line = real(), pitch.goal.half_width = real(), pitch.goal.height = real(), s.rate = world.steps_per_second = real();
    s.expected_step = expected_step(step, s.seen_facing, gait, s.rate);
    ball.velocity = in.next<Vec3>(), ball.drops.position[0] = in.next<Vec3>();
    for (size_t n = 0; n < 10; ++n) s.others[n].plays = real() != 0.0f, s.others[n].place = in.next<Vec3>();
    for (size_t n = 0; n < 80; ++n) ball.points[n].position = in.next<Vec3>();
    std::fill(ball.points.begin() + 80, ball.points.end(), ball.points[79]);

    const KickRecord k = save_kick(s);
    SaveWay way;
    if (s.kind != SaveKind::snaps_under) way = way_of_save(s), way.side = s.facing + (s.mirrored ? -1.0f : 1.0f) * way.side;
    SaveKickResult r{k.kind, k.method, k.has_roll, k.has_side_spin, k.contact.real_kick_only, k.method == KickMethod::BounceInTime ? k.bounce_frames : 0,
                                          k.method == KickMethod::BounceInTime ? k.bounces : 0, k.drop_frames, way, k.method == KickMethod::Given ? Vec3{} : k.note.aim, k.given_velocity, k.roll, k.side_spin,
                                          k.contact.deflection, k.contact.spin_transfer, {k.lob_peak, k.lob_least_speed, k.lob_most_speed}};
    Memory(b[1], true)(at, r);
  }
}
struct SaveTouchResult { uint32_t through, takes; int32_t part, near; };
void run_save_touch(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(SaveTouchResult)) {
    const auto number = [&] { return in.next<int32_t>(); };
    SaveInTime s{.info = animation().info};
    s.kind = static_cast<SaveKind>(number()), s.clip = number(), s.mirrored = number() != 0, s.late_block = number() != 0, s.frame = number(), s.began = number(), s.until = number(), s.touched = number();
    s.touch = {.own = number() != 0, .frame = number(), .kind = number()};
    BallParts parts;
    parts.through = in.next<uint32_t>(), parts.takes = in.next<uint32_t>();
    s.seconds = in.next<float>(), s.step = in.next<float>(), s.rate = in.next<float>();
    const auto joint = in.next<BodyJoint>();
    const auto ball = in.next<Vec3>();
    parts_in_time(s, parts);
    SaveTouchResult r{parts.through, parts.takes, s.part(), has_joint(s.part()) && near_enough(s, joint, ball)};
    Memory(b[1], true)(at, r);
  }
}
void run_let_go(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 8) {
    const auto action = in.next<int32_t>(), step = in.next<int32_t>(), use = in.next<int32_t>();
    in.next<int32_t>();
    BallParts parts;
    parts.through = in.next<uint32_t>(), parts.takes = in.next<uint32_t>();
    let_go_after_touch(parts, action, step, use);
    std::array<uint32_t, 2> r{parts.through, parts.takes};
    Memory(b[1], true)(at, r);
  }
}
PressBody next_press_body(Packed& in) {
  PressBody b;
  for (int32_t* v : {&b.action, &b.frame, &b.touch, &b.gait, &b.work, &b.pace}) *v = in.next<int32_t>();
  for (float* v : {&b.facing, &b.way, &b.kmh, &b.action_way}) *v = in.next<float>();
  for (Vec3* v : {&b.place, &b.step, &b.expected}) *v = in.next<Vec3>();
  return b;
}
struct PressResult { Vec3 target; int32_t action, pace, style; float side; int32_t closes; Vec3 kept; };
void run_press(Blocks b) {
  Packed in(b[0]);
  const PressConstants constants = decode_press_constants({b[2].data, b[2].size});
  const PitchMeasures pitch = pitch_measures(b[3]);
  for (size_t at = 0; at < b[1].size; at += sizeof(PressResult)) {
    BallPath ball{};
    PressSituation s{.ball = ball, .pitch = pitch, .constants = constants, .own = next_press_body(in), .other = next_press_body(in)};
    s.from_ball = in.next<float>(), s.other_to_ball = in.next<float>();
    s.owned = in.next<int32_t>() != 0, s.ball_way = in.next<float>(), s.next_play = in.next<Vec3>(), s.plays_next = in.next<int32_t>() != 0, s.meets_ball = in.next<Vec3>(), s.just_touched = in.next<int32_t>() != 0, s.way_end = in.next<Vec3>(), s.bends_to = s.way_end, s.to_goal = in.next<float>(), s.to_ball = in.next<float>(), s.with_opponent = in.next<int32_t>() != 0;
    s.side = in.next<int32_t>(), s.sprints = in.next<int32_t>() != 0, s.aggression = static_cast<uint8_t>(in.next<int32_t>()), s.rate = in.next<float>();
    auto memory = in.next<PressMemory>();
    ball.velocity = in.next<Vec3>();
    for (size_t n = 0; n < 32; ++n) ball.points[n].position = in.next<Vec3>();
    const PressRun run = press(s, memory);
    PressResult r{run.target, run.action, run.pace, run.style, memory.side, memory.closes, memory.target};
    Memory(b[1], true)(at, r);
  }
}
void run_tackle_touch(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  struct Result { int32_t kept, frames; Vec3 value; };
  for (size_t at = 0; at < b[1].size; at += sizeof(Result)) {
    TackleTouchSituation s{.animation = animation(), .pitch = pitch, .clip = in.next<int32_t>(), .mirrored = in.next<int32_t>() != 0};
    const bool other = in.next<int32_t>() != 0;
    s.body = in.next<float>(), s.rate = in.next<float>(), s.place = in.next<Vec3>(), s.facing = in.next<float>(), s.way = in.next<float>(), s.facing_at_start = in.next<float>();
    s.step_at_start = in.next<Vec3>(), s.own_goal = in.next<float>(), s.ball = in.next<Vec3>(), s.ball_next = in.next<Vec3>();
    const TackleVictim victim{.place = in.next<Vec3>(), .way = in.next<float>(), .feet = {in.next<Vec3>(), in.next<Vec3>()}};
    if (other) s.victim = victim;
    const TackleTouch t = touch_by_tackle(s);
    Result r = t.kept ? Result{1, t.kept->frames, t.kept->to} : Result{0, 0, t.velocity};
    Memory(b[1], true)(at, r);
  }
}
void run_slide_touch(Blocks b) {
  Packed in(b[0]);
  struct Result { int32_t kept, frames, real_kick_only; Vec3 value; };
  for (size_t at = 0; at < b[1].size; at += sizeof(Result)) {
    SlideTouchSituation s{.animation = animation(), .clip = in.next<int32_t>(), .mirrored = in.next<int32_t>() != 0, .keeps_ball = in.next<int32_t>() != 0};
    s.facing = in.next<float>(), s.goal_way = in.next<float>(), s.ball_way = in.next<float>(), s.ball = in.next<Vec3>(), s.rate = in.next<float>();
    const SlideTouch t = touch_by_slide(s);
    Result r = t.kept ? Result{1, t.kept->frames, 0, t.kept->to} : Result{0, 0, t.real_kick_only, t.velocity};
    Memory(b[1], true)(at, r);
  }
}
void run_judge(Blocks b) {
  Packed in(b[0]);
  const ContactLimits limits = decode_contact_limits({b[2].data, b[2].size});
  for (size_t at = 0; at < b[1].size; at += 4) {
    const Collider own = next_collider(in), other = next_collider(in);
    Collision met{.other = in.next<int32_t>(), .own_part = in.next<int32_t>()};
    met.other_part = in.next<int32_t>(), met.shin_3 = in.next<int32_t>() != 0, met.shin_6 = in.next<int32_t>() != 0;
    met.depth = in.next<float>(), met.place = in.next<Vec3>(), met.pushed = in.next<int32_t>() != 0;
    for (float& v : met.bent) v = in.next<float>();
    met.towards_other = in.next<float>(), met.from_other = in.next<float>(), met.finer = in.next<int32_t>() != 0;
    ColliderPose pose{.size = in.next<float>()};
    pose.head = in.next<float>(), pose.pelvis = in.next<float>();
    Vec3 foot_3, foot_6;
    foot_3.y = in.next<float>(), foot_3.z = in.next<float>(), foot_6.y = in.next<float>(), foot_6.z = in.next<float>();
    for (float& v : pose.standing) v = in.next<float>();
    foot_3.x = in.next<float>(), foot_6.x = in.next<float>();
    pose.foot_3 = foot_3.y, pose.foot_6 = foot_6.y;
    pose.foot_3_ahead = pes::math::turned(foot_3 - own.place, -1.0f * own.facing).z, pose.foot_6_ahead = pes::math::turned(foot_6 - own.place, -1.0f * own.facing).z;
    int32_t result = collision_result(own, other, met, pose, limits, in.next<float>());
    Memory(b[1], true)(at, result);
  }
}
void run_next_play(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch;
  for (size_t at = 0; at < b[1].size; at += sizeof(NextPlay)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    for (BoardPlayer& p : of.board.players) p.gave_up = number() != 0;
    for (BoardPlayer& p : of.board.players) p.newest_meeting = in.next<Vec3>(), p.meets_ball = in.next<Vec3>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>(), path.peak.y = in.next<float>(), path.bounced = number() != 0, path.drops.position[0] = in.next<Vec3>(), path.drops.frames[0] = number();
    of.board.last_line = in.next<std::array<float, 2>>();
    NextPlayView v{.last = in.next<NextPlay>(), .since = number(), .touch_kind = number(), .touch_side = number(), .receiver = number(), .pass_to = in.next<Vec3>(), .run_frames = number(), .side_has = number(), .goalkeepers = {0, 11}};
    NextPlay next = played_next(of.board, v);
    note_holder(next, of.board, v.since);
    of.board.next_place = next.place, next.expected = next_at_ball(of.board, v);
    Memory(b[1], true)(at, next);
  }
}
struct BallMeetingResult { int32_t found, with_opponent, sees_skill, own, how, frames; Vec3 place; };
void run_ball_meeting(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(BallMeetingResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    for (BoardPlayer& p : of.board.players) p.ball_way = in.next<float>();
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 160 ? in.next<Vec3>() : path.points[159].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>(), path.note.second = in.next<Vec3>();
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    BallMeetingView v{.board = of.board, .player = number(), .reacts_in = number(), .holder = number(), .first = in.next<std::array<int32_t, 2>>(), .goalkeepers = in.next<std::array<int32_t, 2>>()};
    v.side_has = number(), v.plays_next = number(), v.touch_kind = number(), v.since = number(), v.touch_restart = number(), v.pass_kind = number(), v.receiver = number(), v.sent_to_ball = flag(), v.closes_down = flag();
    v.how_before = static_cast<BallSource>(number()), v.plan = number(), v.waits_low = flag(), v.hands = flag(), v.trap_frames = number(), v.tackle_frames = number(), v.pace = number(), v.has_way = flag(), v.skill_shown = flag();
    const bool turns = flag();
    const int32_t pace = number(), not_before = number();
    number();
    v.soon = in.next<std::array<int32_t, 22>>(), v.looks_after = in.next<std::array<int32_t, 22>>(), v.attack_side = in.next<std::array<float, 2>>(), v.before = in.next<Vec3>(), v.goes_on = in.next<float>(), v.stop_offset = in.next<Vec3>();
    if (const float turn = in.next<float>(); turns) v.skill_turn = turn;
    struct : RunTimes {   // as the check makes them up
      Vec3 from;
      std::array<float, 2> slow{};
      std::optional<float> seconds_to(const Vec3& place, int32_t pace) override {
        const auto far = static_cast<float>(std::hypot(static_cast<double>(place.x) - from.x, static_cast<double>(place.z) - from.z));
        return far < 60.0f ? std::optional(far * slow[0] + slow[1] * static_cast<float>(5 - pace)) : std::nullopt;
      }
    } runs;
    runs.from = of.board.players[static_cast<size_t>(v.player)].place, runs.slow = in.next<std::array<float, 2>>();
    const BallMeeting m = meets(v, runs, pace, not_before);
    BallMeetingResult result{m.found, m.with_opponent, m.sees_skill, m.how == BallSource::to_his_action, static_cast<int32_t>(m.how), m.frames, m.place};
    Memory(b[1], true)(at, result);
  }
}
struct BallPlanResult { Vec3 at, newest, at_run; int32_t frames, run_frames, soon, how, with_opponent, fooled, not_before; Vec3 runs_to; };
void run_ball_plans(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(BallPlanResult)) {
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return in.next<int32_t>() != 0; };
    const BallPlanView v{.player = number(), .since = number(), .dribbles_on = flag(), .side_has = flag(), .jumped = flag(), .place = in.next<Vec3>(), .facing = in.next<float>()};
    BallPlan plan{.at = in.next<Vec3>(), .newest = in.next<Vec3>(), .at_run = in.next<Vec3>(), .frames = number(), .run_frames = number(), .soon = number(), .how = number(), .with_opponent = number(), .fooled = number(), .known = true};
    struct : BallLook {   // the answers that the check makes up
      std::array<BallMeeting, 2> answers;
      int32_t runs = 0, asked_after = -1;
      Vec3 runs_to;
      BallMeeting meets(int32_t pace, int32_t not_before) override {
        if (pace == 3) asked_after = not_before;
        return answers[pace == 4 ? 0 : 1];
      }
      int32_t frames_to(const Vec3& place) override { return runs_to = place, runs; }
    } look;
    for (BallMeeting& m : look.answers) m = {.with_opponent = flag(), .sees_skill = flag(), .how = static_cast<BallSource>(number()), .frames = number(), .place = in.next<Vec3>()};
    look.runs = number();
    renew_plan(plan, v, look);
    BallPlanResult result{plan.at, plan.newest, plan.at_run, plan.frames, plan.run_frames, plan.soon, plan.how, plan.with_opponent, plan.fooled, look.asked_after, look.runs_to};
    Memory(b[1], true)(at, result);
  }
}
struct ReadyResult {
  ReadyMemory memory;
  int32_t goes_on;
  Vec3 target, looks_at;
  int32_t frames, stands;
};
void run_keeper_ready(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(ReadyResult)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    const auto player = in.next<int32_t>();
    const auto side = in.next<float>();
    ReadyResult r{.memory = in.next<ReadyMemory>()};
    of.board.restart.kind = in.next<int32_t>(), of.board.restart.taker = in.next<int32_t>(), of.board.staged = in.next<int32_t>() != 0;
    const auto guess = in.next<PenaltyGuess>();
    if (const auto order = get_ready(of.board, player, side, guess, r.memory)) r.goes_on = 1, r.target = order->target, r.looks_at = order->looks_at, r.frames = order->frames, r.stands = order->stands;
    Memory(b[1], true)(at, r);
  }
}
void run_keeper_claim(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(int32_t)) {
    const auto number = [&] { return in.next<int32_t>(); };
    const bool claims = number() != 0;
    KeeperClaimView v{.keeper = number(), .phase = number(), .first = number(), .first_there = number()};
    v.side_has = number() != 0, v.owner = number(), v.work = number(), v.weighed = number() != 0, v.action = number(), v.clip = number(), v.played = number(), v.touch = number();
    int32_t now = claims_ball(claims, v);
    Memory(b[1], true)(at, now);
  }
}
void run_keeper_after_catch(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(CaughtWay)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto player = in.next<int32_t>();
    const auto side = in.next<float>();
    const auto pace = in.next<int32_t>(), begun = in.next<int32_t>();
    CaughtWay way = way_after_catch(of.board, player, side, pace, begun != 0);
    Memory(b[1], true)(at, way);
  }
}
void run_keeper_by_stick(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(CaughtWay)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto player = in.next<int32_t>();
    const auto side = in.next<float>();
    const auto direction = in.next<int32_t>(), sprints = in.next<int32_t>();
    CaughtWay way = way_by_stick(of.board, player, side, static_cast<float>(direction), sprints != 0);
    Memory(b[1], true)(at, way);
  }
}
void run_keeper_in_area(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  struct Asked {
    Vec3 target;
    int32_t pace;
  };
  for (size_t at = 0; at < b[1].size; at += sizeof(Asked)) {
    const Vec3 place = in.next<Vec3>();
    const auto side = in.next<float>();
    CaughtWay way{.target = in.next<Vec3>()};
    way.pace = in.next<int32_t>();
    keep_in_area(way, place, side, pitch);
    Asked out{way.target, way.pace};
    Memory(b[1], true)(at, out);
  }
}
void run_keeper_sends(Blocks b) {
  const HandReach reach = decode_hand_reach({b[3].data, b[3].size}, {b[4].data, b[4].size});
  struct Sent {
    int32_t sent;
    Vec3 aim;
    float direction, power;
    int32_t style, loft, as_aimed;
    Vec3 target, look_at;
    int32_t pace;
  };
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Sent)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    const auto number = [&] { return in.next<int32_t>(); };
    HandsView v{.board = of.board, .player = number(), .attack_side = in.next<float>(), .reach = reach};
    v.throw_style = number(), v.low_punts = number() != 0, v.throws_far = number() != 0, v.high_punts = number() != 0, v.told = number() != 0;
    const int32_t task = number(), flags = number();
    HandsAsked asked{.kick = {.task = task}};
    asked.kick.flags = flags, asked.kick.direction = in.next<float>(), asked.kick.stick = in.next<float>(), asked.kick.power = in.next<float>();
    BoardPlayer& he = of.board.players[static_cast<size_t>(v.player)];
    he.kmh = in.next<float>(), he.looks_at = in.next<Vec3>(), path.points[0].position = in.next<Vec3>();
    outdated(of.board);
    asked.aimed = number(), asked.over = number(), asked.aim = in.next<Vec3>();
    v.to.player = number(), v.to.stops = in.next<Vec3>(), v.to.runs = is_run(number()), v.low = number() != 0, v.high = number() != 0;
    const HandOrder o = send_from_hands(v, asked);
    Sent out{.sent = o.release.has_value(), .target = o.target, .look_at = o.look_at, .pace = o.pace};
    if (o.release) {
      const KickCommand& c = o.release->kick.command;
      out.aim = c.wish.note.aim, out.direction = c.direction, out.power = c.power, out.style = o.release->style, out.loft = c.loft, out.as_aimed = c.as_aimed;
    }
    Memory(b[1], true)(at, out);
  }
}
void run_clearance_way(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(float)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    const auto number = [&] { return in.next<int32_t>(); };
    path.velocity = in.next<Vec3>(), path.peak.y = in.next<float>(), path.bounced = number() != 0, path.drop_on_pitch = number() != 0, path.drops.position[0] = in.next<Vec3>();
    ClearanceView v{.board = of.board, .player = number(), .goalkeeper = number(), .attack_side = in.next<float>(), .from = in.next<Vec3>(), .has_ball = number() != 0, .stays_ahead = number() != 0};
    float way = clearance_way(v);
    Memory(b[1], true)(at, way);
  }
}
void run_own_goal(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch = pitch_measures(b[2]);
  for (size_t at = 0; at < b[1].size; at += sizeof(int32_t)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    path.velocity = in.next<Vec3>();
    const auto number = [&] { return in.next<int32_t>(); };
    BallHistory::Touch touch;
    touch.kind = number(), touch.player = number(), touch.frame = number();
    OwnGoalView v{.board = of.board, .last_touch = touch, .pitch = pitch, .player = number(), .expected = number(), .goalkeeper = number(), .attack_side = 1, .task = number()};
    v.attack_side = in.next<float>(), v.reaction = number(), v.keeper_claims = number() != 0, v.may_use_hands = number() != 0, number();
    int32_t saves = saves_own_goal(v);
    Memory(b[1], true)(at, saves);
  }
}
void run_ease_off(Blocks b) {
  Packed in(b[0]);
  const PitchMeasures pitch;
  for (size_t at = 0; at < b[1].size; at += sizeof(std::array<int32_t, 2>)) {
    BallPath path;
    BoardCall of(path, pitch);
    of.next(in);
    for (int i = 0; i < BallPath::kPoints; ++i) path.points[static_cast<size_t>(i)].position = i < 120 ? in.next<Vec3>() : path.points[119].position;
    outdated(of.board);
    path.velocity = in.next<Vec3>();
    const auto number = [&] { return in.next<int32_t>(); };
    ComesToPlace he{.player = number(), .target = in.next<Vec3>(), .looks_at = in.next<Vec3>(), .metres = in.next<float>(), .pace_now = number(), .work = number(), .side_has = number() != 0, .first = number() != 0};
    number(), he.attack_side = in.next<float>();
    std::array<int32_t, 2> out{number(), 0};
    out[1] = number();
    ease_off(of.board, he, out[0], out[1]);
    Memory(b[1], true)(at, out);
  }
}
void run_side_with_ball(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(int32_t)) {
    const auto number = [&] { return in.next<int32_t>(); };
    const auto man = [&](FreeBall::Man& m) { m.player = number(), m.frames = in.next<float>(), m.place = in.next<Vec3>(); };
    FreeBall f{.side = number(), .since = number(), .touch_kind = number(), .touch_side = number(), .cross = number() != 0, .bounced = number() != 0, .peak = in.next<float>()};
    f.place = in.next<Vec3>(), f.velocity = in.next<Vec3>(), f.next_place = in.next<Vec3>();
    man(f.next), f.next_squared = in.next<float>(), f.way_to_next = in.next<float>(), f.plays_it = number() != 0, f.keeps_goal = number() != 0, f.attack_side = in.next<float>(), man(f.first);
    int32_t side = side_with_ball(f, in.next<float>());
    Memory(b[1], true)(at, side);
  }
}
void run_possession(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 4) {
    BallOwner o{.action = in.next<int32_t>(), .frame = in.next<int32_t>(), .touch = in.next<int32_t>(), .lets_go = in.next<int32_t>() != 0, .skill = in.next<int32_t>(), .ends = in.next<int32_t>(), .gait = in.next<int32_t>(), .facing = in.next<float>(), .way = in.next<float>()};
    for (Vec3* v : {&o.place, &o.step, &o.ball, &o.ball_next}) *v = in.next<Vec3>();
    o.touched_last = in.next<int32_t>() != 0, o.far_squared = in.next<float>();
    BallHit hit;
    const bool met = in.next<int32_t>() != 0;
    for (bool* v : {&hit.mere, &hit.by_owner, &hit.by_mate, &hit.owner_before}) *v = in.next<int32_t>() != 0;
    hit.since = in.next<int32_t>(), hit.change = in.next<float>();
    for (Vec3* v : {&hit.way, &hit.ball_soon, &hit.place}) *v = in.next<Vec3>();
    hit.facing = in.next<float>();
    if (met) o.hit = &hit;
    std::array<BallRival, 2> rivals;
    for (size_t i = 0; i < rivals.size(); ++i) {
      const bool there = in.next<int32_t>() != 0;
      rivals[i] = {.place = in.next<Vec3>(), .facing = in.next<float>(), .action = in.next<int32_t>()};
      if (there) (i ? o.at_ball : o.beside) = &rivals[i];
    }
    const float rate = in.next<float>();
    BallComer comer;
    const bool comes = in.next<int32_t>() != 0;
    comer.place = in.next<Vec3>(), comer.meets = in.next<Vec3>(), comer.facing = in.next<float>(), comer.frames = in.next<int32_t>(), o.frames = in.next<int32_t>();
    if (comes) o.comers = {&comer, 1};
    int32_t loses = loses_ball(o, rate);
    Memory(b[1], true)(at, loses);
  }
}
void run_stances(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += 8) {
    int32_t n[22];
    for (int32_t& v : n) v = in.next<int32_t>();
    const ContactStance s{.action = n[0], .frame = n[1], .last_touch = n[2], .jumps_from = n[3], .lands = n[4], .since_tackle = n[5], .since_ball_touched = n[6], .work = n[7], .play = n[8], .touched_last = n[9] != 0, .only_feint = n[10] != 0,
                   .owns_ball = n[11] != 0, .in_the_air = n[12] != 0, .keeper = n[13] != 0, .behind_own_line = n[14] != 0, .scripted = n[15] != 0, .wrestles = n[16] != 0, .wrestled_with = n[17] != 0, .stands_tackle = n[18] == 2, .takes_room = n[19] != 0, .finer_body = n[20] != 0, .guards = n[21] != 0};
    const float before = in.next<float>(), rate = in.next<float>();
    auto footing = static_cast<int32_t>(footing_of(s, rate));
    float room = room_of(s, before, rate);
    Memory(b[1], true)(at, footing), Memory(b[1], true)(at + 4, room);
  }
}
void run_pushes(Blocks b) {
  Packed in(b[0]);
  for (size_t at = 0; at < b[1].size; at += sizeof(Vec3)) {
    BodyInContact own;
    next_body(in, own);
    std::array<TrunkContact, 3> contacts;
    const auto count = static_cast<size_t>(in.next<int32_t>());
    const bool early = in.next<int32_t>() != 0;
    const float rate = in.next<float>();
    for (auto& [other, with, player] : contacts) next_body(in, other), with.depth = in.next<float>(), with.away.x = in.next<float>(), with.away.y = in.next<float>(), with.away.z = in.next<float>();
    Vec3 push = pushed_by(own, std::span(contacts).first(count), early, rate).value_or(Vec3{});
    Memory(b[1], true)(at, push);
  }
}
void run_record(Blocks b) {  // what touches him: first his trunk, then his legs
  Packed in(b[0]);
  constexpr size_t kOut = 11 * 4;
  for (size_t at = 0; at < b[1].size; at += kOut) {
    ContactRecord record(in.next<int32_t>() != 0);
    const auto on_trunk = in.next<int32_t>(), all = in.next<int32_t>();
    for (int32_t i = 0; i < 8; ++i) {
      BodyTouch t{.other = in.next<int32_t>(), .own_part = in.next<int32_t>(), .other_part = in.next<int32_t>()};
      t.other_reaches = in.next<int32_t>() != 0, t.other_slides = in.next<int32_t>() != 0, t.both_plain = in.next<int32_t>() != 0;
      t.with.depth = in.next<float>(), t.with.place = in.next<Vec3>(), t.with.away = in.next<Vec3>();
      if (i < on_trunk) record.on_trunk(t);
      else if (i < all) record.on_leg(t);
    }
    ContactMemory met = record.met();
    Memory out(b[1], true);
    out(at, met.other), out(at + 4, met.part), out(at + 8, met.other_part), out(at + 12, met.legs), out(at + 16, met.depth), out(at + 20, met.place), out(at + 32, met.away);
  }
}
void run_throw_in(Blocks b) {  // pitch, command, section of the constants, thrower and long throw, frame rate, record
  KickCommand command;
  int32_t thrower = 0;
  bool long_throw = false;
  float rate = 0;
  kick_command({b[1], false}, command), Memory(b[3], false)(0, thrower), Memory(b[3], false).as<int32_t>(4, long_throw), Memory(b[4], false)(0, rate);
  KickRecord record = throw_in(pitch_view(b[0]), thrower, command, long_throw, decode_throw_in_constants({b[2].data, b[2].size}), rate);
  kick_record({b[5], true}, record);
}

void run_kick_off(Blocks b) {  // command, record
  KickCommand command;
  kick_command({b[0], false}, command);
  KickRecord record = kick_off(command);
  kick_record({b[1], true}, record);
}

void run_keep_still(Blocks b) {  // command, ball, record
  KickCommand command;
  Vec3 ball;
  kick_command({b[0], false}, command), Memory(b[1], false)(0, ball);
  KickRecord record = keep_still(command, ball);
  kick_record({b[2], true}, record);
}

// The whole step at the ball: open kick, error facts, pitch, tuning, command (336 bytes), live data and arguments as for a set piece, facts of a shot
// and opponents as for `shoot`, facts of the scene, movement of the receiver as for `ground_pass`, record, the foot of the next kick or, for
// `play_kick`, number of the touch and stumble.
struct Scene : ErrorKick {
  explicit Scene(Blocks b)
      : ErrorKick(b, b[8]), players(pitch_view(b[9])), tuning(kick_tuning(b[10])), set_piece{path, w.world, pitch, {}, {}}, opponents(shot_opponents(b[15])),
        scene{.kicker = kicker, .command = command, .error = error, .ball = w.constants, .goal = goal, .pitch = players, .set_piece = set_piece, .tuning = tuning} {
    kick_command({b[11], false}, command), set_piece_setting({b[12], false}, {b[13], false}, set_piece);
    const Memory shot(b[14], false), f(b[16], false), r(b[17], false);
    uint32_t style = 0;
    int32_t phase = 0, touches_again = 0, kick_type = 0, receiver = 0;
    float keeper = 0;
    shot(0, style), shot(8, keeper), shot(12, scene.distance_to_goal), shot.as<int32_t>(16, scene.may_move_aim);
    scene.style = {.controlled = (style & 0x800) != 0, .like_free_kick = (style & 0x1000) != 0, .bounces_at_keeper = (style & 0x4000) != 0, .low = (style & 0x8000) != 0,
                   .no_spin = (style & 0x20000) != 0};
    if (keeper >= 0) scene.keeper_distance = keeper;
    scene.opponents = opponents;
    f(0, scene.player), f(4, scene.aim_kind), f(8, scene.help_level), f.as<int32_t>(12, scene.to_nearest_mate), f(16, scene.receiver_distance_squared), f(20, scene.least_power);
    f.as<int32_t>(24, scene.taker_by_user), f(28, phase), f.as<int32_t>(32, scene.staged), f(36, kick_type), f(40, scene.weak_foot_use), f(44, scene.of_action);
    f.as<int32_t>(52, tuning.goal_kick_own_power), f(56, touches_again);
    if (touches_again) {
      NextTouch& next = scene.next_touch.emplace();
      f(60, next.way), f(72, next.turn), f(76, next.frames), f(80, next.pace);
    }
    f.as<int8_t>(84, scene.from_hands.style), f(88, scene.from_hands.limb), f.as<int32_t>(92, scene.from_hands.in_play);
    scene.set_play = phase == 3;
    if (kick_type != KickRecord::kNoKickType) scene.kick_type = static_cast<int16_t>(kick_type);
    if (r(0, receiver); on_pitch(receiver)) receiver_motion(r, players.players[static_cast<size_t>(receiver)].motion);
  }
  PitchView players;
  KickTuning tuning;
  KickCommand command;
  SetPieceSetting set_piece;
  std::vector<ShotOpponent> opponents;
  KickScene scene;
};

void run_set_up_restart(Blocks b) {  // command (336 bytes), ball, pitch measures, facts (action, abilities, left-footed, level, keeps the target), generator
  KickCommand command;
  Kicker kicker;
  GoalFrame goal;
  MatchRandom random;
  RestartAim aim{.kicker = kicker, .goal = goal};
  const Memory g(b[2], false), f(b[3], false);
  kick_command({b[0], false}, command), Memory(b[1], false)(0, aim.ball), g(8, goal.half_width), g(12, goal.height), Memory(b[4], false)(0, random.state);
  f(0, kicker.action), f(4, aim.place_kicking), f(5, kicker.abilities.finishing), f.as<uint8_t>(6, kicker.abilities.left_footed), f.as<uint8_t>(7, aim.keeps_target);
  f(8, kicker.abilities.skills), f(16, aim.team_level);
  set_up_restart(command, aim, random);
  const Memory c(b[0], true);
  c(4, command.lift), c(44, command.wish.note.aim), c(316, command.curl), c(324, command.forward), Memory(b[4], true)(0, random.state);
}

void run_choose_kick(Blocks b) {
  Scene s(b);
  ChosenKick chosen = choose_kick(s.scene, s.random);
  if (chosen.request_done) s.flags &= ~0x2000000u;
  s.finish(b, chosen.kick.with_the_ball), kick_record({b[18], true}, chosen.kick.record), Memory(b[19], true).as<uint8_t>(0, chosen.with_left_next);
}

void run_play_kick(Blocks b) {
  Scene s(b);
  KickRecord record;
  kick_record({b[18], false}, record);
  uint8_t number = 0;
  Memory(b[19], false)(0, number);
  PlayedKick played = play_kick(s.scene, {record, s.kicker.with_the_ball}, {number, (s.flags & 0x80) != 0}, [stumbled = stumble({b[20], false})](Mishit) { return stumbled; }, s.random);
  if (played.foot) number = static_cast<uint8_t>(played.foot->next_touch);
  s.finish(b, played.with_the_ball), kick_record({b[18], true}, played.record), Memory(b[19], true)(0, number);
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
    {"goal_net", {5, run_net}},
    {"follow_goal_line", {6, run_goal_line}},
    {"control_ball", {15, [](Blocks b) { run_ball_frame(b, control_ball); }}},
    {"report_ball", {15, [](Blocks b) { run_ball_frame(b, report_ball); }}},
    {"place_ball", {3, run_place}},
    {"begin_ball_frame", {1, run_begin}},
    {"ball_frame", {19, run_whole_frame}},
    {"ball_frame_alone", {21, run_whole_frame}},
    {"resolve_contacts", {11, run_contacts}},
    {"launch_set_piece", {9, [](Blocks b) { run_set_piece(b, [](auto& r, auto& c, bool direct, auto& s) { r = launch_set_piece(c, direct, s); }); }}},
    {"set_piece_spin", {9, [](Blocks b) { run_set_piece(b, set_piece_spin); }}},
    {"free_kick_at_height", {9, [](Blocks b) { run_set_piece(b, [](auto& r, auto& c, bool, auto& s) { r = free_kick_at_height(c, s); }); }}},
    {"goal_kick", {9, [](Blocks b) { run_set_piece(b, [](auto& r, auto& c, bool own_power, auto& s) { r = goal_kick(c, own_power, s); }); }}},
    {"penalty", {7, run_penalty}},
    {"set_up_restart", {5, run_set_up_restart}},
    {"choose_kick", {20, run_choose_kick}},
    {"play_kick", {21, run_play_kick}},
    {"throw_in", {6, run_throw_in}},
    {"kick_off", {2, run_kick_off}},
    {"keep_still", {3, run_keep_still}},
    {"add_set_piece_error", {10, run_set_piece_error}},
    {"rise_limits", {10, run_rise_limits}},
    {"kick_speed", {10, run_kick_speed}},
    {"kick_spin", {9, run_kick_spin}},
    {"shoot", {15, [](Blocks b) { run_shoot(b, false); }}},
    {"chip_shot", {15, [](Blocks b) { run_shoot(b, true); }}},
    {"kick_ability", {10, run_kick_ability}},
    {"kick_pressure", {10, run_kick_pressure}},
    {"kick_error_size", {16, run_kick_error_size}},
    {"add_kick_error", {14, run_add_kick_error}},
    {"kick_with_foot", {15, run_kick_with_foot}},
    {"strike", {8, run_strike}},
    {"offset_limit", {7, run_offset_limit}},
    {"limit_spoiled_kick", {10, run_limit_spoiled_kick}},
    {"kick_zone", {4, run_kick_zone}},
    {"blocked_share", {6, run_blocked_share}},
    {"decode_shot_constants", {3, run_decode_shot_constants}},
    {"decode_pass_constants", {4, run_decode_pass_constants}},
    {"interception_risk", {9, run_interception_risk}},
    {"lobs_over_opponent", {7, [](Blocks b) { run_lane_test(b, [](const Lane& l, Blocks all) { return lobs_over_opponent(l.pitch, l.kicker, static_cast<uint8_t>(l.receiver), l.target, l.flag, pass_constants(all[6]).lob); }); }}},
    {"changes_sides", {6, [](Blocks b) { run_lane_test(b, [](const Lane& l, Blocks) { return changes_sides(l.pitch, l.kicker, l.receiver, l.target, l.path, l.rate); }); }}},
    {"crosses_from_wing", {7, [](Blocks b) { run_lane_test(b, [](const Lane& l, Blocks all) {
       float area = 0, goal_area = 0;
       Memory(all[6], false)(28, area), Memory(all[6], false)(20, goal_area);
       return crosses_from_wing(l.pitch, l.kicker, l.receiver, l.target, l.path, area, goal_area);
     }); }}},
    {"kick_bend", {7, run_kick_bend}},
    {"pass_rise", {15, run_pass_rise}},
    {"receive_speed", {15, run_receive_speed}},
    {"ground_pass", {15, run_ground_pass}},
    {"decode_lofted_pass_constants", {2, run_decode_lofted_pass_constants}},
    {"lofted_pass", {16, run_lofted_pass}},
    {"cross", {13, run_cross}},
    {"through_pass", {16, run_through_pass}},
    {"clearance", {12, run_clearance}},
    {"push", {4, run_push}},
    {"move", {7, run_move}},
    {"move_frame", {7, run_move_frame}},
    {"keeper_move", {9, run_keeper_move}}, {"reach_time", {3, run_reach_time}},
    {"arm", {10, run_arm}},
    {"planting", {3, run_planting}},
    {"body_contacts", {3, run_body_contacts}},
    {"commands", {2, run_commands}},
    {"stops", {2, run_stops}},
    {"faces", {3, run_faces}},
    {"skill_gestures", {5, run_gestures}},
    {"skill_orders", {2, run_skill_orders}},
    {"kick_buttons", {4, run_kick_buttons}},
    {"kick_orders", {5, run_kick_orders}},
    {"orders", {2, run_orders}},
    {"borders", {3, run_borders}},
    {"shares", {2, run_shares}},
    {"pushes", {2, run_pushes}},
    {"set_back", {2, run_set_back}},
    {"record", {2, run_record}},
    {"stances", {2, run_stances}},
    {"possession", {2, run_possession}}, {"side_with_ball", {2, run_side_with_ball}}, {"next_play", {2, run_next_play}}, {"ease_off", {2, run_ease_off}}, {"clearance_way", {3, run_clearance_way}}, {"own_goal", {3, run_own_goal}}, {"keeper_after_catch", {3, run_keeper_after_catch}}, {"keeper_by_stick", {3, run_keeper_by_stick}}, {"keeper_in_area", {3, run_keeper_in_area}}, {"keeper_sends", {5, run_keeper_sends}}, {"keeper_claim", {2, run_keeper_claim}}, {"keeper_ready", {3, run_keeper_ready}}, {"ball_meeting", {3, run_ball_meeting}}, {"ball_plans", {2, run_ball_plans}},
    {"judge", {3, run_judge}},
    {"tackle", {3, run_tackle}}, {"pressed_tackle", {3, run_pressed_tackle}},
    {"slide", {3, run_slide}},
    {"slide_aim", {2, run_slide_aim}},
    {"self_tackle", {5, run_self_tackle}},
    {"dodge_aside", {3, run_dodge_aside}},
    {"surprise", {2, run_surprise}},
    {"running_form", {2, run_running_form}},
    {"tackle_touch", {3, run_tackle_touch}},
    {"slide_touch", {2, run_slide_touch}},
    {"dodge", {4, run_dodge}},
    {"kick_break", {2, run_kick_break}},
    {"in_the_air", {2, run_in_the_air}},
    {"save_change", {2, run_save_change}},
    {"save_rise", {2, run_save_rise}},
    {"save_lift", {2, run_save_lift}},
    {"block", {4, run_block}},
    {"save_clip", {2, run_save_clip}},
    {"save_step", {2, run_save_step}},
    {"save_flags", {3, run_save_flags}},
    {"save_rules", {3, run_save_rules}},
    {"save_hands", {2, run_save_hands}},
    {"save_crouch", {2, run_save_crouch}},
    {"penalty_aim", {2, run_penalty_aim}}, {"penalty_stand", {2, run_penalty_stand}}, {"penalty_strike", {2, run_penalty_strike}},
    {"save_kick", {2, run_save_kick}},
    {"save_touch", {2, run_save_touch}},
    {"let_go", {2, run_let_go}},
    {"save_search", {3, run_save_search}},
    {"ball_pick_up", {2, run_ball_pick_up}}, {"save_trial", {4, run_save_trial}}, {"save_block", {4, run_save_block}}, {"save_late_block", {4, run_save_late_block}}, {"save_clear", {4, run_save_clear}}, {"save_judge", {4, run_save_judge}}, {"save_later", {4, run_save_later}}, {"keeper_run", {3, run_keeper_run}}, {"save_decision", {3, run_save_decision}}, {"keeper_penalty", {3, run_keeper_penalty}}, {"save_ways", {4, run_save_ways}}, {"save_request", {4, run_save_request}}, {"penalty_dive", {4, run_penalty_dive}}, {"keeper_mind", {3, run_keeper_mind}}, {"keeper_work", {3, run_keeper_work}}, {"way_plan", {2, run_way_plan}}, {"keeper_place", {3, run_keeper_place}}, {"shape", {9, run_shape}}, {"walk", {9, run_walk}}, {"holder", {11, run_holder}}, {"hands", {10, run_hands}}, {"marking", {11, run_marking}}, {"mark_place", {10, run_mark_place}}, {"first_defender", {12, run_first_defender}}, {"cover", {14, run_cover}}, {"delay", {13, run_delay}}, {"team_press", {13, run_team_press}}, {"follow_opponent", {13, run_follow_opponent}}, {"stand_behind", {13, run_stand_behind}}, {"stand_in_lane", {13, run_stand_in_lane}}, {"lanes", {13, run_lanes}}, {"press_helper", {14, run_press_helper}}, {"get_ball", {7, run_get_ball}}, {"bend", {3, run_bend}}, {"runs", {15, run_runs}}, {"walk_and_hold", {14, run_walk_and_hold}}, {"run_past", {14, run_run_past}}, {"run_into_box", {14, run_run_into_box}}, {"space_rules", {14, run_space_rules}}, {"space_runs", {14, run_space_runs}}, {"space_places", {14, run_space_places}}, {"space_choice", {14, run_space_choice}}, {"space_worths", {14, run_space_worths}}, {"attack_chance", {14, run_attack_chance}}, {"hold_before_line", {14, run_hold_before_line}},
      {"wait_to_react", {5, run_wait_to_react}}, {"numbers_at_back", {2, run_numbers_at_back}}, {"keeper_out", {3, run_keeper_out}}, {"keeper_press", {3, run_keeper_press}}, {"reaction_time", {4, run_reaction_time}}, {"hands_law", {3, run_hands_law}},
    {"save_start", {3, run_save_start}},
    {"press", {4, run_press}},
    {"duel_start", {2, run_duel_start}},
    {"duel_may", {2, run_duel_may}},
    {"duel_lets_go", {2, run_duel_lets_go}},
    {"duel_move", {2, run_duel_move}},
    {"duel_begin", {2, run_duel_begin}},
    {"duel_run", {2, run_duel_run}},
    {"duel_away", {2, run_duel_away}},
    {"duel_hands", {2, run_duel_hands}},
    {"reach", {2, run_reach}},
    {"balance", {2, run_balance}},
    {"ball_blow", {2, run_ball_blow}},
    {"at_hips", {2, run_at_hips}},
    {"contact_kind", {2, run_contact_kind}},
    {"stagger", {2, run_stagger}},
    {"recovery", {2, run_recovery}},
    {"upset", {2, run_upset}},
    {"notice", {2, run_notice}},
    {"follow", {19, run_follow}},
    {"contact_follow", {25, run_contact_follow}}, {"look_ahead", {7, run_look_ahead}},
    {"dribble", {14, run_dribble}},
    {"table_dribble", {13, run_table}},
    {"kick_situation", {13, run_kick_situation}},
    {"kick_fit", {23, run_kick_fit}},
    {"kick_choice", {24, run_kick_choice}},
    {"kick_action", {25, run_kick_action}},
    {"trap", {13, run_trap}},
    {"trap_action", {15, run_trap_action}},
    {"skill_action", {16, run_skill_action}},
    {"trap_touch", {18, run_trap_touch}},
    {"trap_orders", {5, run_trap_orders}},
    {"skill", {13, run_skill}},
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
