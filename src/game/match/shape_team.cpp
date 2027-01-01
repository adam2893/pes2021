// What a team does with its shape in a frame. While the match runs it works out one shape a frame, in turns the one that counts now and the one of the other phase,
// and each man stands somewhere between the two: see shape_turnover.h. Source: PES2021.exe 1.01.00, 0x1404F9DC0, 0x14051D9E0, 0x140A408C0.
//
// Not here: restarts and how their shape fades (0x14051D510; +16264 is taken as 0), and two men who exchange their places by command (0x140A422C0).
#include "match/shape_team.h"

#include <cmath>

#include "math/ramp.h"
#include "match/shape_frame.h"
#include "match/shape_helpers.h"

namespace pes::match {
namespace {
using namespace forming;

// Where the goalkeeper stands in the formation: the cell of a game plan's grid of 105 by 105 in the middle of the own goal line. 0x14051B3F0 with 0x1425C5964
Vec3 keeper_cell(const PitchMeasures& pitch) {
  constexpr int kAlong = 0, kAcross = 52, kOfCoarse = 15;
  const auto middle = [](int cell, float half) {
    const float coarse = half * 2.0f / 7.0f;
    return static_cast<float>(cell / kOfCoarse) * coarse - half + (static_cast<float>(cell % kOfCoarse) * coarse / 15.0f + coarse / 15.0f * 0.5f);
  };
  return {middle(kAlong, pitch.goal.line), 0.0f, middle(kAcross, pitch.half_width)};
}

void take_plan(const PlannedShape& plan, TeamShape& shape) {   // 0x1404F5F10
  shape.roles = shape.plan_roles = plan.roles;
  shape.formation = {plan.places, plan.places};
}
}  // namespace

void tell_places(const ShapeSight& s, TeamShape& shape) {
  for (size_t i = 0; i < shape.places.size(); ++i) {
    const ShapeMan& man = s.men[i];
    const bool own_way = man.task == 1 && man.sent && !(man.sent_to_support && shape.supports[i] != 0);
    shape.places[i] = own_way ? man.sent_to : shape.moved[0][i];
  }
}

void shape_one_phase(ShapeSight& s, Phase phase, ShapeMemory& memory) {
  TeamShape& shape = memory.shape;
  const PlannedShape& now = s.planned(s.has_ball ? PlanPhase::with_ball : PlanPhase::without_ball);
  s.phase = phase;
  take_plan(s.planned(phase == Phase::attacking ? PlanPhase::with_ball : PlanPhase::without_ball), shape);
  for (size_t i = 0; i < now.places.size(); ++i) shape.formation[0][i] = shape.roles[i] == Role::none ? keeper_cell(s.pitch) : now.places[i];
  shape.moved[0] = shape.formation[0];
  place_team(s, memory.duties, shape);
  tell_places(s, shape);
  take_plan(now, shape);
}

void run_team_shape(ShapeSight& s, bool mixes, int32_t frame, ShapeMemory& memory) {
  s.ball_along = s.up * s.ball.x, s.ball_side = std::fabs(s.ball.z), s.ball_across = s.ball.z;   // 0x1405F95A0
  const Phase now = s.has_ball ? Phase::attacking : Phase::defending, other = s.has_ball ? Phase::defending : Phase::attacking;
  if (mixes) {
    const Phase turn = (frame & 1) != 0 ? now : other;
    shape_one_phase(s, turn, memory);
    memory.of_phase[static_cast<size_t>(turn)] = memory.shape.moved[0];
    const ShapePlaces &to = memory.of_phase[static_cast<size_t>(now)], &from = memory.of_phase[static_cast<size_t>(other)];
    for (size_t i = 0; i < to.size(); ++i) {
      const float percent = math::ramp_up(memory.turnover.share[i], 0.2f, 0.8f) * 100.0f;
      memory.shape.moved[0][i] = {((to[i].x - from[i].x) * percent) / 100.0f + from[i].x, 0.0f, ((to[i].z - from[i].z) * percent) / 100.0f + from[i].z};
    }
  } else shape_one_phase(s, now, memory);
  tell_places(s, memory.shape);
}

}  // namespace pes::match
