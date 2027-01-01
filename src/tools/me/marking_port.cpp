// The port of who looks after whom (marking.h), where he stands (mark_place.h) and how the first of them goes at the ball (first_defender.h), with the situation packed by marking_live.py, mark_place_live.py
// and first_defender_live.py.
#include <map>
#include <string>

#include "match/first_defender.h"
#include "match/mark_place.h"
#include "match/marking_rules.h"
#include "match/numbers_at_back.h"
#include "match/team_tasks.h"
#include "walk_port.h"

using namespace pes::match;
namespace {
using Men = std::array<int32_t, kShapeMen>;
void read(Packed& in, MarkSight& s) {
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return number() != 0; };
  s.frame = number(), s.has_ball = flag(), s.last_restart = number();
  for (MarkPlayer& p : s.players) p.played = number(), p.touch = number(), p.busy_until = number(), p.plays_on = flag(), p.stops_ball = flag(), p.held_up = flag(), p.wants_to = in.next<float>(), p.next_kick = number(), p.kicks_to = number();
  for (MarkMan& p : s.men) p.task = number(), p.in_wall = flag(), p.tied_to_restart = flag(), p.left_out = flag(), p.presses = number(), p.chosen = flag(), p.plan_mark = number(), p.knows_plan = number(), p.has_style_10 = flag();
  for (MarkOther& p : s.others) p.after_corner = flag(), p.told_x = in.next<float>(), p.passes_and_goes = flag(), p.pulls_away = flag();
  s.homes = in.next<ShapePlaces>(), s.kick_for = number(), s.touch_side = number(), s.touched_by = number(), s.touch_frame = number(), s.touch_64 = number(), s.ball_in_8 = in.next<Vec3>(), s.deep_wing = flag(), s.singled_out = number(), s.user_helps = flag();
  s.leader_knows = number(), s.takers = in.next<std::array<int32_t, 2>>(), s.presses = flag(), s.press_frames = number(), s.at_own_line = number(), s.set_piece = flag(), s.stopped = flag();
}
struct Asked {
  Marking& of;
  int32_t a, b, c, d;
};
template <typename T>
void give(const Memory& out, T v) { out(0, v); }
const std::map<std::string, void (*)(const Asked&, const Memory&)> kQuestions{
    {"danger", [](const Asked& q, const Memory& out) { give(out, q.of.danger(q.a)); }},
    {"limit", [](const Asked& q, const Memory& out) { give(out, q.of.advance_limit()); }},
    {"open_angle", [](const Asked& q, const Memory& out) { give(out, q.of.open_angle(q.of.w.place(q.of.t.player(q.a)), q.of.w.place(q.b + kShapeMen * (1 - q.of.t.side)))); }},
    {"left_out", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.left_out(q.a)}); }},
    {"is_free", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.is_free(q.a, q.of.w.place(q.a + kShapeMen * (1 - q.of.t.side)))}); }},
    {"left_offside", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.left_offside(q.a, q.of.w.place(q.a + kShapeMen * (1 - q.of.t.side)))}); }},
    {"alone", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.alone(q.a, q.b)}); }},
    {"crosses", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.crosses(q.a, q.b, q.c)}); }},
    {"in_way", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.in_way(q.a, q.b, q.c)}); }},
    {"allowed", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.allowed(q.b, q.a)}); }},
    {"may_follow", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.may_follow(q.b, q.a, q.c != 0)}); }},
    {"helper", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.helper(q.a, q.b, q.c != 0, q.d != 0)}); }},
    {"covers_box", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.covers_box(q.a, q.b)}); }},
    {"outruns", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.outruns(q.a, q.b, q.c)}); }},
    {"nearer", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.nearer(q.a, q.b, q.c)}); }},
    {"better", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.better(q.a, q.b, q.c)}); }},
    {"hands_over", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.hands_over(q.a, q.b, q.c)}); }},
    {"takes_over", [](const Asked& q, const Memory& out) { give(out, int32_t{q.of.takes_over(q.b, q.a, q.c, q.d)}); }},
    {"outranks", [](const Asked& q, const Memory& out) { give(out, int32_t{outranks(q.b, q.c, q.of.w.men[static_cast<size_t>(q.a)])}); }},
};
}  // namespace

// Blocks: the question's name, the six of the situation (WalkScene), what the marking reads beside it and keeps, the section defenceMark.o, the question, the answer.
// `assign`: one frame, the question is the orders of the men, and the answer is what it keeps and the orders then. Anything else is one question out of the middle of it: what has been settled so far, and whom it is about.
void run_marking(std::span<const PortBlock> b) {
  const std::string name(reinterpret_cast<const char*>(b[0].data), b[0].size);
  const WalkScene scene(b.subspan<1, 6>());
  const MarkTuning tuning = decode_mark_tuning({b[8].data, b[8].size});
  Packed in(b[7]), question(b[9]);
  MarkSight sight;
  read(in, sight);
  sight.around = &scene.sight, sight.tuning = &tuning;
  auto memory = in.next<MarkMemory>();
  const Memory out(b[10], true);
  if (name == "assign") {
    auto orders = question.next<TeamOrders>();
    assign_marks(sight, memory), order_markers(sight, memory, orders);
    out(0, memory), out(sizeof memory, orders);
    return;
  }
  Marking of(sight, memory);
  of.before = question.next<Men>(), of.old = question.next<Men>(), of.owner = question.next<Men>(), of.owns = question.next<Men>();
  for (bool& v : of.can) v = question.next<int32_t>() != 0;
  for (bool& v : of.fixed) v = question.next<int32_t>() != 0;
  of.list = question.next<Men>(), of.candidate = question.next<Men>(), of.listed = question.next<int32_t>(), of.line = question.next<float>(), of.line_men = question.next<int32_t>();
  if (name == "steps") {                     // everything before the list is used
    Marking fresh(sight, memory);
    fresh.say_who_was_whose(), fresh.find_out_who_can(), fresh.give_fixed(), fresh.measure_line(), fresh.list_opponents(), fresh.give_chosen(), fresh.keep();
    const auto bits = [](const std::array<bool, kShapeMen>& v) { Men n; for (size_t i = 0; i < n.size(); ++i) n[i] = v[i]; return n; };
    const auto put = [&](size_t at, auto v) { out(at, v); };
    put(0, fresh.before), put(44, fresh.old), put(88, fresh.owner), put(132, fresh.owns), put(176, bits(fresh.can)), put(220, bits(fresh.fixed)), put(264, fresh.list), put(308, fresh.listed), put(312, fresh.line), put(316, fresh.line_men);
    return;
  }
  const auto who = question.next<std::array<int32_t, 4>>();
  kQuestions.at(name)({of, who[0], who[1], who[2], who[3]}, out);
}

// Blocks: the six of the situation (WalkScene), what the marking reads beside it and keeps, the section defenceMark.o, what the place needs beside that with what it keeps and the orders, the answer.
void run_mark_place(std::span<const PortBlock> b) {
  const WalkScene scene(b.subspan<0, 6>());
  const MarkTuning tuning = decode_mark_tuning({b[7].data, b[7].size});
  Packed in(b[6]), more(b[8]);
  MarkSight marks;
  read(in, marks);
  marks.around = &scene.sight, marks.tuning = &tuning;
  auto memory = in.next<MarkMemory>();
  const auto number = [&] { return more.next<int32_t>(); };
  const auto flag = [&] { return number() != 0; };
  MarkerSight s;
  s.marks = &marks;
  for (MarkerMan& m : s.men) m.view = more.next<float>(), m.speed = number(), m.marks_strictly = flag(), m.kind = number(), m.row = number();
  for (MarkerOther& o : s.others) o.speed = number(), o.steered = flag(), o.waited_for = flag(), o.flag_3 = flag();
  s.followed = more.next<Men>(), s.level = number(), s.thinks_since = number(), s.attack_level = number(), s.presses = flag(), s.secures_result = flag(), s.press_frames = number(), s.set_on = number();
  s.after_set_piece = flag(), s.flag_5320 = flag(), s.ball_in_tenth = more.next<Vec3>();
  auto places = more.next<MarkerMemories>();
  auto orders = more.next<TeamOrders>();
  place_markers(s, memory, places, orders);
  const Memory out(b[9], true);
  out(0, places), out(sizeof places, orders);
}

// Blocks: the question, the six of the situation (WalkScene), what the marking reads beside it and keeps, the section defenceMark.o, what the choice reads beside that, the man, the answer.
void run_numbers_at_back(std::span<const PortBlock> b) {
  Packed in(b[0]), before(b[1]);
  const auto number = [&] { return in.next<int32_t>(); };
  NumbersSight s;
  for (NumbersSight::Man& m : s.men) m.place = in.next<Vec3>(), m.on_pitch = number() != 0, m.gets_pass = number() != 0, m.follower = number();
  for (size_t side = 0; side < 2; ++side) s.up[side] = number(), s.attack_level[side] = number(), s.goalkeeper[side] = number();
  s.ball = in.next<Vec3>(), s.toucher = number(), s.goal_line = in.next<float>(), s.penalty_area_half_width = in.next<float>(), s.rate = in.next<float>();
  auto memory = before.next<NumbersAtBack>();
  count_at_back(s, memory);
  give(Memory(b[1], true), memory);
}

void run_first_defender(std::span<const PortBlock> b) {
  const std::string name(reinterpret_cast<const char*>(b[0].data), b[0].size);
  const WalkScene scene(b.subspan<1, 6>());
  const MarkTuning tuning = decode_mark_tuning({b[8].data, b[8].size});
  Packed in(b[7]), more(b[9]), man(b[10]);
  MarkSight marks;
  read(in, marks);
  marks.around = &scene.sight, marks.tuning = &tuning;
  const auto memory = in.next<MarkMemory>();
  const auto number = [&] { return more.next<int32_t>(); };
  const auto flag = [&] { return number() != 0; };
  const auto places = more.next<MarkerMemories>();
  DefenderSight s;
  s.marks = &marks, s.memory = &memory, s.markers = &places;
  for (DefenderSight::Man& m : s.men) m.meets_ball = more.next<Vec3>(), m.with_opponent = flag(), m.soon = number(), m.work_frames = number(), m.waits = flag(), m.to_ball = more.next<float>();
  s.round_ball = more.next<std::array<int32_t, 4>>(), s.level = number(), s.user_waits = flag(), s.outnumbered = flag(), s.ball_lies = number(), s.touch_restart = number(), s.half = number(), s.minute = number();
  s.goes_in = flag(), s.ball_height = more.next<float>(), s.ball_in_tenth = more.next<Vec3>(), s.gets_ball = number();
  const auto n = man.next<int32_t>();
  const Memory out(b[11], true);
  give(out, name == "choice" ? press_or_delay(s, n) : name == "leaves" ? int32_t{leaves_it_to_another(s, n)} : int32_t{has_open_way(scene.sight, s.ball_in_tenth)});
}
