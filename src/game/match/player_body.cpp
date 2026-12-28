#include "match/player_body.h"

#include <algorithm>
#include <cmath>
#include <span>

#include "anim/animation_data.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {

struct Weighted {
  int32_t clip = -1;
  float weight = 0;
};
using Mix = std::array<Weighted, 2>;

constexpr float kLookFade = 0.1f;         // seconds
constexpr float kMostTurn = 112.5f, kTurnStep = 3.0f;  // degrees; the second in a frame, whatever the rate
constexpr float kWaistPart = 0.3f;

template <typename Change>
Stance changed(const Stance& a, const Stance& b, const Change& change) {
  return {change(a.left_foot, b.left_foot), change(a.right_foot, b.right_foot), change(a.head, b.head), change(a.pelvis, b.pelvis),
          change(a.belly, b.belly), change(a.chest, b.chest), change(a.left_knee, b.left_knee), change(a.right_knee, b.right_knee),
          change(a.left_hand, b.left_hand), change(a.right_hand, b.right_hand)};
}
Stance operator+(const Stance& a, const Stance& b) { return changed(a, b, [](const Vec3& p, const Vec3& q) { return p + q; }); }
Stance operator*(float f, const Stance& s) { return changed(s, s, [f](const Vec3& p, const Vec3&) { return f * p; }); }

BodyStep operator+(const BodyStep& a, const BodyStep& b) {
  const auto sum = [](const anim::Rotation& p, const anim::Rotation& q) { return anim::Rotation{p.x + q.x, p.y + q.y, p.z + q.z, p.w + q.w}; };
  return {a.side + b.side, a.ahead + b.ahead, a.turn + b.turn,
          a.stance + b.stance,
          {anim::sum(a.spine.hips_at, b.spine.hips_at), sum(a.spine.hips, b.spine.hips), sum(a.spine.belly, b.spine.belly)}};
}
BodyStep operator*(float f, const BodyStep& s) {
  const auto part = [f](const anim::Rotation& r) { return anim::Rotation{f * r.x, f * r.y, f * r.z, f * r.w}; };
  const anim::Point& at = s.spine.hips_at;
  return {f * s.side, f * s.ahead, f * s.turn, f * s.stance,
          {{f * at.x, f * at.y, f * at.z}, part(s.spine.hips), part(s.spine.belly)}};
}
BodyStep mixed(const BodyStep& old, const BodyStep& fresh, float share) { return old + share * (fresh + -1.0f * old); }

float seconds(const anim::Clip& clip) { return static_cast<float>(clip.frames) / anim::kFramesPerSecond; }

// 0x141AEE840: the two neighbours of `pace` among the clips of the set.
Mix mix_of_run(const PlayingClip& run, const anim::AnimationData& animation) {
  const auto& parts = animation.blends.at(static_cast<size_t>(kRunBlend[static_cast<size_t>(run.run_set)]));
  size_t next = 0;
  while (next < parts.size() && parts[next].at <= run.pace) ++next;
  if (parts.empty()) return {};
  if (next == 0) return {{{parts.front().clip, 1.0f}, {}}};
  if (next == parts.size()) return {{{parts.back().clip, 1.0f}, {}}};
  const float share = (run.pace - parts[next - 1].at) / (parts[next].at - parts[next - 1].at);
  return {{{parts[next - 1].clip, 1.0f - share}, {parts[next].clip, share}}};
}

float length_of(const Mix& mix, const anim::AnimationData& animation) {
  float sum = 0;
  for (const Weighted& part : mix)
    if (part.weight > 0) sum += part.weight * seconds(animation.clips.at(static_cast<size_t>(part.clip)));
  return sum;
}

Stance stance_of(const anim::Stance& s, bool mirrored) {
  const auto place = [&](const anim::Point& p) { return Vec3{mirrored ? -p.x : p.x, p.y, p.z}; };
  return {place(mirrored ? s.right_foot : s.left_foot), place(mirrored ? s.left_foot : s.right_foot), place(s.head), place(s.pelvis), place(s.belly), place(s.chest),
          place(mirrored ? s.right_knee : s.left_knee), place(mirrored ? s.left_knee : s.right_knee),
          place(mirrored ? s.right_hand : s.left_hand), place(mirrored ? s.left_hand : s.right_hand)};
}

anim::Spine spine_of(const anim::Spine& s, bool mirrored) {
  if (!mirrored) return s;
  const auto other_side = [](const anim::Rotation& r) { return anim::Rotation{r.x, -r.y, -r.z, r.w}; };
  return {{-s.hips_at.x, s.hips_at.y, s.hips_at.z}, other_side(s.hips), other_side(s.belly)};
}

// How a clip moves its root between two times, `to` perhaps beyond its end; there it begins again.
BodyStep way_of_clip(const anim::Clip& clip, const anim::Skeleton& skeleton, float from, float to, bool mirrored) {
  const float length = seconds(clip);
  const auto difference = [&](float a, float b) {
    const anim::Point p = clip.way_at(a * anim::kFramesPerSecond), q = clip.way_at(b * anim::kFramesPerSecond);
    return BodyStep{q.x - p.x, q.z - p.z, clip.turn_at(b * anim::kFramesPerSecond) - clip.turn_at(a * anim::kFramesPerSecond), {}, {}};
  };
  BodyStep way = difference(from, std::min(to, length));
  if (to > length) {
    way = way + difference(0, to - length);
  }
  // The root's axes at `from` are the player's.
  const float yaw = clip.turn_at(from * anim::kFramesPerSecond) / kDegrees, c = std::cos(yaw), s = std::sin(yaw);
  way = {way.side * c - way.ahead * s, way.side * s + way.ahead * c, math::turn(0, way.turn), {}, {}};
  if (mirrored) way.side = -way.side, way.turn = -way.turn;
  const anim::Stance stance = clip.stance_at((to > length ? to - length : to) * anim::kFramesPerSecond, skeleton);
  way.stance = stance_of(stance, mirrored), way.spine = spine_of(stance.spine, mirrored);
  return way;
}

// Seconds of one stride: what a clip or run takes from its beginning to its end.
float stride(const PlayingClip& playing, const anim::AnimationData& animation) {
  if (playing.run_set == RunSet::none) return seconds(animation.clips.at(static_cast<size_t>(playing.clip))) / playing.speed;
  return length_of(mix_of_run(playing, animation), animation);
}

// Plays one frame of a clip or run and moves its time on, by `share` of its stride.
BodyStep play(PlayingClip& playing, float share, const anim::AnimationData& animation) {
  const bool run = playing.run_set != RunSet::none;
  const Mix mix = run ? mix_of_run(playing, animation) : Mix{{{playing.clip, 1.0f}, {}}};
  const float length = run ? 1.0f : seconds(animation.clips.at(static_cast<size_t>(playing.clip)));
  const float from = playing.time, to = from + share * length;
  playing.time = to >= length ? to - length : to;
  BodyStep sum = 0.0f * BodyStep{};
  for (const Weighted& part : mix) {
    if (part.weight <= 0) continue;
    const anim::Clip& clip = animation.clips.at(static_cast<size_t>(part.clip));
    const float scale = run ? seconds(clip) : 1.0f;
    sum = sum + part.weight * way_of_clip(clip, animation.skeleton, from * scale, to * scale, playing.mirrored);
  }
  return sum;
}

float share_of(const Fade& fade, float rate) {
  const float frames = fade.seconds * rate, age = static_cast<float>(fade.age);
  return age >= frames ? 1.0f : age / frames;
}

// The stride of the newest clip. In step with the one before it goes over from that one's stride, a frame behind the fade.
float shared_stride(const PlayerBody& body, const anim::AnimationData& animation, float rate) {
  const float own = stride(body.now, animation);
  if (!body.now.in_step || body.before.clip < 0) return own;
  return body.old_stride + (own - body.old_stride) * share_of(body.now.fade, rate);
}

// 0x141EB1BF0, 0x141EB3BD0: the step of this frame, `own` being that of the clips. Not included: what the push of another body adds to a slide.
Vec3 glide(PlayerBody::Glide& g, const Vec3& own, float rate) {
  if (g.frame < g.frames) {
    const float at = g.frames == 1 ? 1.0f : 2.0f * static_cast<float>(g.frame) / static_cast<float>(g.frames - 1);
    ++g.frame;
    g.settling = g.settle;
    return g.now = (at < 1.0f ? g.first + at * (g.middle - g.first) : g.middle + (at - 1.0f) * (g.last - g.middle)) + g.extra;
  }
  if (g.slide > 0) {
    --g.slide;
    return g.now = g.drag * g.now;
  }
  if (g.settling > 0) return own + static_cast<float>(--g.settling) / static_cast<float>(g.settle) * (g.now - own);
  if (g.most_change > 0) {
    const float most = per_frame(g.most_change, rate);
    const Vec3 change = own - g.now;
    if (std::fabs(change.x) >= most || std::fabs(change.z) >= most) return g.now = g.now + Vec3{std::clamp(change.x, -most, most), 0, std::clamp(change.z, -most, most)};
    g.most_change = 0;
  }
  return own;
}

anim::Rotation around(float x, float y, float z, float degrees) {
  const float half = 0.5f * degrees / kDegrees, s = std::sin(half);
  return {x * s, y * s, z * s, std::cos(half)};
}

// HumanLookAtIk of the waist, 0x141B2AE20: he follows a place with his upper body, faster when it is far off, and the waist takes a part of the turn. `to`: the
// place seen from his own and his facing. The other parts turn chest, shoulders and pelvis, which no rule reads.
void turn_to_see(PlayerBody::Look& look, anim::Spine& spine, const anim::Skeleton& skeleton, const Vec3& to, bool on, float rate) {
  if (on && look.share <= 0) look.turn = 0;
  const float change = 1.0f / (kLookFade * rate);
  look.share = std::clamp(look.share + (on ? change : -change), 0.0f, 1.0f);
  if (look.share <= 0) return;
  const float off = std::clamp(anim::waist_turn_to(spine, skeleton, {to.x, to.y, to.z}), -kMostTurn, kMostTurn) - look.turn;
  const float eagerness = std::clamp(square(off / 90.0f), 0.5f, 1.0f);
  look.turn += std::clamp(eagerness * off * 0.1f, -kTurnStep, kTurnStep);
  spine.belly = anim::after(around(0, 1, 0, kWaistPart * look.turn * look.share), spine.belly);
}

}  // namespace

// 0x141EB39A0, 0x141EB30C0: the steps go evenly from the first to a middle one and on to the last. The middle one lies between them where it brings
// him nearest to the goal, and what is still missing is spread over all steps.
PlayerBody::Glide start_glide(const BodyOrder::Glide& order, const Vec3& from) {
  const float n = static_cast<float>(order.frames);
  const Vec3 change = order.first - order.last, way = order.to - from, even = 0.5f * n * (order.first + order.last);
  const float square = change.x * change.x + change.z * change.z;
  const float middle = square == 0 ? 0.5f : std::clamp(((way.x - even.x) * change.x + (way.z - even.z) * change.z) / n / square + 0.5f, 0.25f, 0.75f);
  const Vec3 reached = even + (middle - 0.5f) * (n - 1.0f) * 0.5f * change;
  return {.first = order.first, .middle = order.last + middle * change, .last = order.last, .extra = 1.0f / n * (way - reached), .now = {}, .frames = order.frames,
          .slide = order.slide, .settle = order.settle, .drag = order.drag, .most_change = order.most_change};
}

void start_clip(PlayerBody& body, const ClipStart& start, float pace, const Performer& performer) {
  const anim::AnimationData& animation = performer.animation;
  body.now.pace = pace;
  const float old_stride = body.now.clip < 0 ? 1.0f : shared_stride(body, animation, performer.rate);
  PlayingClip next{.clip = start.clip, .run_set = start.run_set, .mirrored = start.mirrored, .time = start.run_set == RunSet::none ? start.from : start.run_phase,
                   .speed = start.speed, .fade = {start.fade, 0}};
  if (start.start >= 2 && body.now.clip >= 0) {  // 0x141B10B20: it goes on where the stride is, half a stride on when left and right change places
    const PlayingClip& old = body.now;
    const float old_length = old.run_set == RunSet::none ? seconds(animation.clips.at(static_cast<size_t>(old.clip))) : 1.0f;
    const float length = next.run_set == RunSet::none ? seconds(animation.clips.at(static_cast<size_t>(next.clip))) : 1.0f;
    const float phase = old.time / old_length + 1.0f / (performer.rate * old_stride) + (old.mirrored != next.mirrored ? 0.5f : 0.0f);
    next.time = std::fmod(phase * length + next.time, length);
    next.in_step = true;
  }
  if (body.before.clip >= 0) {
    if (body.left_count == static_cast<int32_t>(body.left.size())) std::shift_left(body.left.begin(), body.left.end(), 1), --body.left_count;
    body.left[static_cast<size_t>(body.left_count++)] = {body.before.fade, body.before.step};
  }
  body.before = body.now;
  body.old_stride = old_stride;
  body.now = next;
}

BodyStep play_clips(PlayerBody& body, float pace, const Performer& performer) {
  if (body.now.clip < 0) return {};
  const anim::AnimationData& animation = performer.animation;
  const float rate = performer.rate;
  body.now.pace = pace;
  const float on = 1.0f / (rate * shared_stride(body, animation, rate));
  if (body.now.fade.age == 0) {  // a new clip begins to move him in its second frame
    PlayingClip still = body.now;
    const BodyStep first = play(still, 0, animation);
    body.now.step = {.stance = first.stance, .spine = first.spine};
  } else {
    body.now.step = play(body.now, on, animation);
  }
  ++body.now.fade.age;
  const float share = share_of(body.now.fade, rate);
  if (share >= 1.0f || body.before.clip < 0) {
    body.before = {};
    body.left_count = 0;
    return body.now.step;
  }
  body.before.step = play(body.before, body.now.in_step ? on : 1.0f / (rate * body.old_stride), animation);
  ++body.before.fade.age;
  BodyStep under = body.left.front().step;
  for (LeftClip& left : std::span(body.left).first(static_cast<size_t>(body.left_count))) under = &left == body.left.data() ? left.step : mixed(under, left.step, share_of({left.fade.seconds, ++left.fade.age}, rate));
  if (body.left_count == 0 || share_of(body.before.fade, rate) >= 1.0f) {
    body.left_count = 0;
    under = body.before.step;
  } else {
    under = mixed(under, body.before.step, share_of(body.before.fade, rate));
  }
  return mixed(under, body.now.step, share);
}

Vec3 step_of_clip(const PlayerBody& body, const Performer& performer) {
  if (body.now.clip < 0) return {};
  PlayingClip clip = body.now;
  const BodyStep step = play(clip, 1.0f / (performer.rate * shared_stride(body, performer.animation, performer.rate)), performer.animation);
  return {step.side, 0, step.ahead};
}

void move_body(PlayerBody& body, PlayerMovement& motion, const BodyOrder& asked, bool steers, const Performer& performer) {
  const auto turn_to = [&](float from, float to, int32_t frames, bool long_way) {
    float turn = math::turn(math::wrapped_degrees(from), math::wrapped_degrees(to));
    if (long_way) turn += turn < 0 ? 360.0f : -360.0f;
    body.spin_from = from;
    body.spin_turn = turn;
    body.spin_frames = frames;
    body.spin_frame = 0;
  };
  if (asked.ends_spin) body.spin_frames = 0;
  if (asked.facing) turn_to(motion.facing, *asked.facing, 1, false);
  // Both in one frame, a new step in the middle of a turn: the new turn starts where the old one was led to.
  if (asked.spin) turn_to(asked.facing.value_or(motion.facing), asked.spin->to, asked.spin->frames, asked.spin->long_way);
  if (steers && motion.memory.steer != 0) turn_to(motion.facing, motion.facing + motion.memory.turn_scale * motion.memory.steer / performer.rate, 1, false);
  if (asked.ends_glide) body.glide = {};
  if (asked.glide) body.glide = start_glide(*asked.glide, motion.position);
  if (asked.clip_speed) body.now.speed = *asked.clip_speed;
  if (asked.clip) start_clip(body, *asked.clip, motion.memory.pace, performer);

  const BodyStep way = play_clips(body, motion.memory.pace, performer);
  const float facing = motion.facing / kDegrees, c = std::cos(facing), s = std::sin(facing);
  const float size = std::clamp(performer.body, 0.9167f, 1.0833f);
  const Vec3 clips = glide(body.glide, {size * (way.side * c + way.ahead * s), 0, size * (way.ahead * c - way.side * s)}, performer.rate);
  const Vec3 step = asked.step.value_or(clips);
  body.pelvis_before = motion.position + math::turned(body.stance.pelvis, motion.facing);
  motion.position_before = motion.position;
  motion.position = {motion.position.x + step.x, motion.position.y, motion.position.z + step.z};
  body.step = (body.step + 1) % static_cast<int32_t>(body.steps.size());
  body.steps[static_cast<size_t>(body.step)] = step;
  if (body.spin_frame < body.spin_frames) {  // 0x141EB1A50
    ++body.spin_frame;
    motion.facing = math::wrapped_degrees(body.spin_from + static_cast<float>(body.spin_frame) * body.spin_turn / static_cast<float>(body.spin_frames));
  } else {
    motion.facing = math::wrapped_degrees(motion.facing + way.turn);
  }
  motion.spins = body.spin_frame < body.spin_frames;
  body.stance = performer.body * way.stance;

  anim::Spine spine = way.spine;
  spine.belly = anim::after(around(0, 0, 1, motion.lean[1]), spine.belly);  // HumanSlantIk, 0x141B29550; the other angle leans pelvis and legs
  if (asked.turns_to_see) body.look.at = *asked.turns_to_see;
  turn_to_see(body.look, spine, performer.animation.skeleton, 1.0f / size * math::turned(body.look.at - motion.position, -motion.facing), asked.turns_to_see.has_value(), performer.rate);
  body.capsule = trunk_at(anim::belly_of(spine, performer.animation.skeleton), performer.body, motion.position, motion.facing);
  motion.body_facing = body.trunk;
  body.trunk = math::wrapped_degrees(motion.facing + anim::trunk_way(spine));
}

float length_in_seconds(const PlayerBody& body, const Performer& performer) { return body.now.clip < 0 ? 0 : seconds(performer.animation.clips.at(static_cast<size_t>(body.now.clip))); }

float seconds_played(const PlayerBody& body, int32_t clip, const Performer& performer) {
  if (clip < 0 || body.now.clip < 0) return 0;
  if (body.now.run_set == RunSet::none) return body.now.clip == clip ? body.now.time : 0;
  for (const Weighted& part : mix_of_run(body.now, performer.animation))
    if (part.weight > 0 && part.clip == clip) return body.now.time * seconds(performer.animation.clips.at(static_cast<size_t>(clip)));
  return 0;
}

int32_t frames_played(const PlayerBody& body, int32_t clip, const Performer& performer) { return static_cast<int32_t>(performer.rate * seconds_played(body, clip, performer) + 0.5f); }

bool crossfades(const PlayerBody& body, const Performer& performer) {
  return body.now.clip >= 0 && body.before.clip >= 0 && share_of(body.now.fade, performer.rate) < 1.0f;
}

Vec3 mean_step(const PlayerBody& body, int32_t frames) {
  const int32_t kept = static_cast<int32_t>(body.steps.size());
  Vec3 sum;
  for (int32_t i = 0; i < frames; ++i) sum = sum + body.steps[static_cast<size_t>((body.step + kept - i) % kept)];
  return 1.0f / static_cast<float>(frames) * sum;
}

}  // namespace pes::match
