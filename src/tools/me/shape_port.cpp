// The ports of the team's shape (team_shape.h), called on the original's memory layout.
#include <map>
#include <span>
#include <stdexcept>
#include <string>

#include "match/shape_attack.h"
#include "match/shape_defence.h"
#include "match/shape_frame.h"
#include "match/shape_team.h"
#include "port_memory.h"

using namespace pes::match;
void team_shape(const Memory& m, TeamShape& s) {
  for (size_t phase = 0; phase < 2; ++phase) {
    for (size_t i = 0; i < kShapeMen; ++i) {
      m(15004 + 132 * phase + 12 * i, s.formation[phase][i]), m(15268 + 132 * phase + 12 * i, s.moved[phase][i]);
      const Memory seat = m.at(31624 + 8 * (11 * phase + i));
      seat(0, s.seats[phase][i].row), seat(4, s.seats[phase][i].from_left);
    }
    for (size_t r = 0; r < kShapeRows; ++r) {
      const Memory row = m.at(31504 + 60 * phase + 20 * r);
      RowPlace& p = s.rows[phase][r];
      row(0, p.front), row(4, p.back), row(8, p.left), row(12, p.right), row(16, p.men), row(17, p.men_on_pitch);
    }
  }
  for (size_t i = 0; i < kShapeMen; ++i) m(16312 + 4 * i, s.roles[i]);
  m(16120, s.sent_forward), m(33076, s.staying_back), m(16132, s.places), m(31800, s.wished_line), m(31804, s.line), m(31824, s.midfield_home);
  m(31808, s.line_now), m(31812, s.midfield_now), m(32088, s.stands), m(16268, s.plan_roles), m(32160, s.supports), m(32096, s.home_rows), m(16128, s.screening), m(16124, s.best_target), m(33016, s.overlapping);
}

ShapeSight shape_sight(Packed& in) {
  ShapeSight s;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return in.next<int32_t>() != 0; };
  const auto real = [&] { return in.next<float>(); };
  PitchMeasures& p = s.pitch;
  for (float* v : {&p.goal.line, &p.half_width, &p.goal_area_x, &p.goal_area_half_width, &p.penalty_area_x, &p.penalty_area_half_width, &p.penalty_mark_x, &p.middle, &p.goal.half_width, &p.goal.height}) *v = real();
  s.side = number(), s.up = real(), s.phase = in.next<Phase>(), s.has_ball = flag(), s.in_play = flag(), s.restart = number(), s.restart_kind = number(), s.penalty_follows = flag();
  s.needs_goals = flag(), s.attack_level = number(), s.nearest_to_ball = number(), s.last_touch = number(), s.receiver = number(), s.in_hands = flag(), s.target_man = flag();
  s.real_ball = in.next<Vec3>(), s.ball = in.next<Vec3>(), s.ball_along = real(), s.ball_side = real(), s.ball_across = real();
  for (TeamLines& l : s.lines) l.front = real(), l.middle = real(), l.back = real(), l.offside = real();
  for (uint8_t& v : s.instructions) v = static_cast<uint8_t>(number());
  for (uint8_t& v : s.numbers) v = static_cast<uint8_t>(number());
  for (AdvancedInstruction& a : s.advanced) a.kind = number();
  for (AdvancedInstruction& a : s.advanced) a.player = number();
  for (ShapeMan& m : s.men) m.on_pitch = flag(), m.task = number(), m.spare = flag(), m.styles = in.next<uint32_t>(), m.place = in.next<Vec3>(), m.kept_by_referee = flag(), m.told_x = real(), m.next_task = number(), m.next_x = real(),
    m.runs_to = in.next<Vec3>(), m.task_frames = number(), m.follows = number(), m.followed_squared = real(), m.rank_from_line = static_cast<uint8_t>(number()), m.rank_from_goal = static_cast<uint8_t>(number()), m.from_line = real(), m.goal_squared = real();
  for (Role& r : s.roles) r = in.next<Role>();
  s.extents = in.next<Extents>();
  s.rate = real(), s.line_moves = flag(), s.line_way = real(), s.line_given = flag(), s.given_line = real(), s.line_mode = flag(), s.front_tier = number(), s.secures_result = flag();
  s.follows_ball = flag(), s.anchor = flag(), s.long_kick_out = flag(), s.since_kick_off = in.next<uint32_t>(), s.restart_detail = number(), s.restart_along = real();
  s.holder = number(), s.other_nearest = number(), s.ball_velocity = in.next<Vec3>(), s.facing = in.next<std::array<float, 22>>();
  for (ShapeOther& o : s.others) o.on_pitch = flag(), o.place = in.next<Vec3>(), o.task = number();
  for (Role& r : s.other_roles) r = in.next<Role>();
  s.one_more_back = flag(), s.counts_men = flag(), s.keeps_duties = flag(), s.since_touch = number(), s.toucher = number(), s.other_to_ball = real(), s.part = number(), s.part_frames = number();
  s.step = static_cast<uint8_t>(number());
  s.ball_soon = in.next<Vec3>(), s.restart_side = number(), s.row_follows_men = flag(), s.line_to_ball = flag(), s.line_pushes = flag(), s.midfield_to_ball = flag(), s.ball_zone = number();
  s.target = number(), s.at_ball.can_turn = flag(), s.at_ball.wants_to = real(), s.at_ball.runs_to = real(), s.at_ball.ball_way = real(), s.holder_level = number(), s.spare_back = flag(), s.restart_z = real();
  for (ShapeMan& m : s.men) m.in_air = in.next<AerialAbility>(), m.in_air_listed = in.next<AerialAbility>();
  s.plan_forwards = in.next<std::array<int32_t, 3>>();
  for (PlannedShape& p : s.plan) p.roles = in.next<std::array<Role, kShapeMen>>(), p.places = in.next<ShapePlaces>();
  for (ShapeMan& m : s.men) m.sent = flag(), m.sent_to = in.next<Vec3>(), m.sent_to_support = flag(), m.defending = number(), m.switches_at_once = flag(), m.condition = number();
  s.nearest_to_ball_in = in.next<std::array<float, 2>>(), s.holder_step = in.next<Vec3>(), s.only_restarted = flag(), s.ball_height = real();
  return s;
}

namespace {
void duties(const Memory& m, DefendingRows& d) {
  size_t place = 8;
  for (std::array<Seat, kShapeMen>* seats : {&d.now, &d.home, &d.last, &d.own})
    for (Seat& seat : *seats) m(place, seat.row), m(place + 4, seat.from_left), place += 8;
  m(360, d.frames), m(404, d.pause), m(420, d.exchanged), m(428, d.left_out), m.as<uint8_t>(432, d.started), m.as<uint8_t>(460, d.wide_count);
  for (size_t k = 0; k < 2; ++k) m(436 + 4 * k, d.wide[k].man), m.as<int32_t>(444 + 4 * k, d.wide[k].back), m(452 + 4 * k, d.wide[k].share);
}
void lists_of_rows(const Memory& m, RowLists& lists) {
  for (size_t r = 0; r < kShapeRows; ++r) {
    for (size_t i = 0; i < kShapeMen; ++i) {
      const Memory man = m.at(104 * r + 8 * i);
      RowMan& to = lists[r].men[i];
      man(0, to.man), man.as<uint8_t>(1, to.role), man(4, to.across);
    }
    const Memory rest = m.at(104 * r + 88);
    rest(0, lists[r].count), rest(1, lists[r].men_on_pitch), rest(8, lists[r].left), rest(12, lists[r].right);
  }
}

// Of a whole frame: the original keeps them outside the shape.
struct Frame {
  bool mixes = false, changed = false;
  int32_t number = 0;
  Turnover turnover;
  std::array<ShapePlaces, 2> of_phase{};
  void move(const Memory& m) {
    m(0, turnover.share), m(44, turnover.at_change), m(88, turnover.frames), m(92, turnover.hemmed_in_at), m(96, of_phase);
  }
};

struct Step {
  ShapeSight& sight;
  RowLists& lists;
  TeamShape& shape;
  ShapePlaces& places;
  Extents& extents;
  DefendingRows& rows;
  Frame& frame;
};
const std::map<std::string, void (*)(Step&)> kSteps{
    {"extents", [](Step& s) { s.extents = extents_of(s.shape.formation[static_cast<size_t>(s.sight.phase)], s.shape.roles); }},
    {"lists", [](Step& s) { s.lists = row_lists(s.sight, s.shape.moved[static_cast<size_t>(s.sight.phase)], s.shape); }},
    {"rows", [](Step& s) { place_rows(s.sight, s.shape); }},
    {"sides", [](Step& s) { place_sides(s.sight, s.shape); }},
    {"staying_back", [](Step& s) { choose_staying_back(s.sight, s.shape); }},
    {"duties", [](Step& s) { keep_duties(s.sight, s.shape, s.rows); }},
    {"duty_lists", [](Step& s) { s.lists = lists_by_duty(s.sight, s.rows, s.shape); }},
    {"widths", [](Step& s) { for (size_t r = 0; r < kShapeRows; ++r) set_row_width(s.sight, static_cast<ShapeRow>(r), s.lists[0].count, s.lists[r]); }},
    {"in_rows", [](Step& s) { place_men_in_rows(s.sight, s.lists, s.shape, s.places); }},
    {"defence", [](Step& s) { s.lists = place_defence(s.sight, s.rows, s.shape, s.places); }},
    {"trade", [](Step& s) { trade_places(s.sight, s.lists, s.places); }},
    {"gaps", [](Step& s) { close_gaps(s.sight, s.rows, s.lists, s.shape, s.places); }},
    {"stagger", [](Step& s) { stagger_midfield(s.sight, s.shape, s.places); }},
    {"cover", [](Step& s) { cover_neighbours(s.sight, s.rows, s.lists[0].count, s.places); }},
    {"hold_outer", [](Step& s) { hold_outer_midfielders(s.sight, s.lists, s.shape, s.places); }},
    {"wide_men", [](Step& s) { place_wide_men(s.sight, s.rows, s.shape, s.places); }},
    {"to_ball", [](Step& s) { draw_midfield_to_ball(s.sight, s.shape, s.places); }},
    {"press", [](Step& s) { press_at_side(s.sight, s.shape, s.places); }},
    {"line_up", [](Step& s) { line_up_outermost(s.sight, s.shape, s.places); }},
    {"forwards", [](Step& s) { send_named_forwards(s.sight, s.shape, s.places); }},
    {"stretch", [](Step& s) { stretch_attack(s.sight, s.shape, s.places); }},
    {"shift", [](Step& s) { shift_to_ball_side(s.sight, s.shape, s.places); }},
    {"widen", [](Step& s) { widen_attack(s.sight, s.lists, s.places); }},
    {"for_passer", [](Step& s) { step_up_for_passer(s.sight, s.places); }},
    {"full_backs", [](Step& s) { send_full_backs(s.sight, s.lists, s.shape, s.places); }},
    {"build_up", [](Step& s) { spread_build_up(s.sight, s.shape, s.places); }},
    {"spare_man", [](Step& s) { drop_spare_man(s.sight, s.shape, s.places); }},
    {"leave_side", [](Step& s) { leave_side_to_full_backs(s.sight, s.shape, s.places); }},
    {"target", [](Step& s) { gather_at_target(s.sight, s.shape, s.places); }},
    {"push_up", [](Step& s) { push_up(s.sight, s.shape, s.places); }},
    {"last_men", [](Step& s) { spread_last_men(s.sight, s.shape, s.places); }},
    {"attack", [](Step& s) { place_attack(s.sight, s.lists, s.shape, s.places); }},
    {"keeper", [](Step& s) { s.places[0] = keeper_place(s.sight); }},
    {"sent", [](Step& s) { choose_sent_forward(s.sight, s.shape); }},
    {"best", [](Step& s) { choose_best_target(s.sight, s.shape); }},
    {"frame", [](Step& s) { place_team(s.sight, s.rows, s.shape); }},
    {"turnover", [](Step& s) { follow_turnover(s.sight, s.shape, s.frame.mixes, s.frame.changed, s.frame.number, s.frame.turnover); }},
    {"team", [](Step& s) {
      ShapeMemory memory{s.shape, s.rows, s.frame.turnover, s.frame.of_phase};
      run_team_shape(s.sight, s.frame.mixes, s.frame.number, memory);
      s.shape = memory.shape, s.rows = memory.duties, s.frame.of_phase = memory.of_phase;
    }},
    {"towards_rows", [](Step& s) { pull_towards_rows(s.sight, s.shape, s.places); }},
};
}  // namespace

// Blocks: the step's name, the sight packed by shape_check.py, the tuning section, the shape before, the shape, the places, the lists of the rows, the extents, the
// duties; of a whole frame the numbers of `Frame`, too. The last five or six are changed.
void run_shape(std::span<const PortBlock> b) {
  Packed in(b[1]);
  ShapeSight sight = shape_sight(in);
  if (in.left() != 0) throw std::runtime_error("the sight has another size");
  sight.tuning = decode_shape_tuning({b[2].data, b[2].size});
  RowLists lists;
  lists_of_rows(Memory(b[6], false), lists);
  Extents& extents = sight.extents;
  TeamShape before, shape;
  team_shape(Memory(b[3], false), before), team_shape(Memory(b[4], false), shape);
  sight.before = &before;
  ShapePlaces places;
  Memory(b[5], false)(0, places);
  DefendingRows rows;
  duties(Memory(b[8], false), rows);
  Frame frame;
  if (b.size() > 9) {
    Packed numbers(b[9]);
    frame.mixes = numbers.next<int32_t>() != 0, frame.changed = numbers.next<int32_t>() != 0, frame.number = numbers.next<int32_t>();
    frame.move(Memory(b[10], false));
  }
  Step step{sight, lists, shape, places, extents, rows, frame};
  kSteps.at(std::string(reinterpret_cast<const char*>(b[0].data), b[0].size))(step);
  team_shape(Memory(b[4], true), shape), Memory(b[5], true)(0, places), lists_of_rows(Memory(b[6], true), lists), Memory(b[7], true)(0, extents), duties(Memory(b[8], true), rows);
  if (b.size() > 10) frame.move(Memory(b[10], true));
}
