// The port of who looks after whom (marking.h), where he stands (mark_place.h) and how the first of them goes at the ball (first_defender.h), with the situation packed by marking_live.py, mark_place_live.py
// first_defender_live.py and delay_live.py.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "match/cover.h"
#include "match/delay.h"
#include "match/first_defender.h"
#include "match/follow_opponent.h"
#include "match/mark_place.h"
#include "match/marking_rules.h"
#include "match/numbers_at_back.h"
#include "match/pass_lanes.h"
#include "match/press_helper.h"
#include "match/hold_before_line.h"
#include "match/run_into_box.h"
#include "match/walk_to_place.h"
#include "match/run_past.h"
#include "match/runs.h"
#include "match/stand_behind.h"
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
  s.followed = more.next<Men>(), s.level = number(), s.since_turnover = number(), s.attack_level = number(), s.presses = flag(), s.secures_result = flag(), s.press_frames = number(), s.set_on = number();
  s.after_set_piece = flag(), s.flag_5320 = flag(), s.ball_in_tenth = more.next<Vec3>();
  auto places = more.next<MarkerMemories>();
  auto orders = more.next<TeamOrders>();
  place_markers(s, memory, places, orders);
  const Memory out(b[9], true);
  out(0, places), out(sizeof places, orders);
}

// Blocks: the situation, what is kept of it.
void run_numbers_at_back(std::span<const PortBlock> b) {
  Packed in(b[0]), before(b[1]);
  const auto number = [&] { return in.next<int32_t>(); };
  NumbersSight s;
  for (NumbersSight::Man& m : s.men) m.place = in.next<Vec3>(), m.on_pitch = number() != 0, m.gets_pass = number() != 0, m.follower = number();
  for (size_t side = 0; side < 2; ++side) s.up[side] = number(), s.attack_level[side] = number(), s.goalkeeper[side] = number();
  s.ball = in.next<Vec3>(), s.who_has_ball = number(), s.goal_line = in.next<float>(), s.penalty_area_half_width = in.next<float>(), s.rate = in.next<float>();
  auto memory = before.next<NumbersAtBack>();
  count_at_back(s, memory);
  give(Memory(b[1], true), memory);
}

namespace {
// What first_defender.h reads, out of the blocks that its tools pack: the six of the situation (WalkScene), what the marking reads beside it and keeps, the section defenceMark.o, what the choice reads beside that.
struct DefenderScene {
  explicit DefenderScene(std::span<const PortBlock> b) : scene(b.subspan<0, 6>()), tuning(decode_mark_tuning({b[7].data, b[7].size})) {
    Packed in(b[6]), more(b[8]);
    read(in, marks);
    marks.around = &scene.sight, marks.tuning = &tuning;
    memory = in.next<MarkMemory>();
    const auto number = [&] { return more.next<int32_t>(); };
    const auto flag = [&] { return number() != 0; };
    places = more.next<MarkerMemories>();
    s.marks = &marks, s.memory = &memory, s.markers = &places;
    for (DefenderSight::Man& m : s.men) m.meets_ball = more.next<Vec3>(), m.with_opponent = flag(), m.soon = number(), m.work_frames = number(), m.waits = flag(), m.to_ball = more.next<float>();
    s.round_ball = more.next<std::array<int32_t, 4>>(), s.level = number(), s.user_waits = flag(), s.outnumbered = flag(), s.ball_lies = number(), s.touch_restart = number(), s.half = number(), s.minute = number();
    s.goes_in = flag(), s.ball_height = more.next<float>(), s.ball_in_tenth = more.next<Vec3>(), s.gets_ball = number();
  }
  DefenderScene(const DefenderScene&) = delete;
  DefenderScene& operator=(const DefenderScene&) = delete;
  WalkScene scene;
  MarkTuning tuning;
  MarkSight marks;
  MarkMemory memory;
  MarkerMemories places;
  DefenderSight s;
};
}  // namespace

// Blocks: the question, those of DefenderScene, the man, the answer.
void run_first_defender(std::span<const PortBlock> b) {
  const std::string name(reinterpret_cast<const char*>(b[0].data), b[0].size);
  const DefenderScene of(b.subspan(1, 9));
  const auto n = Packed(b[10]).next<int32_t>();
  const Memory out(b[11], true);
  give(out, name == "choice" ? press_or_delay(of.s, n) : name == "leaves" ? int32_t{leaves_it_to_another(of.s, n)} : int32_t{has_open_way(of.scene.sight, of.s.ball_in_tenth)});
}

// Blocks: those of DefenderScene, what CloserSight has beside them, the ball.
struct CloserScene {
  explicit CloserScene(std::span<const PortBlock> b) : of(b.subspan(0, 9)) {
    Packed in(b[9]);
    const auto number = [&] { return in.next<int32_t>(); };
    ball_path(Memory(b[10], false), path);
    for (CloserSight::Player& p : s.players) p.sends_to = in.next<float>(), p.bends = number() != 0, p.way_pace = number(), p.aggression = number();
    s.shuts_out = in.next<Men>(), s.plays_at = in.next<Men>(), s.round_ways = in.next<std::array<float, 4>>();
    s.last_toucher = number(), s.keeper_claims = number() != 0, pressing.given = number() != 0, pressing.near = in.next<float>();
    if (!pressing.given) pressing.near = PressConstants{}.near;
    s.closes_round = number() != 0, s.user_help = number(), s.ball_way = in.next<float>(), s.nearest_others = in.next<std::array<int32_t, 3>>();
    for (CloserSight::Player& p : s.players) p.speed = number(), p.steered = number() != 0, p.waited_for = number() != 0, p.flag_3 = number() != 0, p.has_style_0 = number() != 0, p.style = number();
    s.next_places = in.next<std::array<Vec3, kShapeMen>>(), s.closed_side = number(), s.ball_deep = number() != 0;
    s.defenders = &of.s, s.path = &path, s.pressing = &pressing;
  }
  CloserScene(const CloserScene&) = delete;
  CloserScene& operator=(const CloserScene&) = delete;
  DefenderScene of;
  BallPath path;
  PressConstants pressing;
  CloserSight s;
};

// Blocks: those of CloserScene, the man with what he keeps, the answer.
void run_delay(std::span<const PortBlock> b) {
  const CloserScene scene(b.subspan(0, 11));
  const CloserSight& s = scene.s;
  Packed man(b[11]);
  const auto n = man.next<int32_t>();
  auto memory = man.next<DelayMemory>();
  const CloserOrder order = delay(s, n, memory);
  const Memory out(b[12], true);
  struct Answer {
    DelayMemory memory;
    Vec3 target;
    int32_t corners;
    Vec3 corner;
    int32_t pace, action, style;
    Vec3 looks_at;
  };
  give(out, Answer{memory, order.target, order.corners, order.corner[1], order.pace, order.action, order.style, order.looks_at});
}

void run_team_press(std::span<const PortBlock> b) {
  const CloserScene scene(b.subspan(0, 11));
  Packed man(b[11]);
  const auto n = man.next<int32_t>();
  auto memory = man.next<TeamPressMemory>();
  const PressOrder order = press(scene.s, n, memory);
  const Memory out(b[12], true);
  struct Answer {
    TeamPressMemory memory;
    Vec3 target;
    int32_t corners;
    Vec3 corner;
    int32_t pace, action, style;
    Vec3 looks_at;
  };
  give(out, Answer{memory, order.run.target, order.corners, order.corner[1], order.run.pace, order.run.action, order.run.style, order.looks_at});
}

namespace {
void run_closer(std::span<const PortBlock> b, CloserOrder (*decide)(const CloserSight&, int, RunTimes&)) {
  CloserScene scene(b.subspan(0, 11));
  Packed man(b[11]);
  const auto n = man.next<int32_t>();
  Answers times;
  times.frames = man.next<std::array<int32_t, 4>>();
  scene.s.looks_at = man.next<std::array<Vec3, 22>>();
  const CoverTuning tuning = decode_cover_tuning({b[11].data + b[11].size - 288, 144}, {b[11].data + b[11].size - 144, 144});
  scene.s.covering = &tuning;
  const CloserOrder order = decide(scene.s, n, times);
  const Memory out(b[12], true);
  struct Answer {
    Vec3 target;
    int32_t corners;
    Vec3 corner;
    int32_t bends, early, pace, action, style;
    Vec3 looks_at;
  };
  give(out, Answer{order.target, order.corners, order.corner[1], order.bends, order.early, order.pace, order.action, order.style, order.looks_at});
}
}  // namespace

// Blocks: those of CloserScene; the man, the frames that he needs with each of the four paces, where each of the 22 looks, the sections defenceCover.o and defence.o; what he does.
void run_follow_opponent(std::span<const PortBlock> b) { run_closer(b, follow_opponent); }
void run_stand_behind(std::span<const PortBlock> b) { run_closer(b, stand_behind); }
void run_stand_in_lane(std::span<const PortBlock> b) { run_closer(b, stand_in_lane); }

// Blocks: those of CloserScene; what the team is working on: whom each man looks after, whether nobody else is near him, whom he shuts out, the orders; the last two afterwards.
void run_lanes(std::span<const PortBlock> b) {
  const CloserScene scene(b.subspan(0, 11));
  Packed now(b[11]);
  MarkMemory marks = scene.of.memory;
  MarkerMemories markers = scene.of.places;
  marks.follows = now.next<Men>();
  for (MarkerMemory& m : markers) m.alone = now.next<int32_t>();
  auto shuts_out = now.next<Men>();
  auto orders = now.next<TeamOrders>();
  close_lanes(scene.s, marks, markers, shuts_out, orders);
  const Memory out(b[12], true);
  out(0, shuts_out), out(sizeof shuts_out, orders);
}

// Blocks: as of run_lanes(), but the eleventh is the team's shape of this frame, and after it what it has settled in it so far; the answers.
void run_press_helper(std::span<const PortBlock> b) {
  const CloserScene scene(b.subspan(0, 11));
  auto shape = std::make_unique<TeamShape>();
  team_shape(Memory(b[11], false), *shape);
  Packed in(b[12]);
  const auto number = [&] { return in.next<int32_t>(); };
  MarkMemory marks = scene.of.memory;
  MarkerMemories markers = scene.of.places;
  marks.follows = in.next<Men>();
  for (MarkerMemory& m : markers) m.alone = number();
  const auto shuts_out = in.next<Men>();
  MarkerSight now{.level = scene.s.defenders->level};
  PressSight s{.closer = &scene.s, .now = &now, .shape = shape.get(), .marks = &marks, .markers = &markers, .shuts_out = &shuts_out};
  s.sent = number(), s.first_at_ball = number(), s.peak_height = in.next<float>(), s.line_mode = number() != 0, s.goes_in = number() != 0, s.given = in.next<Men>();
  for (size_t n = 0; n < kShapeMen; ++n) now.men[n].kind = number(), now.men[n].row = shape->seats[0][n].row;
  now.attack_level = number(), now.presses = number() != 0, now.press_frames = number(), now.flag_5320 = number() != 0;
  auto memory = in.next<HelperMemory>();
  auto orders = in.next<TeamOrders>();
  send_helper(s, memory, orders);
  const Memory out(b[13], true);
  out(0, memory), out(sizeof memory, orders);
}

// Blocks: those of CloserScene, the sections defenceCover.o and defence.o, what the team keeps of it with the orders, both afterwards.
void run_cover(std::span<const PortBlock> b) {
  CloserScene scene(b.subspan(0, 11));
  const CoverTuning tuning = decode_cover_tuning({b[11].data, 144}, {b[11].data + 144, 144});
  scene.s.covering = &tuning;
  Packed kept(b[12]);
  auto memory = kept.next<CoverMemory>();
  auto orders = kept.next<TeamOrders>();
  cover_first_man(scene.s, memory, orders);
  const Memory out(b[13], true);
  out(0, memory), out(sizeof memory, orders);
}

namespace {
// What the runs are chosen by, and what the man who runs reads of it.
struct RunScene {
  RunScene(std::span<const PortBlock> closer, const PortBlock& beside) : scene(closer) {
    Packed in(beside);
    const auto number = [&] { return in.next<int32_t>(); };
    const auto flag = [&] { return number() != 0; };
    const auto read_men = [&](std::array<RunMan, kShapeMen>& men) {
      for (RunMan& m : men) {
        m.stage = number(), m.way_left = in.next<float>(), m.out_of_it = flag(), m.next_action = number(), m.next_way = in.next<float>(), m.dribbles_how = number(), m.last_order = number();
        m.would_kick = number(), m.would_kick_to = number(), m.kicks_how = number(), m.kicks_for = number(), m.awareness_listed = number(), m.good_header_listed = flag(), m.weak_foot = number(), m.foot = number();
        m.always_overlaps = flag();
      }
    };
    s.closer = &scene.s;
    before = in.next<TeamOrders>();
    s.before = &before;
    read_men(s.men);
    for (size_t n = 0; n < kShapeMen; ++n) s.into_box_before[n] = flag(), s.into_box[n] = flag(), s.may_join[n] = flag(), s.keeps_out[n] = flag(), s.kinds[n] = number(), s.given[n] = number(), s.worth[n] = in.next<float>();
    s.from_touch_line = in.next<decltype(s.from_touch_line)>(), s.touch_place = in.next<Vec3>(), s.sent_to_goal = number(), s.idea_side = number(), s.sent_forward = number(), s.their_ball_zone = number();
    s.full_backs_wait = flag(), s.chance_to_attack = number(), s.early_before = flag(), s.has_ball = flag(), s.needs_goals = flag(), s.idea_side_now = number(), s.overlaps_end = flag(), s.attack_level = number();
    s.ball_man_free_at = number(), s.ball_man_goes_on = flag();
    s.first_at_ball = number(), s.at_goal.player = number(), s.at_goal.place = in.next<Vec3>();
    rooms.resize(static_cast<size_t>(number()));
    for (FreeRoom& room : rooms) room = in.next<FreeRoom>();
    s.rooms = rooms;
    read_men(s.others);
    if (in.left() != 0) throw std::runtime_error("the sight has another size");
  }
  RunScene(const RunScene&) = delete;
  RunScene& operator=(const RunScene&) = delete;
  CloserScene scene;
  TeamOrders before;
  std::vector<FreeRoom> rooms;
  RunSight s;
};
struct NoTimes : RunTimes {
  std::optional<float> seconds_to(const Vec3&, int32_t) override { throw std::runtime_error("he asks how long he runs, which the original does not"); }
};
}  // namespace

// Blocks: the eleven of CloserScene, the shape of this frame, what RunSight has beside them, what is kept of it with the orders, the answer.
void run_runs(std::span<const PortBlock> b) {
  RunScene scene(b.subspan(0, 11), b[12]);
  auto shape = std::make_unique<TeamShape>();
  team_shape(Memory(b[11], false), *shape);
  scene.s.shape = shape.get();
  Packed kept(b[13]);
  auto memory = kept.next<RunMemory>();
  auto orders = kept.next<TeamOrders>();
  choose_runs(scene.s, memory, orders);
  const Memory out(b[14], true);
  out(0, memory), out(sizeof memory, orders);
}

// Blocks: as of run_run_past(), but instead of what RunPastSight has +56 of the last touch, the man, the pace he is asked with, and that and the metres of the question whether he runs offside; the answers.
void run_hold_before_line(std::span<const PortBlock> b) {
  RunScene scene(b.subspan(0, 11), b[11]);
  Packed in(b[12]);
  scene.s.touch_56 = in.next<int32_t>();
  const auto man = in.next<int32_t>(), pace = in.next<int32_t>(), asks = in.next<int32_t>();
  const auto metres = in.next<float>();
  const RunRules rules(scene.s);
  const Walker& way = rules.w.walker(rules.mine(man));
  struct Answer { int32_t offside, holds, runs_along; } answer{runs_offside(rules, man, way, asks, metres), pace, pace};
  hold_before_line(rules, man, way, answer.holds), run_with_last_man(rules, man, way, answer.runs_along);
  give(Memory(b[13], true), answer);
}

// Blocks: as of run_hold_before_line(), but the last one: +56 of the last touch, the man, whether he goes with the attack so far, the frames that he needs with each pace, what WalkSight
// has beside the shape and the men; the answer.
void run_walk_and_hold(std::span<const PortBlock> b) {
  RunScene scene(b.subspan(0, 11), b[11]);
  Packed in(b[12]);
  scene.s.touch_56 = in.next<int32_t>();
  const auto man = in.next<int32_t>(), joined = in.next<int32_t>();
  Answers times;
  times.frames = in.next<std::array<int32_t, 4>>(), times.rate = scene.s.closer->team().rate;
  WalkSight sight = scene.s.closer->around();
  sight.men.at(static_cast<size_t>(man)).joined = joined != 0;
  sight.at_their_line = in.next<int32_t>(), sight.runs_free = in.next<int32_t>() != 0, sight.line_waits = in.next<int32_t>() != 0;
  sight.gathers = in.next<int32_t>() != 0, sight.keeps_from_line = in.next<int32_t>() != 0, sight.set_on = in.next<int32_t>();
  const RunRules rules(scene.s);
  const WalkOrder order = walk_to_place(sight, man, times, &rules);
  struct Answer { Vec3 target; int32_t corners; std::array<Vec3, 3> corner; int32_t pace, action, along_line, drops_off, joins; };
  give(Memory(b[13], true), Answer{order.target, order.corners, order.corner, order.pace, order.action, order.along_line, order.drops_off, order.joins});
}

// Blocks: the eleven of CloserScene, what RunSight has beside them, +56 of the last touch, the man with what he keeps and what RunPastSight has beside that, the answer.
void run_run_past(std::span<const PortBlock> b) {
  RunScene scene(b.subspan(0, 11), b[11]);
  Packed in(b[12]);
  const auto number = [&] { return in.next<int32_t>(); };
  scene.s.touch_56 = number();
  const int32_t man = number();
  auto memory = in.next<RunPastMemory>();
  RunPastSight s{.runs = &scene.s, .had_it_last = number(), .goes_straight = number() != 0, .play = number(), .in_play = in.next<std::array<int32_t, kShapeMen>>(), .crowds_wing = in.next<uint32_t>(),
                 .paired = in.next<std::array<int32_t, 2>>()};
  for (bool& open : s.ways.open) open = number() != 0;
  NoTimes times;
  const RunOrder order = run_past(s, man, memory, times);
  struct Answer {
    RunPastMemory memory;
    Vec3 target;
    int32_t keeps_way, corners, bends;
    std::array<Vec3, 3> corner;
    int32_t pace, action, style;
    Vec3 looks_at;
    float arrives_by;
  };
  give(Memory(b[13], true), Answer{memory, order.target, order.keeps_way, order.corners, order.bends, order.corner, order.pace, order.action, order.style, order.looks_at, order.arrives_by});
}

// Blocks: as of run_run_past(); in the last one the man, what he keeps, what RunIntoBoxSight has beside the runs with the room of the cells, +56 of the last touch, where each of the 22 looks, and the frames
// that he needs with each of the four paces. The answer ends with the number of cells that our own filling leaves with another room.
void run_run_into_box(std::span<const PortBlock> b) {
  RunScene scene(b.subspan(0, 11), b[11]);
  Packed in(b[12]);
  const auto number = [&] { return in.next<int32_t>(); };
  const int32_t man = number();
  auto memory = in.next<RunIntoBoxMemory>();
  const ShapeSight& team = scene.s.closer->team();
  PitchCells cells(team.pitch), ours(team.pitch);
  RunIntoBoxSight s{.runs = &scene.s, .cells = &cells};
  for (bool& v : s.in_front) v = number() != 0;
  for (bool& v : s.roams) v = number() != 0;
  s.broke_away = in.next<decltype(s.broke_away)>(), s.meets_ball = in.next<decltype(s.meets_ball)>();
  for (bool& v : s.ways.open) v = number() != 0;
  s.holder_since = number(), cells.room = in.next<decltype(cells.room)>(), scene.s.touch_56 = number();
  scene.scene.s.looks_at = in.next<std::array<Vec3, 22>>();
  Answers times;
  times.frames = in.next<std::array<int32_t, 4>>();
  const RunOrder order = run_into_box(s, man, memory, times);
  const WalkSight& walk = scene.s.closer->around();
  ours.fill(ours.men(*walk.pitch, *walk.kept, team.rate), static_cast<size_t>(1 - team.side));
  int32_t others = 0;
  for (size_t n = 0; n < cells.room.size(); ++n) others += cells.room[n] != ours.room[n];
  const int32_t with = team.side ^ (team.has_ball ? 0 : 1);          // the side that has the ball
  const int32_t by = is_player(team.holder) ? team.holder : is_player(team.receiver) && team.receiver / kShapeMen == with ? team.receiver : team.has_ball ? team.nearest_to_ball : team.other_nearest;
  const OpenWays ways = open_ways(*walk.pitch, by, is_player(team.holder) ? scene.s.closer->path->point(0).position : walk.place(by));
  for (size_t n = 0; n < ways.open.size(); ++n) others += 10000 * (ways.open[n] != s.ways.open[n]);
  const WayPoints points = way_points({.corners = order.corners, .corner = order.corner, .arrives_by = order.arrives_by});
  struct Answer {
    RunIntoBoxMemory memory;
    Vec3 target;
    int32_t keeps_way, corners, bends;
    std::array<Vec3, 3> corner;
    int32_t pace, action, style, eases, early, breaks_away;
    Vec3 looks_at;
    int32_t others, points;
    std::array<Vec3, 20> point;
  };
  give(Memory(b[13], true), Answer{memory, order.target, order.keeps_way, order.corners, order.bends, order.corner, order.pace, order.action, order.style, order.eases, order.early, order.breaks_away, order.looks_at, others, points.count, points.point});
}
