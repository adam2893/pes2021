#include "scene/television_camera.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace pes::scene {
namespace {

constexpr float kRate = 54;
// The original's numbers for this camera (its table at 0x1434A00C0).
constexpr float kAngle = 14.41f, kLooksAt = 0.5f, kNearest = 25;   // what is nearer is not drawn: in many stadiums the stand that it looks over
constexpr std::array<float, 3> kTurnsAt{0.4f, 1, 2};                              // of the distance to go, as a share of the reach: where the two curves bend
constexpr std::array<float, 4> kFollows{0.044f, 0.044f, 0.05f, 0.05f}, kPulls{0, 0.0003f, 0.0006f, 0.0006f};
constexpr float kGrid = 0.05f, kQuickest = 0.0204f, kSpeedShare = 0.04f, kAside = 0.1f;
// The picture that the original measures in. That it is 1920 wide is probable: its widest box of players has 1600.
constexpr float kWide = 1920, kHigh = 1080;

float between(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }
float share(float value, float whole) { return std::clamp(value / whole, 0.0f, 1.0f); }

// 0x14087F620
float curve(float x, const std::array<float, 4>& y) {
  if (x < kTurnsAt[0]) return y[0] + (y[1] - y[0]) * (x / kTurnsAt[0]);
  for (size_t i = 1; i < 3; ++i)
    if (x < kTurnsAt[i]) return y[i] + (y[i + 1] - y[i]) * ((x - kTurnsAt[i - 1]) / (kTurnsAt[i] - kTurnsAt[i - 1]));
  return y[2];
}

// Between the pitch and the picture, in the original's points from the upper left corner.
class Screen {
 public:
  explicit Screen(const Camera& c) : eye_(c.eye) {
    const Point way{c.target.x - c.eye.x, c.target.y - c.eye.y, c.target.z - c.eye.z};
    const float flat = std::hypot(way.x, way.z), length = std::hypot(flat, way.y);
    ahead_ = {way.x / length, way.y / length, way.z / length};
    right_ = {-way.z / flat, 0, way.x / flat};
    up_ = {right_.y * ahead_.z - right_.z * ahead_.y, right_.z * ahead_.x - right_.x * ahead_.z, right_.x * ahead_.y - right_.y * ahead_.x};
    scale_ = kHigh / 2 / std::tan(c.angle * 0.00872664626f);
  }
  std::array<float, 2> of(const Point& p) const {
    const Point d{p.x - eye_.x, p.y - eye_.y, p.z - eye_.z};
    const float far = dot(d, ahead_);
    return {kWide / 2 + dot(d, right_) / far * scale_, kHigh / 2 - dot(d, up_) / far * scale_};
  }
  // The place on the grass that is seen there; none above the horizon.
  std::optional<Point> ground(float x, float y) const {
    const float a = (x - kWide / 2) / scale_, b = (kHigh / 2 - y) / scale_;
    const Point way{ahead_.x + right_.x * a + up_.x * b, ahead_.y + right_.y * a + up_.y * b, ahead_.z + right_.z * a + up_.z * b};
    if (way.y >= 0) return std::nullopt;
    const float t = -eye_.y / way.y;
    return Point{eye_.x + way.x * t, 0, eye_.z + way.z * t};
  }

 private:
  static float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
  Point eye_, ahead_, right_, up_;
  float scale_ = 1;
};

}  // namespace

// 0x1408A57F0. Around the first values of the settings nothing changes.
TelevisionCamera::TelevisionCamera(const Settings& settings) {
  const float zoom = float(settings.zoom) / 10, height = float(settings.height) / 10, along = 1 - float(settings.angle) / 10;
  const float close = zoom > 0.25f ? between(zoom, 0.2f, 1) : 0;
  back_ = zoom < 0.15f ? 74 - 4 * between(zoom, 0, 0.2f) : 70 - 20 * close;
  farthest_ = -3 - 7 * close, deep_ = 25.98f + 7.02f * close, sideways_ = 46.72f + 2.28f * close;
  high_ = back_ * (height > 0.35f ? 0.3f + 0.05f * between(height, 0.3f, 1) : height < 0.25f ? 0.28f + 0.02f * between(height, 0, 0.3f) : 0.3f);
  turns_with_ = along > 0.45f ? 0.39f + 0.61f * between(along, 0.4f, 1) : along < 0.35f ? 0.39f * between(along, 0, 0.4f) : 0.39f;
}

// What should be in the middle: of the box around the ball and the players who matter, as they stand in the picture of the frame before (0x1408A4730).
TelevisionCamera::Wish TelevisionCamera::wish(const Play& play) {
  const Point& ball = play.ball;
  if (at_once_ || play.side < 0) return {ball};
  const Screen screen(camera_);
  const float ahead = play.side == 0 ? play.attacks : -play.attacks, line = play.half_length, to_goal = line - ahead * ball.x;
  const auto [middle, height] = screen.of(ball);
  const Point& his_keeper = play.men[size_t(play.side * kSide)].at;
  float left = middle - 350, right = middle + 350;
  for (int n = 0; n < kMen; ++n) {
    if (!play.men[size_t(n)].there) continue;
    const bool his = n / kSide == play.side;
    const Point& p = play.men[size_t(n)].at;
    const float dx = std::abs(ball.x - p.x), dz = std::abs(ball.z - p.z), way = dx * dx + dz * dz;
    const bool in_corner = ball.z > play.area_half_width;
    const bool keeper = n % kSide == 0;
    if (!(keeper && his && play.keeper_holds)) {  // who holds the ball in his hands belongs in the picture wherever he stands
      if (keeper && (his ? way > 225 : line * 0.5f > ahead * ball.x)) continue;
      if (dx > to_goal || std::abs(ahead * line - p.x) > to_goal * 1.3f || (ball.z < 0 && dz > 40)) continue;
      if (his) {
        if (dz > 28 && (ball.x - p.x) * ahead > 6) continue;
        if (in_corner && -ahead * ball.x > play.area_x && way > 529) continue;
        if (play.keeper_holds) {
          const float kx = his_keeper.x - p.x, kz = his_keeper.z - p.z;
          if (std::abs(kx) > 46 || kx * kx + kz * kz > 4900) continue;
        }
      } else if (in_corner && -ahead * ball.x > play.area_x - 6 && (dx > 15 || way > 529)) {
        continue;
      }
    }
    const float x = screen.of(p)[0];
    left = std::min(left, x - 250), right = std::max(right, x + 250);
  }
  if (right - left > 1600) {
    if (right - middle <= middle - left) left = right - 1600;
    else right = left + 1600;
  }
  float x = (left + right) / 2;
  const float wide = right - left;
  if (ahead > 0) x = left > middle - 50 ? middle - 50 : std::max(x, middle + 50);
  else x = right < middle + 50 ? middle + 50 : std::min(x, middle - 50);
  Wish out{ball, 1 + 0.6f * share(wide, 1200)};
  if (const auto seen = screen.ground(x, height + 50)) out.at = *seen;

  // The play of the other side is taken over within three seconds.
  const float whole = 3 * kRate;
  since_ = last_side_ < 0 ? whole : last_side_ == play.side ? since_ + 1 : 0;
  last_side_ = play.side;
  Ground& own = of_side_[size_t(play.side)];
  const Ground& other = of_side_[size_t(1 - play.side)];
  own = {out.at.x, out.at.z};
  if (since_ < whole) out.at.x = other.x + (own.x - other.x) * since_ / whole, out.at.z = other.z + (own.z - other.z) * since_ / whole;
  return out;
}

float TelevisionCamera::zoom_for(const Play& play, const Wish& wish) const {
  const float ahead = play.side < 0 ? 0 : play.side == 0 ? play.attacks : -play.attacks, near = share(wish.at.z, play.half_width);
  const float aside = std::min(std::abs(wish.at.x) / play.half_length, 1.0f) * 0.1f;
  float zoom = (near * 0.5f + 1 - aside) * 1.2f;
  if (wish.at.x * ahead > play.half_length - 14) {
    zoom *= near * 0.17f + 0.83f;
  } else if (-ahead * play.ball.x > 0) {  // he builds up from his own half
    float wide = near * 0.3f + 1;
    if (play.ball.z < 0) wide -= share(-play.ball.z, play.half_width) * 0.4f;
    const float back = share(std::abs(play.ball.x), play.half_length - 31), long_enough = share(float(play.frames), 2 * kRate);
    zoom = std::max((wide - aside) * 1.2f * (back * long_enough * 0.6f + 1), zoom);
  }
  return std::min(wish.widest, zoom);
}

// 0x1408A6B40. `reach`: half of what the picture shows, along and across the pitch.
TelevisionCamera::Ground TelevisionCamera::step(const Play& play, Ground to, const Ground& reach, float side, float nearest, float farthest) {
  const auto on_grid = [](float v, float grid) { return std::trunc(v / grid) * grid; };
  to = {std::clamp(on_grid(to.x, kGrid * reach.x), -side, side), std::clamp(on_grid(to.z, kGrid * reach.z), nearest, farthest)};
  if (at_once_) {
    wanted_ = to, wanted_speed_ = speed_ = {};
    return to;
  }
  const auto length = [](const Ground& g) { return std::sqrt(g.x * g.x + g.z * g.z); };
  const auto unit = [](const Ground& g, float l) { return l == 0 ? g : Ground{g.x / l, g.z / l}; };
  const Ground way{to.x - at_.x, to.z - at_.z}, moved{to.x - wanted_.x, to.z - wanted_.z};
  wanted_ = to;
  // How far it is, as a share of the reach. What the wish has moved since the frame before mixes the two directions.
  float x = std::abs(way.x) / reach.x, z = std::abs(way.z) / reach.z;
  const float mx = std::abs(moved.x) / reach.x, mz = std::abs(moved.z) / reach.z;
  if (mx > 0) z = mz / mx * (z - mz) + mz;
  if (mz > 0) x = mx / mz * (x - mx) + mx;
  const float far = std::sqrt(z * z + x * x), follows = curve(far, kFollows);

  const Ground speed_to{(moved.x - wanted_speed_.x) * kSpeedShare, (moved.z - wanted_speed_.z) * kSpeedShare};
  const float change = length(speed_to), most = kQuickest * reach.z;
  const Ground that_way = unit(speed_to, change);
  wanted_speed_.x += that_way.x * std::min(change, most), wanted_speed_.z += that_way.z * std::min(change, most);

  const float distance = length(way), now = length(speed_);
  float pull = curve(far, kPulls) * distance;
  if (far > kTurnsAt[0]) pull = std::min(pull, length(wanted_speed_));
  const Ground along = unit(speed_, now), there = unit(way, distance);
  const Ground push{wanted_speed_.x * follows + there.x * pull - speed_.x * follows, wanted_speed_.z * follows + there.z * pull - speed_.z * follows};
  const float force = length(push), used = std::min(force, most);
  const Ground pushed = unit(push, force);
  // Across its way the camera yields only a tenth of what it does along it.
  const float same = now == 0 ? 1 : force == 0 ? -1 : along.x * pushed.x + along.z * pushed.z;
  const float counts = same >= 0 ? (1 - kAside) * same + kAside : kAside;
  const float brake = used == 0 ? 0 : same >= 0 ? std::min(1 - counts, now / used) : 1 - kAside;
  speed_.x += pushed.x * used * counts - along.x * used * brake;
  speed_.z += pushed.z * used * counts - along.z * used * brake;

  // Never faster than a small part of what is left to the edge.
  const float part = play.ball_step.x * speed_.x < 0 ? 0.002f : 0.005f;
  speed_.x = speed_.x < 0 ? std::max(speed_.x, (-side - at_.x) * part) : std::min(speed_.x, (side - at_.x) * part);
  speed_.z = speed_.z < 0 ? std::max(speed_.z, (nearest - at_.z) * 0.005f) : std::min(speed_.z, (farthest - at_.z) * 0.005f);
  return {std::clamp(at_.x + speed_.x, -side, side), std::clamp(at_.z + speed_.z, nearest, farthest)};
}

const Camera& TelevisionCamera::follow(const Play& play) {
  const Wish wish = this->wish(play);
  const float wanted = zoom_for(play, wish);
  if (at_once_) {
    zoom_ = wanted, zoom_speed_ = 0;
  } else {
    zoom_speed_ += std::clamp((wanted - zoom_) * 0.007f - zoom_speed_, zoom_ * -0.05f, zoom_ * 0.05f);
    zoom_ += zoom_speed_;
  }
  const Ground reach{play.half_length + 3 - sideways_, play.half_width + 3 - deep_};
  const float side = play.half_length + 3 - reach.x * zoom_, farthest = play.half_width + 3 - reach.z * zoom_;
  Point to = wish.at;
  if (farthest_ > to.z && !at_once_) {  // it does not look so far over; what it looks at keeps its place from left to right
    const Screen screen(camera_);
    if (const auto seen = screen.ground(screen.of(to)[0], screen.of({to.x, 0, farthest_})[1])) to.x = seen->x;
  }
  const Ground now = step(play, {std::clamp(to.x, -play.half_length, play.half_length), std::clamp(to.z, -play.half_width, play.half_width)}, reach, side, farthest_, farthest);
  at_ = {now.x, kLooksAt, now.z};
  at_once_ = false;
  camera_.target = at_;
  camera_.eye = {at_.x * turns_with_, high_, back_};
  camera_.angle = kAngle * zoom_;
  camera_.nearest = kNearest;
  return camera_;
}

}  // namespace pes::scene
