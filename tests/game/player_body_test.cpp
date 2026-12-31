// The rules by which clips carry a player over the pitch, with made-up clips: loops, crossfades, clips in step, runs of two paces, turns. No game data.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "anim/animation_data.h"
#include "match/match_state.h"
#include "match/player_body.h"

using namespace pes::match;
namespace anim = pes::anim;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
constexpr float kRate = 54.0f;
bool near(float a, float b, float by = 1e-5f) { return std::fabs(a - b) <= by; }

// A clip that goes straight on at one speed, and sideways if asked.
anim::Clip straight(int frames, float ahead, float side = 0) {
  const float seconds = static_cast<float>(frames) / 30.0f;
  return {.frames = frames, .way = {{0, {0, 0, 0}}, {frames, {side * seconds, 0, ahead * seconds}}}, .turn = {{0, {}}}};
}

anim::AnimationData made_up() {
  anim::AnimationData a;
  a.clips = {straight(30, 1), straight(15, 3), straight(24, 2, 1), straight(30, 0)};
  anim::Clip turning = straight(30, 0);  // a quarter turn in its second
  const float half = std::sqrt(0.5f);
  turning.turn = {{0, {}}, {30, {0, half, 0, half}}};
  a.clips.push_back(turning);
  a.info = anim::read_motion_info([](std::string_view name) {  // in clip 26 the left foot stands for ten seconds
    std::vector<uint8_t> file(name == "PivotInfo" ? 8 : 0);
    if (const uint32_t stands = 300 << 13; !file.empty()) std::memcpy(file.data(), &stands, 4);
    return file;
  });
  a.blends.resize(94);
  a.blends[80] = {{0, 0.0f}, {1, 1.0f}};
  return a;
}
const anim::AnimationData kAnimation = made_up();
const Performer kPlayer{kAnimation, 1.0f, kRate};
}  // namespace

int main() {
  PlayerBody body;
  CHECK(play_clips(body, 0, kPlayer).ahead == 0);  // nothing plays
  start_clip(body, {.clip = 0}, 0, kPlayer);
  CHECK(play_clips(body, 0, kPlayer).ahead == 0);  // the frame of a start
  float way = 0;
  for (int i = 0; i < 100; ++i) way += play_clips(body, 0, kPlayer).ahead;
  CHECK(near(way, 100 / kRate, 1e-4f));            // on over the end of the clip

  // A crossfade: 5.4 frames, the new clip still in its first.
  start_clip(body, {.clip = 1, .fade = 0.1f}, 0, kPlayer);
  CHECK(near(play_clips(body, 0, kPlayer).ahead, (1 - 1 / 5.4f) / kRate));
  CHECK(near(play_clips(body, 0, kPlayer).ahead, (1 + 2 * 2 / 5.4f) / kRate));
  // Another one inside it. The first clip only repeats its last step now, and the fade of the second goes on below the third.
  start_clip(body, {.clip = 2, .fade = 0.1f}, 0, kPlayer);
  CHECK(body.left_count == 1);
  const BodyStep three = play_clips(body, 0, kPlayer);
  CHECK(near(three.ahead, (1 + 2 * 3 / 5.4f) * (1 - 1 / 5.4f) / kRate) && three.side == 0);
  for (int i = 0; i < 5; ++i) play_clips(body, 0, kPlayer);
  CHECK(body.left_count == 0 && body.before.clip < 0);
  const BodyStep alone = play_clips(body, 0, kPlayer);
  CHECK(near(alone.ahead, 2 / kRate) && near(alone.side, 1 / kRate));

  // In step: the new clip begins at the same part of its stride, half a stride on when the sides change.
  for (const bool mirrored : {false, true}) {
    PlayerBody walker;
    start_clip(walker, {.clip = 0, .from = 0.25f}, 0, kPlayer);
    play_clips(walker, 0, kPlayer);
    start_clip(walker, {.clip = 1, .mirrored = mirrored, .fade = 0.2f, .start = 2}, 0, kPlayer);
    const float phase = 0.25f + 1 / kRate + (mirrored ? 0.5f : 0.0f);
    CHECK(near(walker.now.seconds(), phase * 0.5f));
    play_clips(walker, 0, kPlayer), play_clips(walker, 0, kPlayer);  // both now share a stride between 1 s and 0.5 s
    CHECK(near(walker.now.seconds() / 0.5f, phase + 1 / (kRate * (1 - 0.5f / 10.8f))));
    CHECK(near(walker.before.seconds(), walker.now.seconds() / 0.5f - (mirrored ? 0.5f : 0.0f)));
  }

  // A run between two clips: half of each step, one stride of 0.75 s for both.
  PlayerBody runner;
  start_clip(runner, {.clip = 0, .run_set = RunSet::normal}, 0.5f, kPlayer);
  play_clips(runner, 0.5f, kPlayer);
  CHECK(near(play_clips(runner, 0.5f, kPlayer).ahead, (0.5f * 1.0f + 0.5f * 1.5f) / (0.75f * kRate)));

  // Turns: the clip's own, and one to a direction, which replaces it. A mirrored clip turns the other way.
  PlayerBody turner;
  PlayerMovement motion;
  motion.facing = 350;
  MoveResult asked;
  asked.clip = ClipStart{.clip = 4};
  move_body(turner, motion, asked, false, kPlayer);
  CHECK(motion.facing == 350);
  for (int i = 0; i < 27; ++i) move_body(turner, motion, {}, false, kPlayer);
  CHECK(near(motion.facing, 350 + 45 - 360, 0.01f));
  asked = {};
  asked.spin = MoveResult::Spin{5, 3, true};
  move_body(turner, motion, asked, false, kPlayer);
  CHECK(motion.spins && near(motion.facing, 35 + 110, 0.01f));
  move_body(turner, motion, {}, false, kPlayer), move_body(turner, motion, {}, false, kPlayer);
  CHECK(!motion.spins && near(motion.facing, 5, 0.01f));
  asked = {};
  asked.facing = 15, asked.spin = MoveResult::Spin{45, 3, false};  // a new turn on the last frame of the old one starts where that one ends
  move_body(turner, motion, asked, false, kPlayer);
  CHECK(near(motion.facing, 25, 0.01f));

  // A way to the ball replaces the clips' own: he arrives exactly, slowing down on the way, and then passes into the clip's step.
  PlayerBody reaching;
  motion = {};
  asked = {};
  asked.clip = ClipStart{.clip = 0};  // 1 m/s along z
  asked.glide = BodyOrder::Glide{.to = {0.3f, 0, 0.6f}, .frames = 6, .first = {0, 0, 0.2f}, .last = {0, 0, 0}, .settle = 2};
  float last_step = 1;
  for (int i = 0; i < 6; ++i) {
    move_body(reaching, motion, asked, false, kPlayer);
    CHECK(near(motion.position.x, 0.05f * static_cast<float>(i + 1)));  // what first and last step leave over is spread evenly
    CHECK(motion.position.z - motion.position_before.z < last_step);
    last_step = motion.position.z - motion.position_before.z;
    asked = {};
  }
  CHECK(near(motion.position.z, 0.6f));
  move_body(reaching, motion, {}, false, kPlayer);
  CHECK(near(motion.position.x - motion.position_before.x, 0.025f));
  move_body(reaching, motion, {}, false, kPlayer);
  CHECK(near(motion.position.x, motion.position_before.x) && near(motion.position.z - motion.position_before.z, 1 / kRate));

  // A jump that goes further than the clip's: up until `top`, on the ground again in the frame `until`, however high he then was.
  PlayerBody jumping;
  motion = {};
  asked = {};
  asked.clip = ClipStart{.clip = 0};
  asked.lift = LiftOrder{.height = 0.4f, .from = 2, .until = 7, .top = 4};
  for (const float height : {0.0f, 0.2f, 0.4f, 0.3f, 0.2f, 0.1f, 0.0f, 0.0f}) {
    move_body(jumping, motion, asked, false, kPlayer);
    CHECK(near(motion.position.y, height));
    asked = {};
  }
  asked.lift = LiftOrder{.height = 0.4f, .from = 1, .until = 5, .top = 3, .curved = true};
  for (const float height : {0.0f, 0.3f, 0.4f, 0.3f, 0.0f}) {
    move_body(jumping, motion, asked, false, kPlayer);
    CHECK(near(motion.position.y, height));
    asked = {};
  }
  asked.lift = LiftOrder{.height = 0.4f, .from = 0, .until = 9, .top = 1};
  move_body(jumping, motion, asked, false, kPlayer);
  asked = {};
  asked.ends_lift = true;
  motion.position.y = 0.3f;
  move_body(jumping, motion, asked, false, kPlayer);
  CHECK(motion.position.y == 0);

  // Over the pitch: 90 degrees is along x; tall players step further, up to a limit.
  PlayerBody tall;
  motion = {};
  motion.facing = 90;
  asked = {};
  asked.clip = ClipStart{.clip = 0};
  const Performer giant{kAnimation, 1.5f, kRate};
  move_body(tall, motion, asked, false, giant), move_body(tall, motion, {}, false, giant);
  CHECK(near(motion.position.x, 1.0833f / kRate) && near(motion.position.z, 0) && near(mean_step(tall, 10).x, motion.position.x / 10));

  // A new clip leaves the one that fades its own speed; a speed that a rule sets holds for both.
  PlayerBody fades;
  PlayerMovement there;
  asked = {};
  asked.clip = ClipStart{.clip = 0, .speed = 0.5f};
  move_body(fades, there, asked, false, kPlayer), move_body(fades, there, {}, false, kPlayer);
  asked.clip = ClipStart{.clip = 3, .fade = 0.5f, .speed = 0.1f};
  move_body(fades, there, asked, false, kPlayer);
  CHECK(fades.before.speed == 0.5f && fades.now.speed == 0.1f);
  asked = {};
  asked.clip_speed = 0.8f;
  move_body(fades, there, asked, false, kPlayer);
  CHECK(fades.before.speed == 0.8f && fades.now.speed == 0.8f);

  // He turns his upper body to see something: at most 3 degrees in a frame and 112.5 in all, the waist takes 0.3 of it. The rules see it a frame later.
  PlayerBody watcher;
  PlayerMovement still;
  asked = {};
  asked.clip = ClipStart{.clip = 3};
  move_body(watcher, still, asked, false, kPlayer), move_body(watcher, still, {}, false, kPlayer);
  const float straight_on = watcher.trunk;
  MoveResult looks;
  looks.turns_to_see = Vec3{10, 0, 0};
  move_body(watcher, still, looks, false, kPlayer);
  CHECK(near(watcher.look.turn, 3) && near(watcher.look.share, 1 / 5.4f) && still.body_facing == straight_on);
  for (int i = 0; i < 200; ++i) move_body(watcher, still, looks, false, kPlayer);
  CHECK(near(watcher.look.turn, 90, 0.1f) && watcher.look.share == 1 && !near(still.body_facing, straight_on, 5));
  looks.turns_to_see = Vec3{1, 0, -10};
  for (int i = 0; i < 200; ++i) move_body(watcher, still, looks, false, kPlayer);
  CHECK(near(watcher.look.turn, 112.5f, 0.1f));
  for (int i = 0; i < 8; ++i) move_body(watcher, still, {}, false, kPlayer);
  CHECK(watcher.look.share == 0 && near(still.body_facing, straight_on));

  // His left foot stands in the clip: it is held where it is, at the height of one that stands, until the clip has drawn it 2 cm away; then it steps after it.
  PlayerBody waits;
  PlayerMovement where;
  waits.now = {.clip = 26, .time = 0.1f * PlayingClip::kTicks}, where.clip = 26;
  waits.stance = {.pelvis = {0, 0.9f, 0}, .left_foot = {0.15f, 0.125f, 0}, .right_foot = {-0.15f, 0.3f, 0}};
  BodyOrder rests;
  rests.feet.at_rest = true;
  const auto& foot = waits.feet.planting.feet[0];
  using Foot = FootLeads::Planting::Foot::State;
  const auto drawn = [&](float x) { waits.stance.left_foot.x += x, lead_feet(waits, where, rests, kPlayer); };
  drawn(0), drawn(0.01f);
  CHECK(waits.feet.planting.way == FootLeads::Planting::Way::stands && foot.state == Foot::rests && near(foot.share, 0.99f) && near(foot.place.y, 0.125f) && waits.feet.legs[0].leads());
  CHECK(waits.feet.planting.feet[1].state == Foot::loose && !waits.feet.legs[1].leads());  // the other one is in the air
  drawn(0);
  CHECK(foot.state == Foot::settled);
  drawn(0);
  CHECK(foot.share == 0 && !waits.feet.legs[0].leads());
  drawn(0.04f), drawn(0.01f), drawn(0.01f);
  CHECK(foot.state == Foot::lifts);
  drawn(0);
  CHECK(foot.state == Foot::in_air && near(foot.share, 0.7f) && near(foot.place.y, 0.155f));
  for (int i = 0; i < 20 && foot.state != Foot::settled && foot.state != Foot::rests; ++i) drawn(0);
  CHECK(foot.share < 0.2f && near(foot.place.x, 0.22f));

  // His mean step is one of the last frames only, whatever came before.
  PlayerBody strider;
  const int32_t kept = static_cast<int32_t>(strider.steps.size());
  for (int i = 0; i < 25; ++i) strider.step = (strider.step + 1) % kept, strider.steps[static_cast<size_t>(strider.step)] = {static_cast<float>(i), 0, 0};
  CHECK(mean_step(strider, 1).x == 24 && near(mean_step(strider, 10).x, 19.5f) && near(mean_step(strider, 20).x, 14.5f));

  // The state of the match holds all of it: a copy goes on in the same way.
  MatchState state;
  state.bodies[3] = tall, state.motion[3] = motion;
  MatchState copy = state;
  for (MatchState* s : {&state, &copy})
    for (int i = 0; i < 50; ++i) move_body(s->bodies[3], s->motion[3], {}, false, giant);
  CHECK(checksum(state) == checksum(copy) && state.motion[3].position.x > motion.position.x);

  std::printf("player_body: %s\n", fails ? "FAILED" : "passed");
  return fails != 0;
}
