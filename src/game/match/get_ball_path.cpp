#include "match/get_ball_rules.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/ball_meeting.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match::getting {

float Getting::wanted_way() const {
  if (s.next_action != kAcross) return -1.0f;
  return level_squared(step_if_moves(he().step, he().gait, rate()), {}) > square(per_frame(11.0f, rate())) ? s.next_way : -1.0f;
}

int32_t Getting::frames_to(const Vec3& place, int32_t pace, bool looks_elsewhere, bool stops) const {
  const auto time = ask.to({.place = place, .pace = pace, .looks_elsewhere = looks_elsewhere, .stops = stops});
  return time ? time->frames(rate()) : 0;
}

int32_t Getting::frame_at(const Vec3& place) const {
  const int32_t n = nearest_frame(ball(), place);
  return n >= kLast && square(per_frame(5.0f, rate())) > level_squared(ball().velocity, {}) ? 0 : n;   // that is metres a second against metres a frame: the original's own slip
}

float Getting::reach(int32_t height) const { return plays_up_to(he(), height); }

bool Getting::in_goal_area(const Vec3& p) const {
  const float x = std::fabs(p.x), z = std::fabs(p.z), half = pitch().goal_area_half_width;
  if (x > pitch().goal_area_x && half > z) return true;
  return square(half) > square(z) + square(x - pitch().goal_area_x);
}

bool Getting::disputed_at_goal() const {
  const int32_t mine = nearest_frame(ball(), he().place);
  if (slower(1, 22.0f)) return false;
  const bool slow = level_squared(step(mine), {}) <= square(per_frame(40.0f, rate()));
  const int32_t margin = frames(slow ? 0.25f : 0.4f), least = frames(0.35f);
  const bool on_ground = ball().bounces.frames[0] > he().soon;
  for (int32_t k = 0; k < 11; ++k) {
    const int32_t p = (1 - own_side()) * 11 + k;
    if (!man(p).plays) continue;
    const BoardPlayer& o = of(p);
    Vec3 there;
    if (slow) {
      const int32_t in = on_ground ? o.meets_in : o.soon;
      if (in <= least || in - (on_ground ? he().meets_in : he().soon) >= margin) continue;
      there = o.meets_ball;
    } else {
      if (mine <= least) continue;
      const int32_t his = nearest_frame(ball(), o.place);
      if (his - mine >= margin) continue;
      there = point(his);
    }
    if (in_goal_area(there)) return in_goal_area(point(mine));
  }
  return false;
}

int32_t Getting::speed_frame(const Vec3& from, int32_t first, float most, float least) const {
  const float high = square(per_frame(most, rate())), slow = square(per_frame(least, rate()));
  int32_t by = (BallPath::kPoints - first) / 2, n = by + first;
  for (by /= 2; by != 0; by /= 2) {
    const Vec3& p = point(n);
    const auto in = static_cast<float>(n);
    const float asked = square((p.z - from.z) / in) + square((p.x - from.x) / in);
    n += asked <= slow || high <= asked ? -by : by;
  }
  return n;
}

int32_t Getting::first_reached(const Vec3& from, float kmh, float room, float height, int32_t first, int32_t to) const {
  if (first == to) return first;
  const float speed = per_frame(kmh, rate());
  const auto reached = [&](int32_t n) { return square(static_cast<float>(n) * speed + room) > level_squared(point(n), from) && height >= point(n).y; };
  int32_t n = first;
  while (n < to && !reached(n)) n += 5;
  const int32_t end = std::min(n, to - 1);
  if (end < 5) return end;
  for (n = end - 5; n < end && !reached(n);) ++n;
  return n;
}

int32_t Getting::last_inside(float margin) const {
  const float x = pitch().goal.line - margin, z = pitch().half_width - margin;
  const auto inside = [&](int32_t n) { return !(x < std::fabs(point(n).x) || z < std::fabs(point(n).z)); };
  if (inside(kLast)) return kLast;
  int32_t n = 125;
  for (int32_t by = 125;;) {
    by /= 2;
    if (inside(n)) {
      n += by;
      if (by == 0) return n;
    } else {
      n -= by;
      if (by == 0) return n - 1;
    }
  }
}

int32_t Getting::down_in() const {
  const float still = per_frame(5.0f, rate());
  const int32_t lands = ball().bounces.frames[0];
  if (lands <= 0) return 0;
  int32_t n = 0;
  do {
    if (still > step(n).y) break;
    n += 5;
  } while (n < lands);
  if (n == 0) return 0;
  const int32_t end = std::min(n, kLast);
  for (n = end - 5; n < end && !(still > step(n).y);) ++n;
  return n;
}

int32_t Getting::first_below(float height, int32_t first, int32_t to) const {
  for (int32_t n = first; n < to; ++n) if (!(height < point(n).y)) return n;
  return kLast;
}

int32_t Getting::last_below(float height, int32_t first, int32_t down_to) const {
  for (int32_t n = first; n > down_to; --n) if (!(height < point(n).y)) return n;
  return kLast;
}

int32_t Getting::comes_down(int32_t n) const {
  for (int32_t k = n + 1; k < BallPath::kPoints; ++k) if (!(step(k).y >= 0.0f)) return k;
  return n;
}

int32_t Getting::before(int32_t n, float radius, float height) const {
  for (int32_t k = n - 1; k > 0; --k) if (level_squared(point(k), point(n)) > square(radius) || height >= point(k).y) return k;
  return n;
}

int32_t Getting::after(int32_t n, float radius, float height) const {
  for (int32_t k = n + 1; k < BallPath::kPoints; ++k) if (level_squared(point(k), point(n)) > square(radius) || height >= point(k).y) return k;
  return n;
}

int32_t Getting::slowed_to(float kmh) const {
  int32_t n = 125;
  for (int32_t by = 62; by != 0; by /= 2) n += level_squared(step(n), {}) <= square(per_frame(kmh, rate())) ? -by : by;
  return n;
}

int32_t Getting::first_slower(float kmh) const {
  for (int32_t n = 0; n < BallPath::kPoints; ++n) if (slower(n, kmh)) return n;
  return kLast;
}

// A ball that is too high for him there: sooner while it rises, later while it falls.
int32_t Getting::easier(int32_t n) const {
  const Vec3& p = point(n);
  const float in_time = per_frame(16.0f, rate()) * (static_cast<float>(n) - rate() * 0.5f);
  const float radius = level_squared(he().place, p) <= square(in_time) ? 5.0f : 1.0f;
  if (step(n).y <= 0.0f) return reach(chest) >= p.y ? n : after(n, radius, reach(chest));
  if (reach(low) >= p.y) return n;
  const int32_t early = before(n, radius, reach(low)), down = comes_down(n);
  if (down == n) return early;
  const int32_t late = after(down, radius, reach(chest));
  return level_squared(p, point(late)) > level_squared(p, point(early)) ? early : late;
}

Vec3 Getting::met(float kmh, float height, const Vec3& place) const {
  const int32_t there = nearest_frame(ball(), place);
  if (ball().peak.y < 0.3f || he().newest_meeting.y > height) return point(there);
  const int32_t first = first_reached(he().place, kmh, 0.5f, height, 0, there);
  if (frames_to(point(first), 4, false) - first <= frames(0.2f)) return point(first);
  const int32_t beside_him = nearest_frame(ball(), he().place);
  if (beside_him >= there || frames_to(point(beside_him), 4, false) - beside_him > frames(0.2f)) return point(there);
  return point(beside_him);
}

Vec3 Getting::on_his_way() const {
  const float height = reach(chest);
  const Vec3 sprints = met(28.0f, height, he().newest_meeting), runs = met(16.0f, height, s.at_run);
  const int32_t soon = frame_at(sprints), late = frame_at(runs);
  const auto in = static_cast<float>(late);
  const float share = late == kLast || late < soon ? 1.0f : rate() <= in ? (in - rate()) / in : 0.0f, percent = share * 100.0f;
  Vec3 to{((sprints.x - runs.x) * percent) / 100.0f + runs.x, 0.0f, ((sprints.z - runs.z) * percent) / 100.0f + runs.z};
  if (std::fabs(to.x) > pitch().goal.line || std::fabs(to.z) > pitch().half_width) {
    const Vec3& line = point(last_inside(0.0f));
    to.x = line.x, to.z = line.z;
  }
  const int32_t n = std::max(frame_at(to), soonest());
  to = point(n);
  if (n >= kLast) return to;
  const float up_to = reach(s.next_kick != kTrap ? head : chest);
  if (!(up_to <= to.y)) return to;
  // Too high for him there: the nearest frame, back to where he sprints and half a second on, in which it is not; otherwise the lowest.
  int32_t best = n;
  float lowest = to.y;
  const auto good = [&](int32_t k) {
    const float y = point(k).y;
    if (!(up_to > y) && lowest > y) lowest = y, best = k;
    return up_to > y;
  };
  for (int32_t k = n; k >= soon; --k) if (good(k)) return point(k);
  for (int32_t k = n; k < n - static_cast<int32_t>(rate() * -0.5f) && k <= kLast; ++k) if (good(k)) return point(k);
  return point(best);
}

Vec3 Getting::met_early(int32_t leaves) const {
  const int32_t on = frame_at(plus(he().place, static_cast<float>(frames(0.2f)), he().step)), still = first_slower(5.0f);
  int32_t n = std::max(still > s.at_run_in && still < on ? still : on, soonest());
  const Vec3 way = on_his_way();
  const int32_t there = frame_at(way);
  if (n >= kLast) return way;
  const float height = reach(chest);
  if (ball().peak.y < 1.0f && slower(n, 16.0f)) n = std::max(std::min(there, kLast), first_slower(16.0f));
  if (point(n).y > height) {
    int32_t k = n;
    while (k >= there && point(k).y > height) --k;
    if (k >= there) n = k;
  }
  n = easier(n);
  if (leaves >= 0) n = std::min(n, leaves);
  return n >= there ? point(n) : way;
}

int32_t Getting::given_at() const {
  if (s.touch.receiver != s.player) return frame_at(he().place);
  const Vec3& second = ball().note.second;
  const int32_t n = crosses(he().place, direction(he().place, second));
  return n >= 0 ? n : frame_at(second);
}

int32_t Getting::has_it_in(int32_t player) const {
  const BoardPlayer& o = of(player);
  const int32_t n = frame_at(o.newest_meeting);
  return point(n).y <= 1.4f || o.meets_in >= o.soon ? n : n + o.soon - o.meets_in;
}

bool Getting::before_others(const Vec3& place, float seconds) const {
  const int32_t other = first_other();
  return !is_player(other) || frames(seconds) + frame_at(place) <= has_it_in(other);
}

bool Getting::touched_longer_ago(float seconds) const { return board().frame - s.touch.frame > frames(seconds); }

// In which frame the ball crosses the way that he goes, seen from there; -1: it does not.
int32_t Getting::crosses(const Vec3& from, float way) const {
  const auto to = [&](int32_t n) { return math::direction_degrees(point(n) - from); };
  const float first = to(0), middle = to(nearest_frame(ball(), from)), last = to(kLast);
  const auto between_them = [](float all, float part) { return all > 0.0f ? part > 0.0f && all > part : part < 0.0f && part > all; };
  float all = math::turn(first, middle);
  if (!between_them(all, math::turn(first, way))) {
    all = math::turn(middle, last);
    if (!between_them(all, math::turn(middle, way))) return off(way, first) < 45.0f ? 0 : off(way, last) < 45.0f ? kLast : -1;
  }
  const float sign = all <= 0.0f ? -1.0f : 1.0f;
  int32_t n = 125, before_it = 0, after_it = 0;
  for (int32_t by = 62; by != 0; by /= 2) {
    if (math::turn(way, to(n)) * sign >= 0.0f) after_it = n, n -= by;
    else before_it = n, n += by;
  }
  float nearest = 180.0f;
  for (; before_it <= after_it; ++before_it) {
    const float beside_it = off(way, to(before_it));
    if (beside_it > nearest) break;
    nearest = beside_it;
  }
  return before_it < after_it ? before_it : after_it;
}

bool Getting::kicks_it_high() const { const int32_t w = s.kick_work; return w == 19 || w == 21 || w == 22 || w == 24 || w == 25 || w == 28; }

bool Getting::first_by(float seconds) const {
  const int32_t other = first_other();
  return !is_player(other) || he().meets_in + frames(seconds) <= of(other).meets_in;
}

bool Getting::own_pass() const { return is_pass(s.touch.kind) && s.touch.side == own_side(); }

int32_t Getting::leaves() const {
  if (!in_play()) return -1;
  return m.stays_in < 0 ? m.stays_in : std::max(0, m.touched - board().frame + m.stays_in);
}

Window Getting::window(int32_t height, int32_t leaves, bool minds_other) const {
  const Vec3& place = he().place;
  const float up_to = reach(height), top = top_speed();
  const int32_t newest = frame_at(he().newest_meeting), high = newest >= kLast ? kLast : first_below(up_to, newest, kLast);
  int32_t first = high;
  if (ball().peak.y > reach(hip)) first = std::min(std::max(first_reached(place, top, 0.5f, up_to, 1, BallPath::kPoints), soonest()), high);
  if (first - static_cast<int32_t>(rate() * -0.2f) < high && frames_to(point(first), 4, false) > first - static_cast<int32_t>(rate() * -0.5f)) first = high;
  int32_t last = speed_frame(place, high, 28.0f, top);
  if (slower(high, 22.0f)) last = std::min(last, high);
  if (minds_other) {
    const int32_t rival = first_other(), other = is_player(rival) ? frame_at(of(rival).newest_meeting) : 0;
    if (first < other) {
      const int32_t down = first_below(reach(chest), first, other);
      first = high < other ? high : std::min(down, other);
    }
  }
  return {.first = leaves >= 0 ? std::min(first, leaves) : first, .last = leaves >= 0 ? std::min(last, leaves) : last, .cut = leaves >= 0 && first > leaves};
}

Window Getting::late_window(int32_t height, int32_t leaves) const {
  const Vec3& place = he().place;
  const float up_to = reach(height);
  int32_t first = first_reached(place, top_speed(), 0.0f, up_to, 1, BallPath::kPoints);
  const int32_t way = frame_at(on_his_way()), newest = frame_at(he().newest_meeting);
  if (up_to > point(way).y && first > way) first = way;
  if (up_to > point(newest).y && first < newest) {
    const int32_t beside_him = frame_at(place);
    const bool passes_him = first < beside_him && beside_him < newest && level_squared(point(beside_him), place) < 2.25f;
    first = passes_him && beside_him >= frames_to(point(beside_him), 3, true) ? beside_him : newest;
  }
  const int32_t last = std::min({first_reached(place, 22.0f, 0.0f, up_to, first, BallPath::kPoints), first - static_cast<int32_t>(rate() * -0.5f), kLast});
  return {.first = leaves >= 0 ? std::min(first, leaves) : first, .last = leaves >= 0 ? std::min(last, leaves) : last, .cut = leaves >= 0 && first > leaves};
}

}  // namespace pes::match::getting
