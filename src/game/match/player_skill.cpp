#include "match/player_skill.h"

#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_skill_rules.h"
#include "match/player_table_dribble.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kDribbles = 4, kSlideDribbles = 5, kSkill = 18;  // actions
constexpr float kHighestBall = 0.43474373f;  // metres: a step-over does not go over a higher one

// The step that a row of the clip table begins.
SkillStep step_of(int32_t row, SkillPace pace) {
  if (one_of(row, {1035, 1036, 1174, 1175, 1182, 1183, 1186, 1187})) return SkillStep::on_the_spot;
  if (one_of(row, {1037, 1038, 1176, 1177, 1184, 1185, 1188, 1189})) return SkillStep::moving;
  if (one_of(row, {1212, 1213, 1224, 1225}) || (row >= 1216 && row <= 1219) || (row >= 1230 && row <= 1235) || (row >= 1238 && row <= 1241)) return SkillStep::on_a_turn;
  return pace == SkillPace::standing ? SkillStep::on_the_spot : SkillStep::moving;
}

bool repeats_steps(int32_t trick) { return one_of(trick, {73, 74, 77, 78}); }
bool rolls_on(int32_t trick) { return (trick >= 133 && trick <= 136) || trick == 143 || trick == 144; }
bool flicks_over(int32_t trick) { return one_of(trick, {91, 92, 127, 128}); }
float once_around(float v) { return v > 360.0f ? v - 360.0f : v < -360.0f ? v + 360.0f : v; }

}  // namespace

void SkillPlay::leave_for(int32_t action) {
  if (action == kSlideDribbles) action = kDribbles, result.missing = true;
  result.leaves_for = action, result.feet.lets_go = true;
}

// A feint of the table takes him to another side.
bool SkillPlay::leads_on_by_table() {
  const TableEntry* const table = around.dribbling.table;
  if (!table) {
    result.missing = true;
    return false;
  }
  TableSituation s = table->situation;
  s.asked_way = d.meant_way, s.way_before = d.way_before_step, s.skill_leads_on = m.trick == 63 || m.trick == 64;
  return match::leads_on_by_table(table->order, table->order.asked_way, table->memory, d, p, s);
}

void SkillPlay::frame() {
  if (m.trick == kNoTrick) return leave_for(kMoves);
  if (m.step == SkillStep::entering) return begin();
  if (!now.owner()) m.has_ball = false;
  if (is_scissors(m.trick) || m.trick == 145 || m.trick == 146) return step_over();
  if (now.touches() == 1 || rolls_on(m.trick)) one_touch();
  else several_touches();
  if (!rolls_on(m.trick)) return;
  if (!ahead()) {
    if (played() >= now.touch_frame(0)) leave_for(kSlideDribbles);
  } else if (played() >= now.blend_out() - 4) {
    leave_for(kDribbles);
  }
}

// He is drawn to where the movement has the ball at its touch.
void SkillPlay::draw_to_ball(anim::Choice clip, int32_t in, const Vec3& ball) {
  const Vec3 place = place_for_ball(animation, clip.clip, clip.mirrored, 0, from_here(), math::wrapped_degrees(m.touch_facing), ball);
  const Vec3 step = step_at_touch(animation, clip.clip, clip.mirrored, 0, m.play_speed, body(), rate());
  result.glide = {.to = place, .frames = in + 1, .first = now.last_step(), .last = math::turned(step, m.touch_facing)};
}

// A movement from the match frame `begins` of its clip on, with its touch in `in` frames. `rest`: what the clip leaves of the turn; a clip that turns late
// has it done before its own turn begins.
void SkillPlay::start(anim::Choice clip, int32_t begins, int32_t in, const Vec3& ball, float rest, float fade) {
  draw_to_ball(clip, in, ball);
  const anim::Touch meets = animation.info.touches.at(clip.clip);
  m.facing_after = once_around(meets.body_angle * (clip.mirrored ? -1.0f : 1.0f) + m.touch_facing);
  m.turns_at = -1;
  const ClipTimes times(p, s, clip.clip);
  const int32_t turns = times.turn_from(), touches = times.touch_frame(0);
  if (times.touches() == 1 && begins + 1 < turns && touches > turns) {
    m.turns_at = turns;
    const int32_t until = clip_frames(turns - begins + 1), all = clip_frames(touches - begins);
    result.spin = {.to = math::wrapped_degrees(rest / static_cast<float>(all) * static_cast<float>(until) + p.facing), .frames = until + 1};
  } else {
    result.spin = {.to = math::wrapped_degrees(m.facing_after), .frames = in + 1};
  }
  const float seconds = fade - 1.0f / rate();
  result.clip = ClipStart{.clip = clip.clip, .mirrored = clip.mirrored, .fade = seconds <= 0.16666667f ? std::max(0.1f, seconds) : 0.16666667f, .speed = m.play_speed,
                          .from = static_cast<float>(begins) / rate()};
  result.touch = 0;
  result.feet.stands = {.facing = math::wrapped_degrees(m.facing_after), .turn = FeetOrder::Stand::Turn::with_clip_and_rest};
}

void SkillPlay::begin() {
  const anim::Choice clip{m.clip, m.mirrored != 0};
  m.play_speed = rules(m.column).play_speed(m.trick);
  const int32_t in = clip_frames(ClipTimes(p, s, m.clip).touch_frame(0) - m.skipped);
  m.repeats = 0, m.has_ball = true, m.took_over = !now.owner();
  m.touch_facing = skill_touch_facing(animation, m.trick, m.pace, clip.clip, clip.mirrored, m.turn, p.facing);
  d.turn_class = static_cast<int8_t>(m.column), d.way_before_step = p.facing;
  const float own = static_cast<float>(animation.info.turns.at(clip.clip).angle) * (clip.mirrored ? -1.0f : 1.0f);
  start(clip, m.skipped, in, now.ball_in(in + 1), rest_of_turn(own, m.turn, false), static_cast<float>(static_cast<int32_t>(static_cast<float>(in) * 0.75f)) / rate());
  result.way = math::wrapped_degrees(p.facing + m.turn);
  enter(step_of(m.row, m.pace));
}

void SkillPlay::turn_on() {
  const int32_t left = now.touch_frame(touch()) - m.turns_at - 1;
  if (m.turns_at < 0 || left <= 0 || !passes(m.turns_at + 1)) return;
  result.spin = {.to = math::wrapped_degrees(m.facing_after), .frames = clip_frames(left) + 1};
}

// 0 when he can begin to dribble, else the reason why not.
int32_t SkillPlay::may_dribble() const {
  const Vec3 step = now.last_step();
  const float kmh = kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate());
  return DribbleRules(next, d, p, around.dribbling, random).can_begin(asked_way(), kmh >= 22.0f ? 4 : kmh >= 5.0f ? 3 : 0, false);
}

// He cannot begin to dribble in the usual way: he does so all the same when the ball lies well.
bool SkillPlay::dribbles_on(int32_t reason, int32_t leave, int32_t turned, int32_t last_touch, float distance) const {
  if (now.clip == 1078 || !one_of(reason, {3, 5, 6, 8, 11, 12})) return false;
  const float off = std::fabs(math::turn(p.facing, level_squared(p.position, next.look_at) == 0.0f ? p.facing : direction(p.position, next.look_at)));
  const float reach = off > 11.25f && played() <= turned ? 0.4f : 0.7f;
  if (played() < turned && !(m.column == 9 && played() > last_touch + 1) && !(off < 11.25f && std::fabs(math::turn(p.facing, direction(now.ball_in(0), now.ball_in(1)))) < 22.5f) &&
      !(leave <= played() && reach > distance))
    return false;
  return body_part(now.ball_in(now.frames(10.0f)).y, body()) <= 2;
}

void SkillPlay::turn_to_ball() { result.facing = facing_for_ball(now, view.left_footed, now.ball_in(now.frames(18.0f)), 360.0f, 25.0f); }

void SkillPlay::one_touch() {
  const int32_t meets = now.touch_frame(touch());
  int32_t out = now.blend_out(), leave = now.cancels() != 0 ? now.cancel_frame(now.cancels() - 1) : out;
  if (now.clip == 1011) leave = out = now.cancel_frame(0);
  if (leave <= meets) leave = meets + 1;
  const int32_t turned = now.turn_angle() == 0.0f ? leave : now.turn_to();
  turn_on();

  const bool to_stick = next.speed > 0.0f;
  bool goes = false;                  // the stick takes him away
  if (one_of(m.trick, {67, 68, 71, 72})) {
    const float skill = math::ramp_up(static_cast<float>(view.dribbling), 40.0f, 100.0f);
    leave += now.frames(static_cast<float>(6 - std::min(6, static_cast<int32_t>(skill * skill * 7.0f))));
    goes = leave <= played() && leave > 0 && to_stick && (!m.has_ball || (m.pace == SkillPace::sprinting && (m.row == 1107 || m.row == 1108)));
  } else if (m.trick != 22 && m.trick != 23) {
    goes = leave <= played() && leave > 0 && to_stick && !m.has_ball;
  }

  if (plays_ball() && passes(meets)) {
    result.touches = true;
    result.meets = s.match.touch_player == s.player || s.match.frame - s.match.touch_frame > now.frames(20.0f);
    // A ball that somebody else touched a moment ago he only passes.
    if (result.meets && !(m.trick >= 107 && m.trick <= 110) && m.trick != 113 && m.trick != 114) result.kick = touch_on();
    result.touch = touch() + 1;
  }

  const bool beside = m.trick >= 107 && m.trick <= 110;
  const float distance = level(p.position, now.ball_in(now.frames(10.0f)));
  const bool may = leave <= played() && leave > 0
                       ? to_stick || next.manner == 2 || DribbleRules(next, d, p, around.dribbling, random).ball_comes_to_him() || (beside ? 0.3f : 0.7f) > distance
                       : false;
  bool dribbles = false;
  if (may && !(m.trick >= 133 && m.trick <= 136) && now.owner() && !next.chases) {
    const int32_t reason = may_dribble();
    dribbles = reason == 0 || dribbles_on(reason, leave, turned, meets, distance);
  }
  if (out <= played() || goes || dribbles) return leave_for(!m.has_ball ? kMoves : m.step == SkillStep::on_a_turn ? kSlideDribbles : kDribbles);
  if (!p.spins && !result.spin && (played() >= turned || (ahead() && played() > leave && now.turn_angle() == 0.0f)) && now.owner() && m.trick != 67 && m.trick != 68 && !beside) turn_to_ball();
}

void SkillPlay::several_touches() {
  const int32_t number = touch(), meets = now.touch_frame(number), last = now.touches() - 1;
  int32_t leave = now.cancels() != 0 ? now.cancel_frame(now.cancels() - 1) : now.blend_out();
  if ((m.trick == 63 || m.trick == 64 || (m.trick >= 83 && m.trick <= 86)) && next.speed > 0.0f && number == last && meets - played() >= now.frames(8.0f) && next.work == kDribbles &&
      angle(m.aim, asked_way()) >= 40.0f) {
    if (leads_on_by_table()) return leave_for(kTableDribble);
  }
  if (leave <= meets) leave = meets + 1;
  const int32_t turned = now.turn_angle() == 0.0f ? leave : now.turn_to();
  const int32_t out = now.clip == 981 ? leave : now.blend_out();

  bool goes = false;                  // without the ball the stick takes him away at each later way out
  if (!now.owner() && next.speed > 0.0f && (next.work == kMoves || next.work == kDribbles))
    for (size_t n = 1; n < now.cancels(); ++n) goes = goes || (now.cancel_frame(n) <= played() && now.cancel_frame(n) > 0);

  if (plays_ball() && passes(meets)) {
    result.touches = result.meets = true;
    result.kick = number == last && number != 0 ? last_touch() : flicks_over(m.trick) ? flick_up() : touch_to_next();
    result.touch = number + 1;
  }

  const float distance = level(p.position, now.ball_in(now.frames(10.0f)));
  const bool may = leave <= played() && leave > 0 &&
                   (next.speed > 0.0f || next.manner == 2 || DribbleRules(next, d, p, around.dribbling, random).ball_comes_to_him() || distance < 1.0f);
  bool dribbles = false;
  if (may && now.owner() && !next.chases) {
    const int32_t reason = played() >= turned ? may_dribble() : 0;
    dribbles = (played() >= turned && reason == 0) || dribbles_on(reason, leave, turned, meets, distance);
  }
  if (out <= played() || goes || dribbles) leave_for(m.has_ball ? kDribbles : kMoves);
}

void SkillPlay::step_over() {
  const int32_t meets = now.touch_frame(touch()), out = now.blend_out(), turned = now.turn_to();
  const bool turns = now.turn_angle() != 0.0f, turned_out = m.step == SkillStep::out_of_steps;
  const int32_t spins_at = turns ? now.turn_from() : meets - 1;
  turn_on();
  if (turned_out && plays_ball() && passes(meets)) {
    result.touches = result.meets = true;   // the number of the touch stays
    result.kick = touch_on();
  }
  int32_t leave = now.cancel_frame(0);
  if (m.step == SkillStep::on_a_turn) leave += now.frames(8.0f);
  if (leave > 0 && leave <= meets) leave = meets + 1;
  if (played() >= leave && played() < leave + now.frames(6.0f) && !turned_out && step_again()) return;
  if (turned_out && now.touches() == 1 && played() < meets - now.frames(4.0f) && played() <= spins_at && step_again()) return;

  const bool out_now = out <= played();
  if (out_now && !m.has_ball) return leave_for(kMoves);
  const int32_t to_side = around.dribbling.table ? kTableDribble : kSlideDribbles;   // the game's file decides, only here
  if (out_now) return leave_for(m.step == SkillStep::on_a_turn ? to_side : kDribbles);
  bool goes = turned_out && ahead() && played() >= leave && leave > 0, at_once = false;
  if (m.step == SkillStep::on_the_spot && leave > 0 && played() >= leave + static_cast<int32_t>(rate() * 0.1f + 0.5f) && out - played() > 1 && !(level(now.ball_in(out - played()), now.ball_in(1)) < 0.2f))
    goes = at_once = true;            // the ball rolls away
  if (m.has_ball && m.step != SkillStep::on_a_turn && goes) {
    if (may_dribble() == 0 || at_once) return leave_for(kDribbles);
  } else if (m.has_ball && m.step == SkillStep::on_a_turn && played() >= leave && leave > 0) {
    return leave_for(to_side);
  }
  if (!p.spins && !result.spin && (played() >= turned || (ahead() && played() > leave && !turns)) && turned_out && now.owner()) turn_to_ball();
}

// Another step-over, or out of the steps to where the stick points.
bool SkillPlay::step_again() {
  const bool repeats = repeats_steps(m.trick), more = m.step == SkillStep::moving && (!repeats || m.repeats >= 2);
  const bool held = m.pace == SkillPace::standing && next.manner == 2 && !around.asked_again;
  const float asked = asked_way();
  const bool stays = next.speed == 0.0f && m.step == SkillStep::moving;
  const float turn = stays ? 0.0f : math::turn(p.facing, asked);
  const int32_t column = turn_class(turn);
  bool wants = next.speed > 0.0f;
  if (m.step == SkillStep::out_of_steps)
    wants = m.column != column && angle(p.way, stays ? p.facing : asked) > 11.25f && (m.column > 8 || column < 9) && (m.column < 9 || column > 8);
  if (!held && m.pace != SkillPace::turning && (wants || more)) return turn_out(column, turn);
  return m.step != SkillStep::out_of_steps && repeats && m.repeats < 2 && repeat();
}

bool SkillPlay::repeat() {
  const SkillRules rule = rules(9);
  const float kmh = rule.ball_kmh();
  const anim::Choice clip = animation.choices.at(rule.scissors_row(m.trick, m.pace, p.mirrored ? 0 : 1), 9);
  const int32_t in = clip_frames(ClipTimes(p, s, clip.clip).touch_frame(0));
  d.way_before_step = m.touch_facing = p.facing;
  const Vec3 ball = now.ball_in(in + 1);
  if (ball.y > kHighestBall) return false;
  const ReachResult r = rule.fits(m.trick, clip, ball, m.touch_facing, in);
  if (!r.reaches && !((r.reason == 6 || r.reason == 5) && now.owner())) return false;
  m.column = 9, d.turn_class = 9;
  draw_to_ball(clip, in, ball);
  result.clip = ClipStart{.clip = clip.clip, .mirrored = clip.mirrored, .fade = 0.2f, .speed = m.play_speed, .from = 0.05f};
  result.touch = 0;
  ++m.repeats;
  if (kmh <= 2.5f) enter(SkillStep::on_the_spot);
  return true;
}

int32_t SkillPlay::turned_out_row() const {
  // 0x1425EC800 to 0x1425EC84F: for each pace, one foot and the other.
  constexpr std::array<int16_t, 8> kOthers = {1179, 1178, 1181, 1180, 1181, 1180, 1181, 1180}, kFeints = {1171, 1170, 1173, 1172, 1173, 1172, 1173, 1172}, kBothFeet = {1034, 1033, 1181, 1180, 1181, 1180, 1181, 1180};
  const size_t at = 2 * static_cast<size_t>(m.pace);
  switch (m.trick) {
    case 54: case 76: return kOthers[at + 1];
    case 55: return kFeints[at + 1];
    case 56: return kFeints[at];
    case 57: return kBothFeet[at];
    case 58: return kBothFeet[at + 1];
    case 73: case 74: case 77: case 78: return kOthers[(s.kmh <= 5.0f ? 0u : 2u) + (p.mirrored ? 1u : 0u)];
    default: return kOthers[at];
  }
}

bool SkillPlay::turn_out(int32_t column, float turn) {
  float aim = asked_way();
  if (next.speed == 0.0f && m.step == SkillStep::moving) {
    if (view.constants.strict) return false;
    aim = p.facing;
  }
  const int32_t row = turned_out_row();
  const anim::Choice clip = animation.choices.at(row, column);
  if (clip.clip == p.clip && clip.mirrored == p.mirrored) return false;
  const ClipTimes times(p, s, clip.clip);
  const int32_t touches = times.touch_frame(0);
  const float skill = math::ramp_up(static_cast<float>(view.dribbling + (view.has(Skill::ScissorsFeint) ? 10 : 0)), 40.0f, 110.0f);
  const bool across = ((row == 1171 || row == 1173) && column >= 10) || ((row == 1170 || row == 1172) && column <= 7);
  int32_t begins = frames_at(across ? 10.0f : 5.0f, 1.0f, rate()) + frames_at(static_cast<float>(std::min(4, static_cast<int32_t>(skill * skill * 5.0f))), 1.0f, rate());
  if (m.step == SkillStep::out_of_steps) begins = played() + 1;
  int32_t in = clip_frames(touches - begins);
  if (in <= 2) return false;

  const SkillRules rule = rules(column);
  const float rest = rest_of_turn(static_cast<float>(animation.info.turns.at(clip.clip).angle) * (clip.mirrored ? -1.0f : 1.0f), turn, false), kept = limited(rest, -5.625f, 5.625f);
  // The original keeps these two also when nothing comes of it.
  d.way_before_step = p.facing, m.touch_facing = p.facing + kept;
  Vec3 ball = now.ball_in(in + 1);
  if (ball.y > kHighestBall) return false;
  ReachResult r = rule.fits(m.trick, clip, ball, m.touch_facing, in);
  if (!r.reaches && (r.reason == 4 || r.reason == 10)) {    // too slow for the ball: with more of the clip
    for (int32_t from = begins; from >= 0; --from) {
      in = clip_frames(touches - from);
      if (in <= 2 || (m.step == SkillStep::out_of_steps && from < played() - 1)) return false;
      ball = now.ball_in(in + 1);
      if (ball.y > kHighestBall) continue;
      r = rule.fits(m.trick, clip, ball, m.touch_facing, in);
      if (!r.reaches) continue;
      aim = math::wrapped_degrees(aim - (rest - kept)), begins = from;
      break;
    }
  }
  if (m.step == SkillStep::on_the_spot && around.asked_again) return false;
  if (!r.reaches && !((r.reason == 6 || r.reason == 5) && now.owner())) return false;
  m.column = column, d.turn_class = static_cast<int8_t>(column);
  start(clip, begins, in, ball, kept, static_cast<float>(in) / rate());
  result.way = math::wrapped_degrees(aim);
  enter(SkillStep::out_of_steps);
  return true;
}

void take_skill(const SkillChoice& c, float strength, SkillMemory& m) {
  m = {.trick = c.trick, .number = c.number, .pace = c.pace, .row = c.row, .column = c.column, .skipped = c.skipped, .clip = c.clip, .turn = c.turn, .aim = c.aim, .strength = strength,
       .draw = m.draw, .mirrored = c.mirrored};
}

SkillResult skill_frame(SkillMemory& memory, DribbleMemory& last, const PlayerMovement& motion, const SkillAround& around, MatchRandom& random) {
  SkillPlay play(memory, last, motion, around, random);
  play.frame();
  return play.result;
}

bool may_leave_skill(const SkillMemory& m, int32_t action, const PlayerMovement& motion, const MoveSituation& situation) {
  const ClipTimes now(motion, situation, motion.clip);
  const bool by_itself = action == kDribbles || action == kSlideDribbles || action == kSkill;
  const int32_t played = now.played(), touch = now.touch_frame(0), leave = now.cancel_frame(0), soon = frames_at(6.0f, 1.0f, now.rate());
  if (is_scissors(m.trick)) {
    if (now.cancels() > 1 && played >= now.cancel_frame(1)) return true;
    if (by_itself) return false;
    if (m.step == SkillStep::out_of_steps) return played <= soon;
    if (played >= touch) return true;
    const auto pivots = now.info.pivots.of(now.clip);
    if (pivots.empty()) return played <= soon;
    const int32_t from = now.frame_of(pivots.front().from);   // a quarter of the way from there to the touch
    return played < static_cast<int32_t>(static_cast<float>(touch - from) * 25.0f / 100.0f + static_cast<float>(from));
  }
  if (m.trick == 69 || m.trick == 70) return true;
  const bool past = leave <= played && leave > 0;
  if (!by_itself && (past || (action == 20 && touch > 0 && touch > played))) return true;
  return !m.has_ball && !m.took_over && action != kSlideDribbles && past;
}

int32_t speed_class_after(const SkillMemory& m) {
  if (one_of(m.trick, {49, 50, 71, 72, 91, 92, 127, 128})) return 2;
  if (is_scissors(m.trick)) return m.step == SkillStep::out_of_steps || m.step == SkillStep::moving ? 3 : 0;
  if ((m.trick >= 67 && m.trick <= 70) || (m.trick >= 107 && m.trick <= 112) || (m.trick >= 133 && m.trick <= 136) || m.trick == 139 || m.trick == 140) return 0;
  return 3;
}

}  // namespace pes::match
