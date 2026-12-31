#include "match/player_body.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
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
constexpr float kWaistPart = 0.3f, kPelvisPart = 0.25f, kChestPart = 0.25f, kCollarPart = -0.4f;

BodyStep mixed(const BodyStep& old, const BodyStep& fresh, float share) {
  const auto between = [share](float a, float b) { return a + share * (b - a); };
  return {between(old.side, fresh.side), between(old.ahead, fresh.ahead), between(old.turn, fresh.turn), anim::mixed(old.pose, fresh.pose, share)};
}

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

// For a body of normal size, seen from the root.
Stance places_of(const anim::Pose& pose, const anim::Skeleton& skeleton) {
  const anim::Stance s = anim::stance_of(pose, skeleton);
  const auto place = [](const anim::Point& p) { return Vec3{p.x, p.y, p.z}; };
  return {place(s.left_foot), place(s.right_foot), place(s.head), place(s.pelvis), place(s.belly), place(s.chest), place(s.left_knee), place(s.right_knee),
          place(s.left_hand), place(s.right_hand), place(s.left_heel), place(s.left_toes), place(s.right_heel), place(s.right_toes)};
}

Stance operator*(float f, const Stance& s) {
  return {f * s.left_foot, f * s.right_foot, f * s.head, f * s.pelvis, f * s.belly, f * s.chest, f * s.left_knee, f * s.right_knee, f * s.left_hand, f * s.right_hand,
          f * s.left_heel, f * s.left_toes, f * s.right_heel, f * s.right_toes};
}

// How a clip moves its root between two times, `to` perhaps beyond its end; there it begins again.
BodyStep way_of_clip(const anim::Clip& clip, float from, float to, bool mirrored) {
  const float length = seconds(clip);
  const auto difference = [&](float a, float b) {
    const anim::Point p = clip.way_at(a * anim::kFramesPerSecond), q = clip.way_at(b * anim::kFramesPerSecond);
    return BodyStep{q.x - p.x, q.z - p.z, clip.turn_at(b * anim::kFramesPerSecond) - clip.turn_at(a * anim::kFramesPerSecond), {}};
  };
  BodyStep way = difference(from, std::min(to, length));
  if (to > length) {
    const BodyStep more = difference(0, to - length);
    way.side += more.side, way.ahead += more.ahead, way.turn += more.turn;
  }
  // The root's axes at `from` are the player's.
  const float yaw = clip.turn_at(from * anim::kFramesPerSecond) / kDegrees, c = std::cos(yaw), s = std::sin(yaw);
  way = {way.side * c - way.ahead * s, way.side * s + way.ahead * c, math::turn(0, way.turn), clip.pose_at((to > length ? to - length : to) * anim::kFramesPerSecond)};
  if (mirrored) way.side = -way.side, way.turn = -way.turn, way.pose = anim::other_side(way.pose);
  return way;
}

// Seconds of one stride: what a clip or run takes from its beginning to its end.
float stride(const PlayingClip& playing, const anim::AnimationData& animation) {
  if (playing.run_set == RunSet::none) return seconds(animation.clips.at(static_cast<size_t>(playing.clip))) / playing.speed;
  return length_of(mix_of_run(playing, animation), animation);
}

// Plays one frame of a clip or run and moves its time on, by `share` of its stride; without one a clip goes on at its own speed.
BodyStep play(PlayingClip& playing, std::optional<float> share, const anim::AnimationData& animation, float rate) {
  const bool run = playing.run_set != RunSet::none;
  const Mix mix = run ? mix_of_run(playing, animation) : Mix{{{playing.clip, 1.0f}, {}}};
  const float length = run ? 1.0f : seconds(animation.clips.at(static_cast<size_t>(playing.clip))) * PlayingClip::kTicks;
  const float from = playing.time, to = from + (share ? *share * length : 1.0f / rate * PlayingClip::kTicks * playing.speed);
  const float seconds_before = playing.seconds();
  playing.time = to >= length ? to - length : to;
  playing.went_on = playing.seconds() - seconds_before;
  BodyStep way;
  for (const Weighted& part : mix) {   // their weights add up to 1
    if (part.weight <= 0) continue;
    const anim::Clip& clip = animation.clips.at(static_cast<size_t>(part.clip));
    const float scale = run ? seconds(clip) : 1.0f / PlayingClip::kTicks;
    const BodyStep one = way_of_clip(clip, from * scale, to * scale, playing.mirrored);
    way = part.weight >= 1.0f || &part == mix.data() ? one : mixed(way, one, part.weight);
  }
  return way;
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
  g.frame = g.frames = 0;   // its last step was in an earlier frame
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
// place seen from his own and his facing. Pelvis and chest take a part each and the collars
// turn back; his feet stay where they are.
void turn_to_see(PlayerBody::Look& look, anim::Pose& pose, const anim::Skeleton& skeleton, const Vec3& to, bool on, float rate) {
  if (on && look.share <= 0) look.turn = 0;
  const float change = 1.0f / (kLookFade * rate);
  look.share = std::clamp(look.share + (on ? change : -change), 0.0f, 1.0f);
  if (look.share <= 0) return;
  const float off = std::clamp(anim::waist_turn_to(pose, skeleton, {to.x, to.y, to.z}), -kMostTurn, kMostTurn) - look.turn;
  const float eagerness = std::clamp(square(off / 90.0f), 0.5f, 1.0f);
  look.turn += std::clamp(eagerness * off * 0.1f, -kTurnStep, kTurnStep);
  anim::Pose turned = pose;
  const auto turn = [&](size_t bone, float part) { turned.turns[bone] = anim::after(around(0, 1, 0, part * look.turn), turned.turns[bone]); };
  anim::turn_pelvis(turned, skeleton, kPelvisPart * look.turn / kDegrees);
  turn(anim::kBelly, kWaistPart), turn(anim::kChest, kChestPart), turn(anim::kLeftCollar, kCollarPart), turn(anim::kRightCollar, kCollarPart);
  pose = anim::mixed(pose, turned, look.share);
}

anim::Mask covered_by(const PlayerBody::Arms& arms, const anim::AnimationData& animation) {
  using Arms = PlayerBody::Arms;
  const auto& masks = animation.masks;
  return arms.covers == Arms::upper_body ? masks.upper_body : arms.covers == Arms::only_arms ? masks.arms : arms.mirrored ? masks.left_arm : masks.right_arm;
}

// The parts of his body, a bit each, that show nothing but the clip of his arms.
int32_t wholly_covered(const PlayerBody::Arms& arms, const anim::AnimationData& animation) {
  int32_t parts = 0;
  if (arms.clip < 0 || arms.share <= 0.99f) return parts;
  const anim::Mask mask = covered_by(arms, animation);
  for (size_t i = 0; i < mask.parts.size(); ++i) parts |= (mask.parts[i] > 0.99f ? 1 : 0) << i;
  return parts;
}

anim::Pose with_parts_of(const anim::Pose& pose, const anim::Pose& other, int32_t parts, float share) {
  anim::Mask mask;
  for (size_t i = 0; i < mask.parts.size(); ++i) mask.parts[i] = static_cast<float>(parts >> i & 1);
  return anim::laid_over(pose, other, mask, share);
}

// Lays the clip of his arms over another one.
void lay_arms(const PlayerBody::Arms& arms, anim::Pose& pose, const Performer& performer) {
  if (arms.clip < 0) return;
  anim::Pose clip = performer.animation.clips.at(static_cast<size_t>(arms.clip)).pose_at(arms.time * anim::kFramesPerSecond);
  if (arms.mirrored) clip = anim::other_side(clip);
  pose = anim::laid_over(pose, clip, covered_by(arms, performer.animation), arms.share);
}

void go_on(PlayerBody::Arms& arms, float rate) {
  if (arms.clip < 0) return;
  arms.time += 1.0f / rate;
  arms.share = arms.change > 0 ? std::min(arms.time * arms.change, 1.0f) : arms.share + arms.change / rate;
  if (arms.share <= 0) arms = {};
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

Vec3 way_on_glide(PlayerBody::Glide g, int32_t frames) {
  Vec3 way;
  while (frames-- > 0 && g.frame < g.frames) way = way + glide(g, {}, 0);
  return way;
}

// 0x1406E72A0, 0x1406E7830
Vec3 way_to_leave(const ClipStart& clip, const Performer& performer) {
  if (clip.clip < 0 || clip.clip >= anim::kNoClip) return {};
  const auto cancels = performer.animation.info.cancels.of(clip.clip);
  const anim::Point& way = cancels.empty() ? performer.animation.info.ends.at(clip.clip).way_at_blend_out : cancels.front().way;
  const float size = std::clamp(performer.body, 0.9166f, 1.0833f);
  return {way.x * 0.01f * (clip.mirrored ? -1.0f : 1.0f) * size, way.y * 0.01f * size, way.z * 0.01f * size};
}

// The older clip's last step stays under the newer ones.
void leave(PlayerBody& body) {
  if (body.left_count == static_cast<int32_t>(body.left.size())) std::shift_left(body.left.begin(), body.left.end(), 1), --body.left_count;
  body.left[static_cast<size_t>(body.left_count++)] = {body.before.fade, body.before.step};
}

void start_clip(PlayerBody& body, const ClipStart& start, float pace, const Performer& performer) {
  const anim::AnimationData& animation = performer.animation;
  body.now.pace = pace;
  const float old_stride = body.now.clip < 0 ? 1.0f : shared_stride(body, animation, performer.rate);
  PlayingClip next{.clip = start.clip, .run_set = start.run_set, .mirrored = start.mirrored, .time = start.run_set == RunSet::none ? start.from * PlayingClip::kTicks : start.run_phase,
                   .speed = start.speed, .fade = {start.fade, 0}};
  if (start.start >= 2 && body.now.clip >= 0) {  // 0x141B10B20: it goes on where the stride is, half a stride on when left and right change places
    const PlayingClip& old = body.now;
    const auto length_of_one = [&](const PlayingClip& c) { return c.run_set == RunSet::none ? seconds(animation.clips.at(static_cast<size_t>(c.clip))) * PlayingClip::kTicks : 1.0f; };
    const float old_length = length_of_one(old), length = length_of_one(next);
    const float phase = old.time / old_length + 1.0f / (performer.rate * old_stride) + (old.mirrored != next.mirrored ? 0.5f : 0.0f);
    next.time = std::fmod(phase * length + next.time, length);
    next.in_step = true;
  }
  if (body.before.clip >= 0) leave(body);
  // 0x1423B56A0. shortcut: one older fade for all of them, and the hips' one when the clip fades out later. Two kinds of arm clips within one fade would need a fade a part.
  const int32_t covered = wholly_covered(body.arms, animation);
  if (covered != 0 && body.kept.parts == 0) body.kept.fade = body.now.fade;
  body.kept.parts = covered;
  body.before = body.now;
  body.old_stride = old_stride;
  body.now = next;
}

// Brings his wrists to where the order has them. 0x1406FA930, 0x1406FB0A0, 0x1406FB020
void show_hands(std::array<LimbLead, 2>& hands, anim::Pose& pose, const std::optional<HandsOrder>& order, const PlayerMovement& motion, const Vec3& place, const Performer& performer) {
  const anim::Skeleton skeleton = performer.skeleton();
  for (size_t i = 0; i < hands.size(); ++i) {
    LimbLead& hand = hands[i];
    if (order && order->leads[i]) {
      if (!hand.leads()) hand.begin(order->fade, performer.rate);
      hand.target = order->targets[i], hand.weight = order->weights[i];
    } else if (order && hand.leads()) {
      hand.end(order->fade, performer.rate);
    }
    if (const float share = hand.next_share(); share > 0) {
      const Vec3 target = 1.0f / performer.body * math::turned(hand.target - place, -motion.facing);
      anim::lead_hand(pose, skeleton, i == 0, {target.x, target.y, target.z}, share);
    }
  }
}

BodyStep play_clips(PlayerBody& body, float pace, const Performer& performer) {
  if (body.now.clip < 0) return {};
  const anim::AnimationData& animation = performer.animation;
  const float rate = performer.rate;
  body.now.pace = pace;
  // What a clip or run goes on by. A clip that keeps step with nobody counts in its own speed.
  const auto on = [&](const PlayingClip& playing, float strides) -> std::optional<float> {
    if (playing.run_set == RunSet::none && strides == stride(playing, animation)) return {};
    return 1.0f / (rate * strides);
  };
  const float strides = shared_stride(body, animation, rate);
  const std::optional<float> next = on(body.now, strides);
  if (body.now.fade.age == 0) {  // a new clip begins to move him in its second frame
    PlayingClip still = body.now;
    const BodyStep first = play(still, 0, animation, rate);
    body.now.step = {.pose = first.pose};
  } else {
    body.now.step = play(body.now, next, animation, rate);
  }
  lay_arms(body.arms, body.now.step.pose, performer);  // over each clip that goes on, before they are mixed: what is left of older ones stays as it was
  ++body.now.fade.age;
  if (body.kept.parts != 0) ++body.kept.fade.age;
  const float share = share_of(body.now.fade, rate);
  if (body.before.clip < 0 || !crossfades(body, performer)) {
    body.before = {};
    body.left_count = 0;
    body.kept = {};
    return body.now.step;
  }
  body.before.step = play(body.before, body.now.in_step ? std::optional(1.0f / (rate * strides)) : on(body.before, body.old_stride), animation, rate);
  lay_arms(body.arms, body.before.step.pose, performer);
  ++body.before.fade.age;
  BodyStep under = body.left.front().step;
  for (LeftClip& left : std::span(body.left).first(static_cast<size_t>(body.left_count))) under = &left == body.left.data() ? left.step : mixed(under, left.step, share_of({left.fade.seconds, ++left.fade.age}, rate));
  if (body.left_count == 0 || share_of(body.before.fade, rate) >= 1.0f) {
    body.left_count = 0;
    under = body.before.step;
  } else {
    under = mixed(under, body.before.step, share_of(body.before.fade, rate));
  }
  BodyStep step = mixed(under, body.now.step, share);
  if (body.kept.parts != 0) step.pose = with_parts_of(step.pose, with_parts_of(under.pose, body.now.step.pose, body.kept.parts, share_of(body.kept.fade, rate)), body.kept.parts, 1.0f);
  return step;
}

Vec3 step_of_clip(const PlayerBody& body, const Performer& performer) {
  if (body.now.clip < 0) return {};
  PlayingClip clip = body.now;
  const BodyStep step = play(clip, 1.0f / (performer.rate * shared_stride(body, performer.animation, performer.rate)), performer.animation, performer.rate);
  return {step.side, 0, step.ahead};
}

Vec3 step_of_clip(int32_t clip, float seconds, const Performer& performer) {
  PlayingClip playing{.clip = clip, .time = seconds * PlayingClip::kTicks};
  const BodyStep step = play(playing, {}, performer.animation, performer.rate);
  return {step.side, 0, step.ahead};
}

void move_body(PlayerBody& body, PlayerMovement& motion, const BodyOrder& asked, bool steers, const Performer& performer) {
  const auto turn_to = [&](float from, float to, int32_t frames, bool long_way) {
    float turn = math::turn(math::wrapped_degrees(from), math::wrapped_degrees(to));
    if (long_way) turn += turn < 0 ? 360.0f : -360.0f;
    body.spin_from = from;
    body.spin_turn = turn;
    body.spin_with_clip = false;
    body.spin_frames = frames;
    body.spin_frame = 0;
  };
  if (asked.ends_spin) body.spin_frames = 0;
  if (asked.facing) turn_to(motion.facing, *asked.facing, 1, false);
  // Both in one frame, a new step in the middle of a turn: the new turn starts where the old one was led to.
  if (asked.spin) turn_to(asked.facing.value_or(motion.facing), asked.spin->to, asked.spin->frames, asked.spin->long_way), body.spin_with_clip = asked.spin->with_clip;
  if (steers && motion.memory.steer != 0) turn_to(motion.facing, motion.facing + motion.memory.turn_scale * motion.memory.steer / performer.rate, 1, false);
  if (asked.ends_glide) body.glide = {};
  if (asked.glide) body.glide = start_glide(*asked.glide, motion.position);
  if (asked.ends_lift) body.lift = {};
  if (asked.lift) body.lift = BodyLift::begin(*asked.lift);
  if (asked.clip_speed) body.now.speed = body.before.speed = *asked.clip_speed;
  lead_feet(body, motion, asked, performer);
  if (asked.clip) {
    start_clip(body, *asked.clip, motion.memory.pace, performer);
    motion.clip_ends_at = motion.position + math::turned(way_to_leave(*asked.clip, performer), motion.facing);
  }

  next_form(body.form, form_view(body, motion, performer), performer.animation.info);

  BodyStep way = play_clips(body, motion.memory.pace, performer);
  way.pose = anim::bent(way.pose, performer.animation.skeleton, body.form.bends);
  go_on(body.arms, performer.rate);
  const float facing = motion.facing / kDegrees, c = std::cos(facing), s = std::sin(facing);
  const float size = std::clamp(performer.body, 0.9167f, 1.0833f);
  Vec3 clips{size * (way.side * c + way.ahead * s), 0, size * (way.ahead * c - way.side * s)};
  if (asked.leads) {
    const float length = std::sqrt(clips.x * clips.x + clips.z * clips.z);
    clips = {}, go(clips, *asked.leads, length);
  }
  const bool led = asked.step || body.glide.frame < body.glide.frames;
  const Vec3 glides = glide(body.glide, clips, performer.rate);
  Vec3 step = asked.step.value_or(glides) + body.set_back;
  const float height = body.lift.next(motion.position.y);
  step.y = height - motion.position.y;   // a glide goes over the pitch only
  body.pelvis_before = motion.position + math::turned(body.stance.pelvis, motion.facing), body.head_before = motion.position + math::turned(body.stance.head, motion.facing);
  motion.position_before = motion.position;
  motion.position = {motion.position.x + step.x, height, motion.position.z + step.z};
  body.step = (body.step + 1) % static_cast<int32_t>(body.steps.size());
  body.steps[static_cast<size_t>(body.step)] = step;
  body.set_back = {};
  if (body.spin_frame < body.spin_frames) {  // 0x141EB1A50
    ++body.spin_frame;
    if (body.spin_with_clip) motion.facing = math::wrapped_degrees(motion.facing + way.turn + body.spin_turn / static_cast<float>(body.spin_frames));
    else motion.facing = math::wrapped_degrees(body.spin_from + static_cast<float>(body.spin_frame) * body.spin_turn / static_cast<float>(body.spin_frames));
  } else {
    motion.facing = math::wrapped_degrees(motion.facing + way.turn);
  }
  motion.spins = body.spin_frame < body.spin_frames;

  // While a glide runs out the clips move him first and the rest comes after his legs are bent and his trunk is placed (0x141EB3BD0, +92).
  const Vec3 posed_at = led ? motion.position : motion.position - (glides - clips);
  if (asked.turns_to_see) body.look.at = *asked.turns_to_see;
  const anim::Skeleton skeleton = performer.skeleton();
  anim::stand_wide(way.pose, skeleton, {body.form.hips.x, body.form.hips.y, body.form.hips.z}, body.form.apart, body.form.stance.next_share());
  way.pose.turns[anim::kBelly] = anim::after(around(0, 0, 1, motion.lean[1]), way.pose.turns[anim::kBelly]);
  anim::lean(way.pose, skeleton, motion.lean[0]);
  turn_to_see(body.look, way.pose, skeleton, 1.0f / size * math::turned(body.look.at - posed_at, -motion.facing), asked.turns_to_see.has_value(), performer.rate);
  show_leads(body.feet, way.pose, motion, posed_at, performer);
  show_hands(body.hands, way.pose, asked.hands, motion, posed_at, performer);
  const PlayerBody::Shown shown{way.pose, posed_at, motion.facing, 1};
  body.shown_before = body.shown.seen != 0 ? body.shown : shown, body.shown = shown;
  body.stance = performer.body * places_of(way.pose, skeleton);
  body.capsule = trunk_at(anim::belly_of(way.pose, skeleton), performer.body, posed_at, motion.facing);
  motion.body_facing = body.trunk;
  body.trunk = math::wrapped_degrees(motion.facing + anim::trunk_way(way.pose));
}

void start_arms(PlayerBody& body, int32_t clip, bool mirrored, PlayerBody::Arms::Covers covers, float fade, float rate, int32_t frames) {
  if (body.before.clip >= 0 && share_of(body.now.fade, rate) < 1.0f) {   // what the fading clip did last stays under it, and it fades in over that anew (measured)
    leave(body);
    body.before.fade = body.now.fade;
  }
  const float seconds = static_cast<float>(frames) / rate;
  body.arms = {clip, mirrored, covers, seconds, std::max(seconds / fade, 0.01f), 1.0f / fade};
}

void end_arms(PlayerBody& body, float fade, float rate, int32_t frames) {
  body.arms.share = std::min(body.arms.share, 0.99f);
  body.arms.change = -body.arms.share / fade;
  body.arms.share += static_cast<float>(frames) * body.arms.change / rate;
}

anim::Skeleton Performer::skeleton() const {
  anim::Skeleton bones = animation.skeleton;
  const auto lengthen = [&](size_t bone, float by) { bones[bone].at = {by * bones[bone].at.x, by * bones[bone].at.y, by * bones[bone].at.z}; };
  const float usual = size / body;
  lengthen(anim::kPelvis, 1.0f / body);
  lengthen(anim::kChest, usual * proportions.chest), lengthen(anim::kNeck, usual), lengthen(anim::kHead, usual * proportions.head);
  for (const size_t collar : {anim::kLeftCollar, anim::kRightCollar}) {
    lengthen(collar, usual), lengthen(collar + 1, usual * proportions.shoulders);
    lengthen(collar + 2, usual * proportions.arms), lengthen(collar + 3, usual * proportions.arms);
  }
  return bones;
}

FormView form_view(const PlayerBody& body, const PlayerMovement& motion, const Performer& performer) {
  const Vec3 last = mean_step(body, 1);
  return {.clip = motion.clip, .clip_frames = frames_played(body, motion.clip, performer), .pace = body.now.run_set == RunSet::none ? -1.0f : motion.memory.pace,
          .turn = std::fabs(math::turn(motion.facing, math::direction_degrees(last))), .kmh = kmh_from(std::sqrt(last.x * last.x + last.z * last.z), performer.rate), .arms_busy = body.arms.clip >= 0,
          .own = performer.style, .rate = performer.rate};
}

float length_in_seconds(const PlayerBody& body, const Performer& performer) { return body.now.clip < 0 ? 0 : seconds(performer.animation.clips.at(static_cast<size_t>(body.now.clip))); }

float seconds_played(const PlayerBody& body, int32_t clip, const Performer& performer) {
  if (clip < 0 || body.now.clip < 0) return 0;
  if (body.now.run_set == RunSet::none) return body.now.clip == clip ? body.now.seconds() : 0;
  for (const Weighted& part : mix_of_run(body.now, performer.animation))
    if (part.weight > 0 && part.clip == clip) return body.now.time * seconds(performer.animation.clips.at(static_cast<size_t>(clip)));
  return 0;
}

bool plays(const PlayerBody& body, int32_t clip, const Performer& performer) {
  const auto part_of = [&](const PlayingClip& playing) {
    if (clip < 0 || playing.run_set == RunSet::none) return clip >= 0 && playing.clip == clip;
    const Mix mix = mix_of_run(playing, performer.animation);
    return std::any_of(mix.begin(), mix.end(), [&](const Weighted& part) { return part.weight > 0 && part.clip == clip; });
  };
  return part_of(body.now) || (crossfades(body, performer) && part_of(body.before));
}

int32_t frames_played(const PlayerBody& body, int32_t clip, const Performer& performer) { return static_cast<int32_t>(performer.rate * seconds_played(body, clip, performer) + 0.5f); }

// shortcut: a knee counts as being where the ball is in the clip; one tackle (clip 4168) meets it so, all others and the slides with a foot. Upgrade: the turn of the shin.
bool foot_meets_ball(const PlayerMovement& motion, const FootLeads& feet, const Vec3& ball, const Performer& performer) {
  constexpr float kNearSquared = 0.047250528f;
  const auto touches = performer.animation.info.touches.of(motion.clip);
  if (touches.empty()) return false;
  const int32_t part = motion.mirrored ? anim::mirrored_part(touches[0].part) : touches[0].part;
  const bool foot = part == 3 || part == 6;
  const float before = motion.facing - touches[0].body_angle * (motion.mirrored ? -1.0f : 1.0f);
  const Vec3 off = ball - motion.position - (foot ? math::turned(feet.legs[part == 3 ? 0 : 1].strikes, motion.facing)
                                                  : math::turned(ball_from_body(performer.animation, motion.clip, motion.mirrored, 0, performer.size), before));
  return off.x * off.x + off.y * off.y + off.z * off.z < kNearSquared;
}

bool crossfades(const PlayerBody& body, const Performer& performer) {
  return body.now.clip >= 0 && body.before.clip >= 0 && (share_of(body.now.fade, performer.rate) < 1.0f || (body.kept.parts != 0 && share_of(body.kept.fade, performer.rate) < 1.0f));
}

Vec3 mean_step(const PlayerBody& body, int32_t frames) {
  const int32_t kept = static_cast<int32_t>(body.steps.size());
  Vec3 sum;
  for (int32_t i = 0; i < frames; ++i) sum = sum + body.steps[static_cast<size_t>((body.step + kept - i) % kept)];
  return 1.0f / static_cast<float>(frames) * sum;
}

}  // namespace pes::match
