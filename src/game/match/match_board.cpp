#include "match/match_board.h"

#include <algorithm>
#include <numeric>

#include "match/action_groups.h"
#include "match/ball_plans.h"
#include "match/dodge_choice.h"
#include "match/gait.h"
#include "match/match_state.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/player_contacts.h"
#include "match/player_frame.h"
#include "match/player_frame_kick.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kTraps = 7, kSkill = 18;
constexpr Vec3 kAway{0.0f, 0.0f, 1000.0f};   // somebody who does not play is near nothing

Vec3 watched(const Gaze& gaze, const Vec3& ball) { return gaze.steps_kind == Gaze::place ? gaze.steps_at : ball; }

}  // namespace

MatchBoard board_of(const MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  const BallPath& ball = state.ball_path.published;
  const int32_t owner = state.control.owner;
  MatchBoard b{.ball = ball, .pitch = match.pitch, .rate = match.rate, .owner = owner, .next = state.next_play.expected, .next_place = state.next_play.place, .phase = match.phase, .frame = match.frame,
               .restart = {match.restart, match.restart_side, match.taker}, .staged = match.staged};
  b.kept = state.distances;
  for (size_t p = 0; p < b.players.size(); ++p) {
    BoardPlayer& o = b.players[p];
    const auto number = static_cast<int32_t>(p);
    Arrival& arrival = b.arrivals[static_cast<size_t>(side_of(number))][p % 11];
    o.place = o.aim = kAway;
    arrival = {kNoPlayer, static_cast<float>(BallPath::kPoints)};
    const PlayerMovement& motion = state.motion[p];
    const PlayerAction& action = state.actions[p];
    if (state.bodies[p].now.clip < 0) continue;
    o.place = motion.position, o.step = motion.position - motion.position_before, o.facing = motion.facing, o.gait = gait_of(state, p, setting.animation, match.rate);
    o.expected = expected_step(o.step, o.facing, o.gait, match.rate), o.aim = action.target;
    o.action = action.kind, o.clip = motion.clip, o.row = action.kind == kTraps ? action.trap.row : action.kind == kSkill ? action.skill.row : -1;
    o.played = frames_played(state.bodies[p], motion.clip, {setting.animation, 1.0f, match.rate});
    if (has_touch(action.kind)) o.touch = shown_touch_frame(state, p, setting.animation, match.rate), o.limb = limb_at_ball(setting.animation.info, motion, action.touch);
    o.sent_way = level_squared(motion.position_before, action.target) == 0.0f ? motion.facing : direction(motion.position_before, action.target);
    o.way = motion.way, o.kmh = kmh_from(level(o.step, {}), match.rate), o.ball_way = asked_way_of(action), o.looks_at = watched(state.gazes[p], ball.point(0).position);
    if (const PlayerBody::Glide& glide = state.bodies[p].glide; glide.frames != 0) o.glides = glide.frames - glide.frame;
    o.touched = state.control.touch_player == number && match.frame - state.control.touch_frame < action.frames;
    o.gave_up = is_open_play_kick(action.kind) && action.kick.step == KickStep::broken_off;
    o.in_net = action.kind == kDodge && action.dodge.step == 1;
    o.has_way = action.pace != 0, o.work = action.task, o.height_cm = static_cast<int32_t>(setting.builds[p].height), o.jump = setting.builds[p].jump;
    o.meets_ball = state.plans[p].at, o.newest_meeting = state.plans[p].newest, o.soon = state.plans[p].soon, o.run_frames = state.plans[p].run_frames;
    arrival = {number, state.plans[p].listed};
  }
  for (auto& side : b.arrivals) std::ranges::stable_sort(side, {}, &Arrival::frames);
  for (size_t side = 0; side < 2; ++side) b.last_line[side] = lines_of(state, match, side).back;
  return b;
}

TeamLines lines_of(const MatchState& state, const MoveMatch& match, size_t side, int32_t* at_offside_line) {
  const float up = side == 0 ? 1.0f : -1.0f, goal_line = match.pitch.goal.line;
  float front = -goal_line, last = goal_line;                // of all but the goalkeeper
  std::array<float, 2> rearmost{};                           // of all: how far back the two last ones reach, never beyond the halfway line
  std::array<int32_t, 2> who{kNoPlayer, kNoPlayer};
  int32_t men = 0;
  for (size_t p = 11 * side; p < 11 * side + 11; ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    const PlayerMovement& motion = state.motion[p];
    const Stance& s = state.bodies[p].stance;
    const float x = up * motion.position.x;
    float reach = x;
    const auto counts = [&](const Vec3& joint, float more) { reach = std::min(reach, up * (motion.position.x + math::turned(joint, motion.facing).x) - more); };
    counts(s.head, 0.15f), counts(s.belly, 0.15f);
    for (const Vec3& joint : {s.left_foot, s.right_foot, s.left_knee, s.right_knee}) counts(joint, 0.06f);
    counts(s.left_toes, 0.0f), counts(s.right_toes, 0.0f);
    if (reach < rearmost[0]) rearmost = {reach, rearmost[0]}, who = {static_cast<int32_t>(p), who[0]};
    else if (reach < rearmost[1]) rearmost[1] = reach, who[1] = static_cast<int32_t>(p);
    ++men;
    if (static_cast<int32_t>(p) != match.goalkeepers[side]) front = std::max(front, x), last = std::min(last, x);
  }
  TeamLines lines;                                           // with nobody but the goalkeeper on the pitch: the halfway line
  if (last != goal_line) lines.front = up * front, lines.back = up * last, lines.middle = (lines.back + lines.front) * 0.5f;
  const float behind = std::min(men < 2 ? -goal_line : rearmost[1], up * state.ball_path.published.point(0).position.x);
  lines.offside = up * std::clamp(behind, -goal_line, 0.0f);
  if (at_offside_line) *at_offside_line = who[1];
  return lines;
}

bool somebody_between(const MatchBoard& board, int32_t player, float half_width) {
  const BoardPlayer& he = board.players[static_cast<size_t>(player)];
  const Vec3 own = he.place + he.step, next = board.ball.point(1).position;
  const float far = level(own, next), way = direction(own, next);
  if (!(far > 0.2f)) return false;
  for (int32_t other = 0; other < 22; ++other) {
    const BoardPlayer& o = board.players[static_cast<size_t>(other)];
    if (other == player || level_squared(he.place, o.place) > far * far + 4.0f || !in_lane(o.place + o.step, own, way, half_width, far - 0.2f)) continue;
    if (board.ball.point(frames_to_pass(board.ball, o.place)).position.y <= o.reach() + 0.1f) return true;
  }
  return false;
}

std::array<int32_t, 3> nearest_to_ball(const MatchBoard& board, int32_t side) {
  std::array<int32_t, 11> men;
  std::iota(men.begin(), men.end(), 11 * side);
  std::ranges::stable_sort(men, {}, [&](int32_t p) { return board.kept.squared[static_cast<size_t>(p)]; });
  return {men[0], men[1], men[2]};
}

}  // namespace pes::match
