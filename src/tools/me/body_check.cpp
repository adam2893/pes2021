// The player's body (player_body.h) against recorded matches: with the clips that the game started, does he go where the game took him?
//
// usage: body_check <rows of body_record.py>... [print=<n>] [detail=1] [from=<player>,<frame>]     needs PES_DATA (the game's Data folder)
//        body_check chain <rows of body_trace.py>... [print=<n>] [detail=1] [trunks=<n>]     frames of the emulator, where the turns are known: once the clips of a player are
//        known he goes on, without being put back to the original's place
// Every frame is one step from the recorded place and direction. Turns to a fixed direction are not in the recordings: the frames themselves have to show
// them (docs/me/slice-b.md, B2).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match/pitch_math.h"
#include "match/player_body.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

namespace {
using namespace pes;
using namespace pes::match;

struct Entry {
  int32_t clip;
  uint8_t mirrored, unused[3];
  float time, step, speed;
};
#pragma pack(push, 1)
struct Row {
  uint32_t frame, player, phase, stable;
  uint8_t body[176];
  float position[3], before[3], facing, facing_2, hips, other[5];
  uint16_t clip, played;
  uint32_t clip_rest;
  uint8_t clips_head[12];
  Entry clips[10];
  uint8_t clips_gap[4];
  uint32_t count;
  uint8_t clips_rest[4];
  uint8_t motion[120];
  uint8_t move[104];
  uint8_t action[44];
};
#pragma pack(pop)
static_assert(sizeof(Row) == 748);
template <typename T>
T at(const uint8_t* p, size_t way) {
  T v;
  std::memcpy(&v, p + way, sizeof v);
  return v;
}

struct Sums {
  std::vector<float> place, facing;
  void print(const char* name) {
    if (place.empty()) return;
    std::sort(place.begin(), place.end()), std::sort(facing.begin(), facing.end());
    const auto of = [](const std::vector<float>& v, double share) { return v[std::min(v.size() - 1, static_cast<size_t>(share * static_cast<double>(v.size())))]; };
    const auto within = [](const std::vector<float>& v, float limit) { return 100.0 * static_cast<double>(std::upper_bound(v.begin(), v.end(), limit) - v.begin()) / static_cast<double>(v.size()); };
    std::printf("%-26s %8zu  place mm: median %.4f 99%% %.3f 99.9%% %.2f, within 0.1 mm %.2f%%  facing deg: median %.4f 99%% %.3f, within 0.05 %.2f%%\n", name, place.size(), 1000 * of(place, 0.5),
                1000 * of(place, 0.99), 1000 * of(place, 0.999), within(place, 0.0001f), of(facing, 0.5), of(facing, 0.99), within(facing, 0.05f));
  }
};

struct Asked {  // a row of body_trace.py
  uint32_t kind, frame, player, phase, asked;
  int32_t clip;
  uint32_t mirrored;
  float from, speed, fade;
  int32_t how;
  float to;
  int32_t frames;
  uint32_t long_way;
  float pace, body, rate, x, z, facing;
  uint32_t shift;
  float goal[2];
  int32_t shift_frames;
  float first[2], last[2];
  int32_t after;
  float factor;
  int32_t state, ease;
  float trunk, lean, look[3];  // the direction of the lower trunk, the lean of the belly, what he turns to see,
  int32_t looks;               // whether it does,
  float turned, share;          // and how far it has
};
static_assert(sizeof(Asked) == 160);

// Clips of moving and standing: the rows of the movement rules, and the runs.
std::vector<bool> movement_clips(const anim::AnimationData& animation) {
  std::vector<bool> movement(animation.clips.size());
  for (int r = 1325; r <= 1640; ++r)
    for (int c = 0; c < anim::ClipChoices::kColumns; ++c)
      if (const int clip = animation.choices.at(r, c).clip; clip >= 0) movement.at(static_cast<size_t>(clip)) = true;
  for (const int32_t set : kRunBlend)
    for (const anim::BlendPart& part : animation.blends.at(static_cast<size_t>(set))) movement.at(static_cast<size_t>(part.clip)) = true;
  return movement;
}

int chained(const anim::AnimationData& animation, std::span<char*> names) {
  const std::vector<bool> movement = movement_clips(animation);
  int print = 0, detail = 0, late = -1;  // late: with the trunks' places beside the rows (<rows>.trunks), so many frames after the rows
  std::vector<std::array<float, 2>> capsules;
  std::map<int, std::vector<std::array<float, 2>>> drift;  // by tenths of a second since he was last put in place
  std::vector<std::array<float, 2>> steps;
  std::vector<std::array<float, 2>> ball;
  std::array<std::vector<float>, 2> trunks;  // how far the trunk's direction is off: while he turns to see something, and else
  std::map<uint32_t, int> unknown;  // shifts that are not modelled
  float metres = 0;
  for (const char* name : names) {
    if (std::sscanf(name, "print=%d", &print) == 1 || std::sscanf(name, "detail=%d", &detail) == 1 || std::sscanf(name, "trunks=%d", &late) == 1) continue;
    std::ifstream in(name, std::ios::binary), shapes(std::string(name) + ".trunks", std::ios::binary);
    struct Known {
      std::array<Trunk, 2> capsules;  // of this frame, and of the one before
      PlayerBody body;
      PlayerMovement motion;
      Asked row{};
      int frames = -1, chained = -1;  // since the first start that is seen; since he goes by himself
      bool ball = false;              // a clip that is not for moving
    };
    std::array<Known, 22> known;
    std::array<Vec3, 22> places{};
    Asked row;
    while (in.read(reinterpret_cast<char*>(&row), sizeof row)) {
      Trunk shape;
      if (late >= 0 && !shapes.read(reinterpret_cast<char*>(&shape), sizeof shape)) return std::puts("no places of the trunks"), 1;
      Known& k = known[row.player];
      const Asked old = k.row;
      k.row = row;
      places[row.player] = {row.x, 0, row.z};
      if (old.frame == 0 || row.phase != 1 || row.player % 11 == 0) continue;
      MoveResult asked;
      if (row.asked & 3) {
        ClipStart start{.clip = row.clip, .mirrored = row.mirrored != 0, .fade = row.fade, .speed = row.speed, .from = row.from, .start = row.how};
        if (row.asked & 2) start.run_set = static_cast<RunSet>(row.clip), start.clip = kRunClips.at(static_cast<size_t>(row.clip))[2], start.run_phase = row.from, start.speed = 1.0f;
        const bool moves = (row.asked & 2) != 0 || movement.at(static_cast<size_t>(row.clip));
        k.ball = !moves;
        if (k.frames < 0 && row.how >= 2) {  // in step with something unknown
          k.frames = k.chained = -1;
          continue;
        }
        if (k.frames < 0) k.body = {};
        k.frames = std::max(k.frames, 0);
        asked.clip = start;
      }
      asked.ends_spin = (row.asked & 8) != 0;
      if (row.asked & 4) asked.spin = MoveResult::Spin{row.to, row.frames, row.long_way != 0};
      asked.ends_glide = (row.shift & 64) != 0;
      if (row.shift & 1) asked.glide = MoveResult::Glide{{row.goal[0], 0, row.goal[1]}, row.shift_frames, {row.first[0], 0, row.first[1]}, {row.last[0], 0, row.last[1]}, row.shift & 8 ? row.after : 0};
      if (row.shift & (2 | 4 | 16 | 32) || row.ease != 0) k.frames = k.chained = -1, ++unknown[row.shift];
      if (k.frames < 0) continue;
      ++k.frames;
      if (k.chained < 0) k.motion.position = {old.x, 0, old.z}, k.motion.facing = old.facing;
      k.motion.memory.pace = row.pace;
      k.motion.lean[1] = row.lean;
      if (row.looks != 0) asked.turns_to_see = Vec3{row.look[0], row.look[1], row.look[2]};
      if (k.chained < 0) k.body.look = {{row.look[0], row.look[1], row.look[2]}, old.turned, old.share};
      const Vec3 before = k.motion.position;
      const float facing_before = k.motion.facing;
      move_body(k.body, k.motion, asked, false, {animation, row.body, row.rate});
      k.capsules = {k.body.capsule, k.capsules[0]};
      if (k.chained < 0) {
        if (static_cast<float>(k.body.now.fade.age) >= k.body.now.fade.seconds * row.rate) k.chained = 0;
        continue;
      }
      for (size_t i = 0; i < 22; ++i)
        if (i != row.player && math::length(places[i] - Vec3{row.x, 0, row.z}) < 1.0f) k.chained = k.frames = -1;  // bodies touch or make way
      if (k.chained < 0) continue;
      ++k.chained;
      if (late >= 0 && k.chained > 2) {
        const Trunk& ours = k.capsules.at(static_cast<size_t>(late));
        const auto line = [](const Trunk& t) { const anim::Point p = anim::turned(t.turned, {0, 1, 0}); return Vec3{p.x, p.y, p.z}; };
        const Vec3 a = line(ours), b = line(shape);
        capsules.push_back({math::length(ours.middle - shape.middle), kDegrees * std::acos(std::min(1.0f, a.x * b.x + a.y * b.y + a.z * b.z))});
        if (print > 0 && capsules.back()[0] > 0.01f)
          --print, std::printf("%u player %u clip %d: trunk at %.3f %.3f %.3f, original %.3f %.3f %.3f; line %.2f %.2f %.2f, original %.2f %.2f %.2f; he at %.3f %.3f facing %.1f\n", row.frame, row.player, k.body.now.clip, ours.middle.x, ours.middle.y,
                               ours.middle.z, shape.middle.x, shape.middle.y, shape.middle.z, a.x, a.y, a.z, b.x, b.y, b.z, row.x, row.z, row.facing);
      }
      const float trunk = std::fabs(math::turn(k.motion.body_facing, math::wrapped_degrees(row.trunk)));
      trunks[row.share > 0 ? 0 : 1].push_back(trunk);
      if (detail && trunk > 0.3f && print > 0)
        --print, std::printf("%u player %u chained %d clip %d old %d age %d state %d: trunk off %.2f (%.2f to his facing, original %.2f), lean %.2f, turned %.2f of %.2f, original %.2f of %.2f\n", row.frame, row.player,
                             k.chained, k.body.now.clip, k.body.before.clip, k.body.now.fade.age, row.state, trunk, math::turn(k.motion.facing, k.motion.body_facing), math::turn(math::wrapped_degrees(row.facing), math::wrapped_degrees(row.trunk)),
                             row.lean, k.body.look.turn, k.body.look.share, row.turned, row.share);
      const float off = std::hypot(k.motion.position.x - row.x, k.motion.position.z - row.z), turned = std::fabs(math::turn(k.motion.facing, math::wrapped_degrees(row.facing)));
      const float step = std::hypot((k.motion.position.x - before.x) - (row.x - old.x), (k.motion.position.z - before.z) - (row.z - old.z));
      const float turn = std::fabs(math::turn(math::turn(facing_before, k.motion.facing), math::turn(math::wrapped_degrees(old.facing), math::wrapped_degrees(row.facing))));
      (k.ball ? ball : steps).push_back({step, turn});
      metres += std::hypot(row.x - old.x, row.z - old.z);
      drift[k.chained / 27].push_back({off, turned});
      if (print > 0 && (step > 0.0001f || turn > 0.05f)) {
        --print;
        std::printf("%s %u player %u chained %d asked %u clip %d old %d age %d state %d shift %u glide %d/%d: step off %.3f mm, turn off %.3f; place off %.2f mm, facing off %.3f; spin %d/%d\n", name + std::max<long>(0, static_cast<long>(std::strlen(name)) - 8), row.frame, row.player, k.chained,
                    row.asked, k.body.now.clip, k.body.before.clip, k.body.now.fade.age, row.state, row.shift, k.body.glide.frame, k.body.glide.frames, 1000 * step, turn, 1000 * off, turned, k.body.spin_frame, k.body.spin_frames);
        if (detail) {
          const float f = facing_before / kDegrees, c = std::cos(f), n = std::sin(f), dx = row.x - old.x, dz = row.z - old.z;
          std::printf("    he goes %.1f %.1f (to his side, ahead; mm); clips: now %.1f %.1f turn %.2f (mirrored %d, time %.3f), before %.1f %.1f turn %.2f (mirrored %d, time %.3f, age %d of %.1f), older %d, oldest %.1f %.1f; facing %.2f to %.2f\n",
                      1000 * (dx * c - dz * n), 1000 * (dx * n + dz * c), 1000 * k.body.now.step.side, 1000 * k.body.now.step.ahead, k.body.now.step.turn, k.body.now.mirrored, k.body.now.seconds(), 1000 * k.body.before.step.side,
                      1000 * k.body.before.step.ahead, k.body.before.step.turn, k.body.before.mirrored, k.body.before.seconds(), k.body.before.fade.age, k.body.before.fade.seconds * row.rate, k.body.left_count,
                      1000 * k.body.left[0].step.side, 1000 * k.body.left[0].step.ahead, old.facing, row.facing);
        }
      }
    }
  }
  const auto line = [](const char* title, std::vector<std::array<float, 2>> v) {
    Sums s;
    for (const auto& e : v) s.place.push_back(e[0]), s.facing.push_back(e[1]);
    s.print(title);
  };
  line("each step, moving", steps);
  line("each step, else", ball);
  line("trunk: place, long way", capsules);
  for (size_t t = 0; t < trunks.size(); ++t) {
    std::vector<float>& v = trunks[t];
    if (v.empty()) continue;
    std::sort(v.begin(), v.end());
    const auto of = [&](double share) { return v[std::min(v.size() - 1, static_cast<size_t>(share * static_cast<double>(v.size())))]; };
    std::printf("%-26s %8zu  deg: median %.3f 90%% %.3f 99%% %.3f most %.3f\n", t == 0 ? "trunk, turned to see" : "trunk, else", v.size(), of(0.5), of(0.9), of(0.99), v.back());
  }
  for (const auto& [kind, n] : unknown) std::printf("not modelled: shift %u, %d times\n", kind, n);
  for (const auto& [part, v] : drift) line(("place after " + std::to_string(part / 2) + (part % 2 ? ".5 s" : ".0 s")).c_str(), v);
  std::printf("%.0f m\n", metres);
  return 0;
}
}  // namespace

int main(int argc, char** argv) {
  const char* game = std::getenv("PES_DATA");
  if (!game || !*game || argc < 2) return std::puts("usage: body_check <rows>... with PES_DATA set"), 77;
  vfs::Vfs files;
  files.mount_game(game);
  const anim::AnimationData animation = anim::load_animation_data(files, platform::read_clip_names(std::string(game) + "/../PES2021.exe"));
  if (std::strcmp(argv[1], "chain") == 0) return chained(animation, std::span(argv + 2, static_cast<size_t>(argc - 2)));
  const std::vector<bool> movement = movement_clips(animation);
  std::map<std::string, Sums> sums;
  std::map<std::string, long> turns;
  int print = 0, only = -1, detail = 0;
  uint32_t from = 0;
  struct Known {
    Row row{};
    PlayerBody body;
    int frames = -1;  // since a start was seen; before that nothing is known
    bool whole = false;
    int away = 0;  // frames since the last clip that is not for moving
    float turn = 0;
  };
  for (int a = 1; a < argc; ++a) {
    if (std::sscanf(argv[a], "print=%d", &print) == 1) continue;
    if (std::sscanf(argv[a], "detail=%d", &detail) == 1) continue;
    if (std::sscanf(argv[a], "from=%d,%u", &only, &from) >= 1) continue;
    std::ifstream in(argv[a], std::ios::binary);
    std::array<Known, 22> known;
    Row row;
    std::array<std::array<float, 2>, 22> places{};
    while (in.read(reinterpret_cast<char*>(&row), sizeof row)) {
      Known& k = known[row.player];
      const Row old = k.row;
      k.row = row;
      places[row.player] = {row.position[0], row.position[2]};
      if (old.frame + 1 != row.frame || !row.stable || !old.stable) {
        k.frames = -1, k.whole = false;
        continue;
      }
      const Performer performer{animation, at<float>(row.body, 124), 54.0f};
      // A start: another clip, or the same from its beginning again; not when it only comes round.
      const float fade = at<float>(row.motion, 112);
      const int32_t kind = at<int32_t>(row.motion, 108) & 6;
      const bool run = at<int32_t>(row.motion, 56) < 0;
      const Entry& first = row.clips[0];
      const float length = static_cast<float>(animation.clips.at(first.clip < 0 ? 0 : static_cast<size_t>(first.clip)).frames) / 30.0f;
      const bool round = first.clip == old.clips[0].clip && first.mirrored == old.clips[0].mirrored && std::fabs(old.clips[0].time + first.speed / 54.0f - length - first.time) < 0.03f;
      const bool was_run = at<int32_t>(old.motion, 56) < 0, other = row.clip != old.clip || (first.clip == old.clips[0].clip && first.mirrored != old.clips[0].mirrored && !run) || (row.played < old.played && !round);
      const bool begins = run != was_run || (other && (!run || std::memcmp(row.motion, old.motion, sizeof row.motion) != 0));  // a run's number changes with its pace
      if (begins) {
        ClipStart start{.clip = row.clip, .mirrored = first.mirrored != 0, .fade = fade, .speed = first.speed, .from = kind ? at<float>(row.motion, 60) : first.time, .start = kind};
        if (run) {
          const int found = at<int8_t>(row.move, 65);  // MoveMemory::run_set
          if (found < 0 || found >= 17 || std::none_of(animation.blends.at(static_cast<size_t>(kRunBlend[static_cast<size_t>(std::clamp(found, 0, 16))])).begin(), animation.blends.at(static_cast<size_t>(kRunBlend[static_cast<size_t>(std::clamp(found, 0, 16))])).end(), [&](const anim::BlendPart& part) { return part.clip == first.clip; }) || std::none_of(kRunClips[static_cast<size_t>(found)].begin(), kRunClips[static_cast<size_t>(found)].end(), [&](int32_t clip) { return clip == row.clip; })) {
            k.frames = -1, k.whole = false;
            continue;
          }
          start.run_set = static_cast<RunSet>(found);
          start.run_phase = kind ? 0.0f : first.time / (static_cast<float>(animation.clips.at(static_cast<size_t>(first.clip)).frames) / 30.0f);
          start.speed = 1.0f;
        }
        if (k.frames < 0 && kind != 0) continue;  // in step with something unknown
        if (k.frames < 0) k.body = {};
        start_clip(k.body, start, at<float>(row.move, 68), performer);
        k.frames = 0;
      }
      if (k.frames < 0) continue;
      ++k.frames;
      const BodyStep way = play_clips(k.body, at<float>(row.move, 68), performer);
      if (static_cast<float>(k.body.now.fade.age) >= k.body.now.fade.seconds * 54.0f) k.whole = true;  // from here on every older clip is known
      if (!k.whole || row.phase != 1 || row.player % 11 == 0) continue;
      const float yaw = old.facing / kDegrees, c = std::cos(yaw), s = std::sin(yaw), size = std::clamp(performer.body, 0.9167f, 1.0833f);
      const float x = size * (way.side * c + way.ahead * s), z = size * (way.ahead * c - way.side * s);
      const float dx = row.position[0] - old.position[0] - x, dz = row.position[2] - old.position[2] - z, error = std::hypot(dx, dz);
      const float turned = std::fabs(math::turn(math::wrapped_degrees(old.facing), math::wrapped_degrees(row.facing)) - way.turn);
      float nearest = 99;
      for (size_t i = 0; i < 22; ++i)
        if (i != row.player) nearest = std::min(nearest, std::hypot(places[i][0] - old.position[0], places[i][1] - old.position[2]));
      const PlayingClip &now = k.body.now, &before = k.body.before;
      const auto moves = [&](const PlayingClip& c) { return c.clip < 0 || c.run_set != RunSet::none || movement[static_cast<size_t>(c.clip)]; };
      k.away = moves(now) && moves(before) ? k.away + 1 : 0;
      const char* what = k.away <= 12 ? "ball or body action" : nearest < 1.0f ? "somebody within 1 m" : before.clip >= 0 ? (now.run_set != RunSet::none ? "change to a run" : "change") : now.run_set != RunSet::none ? "run" : "one clip";
      Sums& sum = sums[what];
      const float turn = math::turn(math::wrapped_degrees(old.facing), math::wrapped_degrees(row.facing));
      const bool even = std::fabs(turn - k.turn) < 0.02f, steered = std::fabs(turn) < 180.05f / 54.0f;
      k.turn = turn;
      const char* turning = turned < 0.05f ? "as the clips" : even ? "evenly (a turn to a direction)" : steered ? "less than 180 degrees a second (steering)" : "otherwise";
      if (k.away > 12) ++turns[turning];
      sum.place.push_back(error), sum.facing.push_back(turned);
      if ((only < 0 ? error > 0.0001f : only == static_cast<int>(row.player) && row.frame >= from) && print > 0) {
        --print;
        if (detail) {  // the real step in his own axes, and the parts of ours
          const float rx = (row.position[0] - old.position[0]) / size, rz = (row.position[2] - old.position[2]) / size;
          std::printf("  real %.2f %.2f | now %.2f %.2f before age %d fade %.2f step %.2f %.2f left %d\n", 1000 * (rx * c - rz * s), 1000 * (rx * s + rz * c), 1000 * k.body.now.step.side, 1000 * k.body.now.step.ahead,
                      k.body.before.fade.age, k.body.before.fade.seconds * 54, 1000 * k.body.before.step.side, 1000 * k.body.before.step.ahead, k.body.left_count);
        }
        std::printf("%u %2u %-16s clip %u age %d time %.4f (%.4f) old %d %.4f (%.4f) error %.2f mm turn %.3f (%.3f) moved %.1f side %.1f ahead %.1f nearest %.2f pace %.3f\n", row.frame, row.player, what, row.clip, k.body.now.fade.age, k.body.now.seconds(),
                    first.time, k.body.before.clip, k.body.before.seconds(), row.count > 1 ? row.clips[1].time : 0, 1000 * error, way.turn, math::turn(math::wrapped_degrees(old.facing), math::wrapped_degrees(row.facing)),
                    1000 * std::hypot(row.position[0] - old.position[0], row.position[2] - old.position[2]), 1000 * way.side, 1000 * way.ahead, nearest, at<float>(row.move, 68));
      }
    }
  }
  for (auto& [name, sum] : sums) sum.print(name.c_str());
  for (const auto& [name, n] : turns) std::printf("turns %-45s %ld\n", name.c_str(), n);
  return 0;
}
