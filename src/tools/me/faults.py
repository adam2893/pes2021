#!/usr/bin/env python3
"""Can the tests of the match engine ports fail? Puts one deliberate fault at a time into a copy of the port, builds the test with it and
expects a mismatch. Criteria P-5 of docs/me/poc-ball-criteria.md and F1-8 of docs/me/f1-math-criteria.md. The tree is never changed.

<calls.bin>, <cases.bin>: several files with commas between them.
usage (from the repository root): faults.py ball <cases.bin> <scratch directory>
                                  faults.py math tests/game/crt_math.txt <scratch directory>
                                  faults.py path|launch|kick|touch|frame|whole|contact|setpiece|choice|aim <calls.bin of port_check.py> <scratch directory>
                                  faults.py search|follow recorded <scratch directory>
                                  faults.py numbers:<source file> <calls.bin of port_check.py> <scratch directory> [<earlier output>]
numbers: changes every number in the source, one at a time, and lists the changes that no recorded call notices. With an earlier output of the
same source only the changes that it lists are tried again, on other calls. 'numbers:<source file>/every 7' tries every seventh.
"""
from __future__ import annotations

import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

MOTION, DECODER = 'src/game/match/ball_motion.cpp', 'src/game/match/ball_constants.cpp'
PATH, LAUNCH, KICK = 'src/game/match/ball_path.cpp', 'src/game/match/ball_launch.cpp', 'src/game/match/kick_solver.cpp'
CONTROL, CONTACTS = 'src/game/match/ball_control.cpp', 'src/game/match/ball_contacts.cpp'
SET_PIECE, RANDOM = 'src/game/match/set_piece.cpp', 'src/game/match/match_random.cpp'
OPEN_KICK = tuple('src/game/match/%s.cpp' % name for name in ('kick_motion', 'kick_speed', 'kick_spin', 'shot', 'kick_ability', 'kick_error_size', 'kick_error', 'foot_contact', 'passing_lanes', 'ground_pass', 'lofted_pass', 'through_pass', 'restart_kicks', 'kick_choice', 'restart_aim'))
CRT, ANGLE = 'src/engine/math/crt_math.cpp', 'src/game/math/angle.cpp'
BALL_FAULTS = [
    ('none (must pass)', MOTION, '', ''),
    ('gravity off by one unit in the last place', MOTION, 'kGravity = 9.80665f', 'kGravity = 9.806651f'),
    ('drag sign', MOTION, 'c.air_resist_normal * -0.5f', 'c.air_resist_normal * 0.5f'),
    ('Magnus product regrouped', MOTION, 'magnus_speed * c.magnus_rate * kPi * kPi', 'magnus_speed * c.magnus_rate * (kPi * kPi)'),
    ('position uses the old velocity', MOTION, 'dt * ball.velocity.x + p.x', 'dt * v.x + p.x'),
    ('rolling limit 8 -> 9 km/h', MOTION, 'kRollingSpeed = 2.2222223f', 'kRollingSpeed = 2.5f'),
    ('air force limit inclusive', MOTION, 'kAirForceSpeedSquared = 7.7160487f', 'kAirForceSpeedSquared = 7.8f'),
    ('falling ramp as 1 - rising ramp', MOTION, 'math::ramp_down(down_kmh, c.bound_bound_speed_min, c.bound_bound_speed_max)',
     '(1.0f - math::ramp_up(down_kmh, c.bound_bound_speed_min, c.bound_bound_speed_max))'),
    ('unknown surface counts as 0', MOTION, '(start.surface) : 1;', '(start.surface) : 0;'),
    ('no-spin timer not advanced', MOTION, 'ball.no_spin_time = dt + ball.no_spin_time;', ''),
    ('bounce keeps the no-spin mode', MOTION, 'ball.no_spin = false;', ''),
    ('negative step treated as positive', MOTION, 'if (dt > 0.0f) v.y = -least', 'if (true) v.y = -least'),
    ('top spin ignored', MOTION, 'rolling || top_spin ? 1.0f : spin_blend', 'rolling ? 1.0f : spin_blend'),
    ('roll speed limit one-sided', MOTION, '(-limit > v ? -limit : v)', 'v'),
    ('raised pitch edge ignored on z', MOTION, ' || std::fabs(p.z) > kRaisedPitchHalfWidth', ''),
    ('launch step ignored', MOTION, 'options.launch_step && ', 'false && '),
    ('stop speed ignored', MOTION, 'if (stop * stop > v.z * v.z + v.x * v.x)', 'if (false)'),
    ('rotation direction', MOTION, 'math::multiply({axis.x * s, axis.y * s, axis.z * s, c}, q)', 'math::multiply(q, {axis.x * s, axis.y * s, axis.z * s, c})'),
    ('contact blends spin with momentum', MOTION, 'target_x * scale * kBallInertia', 'target_x * scale'),
    ('no-spin list taken as spin', MOTION, 'spin = spin_of(ball.no_spin_sequence[static_cast<size_t>(interval) % ball.no_spin_sequence.size()]);',
     'spin = ball.no_spin_sequence[static_cast<size_t>(interval) % ball.no_spin_sequence.size()];'),
    # the inertia in the vertical target is no fault to look for: that target is always 0
    ('two constants swapped', DECODER, 'c.drag_speed_max, c.drag_speed_min', 'c.drag_speed_min, c.drag_speed_max'),
]
PATH_FAULTS = [
    ('none (must pass)', PATH, '', ''),
    ('drops counted from 0.9 m', PATH, 'kDropHeight = 1.0f', 'kDropHeight = 0.9f'),
    ('slow from 26 km/h', PATH, 'kSlowSpeedSquared = 48.22531f', 'kSlowSpeedSquared = 52.16f'),
    ('state after the last step kept, not before it', PATH, '  ball = last;\n', ''),
    ('landing frame one early', PATH, 'std::min(i + 1, BallPath::kPoints - 1)', 'std::min(i, BallPath::kPoints - 1)'),
    ('first step not a launch step', PATH, '.launch_step = i == 0, ', ''),
    ('peak also for a ball that was falling', PATH, 'bool rising = ball.velocity.y >= 0.0f', 'bool rising = true'),
    ('old slow place cleared', PATH, '  path.drop_on_pitch = false;\n  path.slow_frames', '  path.drop_on_pitch = false;\n  path.slow_place = {};\n  path.slow_frames'),
    ('landing at the far end noted after a bounce too', PATH, 'if (!path.bounced && path.bounces', 'if (path.bounces'),
    ('landing at the far end noted for a soft fall', PATH, 'kHardFall = -5.555556f', 'kHardFall = -1.0f'),
    ('countdown below 0', PATH, '    if (f != 0) --f;', '    --f;'),
    ('controlled ball keeps its landings', PATH, 'if (controlled || (', 'if (false || ('),
    ('landings kept below 1 m', PATH, 'path.point(0).position.y < kDropHeight && ', 'false && '),
    ('bounces kept after a bounce', PATH, '      path.bounces = {};\n', ''),
    ('next peak from 0.4 m', PATH, 'kNextPeakHeight = 0.5f', 'kNextPeakHeight = 0.4f'),
    ('velocity taken from the simulation', PATH, 'world.steps_per_second * way', 'ball.path_end.velocity'),
    ('slow frames counted below 2 km/h', PATH, '* 3.6f < 1.0f', '* 3.6f < 2.0f'),
    ('part step: rotation the long way round', PATH, 'const bool turned = dot < 0.0f;', 'const bool turned = false;'),
    ('part step: arc cosine off in the last digit', PATH, '0.0308918804f', '0.0308918904f'),
    ('part step: quarter turns rounded down', PATH, 'std::nearbyint(0.636619747f * angle)', 'std::floor(0.636619747f * angle)'),
    ('part step: straight blend from 0.99', PATH, 'cosine < 0.999000013f', 'cosine < 0.99f'),
    ('spin rate summed in another order', PATH, '(spin.y * spin.y + spin.x * spin.x) + spin.z * spin.z', 'spin.y * spin.y + (spin.x * spin.x + spin.z * spin.z)'),
]
LAUNCH_FAULTS = [
    ('none (must pass)', LAUNCH, '', ''),
    ('deflection also when only trying out', LAUNCH, 'contact && real && contact->deflection', 'contact && contact->deflection'),
    ('axis of the deflection brought to length 1', LAUNCH, 'const float half_angle = math::crt_acos(cosine)', 'const float half_angle = 1.0001f * math::crt_acos(cosine)'),
    ('speed of the wanted kick alone', LAUNCH, '(off_speed + wanted_speed) * 0.5f', 'wanted_speed'),
    ('spin off the body limited at 7', LAUNCH, 'kMostSpinTransfer = 8.0f', 'kMostSpinTransfer = 7.0f'),
    ('spin off the body always added', LAUNCH, '(real || !contact->real_kick_only)', 'true'),
    ('turn uses this frame\'s way', LAUNCH, 'path.step(0, world.steps_per_second)', 'path.step(1, world.steps_per_second)'),
    ('body speed taken over by a retreating body', LAUNCH, 'approach > 0.0f ? 1.0f : 0.0f', '1.0f'),
    ('slide 0.8 -> 0.75', LAUNCH, 'in.body_velocity, 0.8f,', 'in.body_velocity, 0.75f,'),
    ('side spin to the other side', LAUNCH, 'spin.y * -1.0f * kTurn', 'spin.y * kTurn'),
    ('roll and spin about the flight summed in another order', LAUNCH, 'about * c - s * roll', '-(s * roll) + about * s'),
    ('launch direction from the C runtime', LAUNCH, 'math::rough_atan2(v.x, v.z)', 'math::crt_atan2(v.x, v.z)'),
    ('surface not taken from the path', LAUNCH, '  ball.surface = path.surface;\n', ''),
    ('rotation of the present point', LAUNCH, 'path.point(1).rotation', 'path.point(0).rotation'),
    ('no-spin clock at frame 0', LAUNCH, 'float clock = 1.0f;', 'float clock = 0.5f;'),
    ('no-spin list: kind 1 as kind 2', LAUNCH, 'no_spin_kind == 1) across', 'no_spin_kind == 7) across'),
    ('no-spin list: first entry drawn for kind 0', LAUNCH, 'if (i == 0 && ball.no_spin_kind != 1 && ball.no_spin_kind != 2)', 'if (false)'),
    ('no-spin list: sign from half on', LAUNCH, 'draws[i].sign > 0.5f', 'draws[i].sign > 0.4f'),
    ('old no-spin list kept', LAUNCH, '    ball.no_spin_sequence = {};\n', ''),
]
KICK_FAULTS = [
    ('none (must pass)', KICK, '', ''),
    ('default roll of kind 4', KICK, 'natural_roll * -0.4f', 'natural_roll * -0.5f'),
    ('direction not corrected for the curve', KICK, 'return {s * v.z + c * v.x, v.y, c * v.z - s * v.x};', 'return v;'),
    ('time: tolerance 1 cm -> 2 cm', KICK, '- wanted) < 0.01f', '- wanted) < 0.02f'),
    ('time: rise limit', KICK, 'r_.rise <= 87.0f ? math::wrapped_degrees(std::fmax(-87.0f, r_.rise)) : 87.0f', 'math::wrapped_degrees(r_.rise)'),
    ('time: slow balls start at half the speed', KICK, '* low < 5.0f) low', '* low < 4.0f) low'),
    ('time: final rise ignored', KICK, 'if (r_.final_rise != 0.0f)', 'if (false)'),
    ('time: spin effects left out without spin', KICK, '  flight_.simplify(false);\n  Vec3 v;\n', '  Vec3 v;\n'),
    ('ground: 29 tries', KICK, 'tries < 30', 'tries < 29'),
    ('ground: ceiling', KICK, '* 3.3f + 3.2f', '* 3.3f + 3.1f'),
    ('ground: arrival speed not limited', KICK, 'slow_enough = speed - slower <= 0.0f', 'slow_enough = true'),
    ('ground: corrections not damped', KICK, '      else factor = (factor + 1.0f) * 0.5f;\n      v = scaled', '      v = scaled'),
    ('ground: no speed limit', KICK, 'if (speed_of(v) > most)', 'if (false)'),
    ('ground: least rise 10', KICK, 'std::fmax(10.0f, rise', 'std::fmax(9.0f, rise'),
    ('lofted: skill ignored', KICK, 's_.low_lofted_pass ? 3.5f : 4.2f', '4.2f'),
    ('lofted: weighted pass ignored', KICK, '(s_.weighted_pass && spin_.x < -4.0f) || ', ''),
    ('lofted: opponent not cleared', KICK, 'if (r_.clears_opponent) peak', 'if (false) peak'),
    ('lofted: flatness of the middle range', KICK, 'r_.flatness * 0.5f', 'r_.flatness * 0.6f'),
    ('lofted: first search 9 tries', KICK, 'std::fabs(top - peak) < kBallRadius', 'std::fabs(top - peak) < 0.1f'),
    ('lofted: vertical speed not reduced', KICK, 'up = up + -1.0f', 'up = up + -0.0f'),
    ('lofted: early stop', KICK, 'tries >= 6 ||', 'tries >= 5 ||'),
    ('lofted: chest height', KICK, 'chest = body * 0.85f', 'chest = body * 0.84f'),
    ('lofted: waist height', KICK, 'body * 0.6f <= chest ? std::fmax(0.0f, body * 0.6f)', 'body * 0.6f <= chest ? std::fmax(0.0f, body * 0.5f)'),
    ('lofted: peak not lowered when late', KICK, 'peak = peak + -0.2f', 'peak = peak + -0.0f'),
    ('lofted: late kicks not faster', KICK, 'late * 3.5f + 1.0f', 'late * 3.0f + 1.0f'),
    ('lofted: small correction when late', KICK, '(late + late) + 1.0f', 'late + 1.0f'),
    ('lofted: last speed correction', KICK, '        flat = flat + 0.5f > most_flat ? most_flat : std::fmax(0.0f, flat + 0.5f);', '        flat = flat;'),
    ('lofted: dropping pass goes on', KICK, 'if (dropping && top > 4.0f', 'if (false && top > 4.0f'),
    ('bounces: power of a vector of 4 taken as less exact', KICK, '(math::crt_pow(kept, static_cast<float>(i)) * 2.0f)', '(math::crt_pow(kept, static_cast<float>(i)) * 2.0000002f)'),
    ('bounces: rising arrival ignored', KICK, 'r_.rising_arrival ? 0 : 1', '1'),
    ('bounces: no limit of 10', KICK, 'kMostBounces = 10', 'kMostBounces = 12'),
    ('bounces: spin effects at the bounces', KICK, 'flight_.simplify(true)', 'flight_.simplify(false)'),
    ('no bounce: later corrections as strong as the first', KICK, 'n < 5.0f ? (n - 5.0f) / -5.0f : 0.0f', '1.0f'),
    ('arrival: ranges not opened again', KICK, '    speed_high = r_.most_start_speed, speed_low = r_.least_start_speed;\n', ''),
    ('arrival: rise limit of fast kicks', KICK, 'rise <= 30.0f ? Raise : Lower', 'rise <= 25.0f ? Raise : Lower'),
    ('fixed: rolling balls searched like flying ones', KICK, 'const float rise = !ground ?', 'const float rise = true ?'),
    ('fixed: early bounce allowed', KICK, 'wanted2 * 0.25f > static_cast<float>(first_touch)', 'false'),
    ('shot: from the point ahead', KICK, '  from_ = s_.path.point(0).position;\n', ''),
    ('shot: low shots as others', KICK, 'if (r_.shot_kind == KickRecord::kLowShot && peak > 1.7f)', 'if (false)'),
    ('shot: most rise', KICK, 'math::wrapped_degrees(rise + 8.0f)', 'math::wrapped_degrees(rise + 7.0f)'),
    ('shot: half degree', KICK, 'rise = math::wrapped_degrees(rise + -0.5f)', 'rise = math::wrapped_degrees(rise + -0.4f)'),
    ('lob: coarse steps in both rounds', KICK, '(fine ? 2.0f : 4.0f)', '4.0f'),
    ('lob: second round over the full range', KICK, 'if (fine) {', 'if (false) {'),
    ('drop: one round', KICK, 'for (int pass = 0; pass < 2; ++pass) {\n    float low = -100000.0f', 'for (int pass = 0; pass < 1; ++pass) {\n    float low = -100000.0f'),
    ('drop: direction from single steps', KICK, 'flight_.step((1.0f / rate_) * 3.0f);\n  return', 'flight_.step();\n  return'),
]
TOUCH_FAULTS = [
    ('none (must pass)', CONTROL, '', ''),
    ('first team always first', CONTROL, '(i + s.first_team * kPlayersPerTeam) % kPlayers', 'i'),
    ('players who may not touch the ball do', CONTROL, 'if (p.may_touch) return true;', 'return true;'),
    ('late touches from anywhere', CONTROL, 'z * z + x * x < 1.0f', 'true'),
    ('late touches long before the contact', CONTROL, '>= 2) return false', '>= 200) return false'),
    ('late touches of an action without contact', CONTROL, 'p.action_contact == 0 || ', ''),
    ('strength of the clean kick kept', CONTROL, 'strongest = player;  // the strength', 'strength = own, strongest = player;  // the strength'),
    ('contested kick beats a clean one', CONTROL, '((over_contested || !record.contested) && own > strength)', '(own > strength)'),
    ('clean kick does not beat a contested one', CONTROL, 'if (over_contested && !record.contested) {', 'if (false) {'),
    ('upward kicks not limited', CONTROL, 'if (record.kind == kUpward)', 'if (false)'),
    ('contested kicks counted with clean ones', CONTROL, 'if (contested > 0 && contested < touches)', 'if (false)'),
    ('sum, not mean', CONTROL, 'if (touches > 1) {', 'if (false) {'),
    ('same contested kick again', CONTROL, 'contested == touches && ball.collided', 'false && ball.collided'),
    ('repeated kick taken', CONTROL, 's.match_frame - s.last.frame < 3', 'false'),
    ('repeated kick refused for four frames', CONTROL, 's.match_frame - s.last.frame < 3', 's.match_frame - s.last.frame < 4'),
    ('repeated kick of another player refused', CONTROL, 's.last.squad_place == s.players[static_cast<size_t>(strongest)].squad_place', 'true'),
    ('repeated kick of the other team refused', CONTROL, 's.last.team == strongest / kPlayersPerTeam', 'true'),
    ('kind 8 launches', CONTROL, 'if (kind != kNoLaunch) apply_kick', 'apply_kick'),
    ('goal contact ignored', CONTROL, '!record.contested && ball.goal_contact.y >= 0.0f', 'false'),
    ('goal contact for contested kicks', CONTROL, '!record.contested && ball.goal_contact.y >= 0.0f', 'ball.goal_contact.y >= 0.0f'),
    ('goal contact from 70 degrees', CONTROL, '> 80.0f', '> 70.0f'),
    ('goal contact at any distance', CONTROL, 'twice + twice > square(ball.now.position - ball.goal_contact)', 'true'),
    ('goal contact also ahead', CONTROL, '(back.y * velocity.y + back.x * velocity.x) + back.z * velocity.z > 0.0f', 'true'),
    ('no-spin list left out', CONTROL, '    prepare_no_spin(ball.now, s.match_frame);\n', ''),
    ('shared kick as a normal one', CONTROL, 'shared ? FlightCause::Contact : FlightCause::Kick', 'FlightCause::Kick'),
    ('action 20 noted for a contested kick', CONTROL, 'record.contested && p.action != 20', 'record.contested'),
    ('special action in every variant', CONTROL, '(p.action_variant == 22 || p.action_variant == 23)', 'true'),
    ('note of the kick left out', CONTROL, '  ball.note = note;\n', ''),
    ('ball put below the ground', CONTROL, 'position.y >= kBallRadius ? position.y : kBallRadius', 'position.y'),
    ('ball put without its own rotation', CONTROL, 'math::multiply(rotation, ball.now.rotation)', 'rotation'),
    ('resting ball runs ahead', CONTROL, 'if (ball.resting) path', 'if (false) path'),
    ('landing outside the pitch counts', CONTROL, 'if (outside || restart)', 'if (restart)'),
    ('landing in a restart counts', CONTROL, 'if (outside || restart)', 'if (outside)'),
    ('restart: play 3 as the others', CONTROL, ' && pitch.play != 3', ''),
    ('restart 9 ignores its step', CONTROL, 'pitch.phase == 9 ? pitch.restart_step > 1', 'pitch.phase == 9 ? true'),
    ('flags of the frame kept', CONTROL, '  ball.new_path = ball.moved = ball.collided = ball.hit_goal = ball.kicked = ball.touched_body = false;\n', ''),
]
CONTACT_FAULTS = [
    ('none (must pass)', CONTACTS, '', ''),
    ('obstacles answer like bodies', CONTACTS, '(obstacle ? 0.1f : 1.0f)', '1.0f'),
    ('limbs have no direction of their own', CONTACTS, 'if (c.part != 3 && (c.part < 6 || c.part > 8)) return nullptr;', 'return nullptr;'),
    ('limb 6 turned like the others', CONTACTS, 'c.part == 6 ? kPart6 : kOthers', 'kOthers'),
    ('limbs 7 and 8 swapped', CONTACTS, 'c.part == 7 ? all.part7 : all.part8', 'c.part == 7 ? all.part8 : all.part7'),
    ('height counted in the way to the bar', CONTACTS, '(from.z - to.z) * (from.z - to.z) + (from.x - to.x) * (from.x - to.x)',
     '(from.z - to.z) * (from.z - to.z) + (from.x - to.x) * (from.x - to.x) + (from.y - to.y) * (from.y - to.y)'),
    ('goal frame not round', CONTACTS, 'if (is_goal) surface = round_goal(', 'if (false) surface = round_goal('),
    ('post above the bar', CONTACTS, 'earlier(t) && half + goal.height >= t * (ball.y - from.y) + from.y', 'earlier(t)'),
    ('bar wider than the goal', CONTACTS, 'earlier(t) && half + goal.half_width >= std::fabs(t * (ball.z - from.z) + from.z)', 'earlier(t)'),
    ('later crossing taken', CONTACTS, '(when < 0.0f || when > t)', 'true'),
    ('ball leaving the post bounces', CONTACTS, 'if ((out.y * relative.y + out.x * relative.x) + out.z * relative.z >= 0.0f) return found;', ''),
    ('contact distance kept on the round post', CONTACTS, 'return {place, unit(out), 0.0f};', 'return {place, unit(out), found.gap};'),
    ('rear frame counted as goal', CONTACTS, 'if (std::fabs(c.object_place.x) > goal.line + 1.0f) return Obstacle::GoalRear;', ''),
    ('bar outside the posts', CONTACTS, 'return between && ', 'return '),
    ('material: fast ball as a slow one', CONTACTS, ' - fast * 100.0f * 0.049999982f / 100.0f', ''),
    ('material: all parts alike', CONTACTS, 'return {0.7f, 0.4f};', 'return {0.75f, 0.45f};'),
    ('goal and others together', CONTACTS, 'if ((only_goal && !is_goal) || (no_goal && is_goal) || ', 'if ('),
    ('state 3 bounces', CONTACTS, '(c.kind == ContactKind::OtherBody && c.state == 3)', 'false'),
    ('gripping bodies bounce', CONTACTS, 'if (c.state == 1 || c.state == 2 || c.state == 6 || c.kind == ContactKind::Grip) {', 'if (false) {'),
    ('state 6 does not grip', CONTACTS, ' || c.state == 6', ''),
    ('kicker in the way of his own kick', CONTACTS, 'from_body ? ball.kick_shield != 0 && ball.last_player == c.player', 'from_body ? false'),
    ('ground object 14 counts', CONTACTS, '(c.kind == ContactKind::Object14 && c.normal.y >= 0.99999f) || ', ''),
    ('ball moving away bounces', CONTACTS, ' || w > 0.0f) continue;', ') continue;'),
    ('last body, not the first', CONTACTS, 'if (!body_known && w < 0.0f) {', 'if (w < 0.0f) {'),
    ('obstacle keeps the body', CONTACTS, 'if (!body_known) ball.body_player = kNoPlayer;', ''),
    ('contacts in quick succession take as much', CONTACTS, 'slide = (1.0f - ball.recent_contact) * m.slide + ball.recent_contact', 'slide = m.slide'),
    ('object 14 as others', CONTACTS, 'if (all.only_14) v =', 'if (false) v ='),
    ('ball always put at the contact', CONTACTS, 'if (all.goal_front || change(before.z, v.z) + change(before.x, v.x) >= 100.0f)', 'if (true)'),
    ('goal contact: ball not put there', CONTACTS, 'if (all.goal_front || change', 'if (change'),
    ('no gravity in quick contacts', CONTACTS, '  v.y = v.y - 9.80665f / rate * ball.recent_contact;\n', ''),
    ('through the ground', CONTACTS, 'if (ground > v.y / rate + ball.now.position.y) {', 'if (false) {'),
    ('faster after quick contacts', CONTACTS, 'if (ball.recent_contact > 0.0f && now > speed_before && now > 69.44446f)', 'if (false)'),
    ('no speed limit', CONTACTS, 'if (speed >= kMostSpeed) {', 'if (false) {'),
    ('no limit for the rise', CONTACTS, 'rise >= kMostRise', 'false'),
    ('spin: soft contacts as hard ones', CONTACTS, '(hard > 2.0f ? (hard < 6.0f ? (hard - 2.0f) * 0.25f : 1.0f) : 0.0f)', '1.0f'),
    ('spin limit left out', CONTACTS, 'if (turns > kMostSpin)', 'if (false)'),
    ('ball on the bar stays', CONTACTS, '  leave_bar(ball, s.goal);\n', ''),
    ('ball rolls into the wrong side of the bar', CONTACTS, 'x < 52.5f ? -0.5555556f : 0.5555556f', '0.5555556f'),
    ('goal contact of a gripping body left out', CONTACTS, 'if (all.weight != 0.0f) ball.goal_contact', 'if (false) ball.goal_contact'),
    ('surroundings of the raised pitch at its height', CONTACTS, 'off_plateau ? kRaisedPitchSurroundings : kRestingHeight', 'kRestingHeight'),
    ('contacts before the match runs', CONTACTS, 's.match_runs && ball.resting', 'ball.resting'),
    ('holder left out', CONTACTS, 'if (s.holder != kNoPlayer) ball.body_player', 'if (false) ball.body_player'),
    ('no shake of the corner flag', CONTACTS, 'if (all.corner_flag) shakes', 'if (false) shakes'),
    ('no shake of the goal', CONTACTS, 'if (all.goal_rear) shakes', 'if (false) shakes'),
    ('kick shield stays', CONTACTS, '  if (ball.kick_shield != 0) --ball.kick_shield;\n', ''),
    ('recent contact fades in one frame', CONTACTS, 'ball.recent_contact - 5.0f / s', 'ball.recent_contact - 500.0f / s'),
    ('path kept after a contact', CONTACTS, '      ball.new_path = true;\n', ''),
    ('holder of the ball kept', CONTACTS, '  ball.keeper = BallKeeper::Nobody;', '  '),
]
SET_PIECE_FAULTS = [
    ('none (must pass)', SET_PIECE, '', ''),
    # the launch
    ('curl limit of the turn 0.2 -> 0.25', SET_PIECE, 'c.curl > 0.2f) return', 'c.curl > 0.25f) return'),
    ('left foot turns like the right', SET_PIECE, 'if (left_footed) return c.curl <= 0.2f ? 1.0f : 358.0f;', ''),
    ('distance to the other goal', SET_PIECE, 's.attacks == 1 ? s.pitch.goal_line : -s.pitch.goal_line', 's.attacks != 1 ? s.pitch.goal_line : -s.pitch.goal_line'),
    ('way without the side', SET_PIECE, 'return std::fmax(std::fabs(static_cast<float>(s.attacks) * s.pitch.area_line - ball.x), std::fabs(ball.z));',
     'return std::fabs(static_cast<float>(s.attacks) * s.pitch.area_line - ball.x);'),
    ('high kick: height as for others', SET_PIECE, 'if (c.high()) return curl * 0.4f + (3.5f - c.lift * 0.4f);', ''),
    ('goal kick as high as a free kick', SET_PIECE, 'if (s.goal_kick) return 2.7f - c.lift * 0.6f;', ''),
    ('weak direct shot rises like others', SET_PIECE, 'if (c.power <= 0.15f) return 0.3f;', ''),
    ('player 1624 shoots like others', SET_PIECE, 's.taker.number_1624 ? 110.0f : 93.0f', '93.0f'),
    ('high kick not slower', SET_PIECE, 'return c.high() ? v + -5.0f : v;', 'return v;'),
    ('goal kick not faster', SET_PIECE, 's.goal_kick ? 103.0f : 101.5f', '101.5f'),
    ('speed set once', SET_PIECE, '  v = scaled(math::unit(v), measured * 1000.0f / (rate * 3600.0f));\n', ''),
    ('aim: half a second always 30 frames', SET_PIECE, 'static_cast<uint32_t>(s.world.steps_per_second) >> 1', '30'),
    ('forced power ignored', SET_PIECE, 's.set_kicking_power >= 0 ?', 'false ?'),
    ('no spin also at full power', SET_PIECE, 'if (c.no_spin && c.power < 1.0f)', 'if (c.no_spin)'),
    ('free kick style counts everywhere', SET_PIECE, 'if (static_cast<float>(s.attacks) * s.spot.x < 8.0f) style = 0;', ''),
    ('free kick style counts on the wing', SET_PIECE, 'if (std::fabs(s.spot.z) > s.pitch.area_half_width + 4.0f) style = 0;', ''),
    ('dipping needs the other skill', SET_PIECE, '(!s.taker.knuckle_shot || style == 8)', 'style == 8'),
    ('small spin: frame 0 as 0', SET_PIECE, 's.match_frame == 0 ? 1.0f : static_cast', 'static_cast'),
    ('outside of the foot as strong', SET_PIECE, 'if (outside && !s.taker.number_1624) most = most * outside_share;', ''),
    ('skill for the outside of the foot ignored', SET_PIECE, 's.taker.outside_curler && !s.taker.number_1624', 'false'),
    ('player 1624: curl not raised', SET_PIECE, 'if (special && size > 0.3f) size = size * 0.28f + 0.55f;', ''),
    ('goal kick always with backspin', SET_PIECE, 'if (s.goal_kick && s.goal_kick_backspin)', 'if (s.goal_kick)'),
    ('forward stick limit 0.8 -> 1', SET_PIECE, 'c.forward <= 0.8f ? std::fmax(0.3f, c.forward) : 0.8f', 'std::fmax(0.3f, c.forward)'),
    ('direct shot: strong curl keeps the roll', SET_PIECE, 'std::fabs(record.side_spin) <= 1.5f ?', 'true ?'),
    ('backspin limit -4 left out', SET_PIECE, 'std::fmax(-4.0f, distance * -0.1f)', 'distance * -0.1f'),
    # the error
    ('error: lift of exactly -0.1 as below it', SET_PIECE, 'if (lift < -0.1f) return {-5', 'if (lift <= -0.1f) return {-5'),
    ('error: curl outwards costs nothing', SET_PIECE, '(outside * spin.y <= 0.0f ? 0.0f : 5.0f)', '0.0f'),
    ('error: unused draw left out', SET_PIECE, '  random.below(2);  // drawn and not used\n', ''),
    ('error: middle not limited', SET_PIECE, 'wanted_middle <= 1.0f ? std::fmax(-0.7f, wanted_middle) : 1.0f', 'wanted_middle'),
    ('error: chance by power not limited', SET_PIECE, 'c.power > 0.65f ? 0.65f : std::fmax(0.35f, c.power)', 'c.power'),
    ('error: roll equal to the chance counts as above', SET_PIECE, 'up_roll > low_chance * 100.0f', 'up_roll >= low_chance * 100.0f'),
    ('error: same width twice', SET_PIECE, 'narrow_up ? 4.0f : 1.5f', 'narrow_up ? 1.5f : 4.0f'),
    ('error: side not mirrored for the left foot', SET_PIECE, 'random.bell(narrow_up ? 4.0f : 1.5f, middle)) * outside', 'random.bell(narrow_up ? 4.0f : 1.5f, middle))'),
    ('error: speed chance the same for all', SET_PIECE, 'up <= 0.1f || side <= 0.1f ? 40 : 70', '40'),
    ('error: spin less and more swapped', SET_PIECE, '0.0f > against ? against + against : against * 0.5f', '0.0f < against ? against + against : against * 0.5f'),
    ('error: tilt the other way', SET_PIECE, 'rise = tilt_cos * velocity.y - tilt_sin * level', 'rise = tilt_cos * velocity.y + tilt_sin * level'),
    ('error: a goal kick goes up and down too', SET_PIECE, 'return {0.0f, 2.0f, 0.02f, 0.0f};', 'return {1.0f, 2.0f, 0.02f, 0.0f};'),
    ('second draw never', SET_PIECE, 's.size != SetPieceError::Shot || !enters', 'true || !enters'),
    ('second draw also for the first place behind the line', SET_PIECE, 'if (was_behind && from_middle(p)', 'if (from_middle(p)'),
    ('second draw: same distance for both goals', SET_PIECE, 'return std::fabs(p.x - kBallRadius);', 'return std::fabs(p.x) - kBallRadius;'),
    ('second draw anywhere in the goal', SET_PIECE, ' && std::fabs(p.z) > inside - 1.0f', ''),
    ('second draw above the bar', SET_PIECE, ' && under > p.y', ''),
    ('second draw starts from the first error', SET_PIECE, '    velocity = meant;\n', ''),
    ('second draw as likely for all', SET_PIECE, '(poor * poor) * 100.0f', '50.0f'),
    # the generator
    ('generator: one constant', RANDOM, '0x4513u', '0x4515u'),
    ('generator: limit by scaling, not remainder', RANDOM, 'std::min(v, 32767) % (limit != 0 ? limit : 1)', 'std::min(v, 32767) * limit / 32768'),
    ('bell curve: exact logarithm', RANDOM, 'std::round(4096.0 * std::log((i == 0 ? 0.1 : i) / kLogSteps))', '4096.0 * std::log((i == 0 ? 0.1 : i) / kLogSteps)'),
    ('bell curve: first value 0', RANDOM, 'i == 0 ? 0.1 : i', 'i == 0 ? 0.5 : i'),
    ('bell curve: value outside not drawn again', RANDOM, 'if (whole >= 0 && whole <= 99) return whole;', 'return whole < 0 ? 0 : whole > 99 ? 99 : whole;'),
    ('bell curve: second value from new numbers', RANDOM, '{angle + 90.0f, angle}', '{angle + 90.0f}'),
]
MATH_FAULTS = [
    ('none (must pass)', CRT, '', ''),
    ('two digits missing in a constant of the power function', CRT, '0x1.9999999bac6d4p-7', '0x1.99999bac6d4p-7'),
    ('cosine changes method at the limit of the sine', CRT, 'cosine ? 500000.0 : 16000000.0', 'cosine ? 16000000.0 : 16000000.0'),
    ('sine keeps the sign of a NaN only', CRT, 'return magnitude > kInfinity ? quiet(x) : from(kInvalid);\n  const double d = x, a = std::fabs(d);\n  if (a <= kQuarterPi) {\n    if (a >= 0x1p-7)',
     'return magnitude > kInfinity ? quiet(x) : from(kInvalid & ~kSign);\n  const double d = x, a = std::fabs(d);\n  if (a <= kQuarterPi) {\n    if (a >= 0x1p-7)'),
    # regrouping the tangent's last line is no fault: the full run shows equal results for all 2^32 inputs
    ('tangent: one digit of a coefficient', CRT, '0x1.27e84a3e73a2ep+0', '0x1.27e84a4e73a2ep+0'),
    ('arcsine in double precision', CRT, 'const float r = 0.5F * (1.0F - y), s = std::sqrt(r)', 'const float r = 0.5F * (1.0F - y), s = static_cast<float>(std::sqrt(static_cast<double>(r)) + 1e-9)'),
    ('arccosine tail left out', CRT, '(s * u - tail)', '(s * u)'),
    ('arctangent limit 7/16 -> 6/16', CRT, 'v < 7.0 / 16', 'v < 6.0 / 16'),
    ('arctangent of two values: index rounded down', CRT, '256 * ratio + 0.5', '256 * ratio'),
    ('exponential: small results become 0 early', CRT, 'scaled < -9600.0', 'scaled < -9500.0'),
    ('logarithm: table tail left out', CRT, ' + from(tables::kLnTail[index]))', ')'),
    ('power: negative base with odd exponent', CRT, 'whole & 1 ? Parity::kOdd', 'whole & 2 ? Parity::kOdd'),
    ('remainder of an infinite value', CRT, 'if ((bits(x) & ~kSign) == kInfinity) return from(kInvalid);\n  if ((bits(y)', 'if ((bits(y)'),
    ('game sine: table not rounded', ANGLE, ' * 1e6) / 1e6)', ' * 1e9) / 1e9)'),
    ('game sine: one turn off at 360 only above', ANGLE, 'else if (a >= 360.0F)', 'else if (a > 360.0F)'),
    ('game arctangent: quarter turn is 0 for y = 0', ANGLE, 'return y > 0.0F ? kHalfPi : -kHalfPi;', 'return y > 0.0F ? kHalfPi : y < 0.0F ? -kHalfPi : 0.0F;'),
    ('game arctangent: third as 0.3333', ANGLE, 'third = 0x1.555556p-2F', 'third = 0.3333F'),
]
CHOICE = 'src/game/match/kick_choice.cpp'
CHOICE_FAULTS = [
    ('none (must pass)', CHOICE, '', ''),
    ('receiver height always of player 0', CHOICE, 'on_pitch(receiver) ? static_cast<size_t>(receiver) : 0', 'on_pitch(receiver) ? 0 : 0'),
    ('own next touch: turn of the player ignored', CHOICE, 'math::wrapped_degrees(next.turn), s.kicker.facing', '0.0f, s.kicker.facing'),
    ('own next touch: pace of the movement ignored', CHOICE, ' / next.pace', ''),
    ('own next touch: not contested', CHOICE, '  record.contested = true;\n', ''),
    ('through pass as a pass', CHOICE, 'case kAimThroughPass:\n', 'case -99:\n'),
    ('push as a pass', CHOICE, 'case kAimPush:', 'case -99:'),
    ('low cross as a lofted pass', CHOICE, '    case kAimLowCross:', '    case -99:'),
    ('clearance as a lofted pass', CHOICE, 'case kAimClearance:', 'case -99:'),
    ('free kick from open play as a shot', CHOICE, 'if (s.aim_kind == kAimFreeKick) return', 'if (false) return'),
    ('no chip shots', CHOICE, 's.command.through_air() ? chip_shot : shoot', 's.command.through_air() ? shoot : shoot'),
    ('level speed never kept', CHOICE, 's.kicker.state == 4', 'false'),
    ('request for the nearest mate stays', CHOICE, 'random), true};', 'random), false};'),
    ('corner without power launched', CHOICE, 'command.power > 0.0f ?', 'command.power >= 0.0f ?'),
    ('free kick of a user as one of the computer', CHOICE, '!s.taker_by_user && ', ''),
    ('free kick of the computer along the ground at a height', CHOICE, 'command.wish.note.aim.y > 0.0f', 'command.wish.note.aim.y >= 0.0f'),
    ('penalty starts from the wish', CHOICE, '      KickRecord record;\n      penalty', '      KickRecord record = command.wish;\n      penalty'),
    ('kick type not noted', CHOICE, 'if (s.aim_kind == kAim27 && s.kick_type)', 'if (false)'),
    ('notes of waiting actions left out', CHOICE, 'if (s.kicker.action == kQuickRestartReady) record.of_action', 'if (false) record.of_action'),
    ('foot of the next kick: no draw', CHOICE, 'static_cast<float>(random.either_way(50))', '0.0f'),
    ('foot of the next kick: weak foot as the strong one', CHOICE, '!s.kicker.abilities.left_footed : s', 's.kicker.abilities.left_footed : s'),
    ('staged kicks with an error', CHOICE, 's.staged ? 0 : s.kicker.action', 's.kicker.action'),
    ('height of the receiver of the wish', CHOICE, 'solving(s, record.receiver)', 'solving(s, s.command.wish.receiver)'),
    ('planned flight without spin always kept', CHOICE, 'if (!out.foot->kick.no_spin) record', 'if (false) record'),
    ('deviation not noted', CHOICE, '        record.note.deviation = out.foot->kick.deviation;\n', ''),
    ('special movements of a pass not noted', CHOICE, 'if (out.foot->pass) record', 'if (false) record'),
    ('error of a cross for a direct free kick', CHOICE, 'direct ? SetPieceError::Shot : SetPieceError::Cross', 'SetPieceError::Cross'),
    ('corner without an error', CHOICE, '    case kSecondFreeKickCross:\n    case kCorner:\n    case kFreeKickShot:', '    case kSecondFreeKickCross:\n    case kFreeKickShot:'),
    ('spin about the flight lost', CHOICE, ', record.spin_about_flight = kick.spin.z', ''),
]
AIM = 'src/game/match/restart_aim.cpp'
AIM_FAULTS = [
    ('none (must pass)', AIM, '', ''),
    ('penalty: finishing ignored', AIM, 'static_cast<float>(ability.finishing) * 0.4f', '0.0f'),
    ('penalty: skill not a whole number', AIM, 'static_cast<float>(static_cast<int32_t>(static_cast<float>(a.place_kicking) * 0.6f + static_cast<float>(ability.finishing) * 0.4f))', '(static_cast<float>(a.place_kicking) * 0.6f + static_cast<float>(ability.finishing) * 0.4f)'),
    ('penalty: chip as a usual one', AIM, 'c.through_air()', 'false'),
    ('penalty: specialist ignored', AIM, 'ability.has(Skill::PenaltySpecialist)', 'false'),
    ('penalty of a staged scene scattered', AIM, 'if (a.keeps_target) return;', ''),
    ('distance on the ground', AIM, 'math::length(a.ball - aim)', 'math::length(Vec3{a.ball.x - aim.x, 0.0f, a.ball.z - aim.z})'),
    ('skill not squared', AIM, '  skill = skill * skill;\n', ''),
    ('length before side', AIM, 'aim.z = aim.z + shift(random.either_way(size));\n    aim.x = aim.x + shift(random.either_way(size));', 'aim.x = aim.x + shift(random.either_way(size));\n    aim.z = aim.z + shift(random.either_way(size));'),
    ('height as often down as up', AIM, 'random.chance(75)', 'random.chance(50)'),
    ('shot at a target under the ground', AIM, '  aim.y = aim.y + shift(up ? change : -change);\n  if (aim.y < 0.0f) aim.y = 0.0f;', '  aim.y = aim.y + shift(up ? change : -change);'),
    ('level of the team ignored', AIM, 'static_cast<float>(a.team_level)', '0.0f'),
    ('quick shot as a cross', AIM, '    case kQuickShot: at_goal = true; break;', '    case kQuickShot: break;'),
    ('corner not set up', AIM, '    case kCorner: break;', ''),
    ('goal kick scattered', AIM, 'case kGoalKick: return read_stick(c, false, a.kicker.abilities.left_footed);', 'case kGoalKick: break;'),
    ('scattered with power', AIM, 'c.power <= 0.0f && aim.y >= 0.0f', 'aim.y >= 0.0f'),
    ('curl of the wrong foot', AIM, 'left_footed ? -1.0f : 1.0f', 'left_footed ? 1.0f : -1.0f'),
    ('curl with the stick', AIM, 'stick.x >= 0.0f ? -1.0f : 1.0f', 'stick.x >= 0.0f ? 1.0f : -1.0f'),
]
NET, FRAME = 'src/game/match/goal_net.cpp', 'src/game/match/ball_frame.cpp'
WHOLE, SEARCH, MESH = 'src/game/match/match_frame.cpp', 'src/game/match/ball_collision.cpp', 'src/engine/formats/geom/geom.cpp'
PORT_TEST = ('tests/game/match_port_test.cpp', 'src/tools/me/match_port.cpp', 'src/tools/me/move_port.cpp', 'src/platform/pc/exe_tables.cpp', PATH, LAUNCH, KICK, CONTROL, CONTACTS, SET_PIECE, RANDOM, *OPEN_KICK, NET, FRAME, WHOLE, SEARCH, MESH, MOTION, DECODER, CRT, ANGLE)
FRAME_FAULTS = [
    ('none (must pass)', NET, '', ''),
    ('net of the other end not turned around', NET, '!(ball.position.x >= 0.0f)', 'false'),
    ('ball outside seen from inside', NET, 'if (side == GoalSide::Beside) {', 'if (false) {'),
    ('faces of the inside for a ball outside', NET, 'const std::span<const Face> faces = side == GoalSide::InGoal ?', 'const std::span<const Face> faces = side != GoalSide::Pitch ?'),
    ('mesh pulls as hard on the way back', NET, 'along > 0.0f ? 0.25f : 1.0f', '1.0f'),
    ('mesh does not slow down', NET, '        v = per_axis(v, weave.keep);\n', ''),
    ('rope on the ground stops every ball', NET, 'weave.thread == Thread::GroundRope && before', 'false && before'),
    ('cord also sends back a ball that leaves', NET, 'if (!(along < 0.0f) || ', 'if ('),
    ('speed before the last cord forgotten', NET, '      before = v;\n', ''),
    ('no spin from the net', NET, 'if (v.x != before.x || v.y != before.y || v.z != before.z)', 'if (false)'),
    ('no weight in the net', NET, '  ball.velocity.y -= 9.80665f / steps_per_second;\n', ''),
    ('no bounce in the goal', NET, 'if (ball.position.y <= kOnGround &&', 'if (false &&'),
    ('depth of the net the same at every height', NET, '(back_at_ground - front_) * (1.0f - up)', '(back_at_top_ - front_) * (1.0f - up)'),
    ('goal side: kept until the ball is back', FRAME, '    if (!(std::fabs(ball.last_position.x) > pitch.goal.line)) ball.goal_side', '    ball.goal_side'),
    ('goal side: judged anew in every frame', FRAME, '} else if (ball.goal_side == GoalSide::Pitch) {', '} else {'),
    ('goal side: by the middle of the frame', FRAME, 'place.y = height_at(place.x, from, now);\n  } else {', 'place.y = now.y;\n  } else {'),
    ('goal side: bar without thickness', FRAME, 'goal.bar_thickness * 0.5f + goal.height > place.y', 'goal.height > place.y'),
    ('goal side: posts without thickness', FRAME, 'goal.post_thickness * 0.5f + goal.half_width', 'goal.half_width'),
    ('part of the net outside by places', FRAME, 'ball.position.y - ball.velocity.y', 'ball.position.y'),
    ('contact in the net not noted', FRAME, '  ball.new_path = ball.collided = true;\n', '  ball.new_path = true;\n'),
    ('area: ball outside with its middle', FRAME, 'place.x - side_of(place.x) * kBallRadius, place.z - side_of(place.z) * kBallRadius', 'place.x, place.z'),
    ('area of a placed ball', FRAME, 'ball.cause == FlightCause::Placed ? 0', 'false ? 0'),
    ('area: corner counts for the touchline', FRAME, 'along > length ? kPastGoalLine', 'across <= pitch.half_width ? kPastGoalLine'),
    ('place on the line from the start of the frame', FRAME, 'closest.place = on_way(from, now, *meeting(from, now, a, b))', 'closest.place = from'),
    ('place behind the line on the line', FRAME, '((pitch.half_width + kBallRadius) + 0.01f)', 'pitch.half_width'),
    ('place behind the line: the second one', FRAME, 'first > *share', 'true'),
    ('leaving noted in every frame outside', FRAME, ' && (last_area & kInside) != 0', ''),
    ('surface compared with the own copy', FRAME, 's.touch.path.surface != s.surface', 'path.surface != s.surface'),
    ('surface not given to the ball', FRAME, ', ball.now.surface = ball.path_end.surface = s.surface', ''),
    ('kick reported without a kick', FRAME, 'if (ball.kicked && on_pitch(ball.kicker))', 'if (on_pitch(ball.kicker))'),
    ('last holder instead of the first', FRAME, 'for (int i = kPlayers - 1; i >= 0; --i)', 'for (int i = 0; i < kPlayers; ++i)'),
    ('scene does not come before hands', FRAME, 'if (s.in_hands && !s.in_scene)', 'if (s.in_hands)'),
    ('hands after the touches', FRAME, '  take_touches(ball, s.touch);\n  if (s.in_scene)', '  take_touches(ball, s.touch);\n  if (s.in_hands && !s.in_scene) place_ball(ball, s.in_hands->position, s.in_hands->rotation);\n  if (s.in_scene)'),
    ('path not renewed', FRAME, '  rebuild_path(ball, path, s.touch.constants, s.touch.world, s.situation);\n', ''),
    ('keeper of the ball', FRAME, 's.in_scene ? BallKeeper::Scene : s.in_hands', 's.in_hands'),
]
# The test reads its recorded movements itself: give any word for the calls file. It counts movements, so only a fault that makes fewer of them equal is noticed.
SEARCH_FAULTS = [
    ('none (must pass)', SEARCH, '', ''),
    ('ball of the inner search as large as the ball', SEARCH, 'kCore = 0.9f', 'kCore = 1.0f'),
    ('first look with the ball itself', SEARCH, 'kReach = kBallRadius + 0.01f', 'kReach = kBallRadius'),
    ('first look 2 cm larger', SEARCH, 'kReach = kBallRadius + 0.01f', 'kReach = kBallRadius + 0.02f'),
    ('no limit of the faces', SEARCH, 'kMostFaces = 32', 'kMostFaces = 1000'),
    ('groups of three', SEARCH, 'kGroup = 4', 'kGroup = 3'),
    ('groups of five', SEARCH, 'kGroup = 4', 'kGroup = 5'),
    ('one halving less', SEARCH, 'kHalvings = 8', 'kHalvings = 7'),
    ('faces in the order of the file', SEARCH, '    std::ranges::stable_sort(candidates, {}, &Candidate::order);\n', ''),
    ('face seen from behind counts', SEARCH, 'if (height < 0) return {};', ''),
    ('touch at the start not first', SEARCH, 'return distance - radius;', 'return 0.0f;'),
    ('touch at the start does not count', SEARCH, 'ball.at(earliest.value_or(0))', 'ball.at(earliest.value_or(kSteps))'),
    ('face touched last in the group', SEARCH, '*time < *earliest', '*time > *earliest'),
    ('place at the end of the frame', SEARCH, 'const Vec3 place = ball.at(earliest.value_or(0));', 'const Vec3 place = to;'),
    ('time without the walk', SEARCH, 'const float step = half + half;', 'return low; const float step = half + half;'),
    ('place on the face, not between ball and face', SEARCH, 'plus(touch.place, -depth / 2, contact.normal)', 'touch.place'),
    ('edges of a face not looked at', SEARCH, 'if (!first) return {};', 'return {};'),
    ('order by time, not by way', SEARCH, 'return time * time * size;', 'return time;'),
    ('face with its other side', SEARCH, 'crossed(corners[1] - corners[0], corners[2] - corners[0])', 'crossed(corners[2] - corners[0], corners[1] - corners[0])'),
]
# The test is ball_follow.py, which follows a recorded match with goals; give any word for the calls file.
FOLLOW_FAULTS = [
    ('none (must pass)', WHOLE, '', ''),
    ('keeper kept through the contacts', CONTACTS, '  ball.keeper = BallKeeper::Nobody;', '  '),
    ('end of the frame runs during restarts', FRAME, 'if (step != kSceneRunsOut) return false;', 'if (step != kSceneRunsOut) return true;'),
    ('landings kept while the scene runs out', FRAME, 'path.drops = path.bounces = {};', ''),
    ('end of the frame runs while the scene runs out', FRAME, 'return stopped;', 'return true;'),
    ('end of the frame waits in open play', FRAME, 'step <= kLastPlay', 'step < kLastPlay'),
    ('end of the frame waits when the ball is placed', FRAME, 'step == kBallAtNewPlace || ', ''),
    ('scene does not move the ball', FRAME, 'if (scene || step', 'if (step'),
    ('goal line not looked at', WHOLE, '  follow_goal_line(ball, path, state.ball_report.published, stadium.pitch, stadium.net, stadium.world.steps_per_second);\n', ''),
    ('contacts with obstacles left out', WHOLE, '  contacts.insert(contacts.end(), obstacles.rbegin(), obstacles.rend());\n', ''),
    ('obstacles in the other order', WHOLE, 'obstacles.rbegin(), obstacles.rend()', 'obstacles.begin(), obstacles.end()'),
    ('frame not begun', WHOLE, '  begin_ball_frame(ball);\n', ''),
    ('rotation not normalised', WHOLE, ' ball.now.rotation = normalised(ball.now.rotation);', ' {}'),
    ('contacts before the step', WHOLE, '  advance_ball(ball, state.ball_path.next, stadium.ball, stadium.world, around.pace, around.controlled);\n', ''),
    ('path of the frame after', WHOLE, '.path = path, .constants', '.path = state.ball_path.next, .constants'),
    ('kicks left out', WHOLE, '.kicks = state.kicks, ', '.kicks = {}, '),
]
# The whole frame again, on recorded calls that put the match into every step (port_check.py frames <n>:steps).
WHOLE_FAULTS = [f for f in FOLLOW_FAULTS if 'obstacles' not in f[0]] + [
    ('rest flag from the end of the frame', WHOLE, '  state.ball.resting = state.held_ball.held;', '  '),
    ('ball stays in the hands while the scene runs out', WHOLE, ' state.held_ball = {};', ' {}'),
    ('hands not looked at', WHOLE, 'if (state.held_ball.held) rest.in_hands = state.held_ball.place;', ''),
    ('rounded on its new place', WHOLE, 'around.play_step != kBallAtNewPlace && ', ''),
    ('rounded without the end of the frame', WHOLE, '  }\n}\n\n}  // namespace', '  } else ball.now.rotation = normalised(ball.now.rotation);\n}\n\n}  // namespace'),
]
# suite: sources of the test (the rest comes from the built libraries), faults, start of the test's command line
SUITES = {'ball': ((MOTION, DECODER, 'tests/game/ball_motion_replay_test.cpp', CRT), BALL_FAULTS, []),
          'path': (PORT_TEST, PATH_FAULTS, []),
          'launch': (PORT_TEST, LAUNCH_FAULTS, []),
          'kick': (PORT_TEST, KICK_FAULTS, []),
          'touch': (PORT_TEST, TOUCH_FAULTS, []),
          'frame': (PORT_TEST, FRAME_FAULTS, []),
          'contact': (PORT_TEST, CONTACT_FAULTS, []),
          'search': ((SEARCH, MESH, 'tests/game/ball_collision_test.cpp', MOTION, PATH, LAUNCH, DECODER, CRT, ANGLE), SEARCH_FAULTS, []),
          'whole': (PORT_TEST, WHOLE_FAULTS, []),
          'follow': (PORT_TEST[1:], FOLLOW_FAULTS, ['python3', 'src/tools/me/ball_follow.py']),
          'setpiece': (PORT_TEST, SET_PIECE_FAULTS, []),
          'choice': (PORT_TEST, CHOICE_FAULTS, []),
          'aim': (PORT_TEST, AIM_FAULTS, []),
          'math': ((CRT, ANGLE, 'src/tools/me/crt_check.cpp'), MATH_FAULTS, ['verify'])}
COMPILE = ['c++', '-std=c++20', '-O2', '-ffp-contract=off', '-Isrc/engine', '-Isrc/platform']
LIBRARIES = ['build-opt/libpes_game.a', 'build-opt/libpes_engine.a', '-lz']  # what the changed sources do not hold themselves; build it before


def compiled(source: str, to: str, include: str) -> str:
    """The error message, empty when it worked."""
    return subprocess.run([*COMPILE, '-Isrc/game', '-I' + include, '-c', source, '-o', to], capture_output=True, text=True).stderr[:300]


def number_faults(source: str) -> list[tuple[str, str, object, str]]:
    """One fault for each number: 2 percent more for a fraction, 1 more for a whole number, another label for a case. Tables of bytes stay out."""
    text = open(source, encoding='utf-8').read()
    code = re.sub(r'//[^\n]*|#[^\n]*|constexpr KickType kTypes.*?;', lambda m: ' ' * len(m.group()), text, flags=re.S)
    faults: list[tuple[str, str, object, str]] = [('none (must pass)', source, '', '')]
    for m in re.finditer(r'(?<![\w.])(\d+\.\d+)f|(?<![\w.])(\d+)(?![\w.])', code):
        if m[1]: new = '%.9gf' % (float(m[1]) * 1.02 + (0.01 if float(m[1]) == 0 else 0))
        else: new = str(int(m[2]) + (100000 if re.search(r'case $', code[:m.start()]) else 1))
        if m[1] and not re.search(r'[.e]', new): new = new[:-1] + '.0f'
        line = text.count('\n', 0, m.start()) + 1
        faults.append(('line %d: %s -> %s  in  %s' % (line, m.group(), new, text.splitlines()[line - 1].strip()[:110]), source, (m.start(), m.end()), new))
    return faults


def run(suite: str, i: int, cases: str, scratch: str) -> tuple[str, bool, str]:
    """The unchanged sources must be compiled already: <scratch>/<name>.o."""
    sources, faults, command = SUITES[suite]
    name, path, old, new = faults[i]
    d = os.path.join(scratch, 'fault%02d' % i)
    os.makedirs(d, exist_ok=True)
    objects = [os.path.join(scratch, os.path.basename(p) + '.o') for p in sources]
    if old:
        text = open(path, encoding='utf-8').read()
        if isinstance(old, tuple): text = text[:old[0]] + new + text[old[1]:]
        elif text.count(old) != 1: return name, False, 'the source no longer contains the text to change exactly once'
        else: text = text.replace(old, new)
        changed = os.path.join(d, os.path.basename(path))
        open(changed, 'w', encoding='utf-8').write(text)
        objects[sources.index(path)] = changed + '.o'
        if error := compiled(changed, changed + '.o', os.path.dirname(path)): return name, False, 'does not compile: ' + error
    exe = os.path.join(d, 'replay')
    whole = suite == 'follow'                           # the test is a script that loads the port
    b = subprocess.run(['c++', *(['-shared'] if whole else []), *objects, *LIBRARIES, '-o', exe], capture_output=True, text=True)
    if b.returncode: return name, False, 'does not link: ' + b.stderr[:300]
    r = subprocess.run([*command, exe] if whole else [exe, *command, *cases.split(',')], capture_output=True, text=True, timeout=300)
    if whole: return name, (r.returncode == 0) == (i == 0) and r.returncode in (0, 1), ' '.join(' '.join(l.split()) for l in r.stdout.splitlines() if 'DIFFERENT' in l)
    differ = ' / '.join(l.split(',')[1].split('(')[0].strip()
                        for l in r.stdout.splitlines() if ' states, ' in l) or ' / '.join(' '.join(l.split()) for l in r.stdout.splitlines() if ' calls, ' in l and ', 0 differ' not in l) or ' / '.join(l.split(':')[0][:28] for l in r.stdout.splitlines() if 'blocks differ' in l)
    return name, (r.returncode == 0) == (i == 0) and r.returncode in (0, 1), differ


def main() -> None:
    suite, cases, scratch = sys.argv[1:4]
    if suite.startswith('numbers:'):
        source, _, nth = suite[8:].partition('/every ')
        faults = number_faults(source)
        SUITES[suite] = (PORT_TEST if source in PORT_TEST else (*PORT_TEST[:4], source), faults[:1] + faults[1::int(nth or 1)], [])
    sources, faults, _ = SUITES[suite]
    if len(sys.argv) > 4:
        again = {re.sub(r'\s+', '', l[4:])[:60] for l in open(sys.argv[4], encoding='utf-8') if l.startswith('BAD')}
        faults[1:] = [f for f in faults[1:] if re.sub(r'\s+', '', f[0])[:60] in again]
    os.makedirs(scratch, exist_ok=True)
    with ThreadPoolExecutor(2) as pool:
        errors = list(pool.map(lambda p: compiled(p, os.path.join(scratch, os.path.basename(p) + '.o'), os.path.dirname(p)), sources))
        if any(errors): sys.exit('does not compile: ' + ''.join(errors))
        results = list(pool.map(lambda i: run(suite, i, cases, scratch), range(len(faults))))
    for name, good, note in results if not suite.startswith('numbers:') else [r for r in results if not r[1]]: print('%-4s %-55s %s' % ('ok' if good else 'BAD', name, note))
    detected = sum(good for _, good, _ in results[1:])
    print('unchanged code passes: %s; faults detected: %d of %d' % (results[0][1], detected, len(faults) - 1))
    sys.exit(0 if all(good for _, good, _ in results) else 1)


if __name__ == '__main__': main()
