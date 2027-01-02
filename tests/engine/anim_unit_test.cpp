// Animation files made up here (no game data): one clip with two keys, damaged archives, the tables' edges, the name keys.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#include "formats/anim/bends.h"
#include "formats/anim/limb.h"
#include "formats/anim/motion_info.h"
#include "formats/anim/selection.h"
#include "formats/strcode/strcode.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
static void put(Buf& b, size_t at, uint32_t v, size_t bytes = 4) { std::memcpy(&b[at], &v, bytes); }

// One clip of 10 frames: the root goes 128 units (1 m) ahead and turns a quarter to the side.
static Buf archive() {
  Buf b(0x30 + 0x100);
  put(b, 4, 1); put(b, 0x20, 0xABCD); put(b, 0x28, 0x30); put(b, 0x2C, 0x100);
  const size_t clip = 0x30, motion = clip + 0x90, group = motion + 0x20, turn = clip + 0xD0, way = clip + 0xE0;
  put(b, motion, 1); put(b, motion + 4, 2); put(b, motion + 12, 10); put(b, motion + 20, 0x20);
  b[group + 4] = 2;
  put(b, group + 8, uint32_t(turn - group - 8)); put(b, group + 12, 0, 2); b[group + 15] = 12;
  put(b, group + 16, uint32_t(way - group - 16)); put(b, group + 20, 1, 2); b[group + 23] = 16;
  // rotation keys of 12 bits: angle, two axis parts, signs, step. The second: half of a half turn around the upward axis (y share 0.99976).
  b[turn + 5] = 10 >> 1;  // the step, bits 39 to 46
  uint64_t key = 0x800ull | 0ull << 12 | 0xFFFull << 24;
  for (int i = 0; i < 39; ++i) if (key >> i & 1) b[turn + size_t(47 + i) / 8] |= uint8_t(1 << ((47 + i) % 8));
  b[way + 6] = 10; put(b, way + 7 + 4, 0x5800, 2);  // half float 128
  return b;
}

int main() {
  namespace a = pes::anim;
  const auto clips = a::read_clips(archive());
  CHECK(clips.size() == 1 && clips[0].key == 0xABCD && clips[0].frames == 10 && clips[0].way.size() == 2 && clips[0].turn.size() == 2);
  CHECK((clips[0].way_at(10) == a::Point{0, 0, 1} && clips[0].way_at(2.5f) == a::Point{0, 0, 0.25f} && clips[0].way_at(99) == a::Point{0, 0, 1}));
  CHECK(std::fabs(clips[0].turn_at(10) - 90) < 0.1f && std::fabs(clips[0].turn_at(5) - 45) < 0.1f && clips[0].turn_at(0) == 0);
  const auto refused = [](size_t at, uint32_t value) {
    Buf b = archive();
    put(b, at, value);
    try { a::read_clips(b); } catch (const a::Error&) { return true; }
    return false;
  };
  CHECK(refused(4, 1000));            // more clips than bytes
  CHECK(refused(0x2C, 0x1000));       // clip longer than the file
  CHECK(refused(0x30 + 0x90, 5000));  // groups
  CHECK(refused(0x30 + 0x90 + 0x20 + 4, 1));  // no way

  const auto empty = [](std::string_view) { return Buf{}; };
  const a::MotionInfo none = a::read_motion_info(empty);
  CHECK(none.turns.of(7).empty() && none.turns.at(7).angle == -878 && none.turns.of(a::kNoClip).size() == 1 && none.ends.of(-1).empty() && none.touches.of(3650).size() == 34);
  const auto too_many = [](std::string_view name) { Buf b(name == "HitData" ? 7 * 108 : 0); return b; };  // seven touches of clip 17
  CHECK(a::read_motion_info(too_many).touches.of(17).size() == 5);
  const auto one_stand = [](std::string_view name) {  // clip 28: a right foot from frame 3 to 40, at the height it has
    Buf b(name == "PivotInfo" ? 8 : 0);
    if (!b.empty()) put(b, 0, 2 | 40 << 13 | 3 << 22 | 1 << 30), put(b, 4, 1);
    return b;
  };
  const a::Stand stand = a::read_motion_info(one_stand).stands.at(28);
  CHECK(stand.from == 3 && stand.to == 40 && stand.right && stand.as_shown && none.stands.of(28).empty());
  const auto cut = [](std::string_view name) { return Buf(name == "RotData" ? 9 : 0); };
  try { a::read_motion_info(cut); CHECK(false); } catch (const a::Error&) {}
  CHECK(a::match_frames(10, 1, 54) == 18 && a::match_frames(10, 0, 60) == 20 && a::match_frames(3, 1.07f, 54) == 5);
  CHECK(a::mirrored_part(1) == 4 && a::mirrored_part(18) == 14 && a::mirrored_part(40) == 40);

  Buf cells(4 * 18 * 2);
  put(cells, 4 * 19, 0x2000 | 5);
  const a::ClipChoices choices(cells);
  CHECK(choices.at(1, 1).clip == 4 && choices.at(1, 1).mirrored && choices.at(0, 0).clip == -1 && choices.at(2, 0).clip == -1 && choices.at(0, 18).clip == -1 && choices.at(1989, 2).clip == 2484);
  Buf dribbles(3 * 28);
  put(dribbles, 28, 1), put(dribbles, 56, 1);  // numbers 0, 1, 1
  const a::DribbleClips d(dribbles);
  CHECK(d.group(0, 0, false, 0).size() == 1 && d.group(0, 0, false, 1).size() == 1 && d.group(0, 0, true, 1).empty() && d.group(13, 0, false, 0).empty());  // the last record is not counted

  // A rig file with one mask: parts at 12, way to the masks at 28; a mask is a hash, its name and one share per part.
  Buf rig(32 + 12 + 16 + 15 * 4);
  put(rig, 12, 15), put(rig, 28, 32), put(rig, 32, 15), put(rig, 36, 1), put(rig, 40, 12);
  std::memcpy(&rig[48], "UBody", 5);
  for (size_t part = 0; part < 15; ++part) put(rig, 60 + 4 * part, std::bit_cast<uint32_t>(float(part) / 8));
  const a::Mask mask = a::read_mask(rig, "UBody");
  for (size_t part = 0; part < 15; ++part) CHECK(mask.parts[part] == float(part) / 8);
  const auto no_mask = [](const Buf& b, std::string_view name) {
    try { a::read_mask(b, name); } catch (const a::Error&) { return true; }
    return false;
  };
  CHECK(no_mask(rig, "UBod") && no_mask(rig, "UBodyLArm") && no_mask(Buf(rig.begin(), rig.end() - 1), "UBody"));
  put(rig, 12, 14);
  CHECK(no_mask(rig, "UBody"));

  // Legs of 40 and 42 cm with knees a little bent: the foot comes to its place, a place out of reach only stretches the leg, and a pelvis turns over standing feet.
  a::Skeleton bones{};
  bones[0].at = {0, 1, 0}, bones[2].at = {0.1f, -0.05f, 0}, bones[5].at = {-0.1f, -0.05f, 0};
  for (const auto [bone, on] : {std::pair<size_t, int>{1, 0}, {2, 1}, {3, 2}, {4, 3}, {5, 1}, {6, 5}, {7, 6}}) bones[bone].on = on;
  for (const size_t shin : {3u, 6u}) bones[shin].at = {0, -0.4f, 0}, bones[shin + 1].at = {0, -0.42f, 0};
  a::Pose stands{};
  for (a::Rotation& turn : stands.turns) turn = {0, 0, 0, 1};
  for (const size_t thigh : {2u, 5u}) stands.turns[thigh] = {std::sin(-0.15f), 0, 0, std::cos(-0.15f)}, stands.turns[thigh + 1] = {std::sin(0.3f), 0, 0, std::cos(0.3f)};
  const auto apart = [](const a::Point& p, const a::Point& q) { return std::hypot(p.x - q.x, p.y - q.y, p.z - q.z); };
  const auto ankle = [&](const a::Pose& pose, bool left) { return a::foot_point(pose, bones, left, {}); };
  const a::Point before = ankle(stands, true), other = ankle(stands, false), hip = a::hip_of(stands, bones, true);
  for (const a::Point& off : {a::Point{0.05f, 0.1f, 0.1f}, a::Point{-0.08f, 0.05f, -0.1f}}) {
    const a::Point there{before.x + off.x, before.y + off.y, before.z + off.z};
    a::Pose led = stands;
    a::lead_foot(led, bones, true, there, {}, 1.0f);
    CHECK(apart(ankle(led, true), there) < 0.01f && apart(ankle(led, false), other) == 0);
    a::Pose none = stands;
    a::lead_foot(none, bones, true, there, {}, 0.0f);
    CHECK(apart(ankle(none, true), before) < 1e-6f);
  }
  a::Pose reaches = stands;
  a::lead_foot(reaches, bones, true, {hip.x, hip.y - 1.2f, hip.z + 0.9f}, {}, 1.0f);
  const a::Point end = ankle(reaches, true);
  CHECK(apart(end, hip) < 0.8201f && apart(end, hip) > 0.81f && std::fabs((end.z - hip.z) / (hip.y - end.y) - 0.75f) < 0.02f);
  a::Pose turned = stands;
  a::turn_pelvis(turned, bones, 0.3f);
  CHECK(apart(ankle(turned, true), before) < 0.01f && apart(ankle(turned, false), other) < 0.01f && apart(a::hip_of(turned, bones, true), hip) > 0.02f);

  // Arms that hang to the sides, elbows a little bent: a hand comes to its place without the other one, and parts turned by hand go the way their names say.
  for (const auto [bone, on] : {std::pair<size_t, int>{8, 0}, {9, 8}, {12, 9}, {13, 12}, {14, 13}, {15, 14}, {16, 9}, {17, 16}, {18, 17}, {19, 18}}) bones[bone].on = on;
  bones[8].at = {0, 0.1f, 0}, bones[9].at = {0, 0.2f, 0};
  for (const auto [collar, side] : {std::pair<size_t, float>{12, 1.0f}, {16, -1.0f}}) {
    bones[collar].at = {0.05f * side, 0.2f, 0}, bones[collar + 1].at = {0.12f * side, 0, 0}, bones[collar + 2].at = {0.28f * side, 0, 0}, bones[collar + 3].at = {0.26f * side, 0, 0};
    stands.turns[collar + 2] = {0, -side * std::sin(0.2f), 0, std::cos(0.2f)};
  }
  // The bones' own axes: along the trunk up, along an arm outwards, a quarter turn from those of the body.
  a::RestTurns rest{};
  rest[a::kBelly] = rest[a::kChest] = rest[a::kNeck] = rest[a::kHead] = {-0.5f, -0.5f, 0.5f, 0.5f};
  for (size_t bone = a::kLeftCollar; bone <= a::kLeftHand; ++bone) rest[bone] = {0.70710678f, 0, 0, 0.70710678f}, rest[bone + 4] = {0, -0.70710678f, -0.70710678f, 0};
  const auto joint = [&](const a::Pose& pose, size_t bone) { return a::joints_of(pose, bones)[bone].at; };
  for (const bool left : {true, false}) {
    const size_t mine = left ? a::kLeftHand : a::kRightHand, his = left ? a::kRightHand : a::kLeftHand;
    const a::Point from = joint(stands, mine);
    a::Pose led = stands;
    a::lead_hand(led, bones, left, {from.x * 0.8f, from.y + 0.15f, from.z + 0.1f}, 1.0f);
    CHECK(apart(joint(led, mine), {from.x * 0.8f, from.y + 0.15f, from.z + 0.1f}) < 0.01f && apart(joint(led, his), joint(stands, his)) == 0);
    a::lead_hand(led = stands, bones, left, {0, 0, 0}, 0.0f);
    CHECK(apart(joint(led, mine), from) < 1e-6f);
    // Bones that are drawn with a bent elbow go straight all the same when the ball is out of reach.
    a::Skeleton bent = bones;
    bent[mine - 1].at.z = -0.03f, bent[mine].at.z = 0.05f;
    a::lead_hand(led = stands, bent, left, {0, 0, 3}, 1.0f);
    const auto at = a::joints_of(led, bent);
    CHECK(std::fabs(apart(at[mine].at, at[mine - 2].at) - apart(at[mine].at, at[mine - 1].at) - apart(at[mine - 1].at, at[mine - 2].at)) < 1e-4f);

    const auto arm = [&](const a::Bends::Arm& bends) {
      a::Bends all;
      all.arms[left ? 0 : 1] = bends;
      const a::Pose pose = a::bent(stands, rest, all);
      CHECK(apart(joint(pose, his), joint(stands, his)) == 0);
      return std::pair{joint(pose, mine), apart(joint(pose, mine), joint(pose, mine - 2))};
    };
    const float long_way = apart(from, joint(stands, mine - 2));
    CHECK(arm({.ahead = 20}).first.z > from.z + 0.1f && arm({.up = 10}).first.y > from.y + 0.05f && std::fabs(arm({.ahead = 20}).second - long_way) < 1e-5f);
    CHECK(arm({.closed = 45}).second < long_way - 0.05f && std::fabs(arm({.closed = -90}).second - 0.54f) < 1e-5f);   // straight, and no farther
  }
  const a::Pose leans = a::bent(stands, rest, {.hips_back = 5, .belly_back = 15, .chest_back = 15});
  CHECK(joint(leans, a::kLeftHand).z < joint(stands, a::kLeftHand).z - 0.1f && apart(ankle(leans, true), before) < 1e-5f);

  // Every system has to calculate the same bits (WIN-1): 400 made-up postures through everything that bends a body. The number comes from the Mac; that the rules are
  // right is shown by the checks above and by bend_check.py, this one only shows that two builds agree.
  uint32_t dice = 1, bits = 2166136261u;
  const auto any = [&] { return static_cast<float>(static_cast<int32_t>((dice = dice * 1664525u + 1013904223u) >> 16) - 32768) / 32768.0f; };  // -1 to 1
  for (int n = 0; n < 400; ++n) {
    a::Pose pose = stands;
    for (a::Rotation& turn : pose.turns) {
      const a::Rotation by{0.3f * any(), 0.3f * any(), 0.3f * any(), 1};
      const float size = std::sqrt(by.x * by.x + by.y * by.y + by.z * by.z + 1);
      turn = a::after({by.x / size, by.y / size, by.z / size, 1 / size}, turn);
    }
    a::Bends all{.hips_back = 30 * any(), .belly_back = 30 * any(), .chest_back = 30 * any(), .neck_back = 30 * any(), .head_back = 30 * any(), .turned = 30 * any()};
    for (a::Bends::Arm& arm : all.arms) arm = {.ahead = 90 * any(), .up = 90 * any(), .turned = 90 * any(), .closed = 90 * any(), .hand = {.turned = 45 * any(), .ahead = 45 * any(), .up = 45 * any()}};
    pose = a::bent(pose, rest, all);
    a::lean(pose, bones, 40 * any()), a::turn_pelvis(pose, bones, 0.5f * any());
    for (const bool left : {true, false}) {
      const a::Point foot = ankle(pose, left), hand = joint(pose, left ? a::kLeftHand : a::kRightHand);
      a::lead_foot(pose, bones, left, {foot.x + 0.3f * any(), foot.y + 0.3f * any(), foot.z + 0.3f * any()}, {0.1f * any(), 0.1f * any(), 0.1f * any()}, 0.5f + 0.5f * any());
      a::lead_hand(pose, bones, left, {hand.x + 0.3f * any(), hand.y + 0.3f * any(), hand.z + 0.3f * any()}, 0.5f + 0.5f * any());
    }
    for (const a::Joint& at : a::joints_of(pose, bones))
      for (const float v : {at.at.x, at.at.y, at.at.z, at.turned.x, at.turned.y, at.turned.z, at.turned.w}) bits = (bits ^ std::bit_cast<uint32_t>(v)) * 16777619u;
  }
  std::printf("anim: bits of 400 postures %08x\n", bits);
  CHECK(bits == 0xc5615271u);

  CHECK(pes::strcode32("run_2_0") == 1914981404u && pes::strcode32("kick_long_4_0_inside_y0_000_punch") == 1649381241u);
  std::printf("anim: %d failures\n", failures);
  return failures != 0;
}
