#include "formats/anim/motion_info.h"

#include <bit>
#include <cmath>

#include "formats/anim/bytes.h"
#include "formats/anim/shoulder_rests.h"

namespace pes::anim {
namespace {

using Record = std::span<const uint8_t>;
float real(Record r, size_t at) { return std::bit_cast<float>(u32(r, at)); }
int bits(Record r, size_t bit, int count) { return static_cast<int>(bit_field(r, bit, count)); }

ClipEnd clip_end(Record r) {
  return {bits(r, 42, 10), {real(r, 12), 0, real(r, 8)}, {real(r, 20), 0, real(r, 24)}, bits(r, 32, 10) - 360, bits(r, 53, 1) != 0, bits(r, 31, 1) != 0};
}
Touch touch(Record r) {
  Touch t{bits(r, 13, 8), static_cast<uint8_t>(bits(r, 27, 5) + 1), bits(r, 32, 5), bits(r, 21, 6), {real(r, 16), real(r, 20), real(r, 12)}, {real(r, 44), real(r, 40), real(r, 36)},
          {real(r, 48), 0, real(r, 56)}, {real(r, 60), 0, real(r, 64)}, real(r, 68), {}, {real(r, 88), real(r, 92), real(r, 84)}};
  constexpr std::array<size_t, 6> kMargins{8, 52, 76, 96, 72, 80};
  for (size_t i = 0; i < kMargins.size(); ++i) t.margins[i] = std::fabs(real(r, kMargins[i]));
  return t;
}
SubTouch sub_touch(Record r) {
  return {bits(r, 11, 4) + 1, static_cast<uint8_t>(bits(r, 15, 1)), {real(r, 20), real(r, 4), real(r, 12)}, {real(r, 8), 0, real(r, 16)}};
}
Danger danger(Record r) { return {bits(r, 19, 4), bits(r, 13, 6) + 8}; }
OwnForm own_form(Record r) { return {bits(r, 12, 1) != 0, bits(r, 13, 1) != 0, bits(r, 14, 1) != 0, bits(r, 15, 1) != 0}; }
Jump jump(Record r) { return {bits(r, 21, 8), static_cast<uint8_t>(bits(r, 13, 8) + 2)}; }
Cancel cancel(Record r) { return {bits(r, 13, 10), {real(r, 8), 0, real(r, 4)}}; }
Hold hold(Record r) { return {bits(r, 21, 6), bits(r, 13, 8) + 4, static_cast<uint8_t>(bits(r, 27, 4) + 8), {real(r, 12), real(r, 8), real(r, 4)}}; }
BodyTurn body_turn(Record r) { return {bits(r, 13, 11) - 878, bits(r, 42, 10) - 517, bits(r, 32, 10) + 1}; }
Step step(Record r) { return {bits(r, 13, 9), static_cast<uint8_t>(bits(r, 22, 2))}; }
Follow follow(Record r) { return {bits(r, 13, 9), static_cast<uint8_t>(bits(r, 22, 4))}; }
Pivot pivot(Record r) { return {bits(r, 19, 5), bits(r, 12, 7) + 1, bits(r, 24, 5), bits(r, 29, 1) != 0, bits(r, 30, 1) != 0, {real(r, 8), real(r, 4), real(r, 12)}}; }
Stand stand(Record r) { return {bits(r, 22, 8), bits(r, 13, 9), bits(r, 30, 1) != 0, bits(r, 32, 1) != 0}; }
BallWay ball_way(Record r) { return {real(r, 4), real(r, 12), real(r, 16), real(r, 8)}; }

template <typename T>
std::vector<std::vector<T>> by_clip(const std::vector<uint8_t>& file, size_t size, int clip_bits, int base, size_t limit, T (*read)(Record)) {
  if (file.size() % size != 0) throw Error("motion table: size is no multiple of the record's");
  std::vector<std::vector<T>> clips(kNoClip + 1);
  for (size_t at = 0; at < file.size(); at += size) {
    const Record r = Record(file).subspan(at, size);
    const size_t clip = static_cast<size_t>(bits(r, 0, clip_bits) + base);
    if (clip >= kNoClip) throw Error("motion table: clip number out of range");
    if (clips[clip].size() < limit) clips[clip].push_back(read(r));
  }
  clips[kNoClip] = {T{}};
  return clips;
}

template <size_t N>
void rest_on_shoulder(std::vector<Touch>& touches, const std::array<Rest, N>& rests) {
  constexpr uint8_t kShoulder = 8;
  touches.resize(N);
  for (size_t i = 0; i < N; ++i) touches[i].frame = rests[i].frame, touches[i].ball = rests[i].ball, touches[i].part = kShoulder;
}

// Four clips whose records the executable replaces (0x1406B1930).
std::vector<std::vector<Pivot>> with_own_pivots(std::vector<std::vector<Pivot>> clips) {
  clips[2100] = {{8, 17, 10, false, true, {36.87409f, 11.71774f, 9.798225f}}};
  clips[2114] = {{9, 15, 12, false, true, {22.36837f, 10.06676f, 7.381887f}}};
  clips[2123] = {{12, 20, 16, false, true, {25.3126f, 12.48204f, 11.03081f}}};
  clips[2124] = {{4, 12, 8, false, true, {10.371f, 13.84647f, 0.7736325f}}};
  return clips;
}

}  // namespace

uint8_t mirrored_part(uint8_t part) {
  constexpr std::array<uint8_t, 19> kOther{0, 4, 5, 6, 1, 2, 3, 7, 8, 9, 10, 15, 16, 17, 18, 11, 12, 13, 14};
  return part < kOther.size() ? kOther[part] : part;
}

MotionInfo read_motion_info(const std::function<std::vector<uint8_t>(std::string_view)>& file) {
  // Record size, bits of the clip number, its base and the records per clip are the game's (0x1425DC370 and the unpackers).
  auto touches = by_clip(file("HitData"), 108, 13, 17, 5, touch);
  rest_on_shoulder(touches[kRunningRestClip], kRunningRest);
  rest_on_shoulder(touches[kStandingRestClip], kStandingRest);
  return {by_clip(file("Animation"), 36, 13, 0, 1, clip_end),  touches,
          by_clip(file("SubHitData"), 32, 11, 97, 6, sub_touch), by_clip(file("HoldData"), 16, 13, 99, 3, hold),
          by_clip(file("JumpData"), 4, 13, 17, 2, jump),
          by_clip(file("DangerData"), 4, 13, 79, 1, danger),
          by_clip(file("PersonalizedData"), 4, 12, 588, 2, own_form),
          by_clip(file("CancelData"), 12, 13, 0, 5, cancel),   by_clip(file("RotData"), 8, 13, 0, 3, body_turn),
          by_clip(file("FootType"), 4, 13, 16, 20, step),        by_clip(file("DemoConnectData"), 4, 13, 85, 4, follow),
          by_clip(file("BallData"), 20, 13, 0, 1, ball_way),    with_own_pivots(by_clip(file("PivothitInfo"), 16, 12, 523, 1, pivot)),
          by_clip(file("PivotInfo"), 8, 13, 26, 10, stand)};
}

}  // namespace pes::anim
