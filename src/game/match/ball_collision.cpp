#include "match/ball_collision.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>

#include "match/ball_path.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr float kSteps = 256;           // times are counted in parts of the movement
constexpr int kHalvings = 8, kWalk = 8;
constexpr float kNothing = 0.000001f, kTiny = 0.00000011920929f;
constexpr float kReach = kBallRadius + 0.01f;  // faces are put in order for a slightly larger ball
constexpr size_t kMostFaces = 32;       // of one body: the nearest ones
constexpr size_t kGroup = 4;            // so many faces are looked at together and report one contact

float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float dot_zxy(const Vec3& a, const Vec3& b) { return a.z * b.z + a.x * b.x + a.y * b.y; }  // the original adds in this order here
Vec3 crossed(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

struct Movement {
  Vec3 from, way;
  Vec3 at(float time) const { return plus(from, time / kSteps, way); }
};

// The point of a simplex of up to four corners that is closest to the origin (Johnson's sub-determinants, as in the usual
// form of the Gilbert-Johnson-Keerthi search).
class Simplex {
 public:
  bool full() const { return used_ == 15; }
  float farthest() const { return farthest_; }

  // Adds a corner and moves `closest` to the closest point. False when rounding leaves no valid answer.
  bool add(const Vec3& corner, Vec3& closest) {
    last_ = 0;
    while (used_ >> last_ & 1) ++last_;
    all_ = used_ | 1 << last_;
    corners_[last_] = corner;
    size_[last_] = dot(corner, corner);
    for (int i = 0; i < 4; ++i)
      if (used_ >> i & 1) {
        edge_[i][last_] = corners_[i] - corner;
        edge_[last_][i] = corner - corners_[i];
        apart_[i][last_] = apart_[last_][i] = dot(edge_[i][last_], edge_[i][last_]);
      }
    weigh();
    for (int set = used_; set > 0; --set)
      if ((set & used_) == set && valid(set | 1 << last_)) {
        used_ = set | 1 << last_;
        closest = middle();
        return true;
      }
    if (!valid(1 << last_)) return false;
    used_ = 1 << last_;
    farthest_ = size_[last_];
    closest = corner;
    return true;
  }

 private:
  // The corner out of `choice` whose edge to `to` is shortest; the later one when equal.
  int nearest(int to, std::initializer_list<int> choice) const {
    int best = -1;
    for (int k : choice)
      if (best < 0 || !(apart_[k][to] > apart_[best][to])) best = k;
    return best;
  }
  float share(int to, int through, int corner) const { return dot(edge_[through][to], corners_[corner]); }

  void weigh() {
    const int l = last_, bit = 1 << l;
    weight_[bit][l] = 1;
    for (int i = 0; i < 4; ++i) {
      if (!(used_ >> i & 1)) continue;
      const int pair = 1 << i | bit;
      weight_[pair][i] = share(i, l, l);
      weight_[pair][l] = share(l, i, i);
      for (int j = 0; j < i; ++j) {
        if (!(used_ >> j & 1)) continue;
        const int three = pair | 1 << j, other = 1 << j | bit, old = 1 << i | 1 << j;
        int k = nearest(j, {i, l});
        weight_[three][j] = share(j, k, i) * weight_[pair][i] + share(j, k, l) * weight_[pair][l];
        k = nearest(i, {j, l});
        weight_[three][i] = share(i, k, j) * weight_[other][j] + share(i, k, l) * weight_[other][l];
        k = nearest(l, {i, j});
        weight_[three][l] = share(l, k, j) * weight_[old][j] + share(l, k, i) * weight_[old][i];
      }
    }
    if (all_ != 15) return;
    for (int i = 0; i < 4; ++i) {
      const int a = i == 0 ? 1 : 0, b = i <= 1 ? 2 : 1, c = i == 3 ? 2 : 3, rest = 15 ^ 1 << i;
      const int k = nearest(i, {a, b, c});
      weight_[15][i] = share(i, k, a) * weight_[rest][a] + share(i, k, b) * weight_[rest][b] + share(i, k, c) * weight_[rest][c];
    }
  }

  bool valid(int set) const {
    for (int i = 0; i < 4; ++i) {
      if (!(all_ >> i & 1)) continue;
      if (set >> i & 1 ? !(weight_[set][i] > 0) : weight_[set | 1 << i][i] > 0) return false;
    }
    return true;
  }

  Vec3 middle() {
    Vec3 sum;
    float weights = 0;
    farthest_ = 0;
    for (int i = 0; i < 4; ++i)
      if (used_ >> i & 1) {
        sum = plus(sum, weight_[used_][i], corners_[i]);
        weights += weight_[used_][i];
        farthest_ = std::max(farthest_, size_[i]);
      }
    return {sum.x / weights, sum.y / weights, sum.z / weights};
  }

  int used_ = 0, last_ = 0, all_ = 0;
  float farthest_ = 0;
  std::array<Vec3, 4> corners_;
  std::array<float, 4> size_{};
  Vec3 edge_[4][4];
  float apart_[4][4]{};
  float weight_[16][4]{};
};

// Does the ball, or for a face a smaller one, meet the target anywhere on its way from `low` to `high`? `axis` keeps the last direction between
// the two for the next search.
template <typename Target>
bool meets(const Movement& way, float low, float high, const Target& target, Vec3& axis) {
  const Vec3 a = way.at(low), b = way.at(high);
  Simplex simplex;
  Vec3 v = axis;
  for (float before = 4000000.0f;;) {
    const float size = dot_zxy(v, v), stretch = size < kNothing ? 0 : 1 / std::sqrt(size);
    const Vec3 ball = plus(dot_zxy(b - a, v) < 0 ? b : a, -stretch * (kBallRadius * Target::kCore), v);
    const Vec3 apart = ball - target.farthest(low, high, v, stretch);
    if (dot_zxy(apart, v) > 0) {
      axis = v;
      return false;
    }
    if (!simplex.add(apart, v)) {
      axis = v;
      return false;
    }
    const float now = dot(v, v);
    if (!(before * 0.00001f < before - now)) {  // also when a place is not a number
      axis = v;
      return true;
    }
    if (simplex.full() || now <= simplex.farthest() * 1.0e-10f) return true;
    before = now;
  }
}

// Is this place of the face's plane between its edges?
bool inside(const Face& face, const Vec3& place) {
  int left = 0, right = 0;
  for (size_t i = 0; i < 4; ++i) {
    const Vec3 edge = face.corners[(i + 1) % 4] - face.corners[i];
    if (dot(edge, edge) == 0) continue;
    (dot(crossed(face.corners[i] - place, edge), face.normal) < 0 ? left : right)++;
  }
  return !left || !right;
}

struct Closest {
  float distance = 0;
  Vec3 place;
};
Closest closest_point(const Face& face, const Vec3& to) {
  const auto& c = face.corners;
  const float height = dot(to - c[0], face.normal);
  Closest best{INFINITY, {}};
  for (size_t i = 0; i < c.size(); ++i) {
    const Vec3 edge = c[(i + 1) % c.size()] - c[i], away = to - c[i];
    const float size = dot(edge, edge);
    if (size == 0) continue;
    const Vec3 place = plus(c[i], std::clamp(dot(away, edge) / size, 0.0f, 1.0f), edge);
    if (const float distance = math::length(to - place); distance < best.distance) best = {distance, place};
  }
  const Vec3 foot = plus(to, -height, face.normal);
  return inside(face, foot) ? Closest{std::fabs(height), foot} : best;
}

struct StillFace {
  static constexpr float kCore = 0.9f;  // the search takes a smaller ball: glancing touches do not count
  const Face& face;

  Vec3 first_axis(const Vec3& ball) const { return ball - face.corners[0]; }
  Vec3 farthest(float, float, const Vec3& v, float) const {
    const Vec3* corner = &face.corners[0];
    float most = dot_zxy(*corner, v);
    for (const Vec3& c : face.corners)
      if (const float far = dot_zxy(c, v); far > most) most = far, corner = &c;
    return *corner;
  }
  float distance(float, const Vec3& ball) const { return closest_point(face, ball).distance; }
};

struct MovingRod {
  static constexpr float kCore = 1.0f;
  const BodyPart& part;

  BodyPart::Place at(float time) const {
    const float share = time / kSteps;
    const auto &[from, first] = part.before;
    const auto &[to, last] = part.now;
    const float same = first.x * last.x + first.y * last.y + first.z * last.z + first.w * last.w < 0 ? -share : share, rest = 1 - share;
    return {plus(from, share, to - from), normalised({rest * first.x + same * last.x, rest * first.y + same * last.y, rest * first.z + same * last.z, rest * first.w + same * last.w})};
  }
  static Vec3 first_axis(const Vec3&) { return {}; }
  // Turned as it is at the begin of the time (kept as it is).
  Vec3 farthest(float low, float high, const Vec3& v, float stretch) const {
    const BodyPart::Place a = at(low);
    const Vec3 b = at(high).middle, along = math::rotate(a.turned, {0, part.half, 0});
    const Vec3 end = plus(dot_zxy(b - a.middle, v) > 0 ? b : a.middle, dot_zxy(along, v) >= 0 ? 1.0f : -1.0f, along);
    return plus(end, stretch * part.radius, v);
  }
  Vec3 closest(const BodyPart::Place& place, const Vec3& ball) const {
    const Vec3 along = math::rotate(place.turned, {0, 1, 0});
    return plus(place.middle, std::clamp(dot(ball - place.middle, along), -part.half, part.half), along);
  }
  float distance(float time, const Vec3& ball) const { return math::length(ball - closest(at(time), ball)) - part.radius; }
};

// When the ball touches the target, in steps. Halving finds the time roughly, a walk in small steps makes it exact.
template <typename Target>
std::optional<float> time_of_contact(const Movement& ball, const Target& target) {
  Vec3 axis = target.first_axis(ball.from);
  if (!meets(ball, 0, kSteps, target, axis)) return {};
  float low = 0, middle = kSteps / 2, half = kSteps / 2;
  for (int i = 0;; ++i) {
    const bool hit = meets(ball, low, middle, target, axis);
    if (i == kHalvings - 1) {
      if (!hit) low = std::min(kSteps, low + half);
      break;
    }
    half *= 0.5f;
    if (!hit) low = middle;
    middle = std::min(kSteps, low + half);
  }
  const auto touches = [&](float time) { return target.distance(time, ball.at(time)) < kBallRadius; };
  const float step = half + half;
  float time = std::max(0.0f, low - step * 6);
  if (!touches(time)) {
    for (int i = 0; i < kWalk; ++i) {
      if (time >= kSteps) return kSteps;
      time = std::min(kSteps, time + step);
      if (touches(time)) return time;
    }
    return low;
  }
  float last = low;
  for (int i = 0; time > 0; ) {
    last = time;
    time = std::max(0.0f, time - step);
    if (!touches(time)) return last;
    if (++i >= kWalk) return time;
  }
  return time;
}

// The place on the edge that a ball of this size flying along `way` touches first, and the squared way to it.
struct EdgeTouch {
  Vec3 place;
  float way = 0;
};
std::optional<EdgeTouch> touch_edge(const Vec3& from, const Vec3& way, const Vec3& corner, const Vec3& edge, float radius) {
  const Vec3 along = scaled(edge, 1 / std::sqrt(dot_zxy(edge, edge)));
  const Vec3 across = scaled(along, dot_zxy(way, along)) - way, start = corner - from;
  const Vec3 off = start - scaled(along, dot_zxy(start, along));
  const float size = dot_zxy(across, across), side = dot_zxy(off, across);
  const float root = side * side - (dot_zxy(off, off) - radius * radius) * size;
  if (size < kTiny || root < kTiny) return {};
  const float time = -(std::sqrt(root) + side) / size;
  if (!(time >= 0 && time <= 1)) return {};
  const Vec3 flown = scaled(way, time), at = flown + from;
  const float share = std::clamp(dot_zxy(at - corner, edge) / dot_zxy(edge, edge), 0.0f, 1.0f);
  return EdgeTouch{plus(corner, share, edge), dot_zxy(flown, flown)};
}

// How soon a ball meets the face: below 0 when it touches at the start (the depth), else the squared way until then.
// Nothing for faces out of reach and faces seen from behind. Only used to put the faces in order.
std::optional<float> reach(const Vec3& from, const Vec3& way, const Face& face, float radius) {
  const auto& c = face.corners;
  const float height = dot_zxy(from - c[0], face.normal);
  if (height < 0) return {};
  if (height < radius)
    if (const float distance = closest_point(face, from).distance; distance < radius) return distance - radius;
  const float speed = dot_zxy(face.normal, way), size = dot_zxy(way, way);
  if (size < kTiny || speed == 0) return {};
  const Vec3 front = plus(from, -radius, face.normal);
  const float time = dot_zxy(c[0] - front, face.normal) / speed;
  if (time > 1) return {};
  if (time >= 0 && inside(face, plus(front, time, way))) return time * time * size;
  std::optional<EdgeTouch> first;
  for (size_t i = 0; i < c.size(); ++i) {
    const Vec3 edge = c[(i + 1) % c.size()] - c[i];
    if (dot(edge, edge) < kTiny) continue;
    if (const auto touch = touch_edge(from, way, c[i], edge, radius); touch && (!first || touch->way < first->way)) first = touch;
  }
  if (!first) return {};
  const Vec3 to = first->place - from;
  const float ahead = dot_zxy(to, way), root = ahead * ahead - (dot_zxy(to, to) - radius * radius) * size;
  const float hit = (ahead - std::sqrt(std::max(root, 0.0f))) / size;
  if (!(root >= 0 && hit > 0 && hit <= 1)) return {};
  return hit * hit * size;
}

}  // namespace

Face make_face(const std::array<Vec3, 4>& corners) {
  return {corners, math::unit(crossed(corners[1] - corners[0], corners[2] - corners[0]))};
}

Solid make_solid(ContactKind kind, std::span<const geom::Mesh> meshes) {
  Solid out{kind, {}};
  for (const geom::Mesh& mesh : meshes)
    for (const geom::Face& face : mesh.faces) {
      std::array<Vec3, 4> corners;
      for (size_t c = 0; c < corners.size(); ++c) corners[c] = {face[c][0], face[c][1], face[c][2]};
      out.faces.push_back(make_face(corners));
    }
  return out;
}

std::vector<Contact> find_body_contacts(const Vec3& from, const Vec3& to, std::span<const BodyPart> parts, float rate) {
  constexpr float kPhysicsRate = 60.0f;  // the physics library is told that a frame lasts 1/60 s, so bodies seem faster than they are (kept as it is)
  const Movement ball{from, to - from};
  std::vector<Contact> contacts;
  for (const BodyPart& part : parts | std::views::reverse) {
    if (part.state == 2 || part.state == 3 || part.state == 7 || part.state == 8) continue;
    const MovingRod rod{part};
    const float time = time_of_contact(ball, rod).value_or(0);
    const Vec3 place = ball.at(time);
    const BodyPart::Place there = rod.at(time);
    const Vec3 inside = rod.closest(there, place);
    const float distance = math::length(place - inside), depth = part.radius + kBallRadius - distance;
    if (depth <= 0) continue;
    const Vec3 normal = distance > 0 ? 1 / distance * (place - inside) : Vec3{0, 1, 0};
    contacts.push_back({.kind = part.kind, .part = part.part, .state = part.state, .player = part.player, .gap = depth, .place = plus(inside, part.radius - depth / 2, normal), .normal = normal,
                        .object_place = part.now.middle, .velocity = kPhysicsRate / rate * (part.now.middle - part.before.middle)});
  }
  return contacts;
}

std::vector<Contact> find_contacts(const Vec3& from, const Vec3& to, std::span<const Solid> solids) {
  const Movement ball{from, to - from};
  struct Candidate {
    float order = 0;
    const Face* face = nullptr;
  };
  std::vector<Contact> contacts;
  std::vector<Candidate> candidates;
  for (const Solid& solid : solids) {
    candidates.clear();
    for (const Face& face : solid.faces)
      if (const std::optional<float> order = reach(from, ball.way, face, kReach)) candidates.push_back({*order, &face});
    std::ranges::stable_sort(candidates, {}, &Candidate::order);
    candidates.resize(std::min(candidates.size(), kMostFaces));
    for (size_t first = 0; first < candidates.size(); first += kGroup) {
      const auto group = std::span(candidates).subspan(first, std::min(kGroup, candidates.size() - first));
      std::optional<float> earliest;
      for (const Candidate& candidate : group)
        if (const auto time = time_of_contact(ball, StillFace{*candidate.face}); time && (!earliest || *time < *earliest)) earliest = time;
      const Vec3 place = ball.at(earliest.value_or(0));  // a ball that touches at the start and moves away still counts
      // The first face in order that touches then, not always the one that was touched first.
      const auto hit = std::ranges::find_if(group, [&](const Candidate& c) { return closest_point(*c.face, place).distance < kBallRadius; });
      if (hit == group.end()) continue;
      const Closest touch = closest_point(*hit->face, place);
      Contact& contact = contacts.emplace_back();
      contact.kind = solid.kind;
      const float depth = kBallRadius - touch.distance;
      contact.gap = std::fabs(depth);
      contact.normal = hit->face->normal;
      contact.place = plus(touch.place, -depth / 2, contact.normal);
    }
  }
  return contacts;
}

}  // namespace pes::match
