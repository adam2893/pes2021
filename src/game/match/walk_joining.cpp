// The pace of a man who goes with the attack. Source: PES2021.exe 1.01.00, 0x140958D00 and what it calls; the names are probable.
#include <algorithm>
#include <cmath>
#include <optional>

#include "match/walk_pace.h"
#include "match/walk_pace_rules.h"
#include "math/ramp.h"

namespace pes::match {
using namespace forming;
using math::ramp_up;

namespace {
// Where the ways a to b and c to d cross. 0x140A90D80 with 0x140A900E0
std::optional<Vec3> crossing(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  const auto beside = [&](const Vec3& v) { return (v.z - a.z) * (a.x - b.x) + (a.x - v.x) * (a.z - b.z); };
  const auto across = [&](const Vec3& v) { return (c.x - v.x) * (c.z - d.z) + (v.z - c.z) * (c.x - d.x); };
  if (!(beside(d) * beside(c) < 0.0f && across(b) * across(a) < 0.0f)) return {};
  const float x = b.x - a.x, z = b.z - a.z, other_x = d.x - c.x, other_z = d.z - c.z, by = x * other_z - other_x * z;
  if (!(std::fabs(by) >= 0.00000011920929f)) return {};
  const float share = (other_z * (c.x - a.x) - other_x * (c.z - a.z)) / by;
  return Vec3{x * share + a.x, (b.y - a.y) * share + a.y, z * share + a.z};
}

struct Joining : PaceRules {
  using PaceRules::PaceRules;

  const WalkMan& told() const { return s.men[static_cast<size_t>(man)]; }
  Role role() const { return shape.roles[static_cast<size_t>(man)]; }
  bool is_forward_now() const { return shape.sent_forward == me; }
  float ball_squared() const { return level_squared(p, t.ball); }
  float hurries() const { return pace_now() == 4 ? 1.0f : 0.0f; }
  int32_t at_ball() const { return t.holder < kPlayersOnPitch ? t.holder : t.nearest_to_ball; }
  // The how manieth of the team somebody is, counted from the goal that it attacks: by the distance from the goal, or from its line.
  int rank(const std::array<float, 22>& by, int32_t player) const {
    int n = 0;
    for (int32_t q = t.player(0); q < t.player(kShapeMen); ++q) n += by[at(q)] < by[at(player)] || (by[at(q)] == by[at(player)] && q < player);
    return n;
  }
  const KeptDistances::Goal& their_goal() const { return s.kept->goal(up); }
  // Opponents of somebody within so many metres and degrees of a direction, seen from him. 0x140A4E720
  bool guarded(int32_t player, float to, float width, float metres) const {
    const Vec3& from = s.place(player);
    for (int32_t q = player >= kShapeMen ? 0 : kShapeMen, last = q + kShapeMen; q < last; ++q) {
      const float far = level_squared(from, s.place(q));
      if (far > 0.0f && far < metres * metres && std::fabs(math::turn(direction(from, s.place(q)), to)) <= width * 0.5f) return true;
    }
    return false;
  }

  // The defence does not rush forward while the ball is far. 0x1409546F0
  void leave_defence_slowly() {
    if (pace <= 1 || attacks.row != 0 || role() == Role::full_back || is_forward_now()) return;
    if (s.touch_detail == 3 && s.touch_kind != 1 && std::abs(t.since_touch) < s.frames(4.0f)) return;
    if (ball_squared() > 400.0f || (ahead(t.own_lines().middle, t.ball.x, -6.0f) && angle(way, s.up_way()) < 65.0f)) --pace;
  }
  // Whoever is too far behind the front closes up. 0x140954F40
  void close_up() {
    if (pace >= 3) return;
    const auto& rows = shape.rows[1];
    const float front = t.own_lines().front, deep = std::fabs(rows[2].front - rows[0].back), behind = std::fabs(front - p.x);
    if (!(behind > std::fabs(front - target.x))) return;
    if (behind > deep) ++pace;
    if (pace <= 3 && behind > deep + 5.0f) ++pace;
  }
  // The outermost man of a row runs to his side. 0x1409541C0
  void open_side() {
    if (pace >= 3 || (role() != Role::full_back && role() != Role::side_midfielder && role() != Role::winger)) return;
    if (attacks.from_left != 0 && attacks.from_left != shape.rows[1][at(attacks.row)].men - 1) return;
    if (std::fabs(p.z) > t.pitch.penalty_area_half_width || squared < 64.0f) return;
    float side = attacks.from_left != 0 ? 0.0f : 180.0f;
    if (up < 0.0f) side = math::wrapped_degrees(side + 180.0f);
    if (angle(way, side) > 40.0f || (s.play_frames > s.frames(4.0f) && ball_squared() > 1444.0f)) return;
    pace = 3;
  }
  // The ball has been played far forward: the front runs after it. 0x1409521C0
  bool follow_long_ball() {
    if (pace >= 4 || (!is_forward_now() && role() < Role::side_midfielder)) return false;
    if (s.played_frames > 4 * static_cast<int32_t>(t.rate) || level_squared(t.ball, s.played_from) < 225.0f || angle(direction(s.played_from, t.ball), s.up_way()) > 50.0f) return false;
    if (p.x * up > up * target.x || ahead(t.ball.x, p.x, -6.0f) || std::fabs(p.x - target.x) < 6.0f) return false;
    ++pace;
    return true;
  }
  // After a run that led to nothing he comes back slowly. 0x1409517E0
  void come_back_slowly() {
    constexpr auto is_run = [](int32_t task) { return (task >= 29 && task <= 33) || task == 36 || task == 37 || task == 39 || task == 44; };
    if (pace <= 1 || angle(way, s.up_way()) < 110.0f || !ahead(s.their_line(), p.x, -12.0f) || told().offers_himself) return;
    if (static_cast<uint32_t>(he().task_frames) > static_cast<uint32_t>(s.frames(3.0f)) || !is_run(told().last_run)) return;
    if (t.holder < kPlayersOnPitch || (s.at_ball < kPlayersOnPitch && s.kept->squared[at(s.at_ball)] <= 100.0f && s.at_ball_frames <= static_cast<float>(s.frames(1.8f)))) --pace;
  }
  // The man at the ball runs, and his way crosses this man's: does he get there first? 0x1405A1310
  bool crosses_holder(float room) const {
    if (t.holder >= kPlayersOnPitch || level_squared_kept(t.holder) > 36.0f) return false;
    const Walker& holder = s.walker(t.holder);
    const Vec3& from = s.place(t.holder);
    Vec3 far = from, beyond = target;
    go(far, math::wrapped_degrees(direction(from, holder.way_end)), 100.0f);
    const Vec3 step = s.expected(t.holder);
    const float sprint = s.metres_at(12.9f), speed = std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z);
    const float needs = ramp_up(speed, s.metres_at(32.7f), sprint * 0.8f) * 7.0f + 3.5f + room;
    go(beyond, math::wrapped_degrees(way), 25.0f);
    const std::optional<Vec3> cross = crossing(p, beyond, from, far);
    if (!cross) return false;
    const bool turns = angle(s.moves_to(me), way) > 60.0f;
    const float squared_there = level_squared(from, *cross);
    if (squared_there > square((turns ? 15.0f : 5.0f) + needs)) return false;
    const float own = std::sqrt(level_squared(p, *cross)) / (pace_now() == 4 ? sprint : s.metres_at(22.5f));
    return std::sqrt(squared_there) / sprint <= static_cast<float>(s.frames(turns ? 0.5f : 0.2f)) + own;
  }
  float level_squared_kept(int32_t player) const {
    for (const Neighbour& n : s.pitch->near[at(player)][at(t.side)])
      if (n.player == me) return n.distance_squared;
    return 0.0f;
  }
  // And may he run on before him? 0x14095C130
  bool runs_before_holder() const {
    if (t.holder < kPlayersOnPitch && guarded(t.holder, s.up_way(), 100.0f, 7.0f)) return false;
    return t.holder < kPlayersOnPitch && ahead(s.place(t.holder).x, p.x, 2.0f) && ahead(p.x, target.x, 7.0f) && role() > Role::defensive_midfielder;
  }
  // The defender who has been sent forward goes across to the side of the ball. 0x140953A40
  void change_side() {
    if (pace >= 3 || !is_forward_now() || !beyond_line(s, man, -7.0f) || std::fabs(p.z - target.z) < 6.0f || angle(t.ball.z <= target.z ? 0.0f : 180.0f, way) > 32.0f) return;
    if (ahead(t.ball.x, p.x, 18.0f) && !ahead(t.own_lines().middle, t.ball.x, 0.0f)) ++pace;
  }
  // The foremost man starts behind the last line in time. 0x140953E40 with 0x1405AA300
  void start_as_foremost() {
    if (pace >= 3 || (role() != Role::second_striker && role() != Role::centre_forward) || s.at_ball >= kPlayersOnPitch) return;
    const int first = rank(their_goal().squared, me);
    if (first != 0 && !(first == 1 && rank(their_goal().squared, s.at_ball) == 0)) return;
    if (std::fabs(p.z - t.ball.z) > 36.0f || up * p.x > t.pitch.penalty_area_x - 12.0f || !beyond_line(s, man, -18.0f)) return;
    if (angle(s.up_way(), way) <= 85.0f && !beyond_line(s, man, -2.5f) && std::fabs(p.x - target.x) >= 2.2f) pace = 3;
  }
  // A full sprint is worth it. 0x14095CB90
  bool may_sprint() const {
    const uint32_t rate = static_cast<uint32_t>(t.rate), played = static_cast<uint32_t>(s.play_frames);
    if (!s.tuning.sprints_forward || t.part != 1 || t.since_kick_off < 4 * rate) return false;
    if (may_run_past(s, man, target)) return true;
    const int32_t gets = t.holder < kPlayersOnPitch ? t.holder : t.receiver;
    bool free = false;
    if (gets < kPlayersOnPitch) {
      free = true;
      for (int32_t q = gets >= kShapeMen ? 0 : kShapeMen, last = q + kShapeMen; q < last; ++q) free &= !(level_squared(s.place(gets), s.place(q)) < 25.0f);
      free = free || !guarded(gets, s.up_way(), 90.0f, 6.0f);
    }
    if (played < 3 * rate && !free && !t.in_hands && !s.keeper_kicks_out && up * t.ball.x < 0.0f) return false;
    if (!ahead(t.own_lines().middle, t.ball.x, -2.0f) && 4 * rate < played) return false;
    const int first = rank(their_goal().squared, me);
    if ((first > 4 && 4 * rate < played) || role() == Role::centre_back || he().has_style(11)) return false;
    if (std::fabs(p.x - target.x) < 10.0f || ahead(t.ball.x, p.x, 2.0f)) return false;
    return first <= 2 || std::fabs(t.ball.x - p.x) >= 7.0f || std::fabs(t.ball.x - target.x) >= 7.0f;
  }
  // Of those who look after him, or stand next to him: the one who is nearest.
  int32_t marker() const {
    int32_t best = kNobodyInShape;
    for (int k = 0; k < kShapeMen; ++k) {
      const int32_t q = k + kShapeMen * (1 - t.side);
      if (s.followed[at(k)] != me && told().marker != q && s.pitch->near[at(me)][at(1 - t.side)][0].player != q) continue;
      if (best >= kPlayersOnPitch || std::sqrt(level_squared(p, s.place(best))) > std::sqrt(level_squared(p, s.place(q)))) best = q;
    }
    return best;
  }
  Vec3 soon(int32_t player) const {
    const Vec3 &place = s.place(player), &step = s.on_pitch(player).velocity;
    const auto n = static_cast<float>(s.frames(0.1f));
    return {n * step.x + place.x, n * step.y + place.y, n * step.z + place.z};
  }

  int32_t choose(const Vec3& first_point);
};

int32_t Joining::choose(const Vec3& first_point) {
  start();
  if (s.tuning.defence_leaves_slowly) leave_defence_slowly();
  if (s.tuning.closes_up) close_up();
  open_side();
  keep_last_line(false);
  const bool after_ball = follow_long_ball();
  by_first_at_ball();
  come_back_slowly();
  bool overtakes = false;
  if (crosses_holder(6.0f) && runs_before_holder()) {
    const Vec3 step = s.expected(t.holder);
    if (std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z) > s.metres_at(22.5f) * 0.8f) pace = 4, overtakes = true;
  }
  change_side();
  start_as_foremost();
  if (pace > 2 && waits_for_keeper(s, man, target)) pace = 2;

  const WalkMan& me_told = told();
  const int32_t second = me_told.second_support, first = at_ball();
  const bool ball_high = t.ball_height >= 1.0f;
  const float from_ball = ball_squared(), their_line = s.their_line();
  // How many of the team are behind the ball, and the how manieth he is from the front.
  int behind = 0;
  const int front = rank(their_goal().along, me);
  for (int k = 0; k < kShapeMen; ++k)
    if (t.men[at(k)].on_pitch && shape.roles[at(k)] != Role::none) behind += t.ball.x * up <= s.place(t.player(k)).x * up ? -1 : 1;
  const int of_front = t.attack_level == 4 ? 9 : t.attack_level == 3 || t.needs_goals ? 7 : 5;
  bool runs = false, goes = (t.needs_goals ? 0 : 2) <= behind && front < of_front && up * target.x - 6.0f > up * p.x, wants = me_told.hurries, sprints = false;
  if (me_told.opens) {
    if (!(from_ball >= 400.0f) && std::fabs(p.z - target.z) > 6.0f) wants = true;
    runs = s.holder_wishes[2] != 0;
  }
  switch (t.attack_level) {
    case 2: runs = runs || from_ball < 400.0f || second != 0; break;
    case 3: runs = runs || from_ball < 900.0f || front < 7; break;
    case 4: runs = true; break;
    default: runs = runs || (from_ball < 900.0f && front < 4) || second != 0;
  }
  const bool quick = s.holder_wishes[1] != 0;
  if (t.part == 1) runs = runs || quick || he().has_style(8);

  // He offers himself: away from whoever looks after him.
  if (shape.supports[at(man)] != 0)
    if (const int32_t by = marker(); by < kPlayersOnPitch) {
      const Vec3 there = soon(by);
      const float deep = quick ? 0.0f : ramp_up(up * p.x, up * line() + 10.0f, up * their_line - 10.0f);
      if (!((5.0f - (deep + deep)) + hurries() <= std::sqrt(level_squared(p, there)) || std::sqrt(level_squared(target, there)) <= 5.0f - hurries())) {
        if (t.attack_level <= 2) runs = runs || from_ball < 900.0f;
        else if (t.attack_level == 3) wants = wants || from_ball < 900.0f, runs = runs || front < 7;
        else if (t.attack_level == 4) wants = true;
        if (s.holder_wishes[0] == 0 && runs) sprints = true;
      }
    }
  bool presses = sprints;                                // he runs even where the ball is not near
  if (quick && second == 1) sprints = true;
  if (static_cast<uint32_t>(s.won_frames) < static_cast<uint32_t>(s.frames(3.0f))) runs = true;
  if (runs) {
    if (t.part == 1 && !me_told.passes_and_goes && second != 0 && quick) wants = true;
    if (ball_high) wants = true, sprints = true;
    if (up * t.ball.x > their_line * up - 10.0f && quick) sprints = true;
  }
  if ((s.touch_kind >= 9 && s.touch_kind <= 14 && t.since_touch < s.frames(0.3f)) || !me_told.may_hurry) runs = goes = wants = sprints = false;
  if (first < kPlayersOnPitch) {
    const float apart = std::sqrt(level_squared(s.place(first), p)), then = std::sqrt(level_squared(s.place(first), target));
    if (ball_high) {
      if (runs) sprints = wants = true;
    } else if (!quick && !t.told(6)) {
      wants = (s.holder_wishes[0] != 0 ? 15.0f : 10.0f) + hurries() > apart && (then + 3.0f) + hurries() > apart;
      if (wants) goes = presses = true;
      runs = wants || (me_told.opens && s.holder_wishes[2] != 0);
    }
  }
  if (me_told.overlaps && std::fabs(p.x - target.x) > 4.0f) wants = sprints = true;
  if (me_told.sprints) wants = true;
  if (me_told.by_instruction) goes = presses = true;
  const auto& near = s.pitch->near[at(me)];
  if (role() == Role::centre_back && std::fabs(p.z - target.z) > 3.0f && near[at(1 - t.side)][0].distance_squared < 25.0f) wants = true;
  if (t.told(4) && role() == Role::full_back && std::fabs(p.x - target.x) > 6.0f) wants = true;
  if (const Neighbour& mate = near[at(t.side)][0]; mate.player < kPlayersOnPitch && !(mate.distance_squared > 49.0f) && squared > 25.0f && level_squared(s.place(mate.player), target) > 64.0f)
    wants = sprints = true;

  if (runs || goes || wants) {
    int32_t at_least = squared > 100.0f && (t.attack_level >= 3 || goes) ? 4 : squared > 9.0f ? 3 : squared > 1.0f ? 2 : 1;
    if (first < kPlayersOnPitch && second != 0) {
      const float metres = std::sqrt(squared) + hurries();
      if (metres > 10.0f) {
        at_least = 4, wants = true;
        if (std::fabs(their_line - s.place(first).x) < 10.0f) sprints = true;
      }
    }
    if (second == 2) at_least = 4;
    if ((goes || wants) && first < kPlayersOnPitch) {
      const Vec3& there = s.place(first);
      if (level_squared(p, there) >= 225.0f || level_squared(target, there) >= 100.0f || (second == 1 && s.idea == 5)) {
        const float along = p.x * up;
        if (along - 10.0f > there.x * up || target.x * up > along || presses) {
          if (squared <= 25.0f) {
            if (squared > 4.0f) at_least = std::max(at_least, 3);
          } else if (me_told.sprints || sprints || goes || quick) {
            wants = sprints = true, at_least = 4;
          } else {
            at_least = std::max(at_least, 3);
          }
        }
      } else {
        at_least = std::max(at_least, pace);
      }
    }
    if (pace <= at_least || (!overtakes && !after_ball && !wants && !may_sprint())) pace = at_least;
  }
  // Past the man at the ball he does not run back.
  if (from_ball < 900.0f) {
    const Walker& now = s.walker(me);                    // on the way that he is on already, and not the new one
    const float goes_to = now.way.count > 2 ? direction(p, now.way.point[at(now.next)]) : way;
    if (angle(goes_to, s.up_way()) > 90.0f && first < kPlayersOnPitch && angle(goes_to, direction(p, soon(first))) < 60.0f) {
      if (s.holder_wishes[0] != 0 || (quick && from_ball < 100.0f)) pace = std::min(pace, 2);
      else if (quick && from_ball < 169.0f) pace = std::min(pace, 3);
    }
  }
  // shortcut: whoever would run offside before the ball can be played holds back (0x140592120); without it only mind_offside() does, when the runs forward are there.
  if (s.tuning.minds_offside) {
    PaceRules on_way(s, man, first_point, times);
    on_way.pace = pace, on_way.mind_offside(), pace = on_way.pace;
  }
  return pace >= 4 && !overtakes && !after_ball && !wants && !may_sprint() ? 3 : pace;
}
}  // namespace

bool waits_for_keeper(const WalkSight& s, int man, const Vec3& target) {
  const ShapeSight& t = *s.team;
  const int32_t me = s.player(man);
  if (t.part != 1 || s.keeper >= kPlayersOnPitch || !t.in_hands || s.kept->squared[at(me)] > 400.0f) return false;
  const int32_t action = s.walker(s.keeper).action;
  if ((action != 2 && action != 3 && action != 66) || s.run_frames < s.frames(2.0f)) return false;
  if (s.run_frames > static_cast<int32_t>(t.rate) && t.has_ball) {
    if (angle(s.pitch->bearing[at(s.keeper)][at(me)], s.on_pitch(me).facing) > 55.0f) return false;
    const auto& mates = s.pitch->near[at(s.keeper)][at(t.side)];
    if (std::find_if(mates.begin(), mates.end(), [&](const Neighbour& n) { return n.player == me; }) - mates.begin() > 2) return false;
  }
  return s.run_frames >= s.frames(5.0f) || s.men[at(man)].offers_himself || s.shape().roles[at(man)] <= Role::defensive_midfielder || !ahead_of(s.place(me).x, target.x, 10.0f, t.up);
}

int32_t joining_pace(const WalkSight& s, int man, const Vec3& target, const Vec3& first_point, RunTimes& times) { return Joining(s, man, target, times).choose(first_point); }

}  // namespace pes::match
