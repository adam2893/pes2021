// The usual route: he runs to where he means to play the ball, at a pace that brings him there in time, and watches it or looks where he goes.
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/get_ball_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match::getting {
namespace {
using Memory = GetBallMemory;

class Running : Getting {
 public:
  explicit Running(const Getting& g) : Getting(g), r_(g.m.run), at_(g.m.at) {}

  // 0x140941D50
  void frame() {
    if (!r_.active) r_.cuts = false, r_.lets_pass = passes_him(), r_.renews = false, r_.active = true;
    // 0x14093CAE0
    r_.cuts = cuts_short();
    r_.place = at_.place;
    leave_way();
    r_.frame = nearest_frame(ball(), goes_to());
    if (r_.lets_pass && (at_.since > 0.3f || nearest_frame(ball(), he().place) < frames(0.3f))) r_.lets_pass = false, r_.renews = true;   // 0x14093E270
    choose_plan();
    see_way();
    choose_pace();
    if (r_.has_speed) r_.speed = speed_to(goes_to());
    if (r_.has_steps) r_.steps.step();
    choose_look();
    r_.free = is_free();
    tell();
    ++r_.frames;
  }

  std::optional<Memory::Plan> plan_to(const Vec3& place) { return plan({}, place, false, 0, at_.frame, kTrap, false); }

 private:
  Memory::Run& r_;
  const Memory::Situation& at_;

  const Vec3& start() const { return point(0); }
  float to_ball() const { return board().kept.to_ball(s.player); }
  float own_way() const { return math::direction_degrees(step_if_moves(he().step, he().gait, rate())); }
  const Vec3& goes_to() const { return !r_.beside && r_.cuts ? r_.cut_to : r_.place; }
  bool faster(const Vec3& step, float kmh) const { return level_squared(step, {}) > square(per_frame(kmh, rate())); }
  int32_t time_to(const Vec3& place, int32_t pace, bool watches, bool* on_the_way = nullptr) const {
    const auto time = ask.to({.place = place, .pace = pace, .looks_elsewhere = watches});
    if (on_the_way != nullptr) *on_the_way = time && time->on_the_way;
    return time ? time->frames(rate()) : 0;
  }

  // The ball comes from behind and runs his way: he lets it overtake him. 0x14093C3A0
  bool passes_him() const {
    return off(s.body_facing, to_ball()) <= 60.0f && angle(s.ball_way, to_ball()) >= 150.0f && nearest_frame(ball(), he().place) <= at_.frame && off(s.runs_to, direction(he().place, at_.place)) >= 75.0f;
  }

  // The ball runs beside him, along his way, slower than he does. 0x14093BEA0
  bool runs_with_ball_beside() const {
    const Vec3 step_now = step(1);
    return angle(own_way(), s.ball_way) < 30.0f && faster(step_now, 5.0f) && slower(1, 40.0f);
  }

  // He goes to a place a fifth of a second further on. 0x14093E2F0
  bool cuts_short() {
    if ((is_player(at_.other) && at_.other_frames - at_.frame < frames(0.1f)) || r_.frames == 0) return false;
    float wanted = wanted_way();
    if (wanted < 0.0f && s.next_action == kAcross) wanted = s.next_way;
    if (wanted >= 0.0f) {
      if (angle(wanted, direction(he().place, at_.place)) < 67.5f || slower(at_.frame, 13.5f) || angle(wanted, s.ball_way) > 65.0f || angle(s.ball_way, moves_to()) < 50.0f) return false;
    } else if (!runs_with_ball_beside()) {
      return false;
    }
    if (at_.frame > frames(0.5f)) return false;
    r_.cut_to = point(at_.frame - static_cast<int32_t>(rate() * -0.2f));
    return true;
  }

  // He does not run on the very line of the ball but half a metre or a metre beside it. 0x14093B530
  void leave_way() {
    const Vec3 to = r_.cuts ? r_.cut_to : r_.place, &place = he().place;
    r_.beside = false, r_.place = to;
    if (!(level_squared(ball().velocity, {}) >= 4.938272f) || off(direction(to, start()), direction(to, place)) > 22.5f || is_ahead(to)) return;
    const float looks = r_.frames == 0 ? angle(he().facing, s.ball_way) : r_.watches == 1 ? angle(direction(place, r_.look), s.ball_way) : 0.0f;
    if (looks > 135.0f) return;
    const Vec3 &beside_him = point(nearest_frame(ball(), place)), &there = point(at_.frame);
    const float dx = there.x - beside_him.x, dz = there.z - beside_him.z;
    Vec3 aside{dz, 0.0f, -dx};
    if (((place.z - to.z) * dx - (place.x - to.x) * dz) * (-dx * dx - dz * dz) < 0.0f) aside = {-dz, -0.0f, dx};
    r_.beside = true, r_.place = plus(to, level_squared(beside_him, place) >= 0.25f ? 0.5f : 1.0f, math::unit(aside));
  }
  // The ball lies on his side of that place. 0x14093C090
  bool is_ahead(const Vec3& to) const {
    const Vec3 way = math::unit(to - he().place), seen = start() - he().place;
    return way.z * seen.z + way.x * seen.x > 0.10868593f;
  }

  // How he runs there: a new plan when he goes somewhere else, when he keeps to it no longer, or now and then. 0x14093E580
  void choose_plan() {
    const Vec3 place = goes_to();
    bool forced = false, anew = true;
    if (r_.frames > 0 && level_squared(r_.plan.made_for, place) < 4.0f && r_.pace != 4) {
      if (r_.watches != 0 || r_.watched <= frames(0.1f) || at_.frame <= r_.plan.frame) anew = r_.pace != r_.plan.pace || r_.watches != r_.plan.watches;
      else forced = true;
    }
    if (r_.renews) r_.renews = false, anew = forced = true;
    const std::pair before{r_.plan.pace, r_.plan.watches};
    bool planned = false;
    if (anew)
      if (const auto next = plan(r_.plan, place, false, r_.frames, r_.frame, s.next_kick, forced)) r_.plan = *next, planned = true;
    if (r_.frames != 0 && !planned) return;
    if (at_.state == static_cast<int32_t>(Memory::State::contest)) {
      if (!r_.settled) return;
    } else {
      const Memory::Plan next = plan({}, place, true, r_.frames, r_.frame, s.next_kick, forced).value_or(Memory::Plan{});
      if (r_.frames != 0 && before != std::pair{next.pace, next.watches}) r_.settled = false;
      if (is_better(r_.plan, next)) {
        r_.plan = next, r_.pace = next.pace - 1, r_.watches = false, r_.settled = true;
        return;
      }
    }
    r_.pace = 4, r_.watches = false, r_.settled = false;
  }

  // Whether he should rather take the plan that does not quite fit. 0x1409393F0
  bool is_better(const Memory::Plan& fits, const Memory::Plan& other) const {
    const Vec3& place = he().place;
    const float way = direction(place, other.place);
    if ((r_.frames != 0 && way_points(s.way).count > 2) || other.pace < 2) return false;
    if (off(way, to_ball()) < 92.5f && off(way, s.ball_way) < 30.0f) return false;
    if (r_.settled) return true;
    if (fits.watches == 1 && (fits.pace == 3 || (fits.pace < 3 && level_squared(place, other.place) <= 25.0f))) return false;
    if (other.watches == 0 && fits.made_for.y >= static_cast<float>(he().height_cm) / 100.0f + 0.4f) return true;
    if (!s.side_has_ball || !(fits.pace < other.pace || fits.watches != 0 || other.watches != 1)) return false;
    if (slower(1, 11.0f) && level_squared(place, start()) < 2.25f) return false;
    return off(way, direction(fits.place, point(frames_to_pass(ball(), fits.made_for)))) >= 87.5f;
  }

  // The fastest pace, running or with his eyes on the ball, that does not bring him to the place much before the ball. Nothing: what he has is good enough.
  // `next_best`: also one that does not fit. 0x14093CBD0
  std::optional<Memory::Plan> plan(Memory::Plan now, const Vec3& to, bool next_best, int32_t frames_so_far, int32_t frame, int32_t kick, bool forced) const {
    const BoardPlayer& me = he();
    const Vec3& place = me.place;
    const WayPoints points = r_.frames != 0 ? way_points(s.way) : WayPoints{};
    const bool bends = points.count > 2;
    const float way = bends ? direction(points.point[static_cast<size_t>(points.count - 2)], points.point[static_cast<size_t>(points.count - 1)]) : direction(place, to);
    const bool due = [&] {
      if (forced || now.pace == 0 || now.kind != kick) return true;
      if (r_.pace == 4 && frames_so_far % (frame > static_cast<int32_t>(rate()) ? 8 : 4) == 0 && !next_best) return true;
      if (!stands_or_goes(me.action) || me.gait == 5 || level_squared(to, now.made_for) >= 0.25f) return true;
      return !bends && off(me.ball_way, way) >= 5.0f && level_squared(place, to) < 1.0f;
    }();
    if (!due) return {};
    const float far = level(place, to);
    const int32_t soon = soonest(), beside_him = nearest_frame(ball(), place);
    const Vec3 &there = point(frame), &at_soonest = point(soon);
    now = {.pace = 1, .watches = false, .place = to, .made_for = to, .then = to, .kind = kick, .frame = soon};

    const bool hurries = s.hurries, chases = kick == kTrap && beside_him > soon && level_squared(place, to) > level_squared(at_soonest, to) && off(way, math::direction_degrees(step(1))) < 22.5f;
    const bool comes_at_him = kick == kTrap && off(me.facing, direction(place, at_soonest)) < 30.0f && off(me.facing, s.ball_way) > 145.0f;
    const bool near = !bends && far / level(start(), there) <= 1.5f;
    bool near_now = near;
    bool may_watch = true;
    if (!bends) {
      if (off(way, math::direction_degrees(step(frame))) >= 100.0f) may_watch = false;
      if (is_player(at_.other) && level_squared(of(at_.other).place, place) < 2.25f) may_watch = false;
      if (may_watch) {
        const Vec3 goes{to.x - place.x, 0.0f, to.z - place.z};
        if (slower(frame, 16.0f) || chases) may_watch = false;
        else if (comes_at_him && level_squared(goes, {}) < 2.25f && [&] { const Vec3 unit = math::unit(goes), seen = start() - place; return seen.z * unit.z + seen.x * unit.x > 1.0f; }()) may_watch = false;
        else if (there.y > reach(head)) may_watch = false;
      }
    }
    const bool is_behind = off(s.ball_way, way) < 30.0f && level_squared(point(beside_him), place) < 0.5625f && off(direction(start(), place), way) > 90.0f;

    std::optional<Memory::Plan> kept;       // the first that does not fit: the plan, when he goes on looking in vain
    int32_t sprints = -1;
    for (int32_t pace = chases && !hurries ? 3 : 4; pace >= 1; --pace) {
      int32_t plays = soon;
      const AheadQuestion question{.pace = pace, .pace_after = hurries ? 4 : pace < 3 ? 0 : 3, .way = way, .height = there.y, .frame = frame, .kick_way = s.kick_way};
      std::optional<Vec3> ahead = ask.ahead(kick, question);
      if (ahead && far - std::fabs(ahead->z) > std::fabs(ahead->x)) plays = soonest_of(kick);
      else ahead = ask.ahead(kTrap, question);
      const Vec3 by = ahead.value_or(Vec3{}), stands = to - math::turned(by, way);
      Vec3 then = stands;
      go(then, way, by.z);
      bool on_the_way = false;
      const int32_t runs = time_to(stands, pace, false, &on_the_way);
      bool good = true;
      if (pace == 4) {
        sprints = runs;
        if (is_behind && may_watch && !near_now) may_watch = runs + static_cast<int32_t>(rate()) <= frame;
        else if (on_the_way && !next_best) good = faster(me.step, 22.0f) && off(way, math::direction_degrees(me.step)) < 11.25f;
      }
      if (!(far > by.z || chases) || !good) continue;
      if (kept) {
        now = *kept;
        continue;
      }
      const Memory::Plan runs_there{.pace = pace, .watches = false, .place = stands, .made_for = to, .then = then, .kind = kick, .frame = plays};
      const Memory::Plan watches_there{.pace = pace, .watches = true, .place = to, .made_for = to, .then = then, .kind = kick, .frame = plays};
      const int32_t until = frame - plays;
      const bool watches = may_watch && ((pace == 3 && hurries) || pace <= (near_now || next_best ? 3 : 2));
      const int32_t watched = watches ? time_to(to, pace, true) : 0;
      if (near_now && !comes_at_him && pace == 3) {
        bool passes = false;
        const int32_t sprint = time_to(to, 4, false, &passes);
        if ((!passes || off(me.facing, way) < 22.5f) && sprint > until) near_now = false;
      }
      if (near_now) {
        if (watches) {
          if (until <= watched) return watches_there;
          if (next_best) {
            kept = Memory::Plan{.pace = pace, .watches = true, .place = stands, .made_for = {}, .then = then, .kind = kTrap, .frame = plays}, now = *kept;
            continue;
          }
        }
        if (is_behind && comes_at_him) continue;
        if (until <= runs) return runs_there;
        if (next_best) kept = Memory::Plan{.pace = pace, .watches = false, .place = stands, .made_for = {}, .then = then, .kind = kTrap, .frame = plays};
      } else {
        if (until <= runs || next_best) return runs_there;
        if (chases && pace == 3) return runs_there;
        if (!watches) continue;
        bool late = until <= watched;
        if (pace == 3 && late && sprints >= 0 && until < sprints - static_cast<int32_t>(rate() * -0.75f)) late = false;
        if (late) return watches_there;
      }
    }
    return now;
  }

  // 0x14093B900
  void see_way() {
    r_.turns_to_way = false, r_.at_leisure = lets_it_come();
    const float wanted = wanted_way();
    if (!(wanted >= 0.0f)) return;
    const Vec3 there = step(nearest_frame(ball(), r_.place));
    if (!(off(s.ball_way, math::wrapped_degrees(wanted)) < 30.0f)) return;
    const float turned = off(own_way(), wanted);
    if (!(turned < 135.0f)) return;
    const float least = turned > 90.0f ? 5.0f : s.hurries ? 22.0f : 16.0f, most = s.hurries ? 33.0f : 28.0f;
    r_.turns_to_way = faster(there, least) && square(per_frame(most, rate())) > level_squared(there, {});
  }
  // A long high ball that comes his way from before him: there is time. 0x14093C1A0
  bool lets_it_come() const {
    if (s.hurries || ball().bounced || ball().peak_height < 3.0f || r_.watches == 1 || off(he().facing, s.ball_way) > 135.0f) return false;
    const Vec3& v = ball().velocity;
    if (v.y * v.y + v.x * v.x + v.z * v.z < 156.25003f || off(s.ball_way, direction(he().place, at_.place)) > 45.0f) return false;
    return at_.leaves < 0 || time_to(point(at_.leaves), 4, false) <= at_.leaves;
  }

  // Close behind the ball, and about as fast: he keeps its speed. 0x14093BC00
  bool is_with_ball() const {
    const Vec3& place = he().place;
    const Vec3 now = step_if_moves(he().step, he().gait, rate());
    const float way = math::direction_degrees(now);
    if (angle(s.ball_way, way) > 45.0f || angle(direction(place, at_.place), way) > 22.5f) return false;
    const Vec3 unit = math::unit(now), &v = ball().velocity, seen = start() - place;
    const float ball_kmh = (unit.z * v.z + unit.x * v.x) * 3.6f, faster_by = own_kmh() - ball_kmh;
    if (ball_kmh > 28.0f) return false;
    const float within = ball_kmh < 16.0f && faster_by < 1.0f ? 1.0f : std::fmax(faster_by, 0.0f) / 28.0f * 3.75f + 0.5f;
    return seen.z * unit.z + seen.x * unit.x <= within;
  }
  float own_kmh() const { return kmh_from(level(he().step, {}), rate()); }

  // 0x140939CC0
  void choose_pace() {
    const Memory::Plan& plan = r_.plan;
    const int32_t pace = r_.pace, watches = r_.watches;
    r_.for_way = false;
    if (r_.lets_pass) {
      r_.watches = true, r_.pace = std::min(r_.pace, 3);
    } else if (is_beaten_to_it()) {
      r_.watches = false, r_.pace = 4;
    } else if (r_.turns_to_way && is_with_ball()) {
      r_.has_speed = true;
    } else if (r_.turns_to_way && r_.watches != 1 && plan.watches != 1 && passes_close()) {
      r_.has_speed = r_.for_way = true;
    } else if (r_.pace == plan.pace && r_.watches == plan.watches) {
      ++r_.watched;
    } else {
      r_.watched = 0;
      change_pace();
    }
    if (r_.has_speed && (pace != r_.pace || watches != r_.watches || r_.has_steps)) r_.has_speed = false;
  }
  // An opponent will have a high ball before it is where he goes. The original looks the opponent up, but then asks for the ball as the man himself meets it.
  bool is_beaten_to_it() const {
    if (r_.plan.watches != 0 || r_.plan.pace != 3 || !is_player(at_.other) || ball().peak.y <= 2.0f || off(s.ball_way, direction(he().place, r_.plan.made_for)) <= 30.0f) return false;
    return r_.frame - nearest_frame(ball(), he().newest_meeting) < frames(0.5f) && he().soon > frames(0.5f) && at_.other_frames < r_.frame;
  }
  // 0x14093BFF0
  bool passes_close() const {
    const int32_t n = nearest_frame(ball(), he().place);
    return n != 0 && level_squared(point(n), he().place) < 6.25f;
  }

  // From the pace that he has to the one of his plan.
  void change_pace() {
    const Memory::Plan& plan = r_.plan;
    const Vec3& place = he().place;
    const int32_t beside_him = frames_to_pass(ball(), place);
    const float way = direction(place, plan.place);
    bool on_the_way = false;
    int32_t runs = time_to(plan.place, plan.pace, plan.watches != 0, &on_the_way);
    if (on_the_way && (runs < plan.frame || (r_.watches == plan.watches && plan.pace == 3 && r_.pace == 4 && off(he().facing, way) < 40.0f))) on_the_way = false;
    const Vec3 past = math::turned(place - plan.place, -math::direction_degrees(plan.made_for - plan.place));
    if (std::fabs(past.z) < 0.5f && std::fabs(past.x) < 0.15f) runs = 0;
    if (plan.watches == 0) runs += plan.frame;
    if (r_.settled) {
      if (!(runs < r_.frame)) r_.pace = plan.pace, r_.watches = plan.watches;
      else if (plan.pace - r_.pace >= 2 && time_to(plan.place, r_.pace + 1, r_.watches != 0) > r_.frame) ++r_.pace;
      return;
    }
    const float far = level_squared(plan.place, place);
    const bool late = level_squared(plan.made_for, plan.place) <= level_squared(plan.made_for, place) && (runs > r_.frame || r_.frame >= kLast) && !on_the_way;
    if (late) return ease_off(runs, beside_him, far);
    if (plan.watches != 1) {
      r_.pace = plan.pace, r_.has_steps = false, r_.watches = plan.watches;
      return;
    }
    const float fast = level_squared(step_if_moves(he().step, he().gait, rate()), {});
    if ((square(per_frame(8.0f, rate())) <= fast && (square(per_frame(22.0f, rate())) <= fast || angle(moves_to(), way) >= 45.0f)) || far >= 16.0f) {
      if (time_to(plan.place, plan.pace, false) <= r_.frame) r_.pace = plan.pace;
    } else {
      r_.pace = plan.pace, r_.watches = plan.watches;
    }
  }
  // By his plan he would come too late: he slows down only as far as he can afford.
  void ease_off(int32_t runs, int32_t beside_him, float far) {
    const Memory::Plan& plan = r_.plan;
    const int32_t frame = r_.frame;
    if (plan.watches == 1 && r_.pace != plan.pace && r_.pace == 3 && r_.watches != 1 && !(static_cast<float>(he().height_cm) / 100.0f + 0.2f < point(beside_him).y) && !(square(s.side_has_ball ? 3.0f : 6.5f) <= far)) {
      r_.watches = 1;
      return;
    }
    if (r_.pace == 4 && plan.watches == 1 && level_squared(point(beside_him), he().place) < 1.0f && frame < static_cast<int32_t>(rate()) && time_to(plan.place, 4, false) > runs) {
      r_.pace = 3, r_.watches = true;
      return;
    }
    if (far < 49.0f) {
      if (r_.pace == 4 && plan.watches == 1 && time_to(plan.place, 3, r_.watches != 0) < frame && frame > frames(0.6f) && frame < frames(3.0f)) {
        r_.pace = 3;
        return;
      }
      if (r_.pace - plan.pace >= 2) {
        bool on_the_way = false;
        const int32_t slower_by_one = time_to(plan.place, r_.pace - 1, plan.watches != 0, &on_the_way);
        if (!on_the_way || square(per_frame(16.0f, rate()) * static_cast<float>(frame)) <= far)
          if (slower_by_one >= frame || slower_by_one >= frames(1.5f)) return;
        --r_.pace, r_.watches = plan.watches;
        return;
      }
    }
    if (plan.watches != 0 || r_.pace != 4) return;
    const float kmh = own_kmh();
    const int32_t sprint = time_to(plan.place, 4, false);
    if (!(kmh > 22.0f)) return;
    if (frame > plan.frame && !r_.has_steps) {
      const int32_t left = frame - plan.frame;
      const float mean = level(he().place, plan.place) / (static_cast<float>(left) / rate()), slows_to = mean * 3.6f + mean * 3.6f - kmh;   // 0x140934A50
      if (slows_to > 20.0f && slows_to < 22.0f) {
        r_.steps = {.now = kmh, .by = (kmh - slows_to) / static_cast<float>(left), .to = slows_to}, r_.has_steps = true;   // 0x140934B20
        return;
      }
    }
    if (is_with_ball()) r_.has_speed = true;
    if (r_.has_speed || plan.pace != 3 || r_.has_steps) return;
    if (sprint < static_cast<int32_t>(seconds_to_change(*s.runner, 0.6f, highest_pace(*s.runner), highest_pace(*s.runner), rate()) * rate()) && sprint + plan.frame <= frame) --r_.pace;
  }

  // The speed of the ball on his way to the place, less what he is behind it. 0x14093C930
  float speed_to(const Vec3& to) const {
    const Vec3 unit = math::unit(to - he().place), &v = ball().velocity, seen = start() - he().place;
    const float ball_kmh = (unit.z * v.z + unit.x * v.x) * 3.6f, ahead = seen.z * unit.z + seen.x * unit.x;
    if (ball_kmh > 0.0f && ahead < 0.5f) return ball_kmh;
    const float least = std::fmin(ball_kmh, 5.0f);
    const int32_t n = nearest_frame(ball(), to);
    return n == 0 ? least : std::fmax(ball_kmh - kmh_from((0.5f - ahead) / static_cast<float>(n), rate()), least);
  }

  // 0x14093AA80
  void choose_look() {
    const Vec3& place = he().place;
    const float far = level_squared(place, r_.plan.made_for), way = far >= 0.09f ? direction(place, r_.plan.made_for) : own_way();
    float looks;
    if (r_.watches == 1) {
      looks = watches_from(way, far);
    } else {
      if (!(off(he().facing, direction(place, start())) > 145.0f)) {
        r_.look = point(1);
        return;
      }
      looks = math::wrapped_degrees(he().facing + (math::turn(he().facing, direction(place, point(nearest_frame(ball(), place)))) <= 0.0f ? -135.0f : 135.0f));
    }
    r_.look = place;
    go(r_.look, looks, 5.0f);
  }
  float watches_from(float way, float far) const {
    const Vec3& place = he().place;
    const Vec3& there = r_.plan.made_for;
    const float goal_way = math::wrapped_degrees(board().kept.goal(static_cast<float>(s.up)).ball_way), from_there = direction(there, start());
    const float along = std::fabs(math::turn(0.0f, s.ball_way));
    if ((along < 30.0f || along > 150.0f) && off(goal_way, s.ball_way) <= 90.0f && std::fabs(there.z) >= pitch().penalty_area_half_width) return direction(place, {place.x, 0.0f, start().z});
    if (off(s.ball_way, to_ball()) < 85.0f && off(s.ball_way, way) < 60.0f) return way;
    if (r_.lets_pass) return to_ball();
    if (speed(at_.frame) >= 20.0f && off(goal_way, from_there) < 90.0f && far <= 1.0f) return from_there;
    const float turned = math::turn(way, from_there);
    return std::fabs(turned) > 135.0f || ball().peak.y > 0.5f ? from_there : math::wrapped_degrees(way + (turned >= 0.0f ? 1.0f : -1.0f) * 90.0f);
  }

  // Whether he may leave his way for others. 0x14093C5F0
  bool is_free() const {
    if (r_.at_leisure) return false;
    const bool follows = r_.turns_to_way || r_.plan.pace < 3;
    if (follows || r_.watches == 1) {
      const int32_t n = nearest_frame(ball(), goes_to());
      if (n > frames(0.75f) && level_squared(point(n), start()) > 0.5625f && faster(step(0), 18.0f)) return false;
      if (n > r_.plan.frame && (r_.for_way || (follows && !r_.has_speed && r_.plan.watches != 1 && r_.pace == 4 && r_.plan.pace != 4))) return false;
    }
    const float wanted = wanted_way();
    return !(s.touch.kind == 2 && s.touch.receiver == s.player && wanted >= 0.0f && angle(wanted, s.ball_way) < 40.0f && faster(step(1), 35.0f) && slower(r_.frame, 28.0f) && r_.frame > frames(0.5f));
  }

  // 0x140939910
  void tell() {
    Memory::Order& o = m.order;
    o.watches = r_.cuts ? 0 : r_.watches, o.pace = r_.pace, o.speed = r_.has_speed ? r_.speed : r_.has_steps ? r_.steps.now : -1.0f, o.look = r_.look, o.second = r_.second;
    o.free = r_.free;
    const Vec3& place = he().place;
    o.target = goes_to();
    const float tall = static_cast<float>(he().height_cm) / 100.0f, low = tall - 50.0f;   // metres less centimetres: the original's own slip, next to nothing remains of the offset
    const float from = math::ramp_up(off(direction(place, o.target), to_ball()), 60.0f, 90.0f), high = low < o.target.y ? o.target.y < tall ? (o.target.y - tall) / (low - tall) : 0.0f : 1.0f;
    o.target = {at_.offset.x * high * from + o.target.x, at_.offset.y * high * from + o.target.y, at_.offset.z * high * from + o.target.z};
    if (!faster(step(at_.frame), 5.0f) || o.pace == 4 || r_.plan.pace > 1) return;
    const Vec3& soon = point(frames(0.333f));
    if (level_squared(soon, place) > 1.0f && off(s.body_facing, direction(place, soon)) > 40.0f) o.stands = true;
  }
};

}  // namespace

void run(Getting& g) { Running(g).frame(); }
std::optional<GetBallMemory::Plan> plan_to(Getting& g, const Vec3& place) { return Running(g).plan_to(place); }

}  // namespace pes::match::getting
