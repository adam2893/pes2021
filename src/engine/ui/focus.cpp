#include "ui/focus.h"

#include <cmath>

namespace pes::ui {
namespace {

// A choice along the direction (0 = begin, 1 = end) and across it. Up and left are down and right in a mirror.
struct Span { float along0, along1, across0, across1; };

Span turned(const Box& b, Direction d) {
  switch (d) {
    case Direction::up: return {-b.y1, -b.y0, b.x0, b.x1};
    case Direction::down: return {b.y0, b.y1, b.x0, b.x1};
    case Direction::left: return {-b.x1, -b.x0, b.y0, b.y1};
    case Direction::right: break;
  }
  return {b.x0, b.x1, b.y0, b.y1};
}

float middle(float a, float b) { return (a + b) * 0.5f; }
float length_of(float x, float y) { return std::sqrt(x * x + y * y); }

float distance(const Span& a, const Span& b) {
  const bool overlap = (b.across0 >= a.across0 && a.across1 >= b.across0) || (b.across1 >= a.across0 && a.across1 >= b.across1) ||
                       (a.across0 >= b.across0 && b.across1 >= a.across1);
  const float across = std::fabs(middle(a.across0, a.across1) - middle(b.across0, b.across1));
  if (overlap) return length_of(across, b.along0 - a.along1);
  // From middle to middle, up to twice as far the more it leads aside: d * (1 + (1 - cos)), cos = along / d.
  const float along = std::fabs(middle(a.along0, a.along1) - middle(b.along0, b.along1)), d = length_of(across, along);
  return 2 * d - along;
}

}  // namespace

std::optional<Step> DirectionRepeat::step(uint64_t now_ms, const Buttons& held, const Buttons& pressed) {
  for (size_t i = 0; i < held.size(); ++i) {
    if (!held[i]) continue;
    if (last_ && now_ms - *last_ <= (repeating_ ? 66u : 333u)) return std::nullopt;
    repeating_ = last_.has_value();
    last_ = now_ms;
    return Step{Direction(i), pressed[i]};
  }
  last_.reset();
  repeating_ = false;
  return std::nullopt;
}

std::optional<size_t> next_choice(std::span<const Box> choices, size_t from, Step step, bool goes_round, float screen_width, float screen_height) {
  constexpr float kSlack = 0.99f;
  const bool upright = step.direction == Direction::up || step.direction == Direction::down;
  const bool forward = step.direction == Direction::down || step.direction == Direction::right;
  const float screen = upright ? screen_height : screen_width;
  const Span a = turned(choices[from], step.direction);
  // Going round starts from far outside: with its upper or left edge 4 screens before the screen, or 5 behind it.
  const float length = a.along1 - a.along0, outside = forward ? -4 * screen : -5 * screen - length;
  const Span round{outside, outside + length, a.across0, a.across1};
  std::optional<size_t> best, best_round;
  float nearest = 0, nearest_round = 0;
  for (size_t i = 0; i < choices.size(); ++i) {
    const Span b = turned(choices[i], step.direction);
    if (b.along0 - kSlack > a.along0 && b.along1 - kSlack > a.along1) {
      if (const float d = distance(a, b); !best || d < nearest) best = i, nearest = d;
    } else if (goes_round && step.fresh && b.along0 > round.along0 && b.along1 > round.along1) {
      if (const float d = distance(round, b); !best_round || d < nearest_round) best_round = i, nearest_round = d;
    }
  }
  const std::optional<size_t> to = best && (!best_round || nearest <= nearest_round) ? best : best_round;
  return to && *to != from ? to : std::nullopt;
}

std::optional<size_t> next_around(std::span<const Box> choices, size_t from, Direction direction, size_t group) {   // 0x140E45610, 0x140E45C30
  constexpr float kNear = 45.01f, kAside = 55, kAsideCost = 1000, kOtherGroupCost = 2000, kDegree = 3.14159265f / 180;
  const auto middle = [](const Box& b) { return std::pair((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2); };
  const auto [x, y] = middle(choices[from]);
  std::optional<size_t> best;
  float least = 0;
  for (size_t i = 0; i < choices.size(); ++i) {
    if (i == from) continue;
    const auto [cx, cy] = middle(choices[i]);
    const float right = cx - x, down = cy - y;
    const float along = direction == Direction::up ? -down : direction == Direction::down ? down : direction == Direction::left ? -right : right;
    const float across = direction == Direction::up || direction == Direction::down ? right : down;
    const float angle = std::fabs(std::atan2(across, along)) / kDegree;
    if (angle >= kAside) continue;
    float score = std::hypot(right, down) * std::exp(angle * kDegree * 0.5f);
    if (angle >= kNear) score += kAsideCost;
    if ((i < group) != (from < group)) score += kOtherGroupCost;
    if (!best || score < least) best = i, least = score;
  }
  return best;
}

void ListFocus::show(size_t places) {
  if (focus < first) first = focus;
  if (focus >= first + places) first = focus - places + 1;
}

bool ListFocus::move(Step step, size_t total, size_t places) {
  const bool down = step.direction == Direction::down;
  if (total < 2 || (!down && step.direction != Direction::up)) return false;
  if (down ? focus + 1 < total : focus > 0) focus += down ? 1 : size_t(-1);
  else if (step.fresh && total <= places) focus = down ? 0 : total - 1;
  else return false;
  show(places);
  return true;
}

}  // namespace pes::ui
