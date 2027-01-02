#include "formats/anim/clip.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <string>

#include "formats/anim/bytes.h"
#include "math/crt_math.h"

namespace pes::anim {
namespace {

constexpr float kUnitsPerMetre = 128.0f;
constexpr size_t kMotion = 0x90;
constexpr int kTurnChannel = 0, kWayChannel = 1, kHipsChannel = 3;  // the same in every clip of the game (body_skel.frig)
constexpr std::array<int, kBones> kBoneChannels{2, 4, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 24, 25, 26};
constexpr size_t kHips = 0, kLeftFoot = 4, kRightFoot = 7;
constexpr Point kTrunkForward{0, -0.083f, 0.997f};  // of the waist joint at rest, from recorded joints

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
  const float length = std::sqrt(a * a + b * b + c * c), s = length > 1e-9f ? math::crt_sin(half_angle) / length : 0.0f;
  return {a * s * sign(0), b * s * sign(1), c * s * sign(2), math::crt_cos(half_angle)};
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

// The shorter way round, at an even pace.
Rotation mixed(const Rotation& a, const Rotation& b, float share) {
  const float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, side = cosine < 0 ? -1.0f : 1.0f;
  const float angle = math::crt_acos(std::min(1.0f, std::fabs(cosine)));
  const bool near = angle < 1e-4f;
  const float p = near ? 1 - share : math::crt_sin((1 - share) * angle) / math::crt_sin(angle), q = side * (near ? share : math::crt_sin(share * angle) / math::crt_sin(angle));
  return {a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q, a.w * p + b.w * q};
}

Rotation rotation_at(const Track<Rotation>& track, float frame) {
  const auto [a, b, share] = between(track, frame);
  return mixed(a, b, share);
}

Point point_at(const Track<Point>& track, float frame) {
  const auto [a, b, share] = between(track, frame);
  return {mix(a.x, b.x, share), mix(a.y, b.y, share), mix(a.z, b.z, share)};
}

float way_of(const Point& p) { return math::crt_atan2(p.x, p.z) * 180 / std::numbers::pi_v<float>; }

}  // namespace

Point Clip::way_at(float frame) const { return point_at(way, frame); }

float Clip::turn_at(float frame) const {
  const Rotation r = rotation_at(turn, frame);
  return math::crt_atan2(2 * (r.x * r.z + r.w * r.y), 1 - 2 * (r.x * r.x + r.y * r.y)) * 180 / std::numbers::pi_v<float>;
}

Pose Clip::pose_at(float frame) const {
  Pose pose{point_at(hips, frame), {}};
  for (size_t i = 0; i < kBones; ++i) pose.turns[i] = rotation_at(bones[i], frame);
  return pose;
}

Pose other_side(const Pose& pose) {
  constexpr std::array<size_t, kBones> kOther{0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 16, 17, 18, 19, 12, 13, 14, 15};
  Pose other{{-pose.hips.x, pose.hips.y, pose.hips.z}, {}};
  for (size_t i = 0; i < kBones; ++i) {
    const Rotation& r = pose.turns[kOther[i]];
    other.turns[i] = {r.x, -r.y, -r.z, r.w};
  }
  return other;
}

Pose mixed(const Pose& a, const Pose& b, float share) {
  Pose pose{{mix(a.hips.x, b.hips.x, share), mix(a.hips.y, b.hips.y, share), mix(a.hips.z, b.hips.z, share)}, {}};
  for (size_t i = 0; i < kBones; ++i) pose.turns[i] = mixed(a.turns[i], b.turns[i], share);
  return pose;
}

Pose laid_over(const Pose& under, const Pose& over, const Mask& mask, float share) {
  constexpr std::array<size_t, kBones> kParts{2, 2, 3, 3, 4, 5, 5, 6, 7, 8, 9, 10, 11, 11, 11, 12, 13, 13, 13, 14};
  Pose pose = under;
  for (size_t i = 0; i < kBones; ++i)
    if (const float part = mask.parts[kParts[i]] * share; part > 0) pose.turns[i] = mixed(under.turns[i], over.turns[i], part);
  return pose;
}

std::array<Joint, kBones> joints_of(const Pose& pose, const Skeleton& skeleton) {
  std::array<Joint, kBones> joints;
  for (size_t i = 0; i < kBones; ++i) {
    const Bone& bone = skeleton[i];
    if (bone.on < 0) {
      joints[i] = {i == kHips ? sum(bone.at, pose.hips) : bone.at, pose.turns[i]};
      continue;
    }
    const Joint& on = joints[static_cast<size_t>(bone.on)];
    joints[i] = {sum(on.at, turned(on.turned, bone.at)), after(on.turned, pose.turns[i])};
  }
  return joints;
}

Stance stance_of(const Pose& pose, const Skeleton& skeleton) {
  const std::array<Joint, kBones> joints = joints_of(pose, skeleton);
  const auto place = [&](size_t bone) { return joints[bone].at; };
  // From the ankle, by the foot's body in the game's ragdoll (as it is loaded in the running original).
  constexpr Point kHeel{0, -0.0177f, 0.0333f}, kToes{0, -0.0177f, 0.2013f};
  const auto on_foot = [&](size_t foot, const Point& at) { return sum(place(foot), turned(joints[foot].turned, at)); };
  return {place(kLeftFoot), place(kRightFoot), place(kHead), place(kPelvis), place(kBelly), place(kBelly + 1), place(kLeftFoot - 1), place(kRightFoot - 1),
          place(kLeftHand), place(kRightHand), on_foot(kLeftFoot, kHeel), on_foot(kLeftFoot, kToes), on_foot(kRightFoot, kHeel), on_foot(kRightFoot, kToes)};
}

Joint belly_of(const Pose& pose, const Skeleton& skeleton) {
  const Point chest = skeleton[kBelly + 1].at;
  const float half = math::crt_atan2(chest.z, chest.y) / 2;
  const Rotation at_rest = after({math::crt_sin(half), 0, 0, math::crt_cos(half)}, {0.5f, 0.5f, -0.5f, -0.5f});
  return {sum(sum(skeleton[kHips].at, pose.hips), turned(pose.turns[kHips], skeleton[kBelly].at)), after(after(pose.turns[kHips], pose.turns[kBelly]), at_rest)};
}

float trunk_way(const Pose& pose) { return way_of(turned(after(pose.turns[kHips], pose.turns[kBelly]), kTrunkForward)); }

float waist_turn_to(const Pose& pose, const Skeleton& skeleton, const Point& place) {
  const Point belly_at = belly_of(pose, skeleton).at;
  const Point there = turned(inverse(pose.turns[kHips]), {place.x - belly_at.x, place.y - belly_at.y, place.z - belly_at.z});
  return std::remainder(way_of(there) - way_of(turned(pose.turns[kBelly], {0, 0, 1})), 360.0f);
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
    Clip clip{.key = e.key, .frames = last, .way = positions(channel(data, kWayChannel), last), .turn = rotations(channel(data, kTurnChannel), last)};
    // A part of the body the clip does not move stays at rest.
    const Channel hips = channel(data, kHipsChannel);
    clip.hips = hips.bits == 0 ? Track<Point>{{0, {}}} : positions(hips, last);
    for (size_t i = 0; i < kBones; ++i) {
      Channel turns = channel(data, kBoneChannels[i]);
      if (turns.bits == 16) turns = channel(data, kBoneChannels[i] - 1);  // 28 clips: a leg's unused position lies between its two rotations, not before them
      clip.bones[i] = turns.bits == 0 ? Track<Rotation>{{0, {}}} : rotations(turns, last);
    }
    clips.push_back(std::move(clip));
  }
  return clips;
}

std::vector<float> read_mask_parts(std::span<const uint8_t> rig, std::string_view name) {
  const size_t masks = u32(rig, 28);
  const uint32_t parts = u32(rig, 12), count = u32(rig, masks + 4);
  if (parts > 256 || u32(rig, masks) != parts) throw Error("rig: another number of parts");
  if (count > 256) throw Error("rig: too many masks");
  for (uint32_t i = 0; i < count; ++i) {
    const size_t at = masks + u32(rig, masks + 8 + 4 * i);
    std::string its;
    for (size_t c = 0; c < 12 && u8(rig, at + 4 + c) != 0; ++c) its += static_cast<char>(u8(rig, at + 4 + c));
    if (its != name) continue;
    std::vector<float> out(parts);
    for (size_t part = 0; part < parts; ++part) out[part] = std::bit_cast<float>(u32(rig, at + 16 + 4 * part));
    return out;
  }
  throw Error("rig: no mask " + std::string(name));
}

Mask read_mask(std::span<const uint8_t> rig, std::string_view name) {
  const std::vector<float> parts = read_mask_parts(rig, name);
  Mask mask;
  if (parts.size() != mask.parts.size()) throw Error("rig: another number of parts");
  std::ranges::copy(parts, mask.parts.begin());
  return mask;
}

Skeleton read_skeleton(std::span<const uint8_t> file) {
  if (u32(file, 4) < kBones) throw Error("skeleton: too few bones");
  const auto number = [&](size_t at) { return std::bit_cast<float>(u32(file, at)); };
  Skeleton skeleton;
  for (size_t i = 0; i < kBones; ++i) {
    const size_t at = 8 + 44 * i;
    skeleton[i] = {static_cast<int>(u32(file, at + 8)), {number(at + 12), number(at + 16), number(at + 20)}};
    if (skeleton[i].on >= static_cast<int>(i)) throw Error("skeleton: a bone before the one it hangs on");
  }
  if (skeleton[kBelly].on != static_cast<int>(kHips) || skeleton[kChest].on != static_cast<int>(kBelly)) throw Error("skeleton: the trunk hangs on other bones");
  for (size_t bone : {kHead, kLeftHand, kRightHand}) {
    while (bone > kChest) bone = static_cast<size_t>(std::max(skeleton[bone].on, 0));
    if (bone != kChest) throw Error("skeleton: head or arms do not hang on the chest");
  }
  return skeleton;
}

int frames_of(std::span<const uint8_t> clip) {
  const uint32_t frames = u32(clip, kMotion + 12);
  if (frames > 100000) throw Error("clip: wrong number of frames");
  return static_cast<int>(frames);
}
Track<Rotation> turns_of(std::span<const uint8_t> clip, int wanted) {
  const Channel found = channel(clip, wanted);
  return found.bits == 0 ? Track<Rotation>{} : rotations(found, frames_of(clip));
}
Track<Point> places_of(std::span<const uint8_t> clip, int wanted) {
  const Channel found = channel(clip, wanted);
  return found.bits == 0 ? Track<Point>{} : positions(found, frames_of(clip));
}
Rotation value_at(const Track<Rotation>& track, float frame) { return rotation_at(track, frame); }
Point value_at(const Track<Point>& track, float frame) { return point_at(track, frame); }
RestTurns read_rest_turns(std::span<const uint8_t> file) {
  if (u32(file, 4) < kBones) throw Error("skeleton: too few bones");
  const auto number = [&](size_t at) { return std::bit_cast<float>(u32(file, at)); };
  RestTurns turns;
  for (size_t i = 0; i < kBones; ++i) {
    const size_t at = 8 + 44 * i + 28;
    turns[i] = {number(at), number(at + 4), number(at + 8), number(at + 12)};
    const float length = turns[i].x * turns[i].x + turns[i].y * turns[i].y + turns[i].z * turns[i].z + turns[i].w * turns[i].w;
    if (!(length > 0.999f && length < 1.001f)) throw Error("skeleton: a bone without a rotation at rest");
  }
  return turns;
}

}  // namespace pes::anim
