// The ports of a man who goes to his place in the shape (walk_sight.h, walk_pace.h), with the situation packed by walk_live.py.
#include <map>
#include <span>
#include <stdexcept>
#include <string>

#include "match/walk_pace.h"
#include "match/walk_pace_rules.h"
#include "match/walk_to_place.h"
#include "walk_port.h"

using namespace pes::match;
namespace {
WalkSight walk_sight(Packed& in) {
  WalkSight s;
  const auto number = [&] { return in.next<int32_t>(); };
  const auto flag = [&] { return number() != 0; };
  s.play_frames = number(), s.restart_frames = number(), s.touch_kind = number(), s.touch_detail = number(), s.quickest_to_ball = in.next<float>(), s.receiver_to_ball = in.next<float>();
  s.at_their_line = number(), s.runs_free = flag(), s.line_waits = flag(), s.gathers = flag(), s.keeps_from_line = flag(), s.set_on = number(), s.keeper_kicks_out = flag(), s.keeper_has_it = flag();
  s.holder_about_to_pass = flag(), s.throws_to = number(), s.nearest_goes_to_it = flag(), s.holder_wishes = in.next<std::array<int32_t, 3>>(), s.at_ball = number(), s.at_ball_frames = in.next<float>(), s.played_from = in.next<Vec3>(), s.played_frames = number();
  s.keeper = number(), s.their_keeper = number(), s.keeper_frames = number(), s.won_frames = number(), s.idea = number(), s.followed = in.next<std::array<int32_t, kShapeMen>>(), s.strips = in.next<std::array<uint8_t, 33>>();
  for (WalkMan& m : s.men) {
    m.share = in.next<float>(), m.told = in.next<Vec3>(), m.kind = number(), m.at_once = flag(), m.curves = flag(), m.to_ball_side = flag(), m.watches_less = flag();
    m.last_run = number(), m.marks_closely = flag(), m.offers_himself = flag(), m.looks_at = in.next<Vec3>(), m.way_pace = number();
    m.hurries = flag(), m.second_support = number(), m.opens = flag(), m.overlaps = flag(), m.sprints = flag(), m.passes_and_goes = flag(), m.may_hurry = flag(), m.by_instruction = flag(), m.marker = number();
  }
  for (Walker& w : s.walkers) w.action = number(), w.pace = number(), w.work = number(), w.is_down = flag(), w.stumbles = flag(), w.way.count = number(), w.next = number(), w.way.point = in.next<std::array<Vec3, 20>>(), w.way_end = in.next<Vec3>();
  return s;
}

// The original's own answers for the one place that is asked for.
struct Answers : RunTimes {
  std::array<int32_t, 4> frames{};
  float rate = 54;
  std::optional<float> seconds_to(const Vec3&, int32_t pace) override {
    const int32_t n = frames.at(static_cast<size_t>(pace - 1));
    return n == 0 ? std::nullopt : std::optional<float>((static_cast<float>(n) + 0.25f) / rate);
  }
};
struct Step {
  const WalkSight& sight;
  int man;
  Vec3 target;
  int32_t pace;
  Answers& times;
  const Memory& out;
};
void give(const Memory& out, int32_t v) { out(0, v); }
// One rule alone, out of any pace.
template <void (PaceRules::*kRule)()>
void rule(const Step& s) {
  PaceRules r(s.sight, s.man, s.target, s.times);
  r.pace = s.pace;
  (r.*kRule)();
  give(s.out, r.pace);
}
template <void (PaceRules::*kRule)(bool), bool kHow>
void rule(const Step& s) {
  PaceRules r(s.sight, s.man, s.target, s.times);
  r.pace = s.pace;
  (r.*kRule)(kHow);
  give(s.out, r.pace);
}
const std::map<std::string, void (*)(const Step&)> kSteps{
    {"holding", [](const Step& s) { give(s.out, holding_pace(s.sight, s.man, s.target, s.times)); }},
    {"spared", [](const Step& s) { give(s.out, spared_pace(s.sight, s.man, s.target, s.pace)); }},
    {"start", rule<&PaceRules::start>}, {"hold_back", rule<&PaceRules::hold_back>}, {"hold_back_with_ball", rule<&PaceRules::hold_back_with_ball>},
    {"until_ball_arrives", rule<&PaceRules::until_ball_arrives>}, {"in_time", rule<&PaceRules::in_time>}, {"walk_forwards", rule<&PaceRules::walk_forwards>},
    {"run_to_side", rule<&PaceRules::run_to_side>}, {"go_with_ball", rule<&PaceRules::go_with_ball>}, {"keep_last_line", rule<&PaceRules::keep_last_line, false>},
    {"keep_last_line_always", rule<&PaceRules::keep_last_line, true>}, {"let_line_wait", rule<&PaceRules::let_line_wait>}, {"drop_behind_ball", rule<&PaceRules::drop_behind_ball>},
    {"trust_cover", rule<&PaceRules::trust_cover, false>}, {"trust_cover_in_hands", rule<&PaceRules::trust_cover, true>}, {"close_strip", rule<&PaceRules::close_strip>},
    {"stay_near_defence", rule<&PaceRules::stay_near_defence>}, {"leave_midfield", rule<&PaceRules::leave_midfield>}, {"by_first_at_ball", rule<&PaceRules::by_first_at_ball>},
    {"mind_offside", rule<&PaceRules::mind_offside>}, {"drop_with_last", rule<&PaceRules::drop_with_last>}, {"push_up_together", rule<&PaceRules::push_up_together>},
    {"follow_up", rule<&PaceRules::follow_up>},
    {"go", [](const Step& s) {
       WalkOrder o = walk_to_place(s.sight, s.man, s.times);
       s.out(0, o.target), give(s.out.at(12), o.corners);
       for (int k = 0; k < o.corners; ++k) s.out(16 + 12 * static_cast<size_t>(k), o.corner[static_cast<size_t>(k)]);
       give(s.out.at(52), o.pace), give(s.out.at(56), o.action), give(s.out.at(60), o.along_line), give(s.out.at(64), o.drops_off), give(s.out.at(68), o.joins);
     }},
};
}  // namespace

WalkScene::WalkScene(std::span<const PortBlock, 6> b) : pitch(pitch_view(b[4])) {
  Packed shape_in(b[0]), in(b[3]), kept_in(b[5]);
  team = shape_sight(shape_in);
  team_shape(Memory(b[2], false), published);
  team.before = &published;
  sight = walk_sight(in);
  if (shape_in.left() != 0 || in.left() != 0) throw std::runtime_error("the sight has another size");
  kept = kept_in.next<KeptDistances>();
  sight.pitch = &pitch, sight.kept = &kept, sight.team = &team, sight.tuning = decode_walk_tuning({b[1].data, b[1].size});
}

// Blocks: the step's name, the six of the situation, the question (man, place, pace, frames he needs there with each pace, did he join the attack so far), the answer.
void run_walk(std::span<const PortBlock> b) {
  WalkScene scene(b.subspan<1, 6>());
  Packed question(b[7]);
  WalkSight& sight = scene.sight;
  Answers times;
  const int32_t man = question.next<int32_t>();
  const Vec3 target = question.next<Vec3>();
  const int32_t pace = question.next<int32_t>();
  times.frames = question.next<std::array<int32_t, 4>>(), times.rate = scene.team.rate, sight.men.at(static_cast<size_t>(man)).joined = question.next<int32_t>() != 0;
  kSteps.at(std::string(reinterpret_cast<const char*>(b[0].data), b[0].size))({sight, man, target, pace, times, Memory(b[8], true)});
}
