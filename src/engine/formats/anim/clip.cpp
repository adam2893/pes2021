#include "formats/anim/clip.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

#include "formats/anim/bytes.h"

namespace pes::anim {
namespace {

constexpr float kUnitsPerMetre = 128.0f;
constexpr size_t kMotion = 0x90;
constexpr int kTurnChannel = 0, kWayChannel = 1;  // the same in every clip of the game (body_skel.frig: the first unit has no bones)

float half(uint16_t h) {
  const uint32_t sign = static_cast<uint32_t>(h & 0x8000) << 16, exponent = h >> 10 & 31, fraction = h & 0x3FF;
  if (exponent == 31) throw Error("clip: a position that is no number");
  const float size = exponent == 0 ? std::ldexp(static_cast<float>(fraction), -24) : std::ldexp(static_cast<float>(fraction | 0x400), static_cast<int>(exponent) - 25);
  return sign != 0 ? -size : size;
}

struct Channel {
  int bits = 0;  // 0: not found
  size_t at = 0;
  std::span<const uint8_t> data;  // of the clip up to the next channel's keys
};
Channel channel(std::span<const uint8_t> clip, int wanted) {
  const uint32_t groups = u32(clip, kMotion);
  if (groups > 256) throw Error("clip: too many groups");
  Channel found;
  std::vector<size_t> starts;
  for (uint32_t g = 0; g < groups; ++g) {
    const size_t group = kMotion + u32(clip, kMotion + 20 + 4 * g);
    for (int c = 0; c < u8(clip, group + 4); ++c) {
      const size_t entry = group + 8 + 8 * static_cast<size_t>(c);
      starts.push_back(entry + u32(clip, entry));
      if (static_cast<int16_t>(u16(clip, entry + 4)) == wanted) found = {static_cast<int8_t>(u8(clip, entry + 7)), starts.back(), clip};
    }
  }
  for (const size_t start : starts)
    if (start > found.at && start < found.data.size()) found.data = found.data.first(start);
  return found;
}

// A track ends at the clip's last frame or before the next channel; one that does not move has a single key.
Track<Point> positions(const Channel& channel, int frames) {
  if (channel.bits != 16) throw Error("clip: no position track for the way");
  const auto clip = channel.data;
  Track<Point> keys;
  size_t at = channel.at;
  for (int frame = 0;;) {
    keys.push_back({frame, {half(u16(clip, at)) / kUnitsPerMetre, half(u16(clip, at + 2)) / kUnitsPerMetre, half(u16(clip, at + 4)) / kUnitsPerMetre}});
    if (frame >= frames || at + 6 >= clip.size()) return keys;
    const int step = static_cast<int8_t>(u8(clip, at + 6));
    if (step <= 0) return keys;
    frame += step, at += 7;
  }
}

Rotation rotation(std::span<const uint8_t> clip, size_t bit, int bits) {
  const auto share = [&](int n) { return static_cast<float>(bit_field(clip, bit + static_cast<size_t>(n * bits), bits)) / static_cast<float>(1u << bits); };
  const auto sign = [&](int n) { return bit_field(clip, bit + static_cast<size_t>(3 * bits + n), 1) != 0 ? -1.0f : 1.0f; };
  const float half_angle = share(0) * std::numbers::pi_v<float> / 2, a = share(1), b = share(2), c = 1 - a - b;
  const float length = std::sqrt(a * a + b * b + c * c), s = length > 1e-9f ? std::sin(half_angle) / length : 0.0f;
  return {a * s * sign(0), b * s * sign(1), c * s * sign(2), std::cos(half_angle)};
}
Track<Rotation> rotations(const Channel& channel, int frames) {
  if (channel.bits != 12 && channel.bits != 20) throw Error("clip: no rotation track for the turn");
  const auto clip = channel.data;
  const size_t key = static_cast<size_t>(3 * channel.bits + 3);
  Track<Rotation> keys;
  size_t bit = 8 * channel.at;
  for (int frame = 0;;) {
    keys.push_back({frame, rotation(clip, bit, channel.bits)});
    if (frame >= frames || bit + key + 8 > 8 * clip.size()) return keys;
    const int step = static_cast<int>(bit_field(clip, bit + key, 8));
    if (step == 0) return keys;
    frame += step, bit += key + 8;
  }
}

template <typename T>
struct Between {
  const T& from;
  const T& to;
  float share;
};
template <typename T>
Between<T> between(const Track<T>& track, float frame) {
  const auto next = std::find_if(track.begin(), track.end(), [&](const Key<T>& k) { return static_cast<float>(k.frame) >= frame; });
  if (next == track.end()) return {track.back().value, track.back().value, 0};
  if (next == track.begin()) return {next->value, next->value, 0};
  const Key<T>& last = *(next - 1);
  return {last.value, next->value, (frame - static_cast<float>(last.frame)) / static_cast<float>(next->frame - last.frame)};
}
float mix(float a, float b, float share) { return a + (b - a) * share; }

}  // namespace

Point Clip::way_at(float frame) const {
  const auto [a, b, share] = between(way, frame);
  return {mix(a.x, b.x, share), mix(a.y, b.y, share), mix(a.z, b.z, share)};
}

float Clip::turn_at(float frame) const {
  const auto [a, b, share] = between(turn, frame);
  const float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, side = cosine < 0 ? -1.0f : 1.0f;
  const float angle = std::acos(std::min(1.0f, std::fabs(cosine)));
  const bool near = angle < 1e-4f;
  const float p = near ? 1 - share : std::sin((1 - share) * angle) / std::sin(angle), q = side * (near ? share : std::sin(share * angle) / std::sin(angle));
  const float x = a.x * p + b.x * q, y = a.y * p + b.y * q, z = a.z * p + b.z * q, w = a.w * p + b.w * q;
  return std::atan2(2 * (x * z + w * y), 1 - 2 * (x * x + y * y)) * 180 / std::numbers::pi_v<float>;
}

std::vector<Clip> read_clips(std::span<const uint8_t> archive) {
  const uint32_t count = u32(archive, 4);
  if (count > archive.size() / 16) throw Error("clip archive: wrong number of clips");
  struct Entry {
    uint32_t key, at, size;
  };
  std::vector<Entry> entries;
  for (uint32_t i = 0; i < count; ++i) entries.push_back({u32(archive, 0x20 + 16 * i), u32(archive, 0x28 + 16 * i), u32(archive, 0x2C + 16 * i)});
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.at < b.at; });
  std::vector<Clip> clips;
  for (const Entry& e : entries) {
    if (e.at > archive.size() || e.size > archive.size() - e.at) throw Error("clip archive: clip behind the end");
    const auto data = archive.subspan(e.at, e.size);
    const uint32_t frames = u32(data, kMotion + 12);
    if (frames > 100000) throw Error("clip: wrong number of frames");
    const int last = static_cast<int>(frames);
    clips.push_back({e.key, last, positions(channel(data, kWayChannel), last), rotations(channel(data, kTurnChannel), last)});
  }
  return clips;
}

}  // namespace pes::anim
