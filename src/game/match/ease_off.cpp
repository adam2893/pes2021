#include "match/ease_off.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr int32_t kRuns = 2, kWatches = 3, kDelays = 51;

// 0 up to the first value, 1 from the second on.
float share(float v, float from, float to) { return v > from ? (v < to ? (v - from) / (to - from) : 1.0f) : 0.0f; }

// How little the play asks of him on his way, 0 and up.
float ease(const MatchBoard& b, const ComesToPlace& c, float way) {
  const BoardPlayer& he = b.players[static_cast<size_t>(c.player)];
  const Vec3& ball = b.ball.point(0).position;
  float out = 0.5f;
  if (b.phase != 1) return out;
  if (c.first && !is_player(b.owner)) {
    out = 0.0f;
  } else if (c.side_has) {
    out = share(b.kept.metres(c.player), 12.5f, 30.0f) * 0.6f + 0.5f;
  } else if (angle(c.attack_side > 0.0f ? 90.0f : 270.0f, way) < 70.0f) {
    out = 1.0f;
  } else {
    out = c.work == kDelays ? 0.0f : share(c.attack_side * ball.x - c.attack_side * c.target.x, 4.0f, 12.0f) * 0.6f;
  }
  float kmh = level({}, b.ball.velocity) * 3.6f;
  if (is_player(b.owner)) kmh = std::max(kmh_from(level({}, b.players[static_cast<size_t>(b.owner)].expected), b.rate), kmh);
  if (kmh <= 10.0f) return out;
  const float off = angle(direction(ball, b.ball.point(30).position), way);
  if (off < 50.0f) return out - share(kmh, 20.0f, 45.0f) * 0.5f;
  return out + (off <= 130.0f ? 0.3f : 0.8f);
}

}  // namespace

void ease_off(const MatchBoard& b, const ComesToPlace& c, int32_t& action, int32_t& pace) {
  const BoardPlayer& he = b.players[static_cast<size_t>(c.player)];
  const float way = direction(he.place, c.target), easy = std::max(0.0f, ease(b, c, way));
  bool turns = false;
  if (!watches(action)) {
    const float to_ball = b.kept.from_ball[static_cast<size_t>(c.player)] + 180.0f, away = share(angle(to_ball, he.facing), 100.0f, 150.0f);
    turns = easy * 3.0f + 2.5f + away * 0.9f + (watches(he.action) ? 1.8f : 0.0f) > c.metres;
    if (turns && angle(way, direction(he.place, c.looks_at)) > (watches(he.action) ? 45.0f : 50.0f)) action = kWatches;
  }
  if (watches(action) || turns) {
    const float walks = easy * 1.5f + 0.7f + (c.pace_now == 1 ? 0.3f : 0.0f), jogs = easy + easy + 1.5f + (c.pace_now == 2 ? 0.4f : 0.0f);
    if (walks > c.metres && !(c.first && !is_player(b.owner) && b.phase == 1)) pace = std::min(pace, 1);
    else if (jogs > c.metres) pace = std::min(pace, 2);
  }
  if (b.phase == 3 && action == kRuns && c.metres < 0.4f) action = kWatches;
}

}  // namespace pes::match
