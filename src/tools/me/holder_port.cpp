// The ports of the man with the ball, with the situation packed by walk_live.py and holder_live.py.
#include <map>
#include <string>

#include "match/attack_image.h"
#include "match/holder_dribble.h"
#include "match/holder_ground.h"
#include "match/holder_kick.h"
#include "match/holder_mates.h"
#include "match/holder_mind.h"
#include "match/holder_passes.h"
#include "match/holder_shot.h"
#include "match/holder_sight.h"
#include "match/holder_space.h"
#include "match/kick_command.h"
#include "walk_port.h"

using namespace pes::match;
namespace {
// Answers, one after the other, each four bytes.
class Answer {
 public:
  explicit Answer(const PortBlock& block) : out_(block, true) {}
  template <typename... T>
  void operator()(const T&... values) { (put(values), ...); }

 private:
  void put(float v) { out_(at_, v), at_ += 4; }
  void put(int32_t v) { out_(at_, v), at_ += 4; }
  void put(bool v) { put(static_cast<int32_t>(v)); }
  void put(const Vec3& v) { put(v.x), put(v.y), put(v.z); }
  Memory out_;
  size_t at_ = 0;
};
HolderSight holder_sight(Packed& in, const WalkSight& around, const BallPath& ball) {
  HolderSight s{.around = &around, .ball = &ball};
  const auto number = [&] { return in.next<int32_t>(); };
  s.player = number(), s.frame = number();
  s.touch = {.kind = number(), .side = number(), .frame = number(), .in_a_row = number(), .place = in.next<Vec3>(), .velocity = in.next<Vec3>(), .detail = number(), .by_somebody = number() != 0, .by_side = number(), .by = number()};
  for (LoggedEvent* e : {&s.won, &s.taken_over}) *e = in.next<LoggedEvent>();
  s.restart_played = number() != 0, s.touched_now = number() != 0, s.ball_cause = number(), s.restart_place = in.next<Vec3>(), s.luck = in.next<float>(), s.percent = number();
  s.meets_ball = in.next<Vec3>(), s.newest_meeting = in.next<Vec3>(), s.played = number(), s.touch_at = number(), s.wants_to = in.next<float>(), s.asked = in.next<float>();
  s.next_touch = in.next<Vec3>(), s.takers = in.next<std::array<int32_t, 2>>(), s.goals = in.next<std::array<int32_t, 2>>(), s.period = number(), s.minute = number(), s.user_order = number(), s.daring = number(), s.haste = number();
  s.all_forward = number() != 0, s.crosses_early = number() != 0, s.crosser = number(), s.long_passer = number(), s.attack_frames = in.next<std::array<int32_t, 2>>();
  s.behind_line = number() == 1, s.runs_behind = number(), s.restart_waits = number() != 0, s.wishes = in.next<std::array<int32_t, 3>>();
  s.open_side = number(), s.side_settled = number() != 0, s.touch.feint = number(), s.touch.again = number() != 0, s.trunk = in.next<float>(), s.next_action = number();
  s.sent = in.next<std::array<int32_t, kShapeMen>>();
  for (Abilities& a : s.men) {
    for (int32_t* value : {&a.dribbling, &a.finishing, &a.low_pass, &a.lofted_pass, &a.speed, &a.physical, &a.kicking_power, &a.jump, &a.height, &a.weak_foot}) *value = number();
    a.left_footed = number() == 1, a.skills = in.next<uint64_t>(), a.playing_style = in.next<uint32_t>(), a.computer_styles = in.next<uint32_t>();
  }
  s.next_detail = number(), s.touches_ball = number() != 0, s.asks_58 = number() != 0, s.touch.lifted = number() != 0, s.last_pass = in.next<HolderSight::Pass>();
  s.event_8 = {number(), number(), number()}, s.waits_for_user = number() != 0, s.told_apart = number() != 0, s.in_his_hands = number() != 0, s.may_use_hands = number() != 0, s.clears_to = in.next<float>(), s.may_pick_up = number() != 0, s.keepers_man = number();
  s.clears_anyway = in.next<float>();
  if (in.left() != 0) throw std::runtime_error("what the man with the ball sees has another size");
  return s;
}

// As the original keeps it, 248 bytes.
void give(Answer& out, const PassWay& w) {
  out(static_cast<int32_t>(w.lane), static_cast<int32_t>(w.goes), static_cast<int32_t>(w.turns), w.to, w.way, w.from_attack, w.from_sight, w.metres, w.trouble, w.openness);
  for (size_t side = 0; side < 2; ++side) {
    out(w.near_count[side]);
    for (const PassWay::Near& n : w.near[side]) out(n.player, n.distance);
  }
}

PassWay way_of(Packed& in) {
  PassWay w;
  const auto number = [&] { return in.next<int32_t>(); };
  w.lane = static_cast<Lane>(number()), w.goes = static_cast<Turn>(number()), w.turns = static_cast<Turn>(number()), w.to = in.next<Vec3>();
  for (float* value : {&w.way, &w.from_attack, &w.from_sight, &w.metres, &w.trouble, &w.openness}) *value = in.next<float>();
  for (size_t side = 0; side < 2; ++side) w.near_count[side] = number(), w.near[side] = in.next<std::array<PassWay::Near, kShapeMen>>();
  return w;
}

// The attack he pictures to himself, 26 numbers.
AttackImage image_of(Packed& in) {
  AttackImage i;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto route = [&] { return static_cast<Route>(number()); };
  i.plan = static_cast<AttackPlan>(number()), i.frames = number(), i.began = in.next<Vec3>(), i.aim = in.next<Vec3>(), i.way = in.next<float>(), i.route = route(), i.before = route(), i.mate = number();
  i.turn = in.next<float>(), i.turn_from_attack = in.next<float>(), i.blocked = number() != 0, i.free = number() != 0, i.on_way = number(), i.basic_route = route(), i.curve_route = route();
  i.through_clear = number() != 0, i.through_behind = number() != 0, i.cross_clear = number() != 0, i.through_to = number(), i.long_to = number(), i.side_to = number(), i.behind_to = number();
  return i;
}
void give(Answer& out, const AttackImage& i) {
  out(static_cast<int32_t>(i.plan), i.frames, i.began, i.aim, i.way, static_cast<int32_t>(i.route), static_cast<int32_t>(i.before), i.mate, i.turn, i.turn_from_attack, i.blocked, i.free, i.on_way);
  out(static_cast<int32_t>(i.basic_route), static_cast<int32_t>(i.curve_route), i.through_clear, i.through_behind, i.cross_clear, i.through_to, i.long_to, i.side_to, i.behind_to);
}

// What he keeps of his dribbles, 15 numbers.
DribbleThoughts dribbles_of(Packed& in) {
  DribbleThoughts d;
  const auto number = [&] { return in.next<int32_t>(); };
  d.wanted = in.next<float>(), d.rounds = number(), d.best = in.next<float>(), d.played = number(), d.frame = number(), d.attacks = number(), d.after_trick = in.next<float>(), d.feinted = number(), d.tricked = number();
  d.answer.does = static_cast<HolderAnswer::Does>(number()), d.answer.how = number(), d.answer.way = in.next<float>(), d.answer.side = number(), d.answer.goes_on = number(), d.answer.by_image = number();
  return d;
}
void give(Answer& out, const HolderAnswer& a) { out(static_cast<int32_t>(a.does), a.how, a.way, a.side, a.goes_on, a.by_image, a.whom, a.gives_and_goes, a.outjumps, a.ahead, a.over_them, a.at); }

HolderAnswer answer_of(Packed& in) {
  HolderAnswer a;
  const auto number = [&] { return in.next<int32_t>(); };
  a.does = static_cast<HolderAnswer::Does>(number()), a.how = number(), a.way = in.next<float>(), a.side = number(), a.goes_on = number(), a.by_image = number(), a.whom = number();
  a.gives_and_goes = number() != 0, a.outjumps = number() != 0, a.ahead = number() != 0, a.over_them = number() != 0, a.at = in.next<Vec3>();
  return a;
}
// What he keeps, without what the other steps have as well.
void decisions_of(Packed& in, HolderMind& mind) {
  const auto number = [&] { return in.next<int32_t>(); };
  for (HolderMind::Unit& u : mind.units) u = {static_cast<HolderMind::Unit::Is>(number()), number(), answer_of(in)};
  for (HolderAnswer& a : mind.answers) a = answer_of(in);
  mind.dribble = answer_of(in), mind.chosen = static_cast<HolderUnit>(number()), mind.decided = static_cast<HolderUnit>(number()), mind.answer = answer_of(in), mind.decided_at = in.next<Vec3>();
  mind.may_cancel = number(), mind.last_kick = number(), mind.order.work = number(), mind.order.feint = number();
  mind.worth = in.next<std::array<PlaceWorth, kShapeMen>>();
  for (size_t n = 0; n < kShapeMen; ++n) mind.mates.to_him[n] = way_of(in), mind.mates.into_space[n] = way_of(in);
  mind.mates.lanes = in.next<std::array<int32_t, 6>>(), mind.mates.turns = in.next<std::array<int32_t, 6>>(), mind.passing.keeper_to = number();
}
void give(Answer& out, const HolderMind& mind) {
  const HolderMemory& m = mind.moment;
  out(m.frames, m.with_ball, m.steady, m.luck, m.wanted, m.turned, static_cast<int32_t>(mind.stage));
  for (const auto& frames : mind.room_frames) out(frames[0], frames[1], frames[2], frames[3]);
  give(out, mind.image);
  const DribbleThoughts& d = mind.dribbling;
  out(d.wanted, d.rounds, d.best, d.played, d.frame, d.attacks, d.after_trick, d.feinted, d.tricked);
  out(mind.passing.long_to);
  for (const HolderMind::Unit& u : mind.units) out(static_cast<int32_t>(u.is), u.frame), give(out, u.answer);
  for (const HolderAnswer& a : mind.answers) give(out, a);
  give(out, mind.dribble), out(static_cast<int32_t>(mind.chosen), static_cast<int32_t>(mind.decided)), give(out, mind.answer), out(mind.decided_at, mind.may_cancel, mind.last_kick);
  const HolderOrder& o = mind.order;
  out(o.valid, o.work, o.shot, o.at, o.clears, o.whom, o.gives_and_goes, o.outjumps, o.ahead, o.over_them, o.to, o.pace, o.looks_up, o.turns, o.flag_58, false, o.goes_on, o.feint, o.feint_way, o.feint_side, o.feint_goes_on, o.cancels);
  for (const PlaceWorth& w : mind.worth) out(w.all, w.forward, w.behind, w.sight);
  for (size_t n = 0; n < kShapeMen; ++n) give(out, mind.mates.to_him[n]), give(out, mind.mates.into_space[n]);
  for (const auto& counts : {mind.mates.lanes, mind.mates.turns}) for (const int32_t count : counts) out(count);
  out(mind.passing.keeper_to);
}

struct Step {
  const WalkSight& sight;
  const HolderSight& holder;
  HolderMemory memory;
  HolderSpace space;                         // of the frame before, the frames of it
  int32_t stage;
  AttackImage image;                         // of the frame before
  std::optional<float> dribbles;
  DribbleThoughts dribbling;
  PassMemory passing;
  const DribbleTouches& touches;
  const HolderMind* mind;
  const HolderOrder* order;
  Answer& out;
  int32_t player = holder.player;
};
const std::map<std::string, void (*)(const Step&)> kSteps{
    {"moment", [](const Step& s) {
       HolderMemory memory = s.memory;
       const Holder he = holder_of(s.holder);
       const HolderMoment m = holder_moment(s.holder, he, memory);
       s.out(he.player, he.man, he.side, he.attack, he.up, he.place, he.along, he.facing, static_cast<int32_t>(he.role));
       s.out(m.at_restart, memory.frames, memory.with_ball, m.since, memory.steady, memory.luck, m.place, m.velocity, m.facing, m.looks, m.soon, m.ball, memory.wanted, memory.turned, m.goal, m.own_goal);
       s.out(m.has_ball, m.controls, m.comes_high, m.way_to_goal, m.way_forward, m.beside_area, m.wide, m.forwards_up);
     }},
    {"mates", [](const Step& s) {
       HolderMemory memory = s.memory;
       const Holder he = holder_of(s.holder);
       const HolderMoment m = holder_moment(s.holder, he, memory);
       Mates mates;
       look_at_mates(mates, s.holder, he, m, true, true);
       for (const int32_t n : mates.lanes) s.out(n);
       for (const int32_t n : mates.turns) s.out(n);
       s.out(mates.line_frames, mates.line, mates.frames);
       for (const MateIs is : mates.is) s.out(static_cast<int32_t>(is));
       for (size_t n = 0; n < kShapeMen; ++n)
         if (mates.is[n] == MateIs::free) give(s.out, mates.to_him[n]), give(s.out, mates.into_space[n]);
     }},
    {"space", [](const Step& s) {
       HolderMemory memory = s.memory;
       const Holder he = holder_of(s.holder);
       const HolderMoment m = holder_moment(s.holder, he, memory);
       HolderSpace space = s.space;
       look_around(space, s.holder, he, m);
       s.out(space.me);
       for (size_t side = 0; side < 2; ++side) {
         s.out(space.near_count[side]);
         for (int32_t n = 0; n < space.near_count[side]; ++n) s.out(space.near[side][static_cast<size_t>(n)].player, space.near[side][static_cast<size_t>(n)].distance);
       }
       for (const Surroundings& r : space.men) {
         s.out(r.known != 0);
         if (!r.known) continue;
         s.out(r.place, static_cast<int32_t>(r.room), r.circles[0], r.circles[1], r.circles[2], r.frames[0], r.frames[1], r.frames[2], r.frames[3], r.within[0], r.within[1], r.within[2]);
         for (const Surroundings::Other& o : r.others) {
           s.out(o.counts != 0);
           if (o.counts) s.out(o.place, o.distance, o.way, o.frames);
         }
       }
       const ShotZones z = shot_zones(s.holder, he, m.ball);
       s.out(static_cast<int32_t>(z.zones & 0x1801u), z.metres, z.angle, static_cast<int32_t>(z.aside), static_cast<int32_t>(z.away), z.near_metres, z.far_metres);
       Mates mates;
       look_at_mates(mates, s.holder, he, m, true, false);
       s.out(has_chance(s.holder, he, m, z), is_pressed(s.holder, he, m, space, mates), static_cast<int32_t>(attack_stage(static_cast<AttackStage>(s.stage), s.holder, he, m, z)));
     }},
    {"image", [](const Step& s) {
       HolderMemory memory = s.memory;
       const Holder he = holder_of(s.holder);
       const HolderMoment m = holder_moment(s.holder, he, memory);
       HolderSpace space = s.space;
       look_around(space, s.holder, he, m);
       const ShotZones zones = shot_zones(s.holder, he, m.ball);
       Mates mates;
       look_at_mates(mates, s.holder, he, m, true, true);
       const DefenceLine line = defence_line(s.sight);
       const auto worth = places_worth(s.sight, line);
       const HolderView view{s.holder, he, m, mates, space, line, worth, zones, is_pressed(s.holder, he, m, space, mates), attack_stage(static_cast<AttackStage>(s.stage), s.holder, he, m, zones), has_chance(s.holder, he, m, zones)};
       AttackImage image = s.image;
       renew_image(image, view, s.dribbles);
       give(s.out, image);
       DribbleThoughts d = s.dribbling;
       const HolderAnswer answer = dribble(d, view, image, near_men(*s.sight.pitch, 1 - he.side, he.place), s.touches);
       s.out(d.wanted, d.rounds, d.best, d.played, d.frame, d.attacks, d.after_trick, d.feinted, d.tricked);
       give(s.out, answer);
       give(s.out, shot(view, image));
       for (auto unit = HolderUnit::pass_before_goal; unit <= HolderUnit::pass_to_target; unit = static_cast<HolderUnit>(static_cast<int32_t>(unit) + 1)) {
         PassMemory passes = s.passing;
         give(s.out, pass(unit, passes, view, image));
         s.out(passes.long_to);
       }
     }},
    {"mind", [](const Step& s) {
       HolderMind mind = *s.mind;
       think_at_ball(mind, s.holder, s.touches);
       give(s.out, mind);
     }},
    {"kick", [](const Step& s) {
       const auto kick = kick_of(*s.order, s.holder);
       s.out(kick.has_value());
       if (!kick) return;
       const KickCommand& c = kick->order.command;
       s.out(kick->missing, kick->order.action, c.direction, c.lift, c.power, c.curl, c.forward, static_cast<int32_t>(c.loft), static_cast<int32_t>(c.through), c.as_aimed, c.no_spin, c.turned, c.chip,
             c.wish.receiver, c.wish.note.aim, c.wish.note.second);
       if (c.turned) s.out(kick->order.look_at);
     }},
    {"near", [](const Step& s) {
       const NearMen near = near_men(*s.sight.pitch, 1 - s.sight.team->side, s.sight.place(s.player));
       s.out(near.count);
       for (int32_t n = 0; n < near.count; ++n) s.out(near.men[static_cast<size_t>(n)].player, near.men[static_cast<size_t>(n)].distance, near.men[static_cast<size_t>(n)].way, near.men[static_cast<size_t>(n)].place);
     }},
    {"line", [](const Step& s) {
       const DefenceLine line = defence_line(s.sight);
       s.out(line.count, line.covers_count, line.gaps_count, line.up, line.depth, line.last, line.deepest);
       for (const Vec3& p : line.points) s.out(p);
       for (int32_t n = 0; n < line.covers_count; ++n) s.out(line.covers[static_cast<size_t>(n)].player, line.covers[static_cast<size_t>(n)].behind, line.covers[static_cast<size_t>(n)].home);
       for (int32_t n = 0; n < line.gaps_count; ++n) {
         const DefenceLine::Gap& g = line.gaps[static_cast<size_t>(n)];
         s.out(g.number, g.men[0], g.men[1], g.from, g.to, g.deepest, g.depth);
       }
     }},
    {"worth", [](const Step& s) {
       for (const PlaceWorth& w : places_worth(s.sight, defence_line(s.sight))) s.out(w.all, w.forward, w.behind, w.sight);
     }},
};
}  // namespace

// Blocks: the step's name, the six of the situation (WalkScene), what the man with the ball reads, the ball, what is left of his moments before, the answer, the section ballplayer.o of constant_player; and for "kick" his order.
void run_holder(std::span<const PortBlock> b) {
  const WalkScene scene(b.subspan<1, 6>());
  BallPath ball;
  ball_path(Memory(b[8], false), ball);
  Packed in(b[7]);
  const HolderSight sight = holder_sight(in, scene.sight, ball);
  Answer out(b[10]);
  Packed before(b[9]);
  const auto memory = before.next<HolderMemory>();
  const auto stage = before.next<int32_t>();
  HolderSpace space;
  for (Surroundings& r : space.men) r.frames = before.next<std::array<int32_t, 4>>();
  const AttackImage image = image_of(before);
  const bool dribbles = before.next<int32_t>() != 0;
  const auto way = before.next<float>();
  const DribbleThoughts dribbling = dribbles_of(before);
  const PassMemory passing{before.next<int32_t>()};
  HolderMind mind{.moment = memory, .stage = static_cast<AttackStage>(stage), .image = image, .dribbling = dribbling, .passing = passing};
  for (size_t n = 0; n < kShapeMen; ++n) mind.room_frames[n] = space.men[n].frames;
  if (before.left() != 0) decisions_of(before, mind);
  const DribbleTouches touches = decode_dribble_touches({b[11].data, b[11].size});
  HolderOrder order;
  if (b.size() > 12) {
    Packed o(b[12]);
    order.valid = true;
    for (int32_t* value : {&order.work, &order.shot}) *value = o.next<int32_t>();
    order.at = o.next<Vec3>(), order.clears = o.next<float>();
    for (int32_t* value : {&order.whom, &order.gives_and_goes, &order.outjumps, &order.ahead, &order.over_them}) *value = o.next<int32_t>();
  }
  kSteps.at(std::string(reinterpret_cast<const char*>(b[0].data), b[0].size))({scene.sight, sight, memory, space, stage, image, dribbles ? std::optional(way) : std::nullopt, dribbling, passing, touches, &mind, &order, out});
}
