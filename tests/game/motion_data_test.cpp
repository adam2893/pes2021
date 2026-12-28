// The game's animation data as the port reads it, against what the original's own readers returned for every clip (src/tools/me/motion_data_record.py), and
// a changed table in a later archive. Needs PES_DATA (the game's Data folder) and PES_PRIVATE; 77 without them.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

#define main cpk_unit_main  // for build_cpk and open_bytes
#include "../engine/cpk_unit_test.cpp"
#undef main

namespace {
using namespace pes::anim;

struct Row {
  uint16_t kind, clip;
  uint8_t index, flags;
  uint16_t unused;
  uint32_t out[3];
  float speed;
};
static_assert(sizeof(Row) == 24);
constexpr float kRate = 54.0f;

struct Answer {
  uint32_t v[3]{};
  Answer(int i) : v{static_cast<uint32_t>(i)} {}
  Answer(bool b) : v{b ? 1u : 0u} {}
  Answer(float f) : v{std::bit_cast<uint32_t>(f)} {}
  Answer(const Point& p) : v{std::bit_cast<uint32_t>(p.x), std::bit_cast<uint32_t>(p.y), std::bit_cast<uint32_t>(p.z)} {}
};

Answer margins(const Touch& t, bool mirrored, size_t first) {
  if (t.margins == std::array<float, 6>{}) return Point{};
  const auto m = [&](size_t i) { return t.margins[mirrored && i < 2 ? 1 - i : i] * 0.01f; };
  return Point{m(first), m(first + 1), m(first + 2)};
}

// The port's answer to the question that a row holds.
Answer answer(const MotionInfo& info, const Row& r) {
  const int clip = r.clip;
  const bool mirrored = (r.flags & 1) != 0, sub = (r.flags & 2) != 0;
  const auto frames = [&](int f) { return Answer(match_frames(f, r.speed, kRate)); };
  const float sign = mirrored ? -1.0f : 1.0f;
  const ClipEnd end = info.ends.at(clip);
  const SubTouch second = info.sub_touches.at(clip, r.index);
  const Touch touch = info.touches.at(clip, sub ? second.touch : r.index);
  const Jump jump = info.jumps.at(clip, r.index);
  const Cancel cancel = info.cancels.at(clip, r.index);
  const BodyTurn turn = info.turns.at(clip, r.index);
  const Step step = info.steps.at(clip, r.index);
  switch (r.kind) {
    case 1: return frames(end.blend_out);
    case 2: return end.way_at_blend_out;
    case 3: return end.way_at_first_frame;
    case 4: return end.derived;
    case 5: return end.has_derivations;
    case 6: return static_cast<int>(sub ? info.sub_touches.of(clip).size() : info.touches.of(clip).size());
    case 7: return match_frames(sub ? second.frame : touch.frame, r.speed, 60);  // this reader counts 60 frames per second
    case 30: return frames(sub ? second.frame : touch.frame);
    case 8: return sub ? second.ball : touch.ball;
    case 9: return touch.offset;
    case 10: return sub ? second.way : touch.way;
    case 11: return touch.way_step;
    case 12: return static_cast<float>(touch.frame) / 30.0f;
    case 13: return frames(touch.reach_to);
    case 14: return touch.reach_target;
    case 15: return frames(touch.reach_from);
    case 16: return sign * touch.body_angle;
    case 17: return static_cast<int>(mirrored ? mirrored_part(touch.part) : touch.part);
    case 18: return margins(touch, mirrored, 0);
    case 19: return margins(touch, mirrored, 3);
    case 24: return static_cast<int>(info.jumps.of(clip).size());
    case 25: return static_cast<int>(info.cancels.of(clip).size());
    case 26: return static_cast<int>(info.turns.of(clip).size());
    case 29: return static_cast<int>(info.steps.of(clip).size());
    case 40: return frames(jump.from);
    case 41: return frames(jump.to);
    case 42: return frames(cancel.frame);
    case 43: return cancel.way;
    case 44: return static_cast<float>(cancel.frame) / 30.0f;
    case 45: return static_cast<float>(turn.angle) * sign;
    case 46: return frames(turn.from);
    case 47: return frames(turn.to);
    case 27: return static_cast<int>(info.follows.of(clip).size());
    case 48: return static_cast<int>(step.foot);
    case 49: return frames(step.frame);
    case 50: return r.index < info.follows.of(clip).size() ? static_cast<int>(info.follows.at(clip, r.index).stride) : -1;
    case 51: return match_frames(info.follows.at(clip, r.index).frame, 1.0f, kRate);
    default: throw std::runtime_error("unknown kind of row");
  }
}

std::vector<uint8_t> part(std::ifstream& in) {
  uint64_t size = 0;
  in.read(reinterpret_cast<char*>(&size), 8);
  std::vector<uint8_t> bytes(size);
  in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
  if (!in) throw std::runtime_error("recording cut short");
  return bytes;
}
template <typename T>
T get(const std::vector<uint8_t>& bytes, size_t at) {
  T v;
  std::memcpy(&v, bytes.data() + at, sizeof v);
  return v;
}

int differences = 0;
void differ(const char* what, long a, long b, long c) {
  if (++differences <= 20) std::printf("differs: %s %ld %ld %ld\n", what, a, b, c);
}

void compare_dribbles(const DribbleClips& mine, const std::vector<uint8_t>& theirs) {
  constexpr size_t kGroups = 6084, kFirst = 8 * kGroups, kSize = 56;
  if (theirs.size() != kFirst + kSize * mine.all().size()) differ("number of dribble records", static_cast<long>(mine.all().size()), 0, 0);
  for (size_t i = 0; i < mine.all().size(); ++i) {
    const DribbleClip& c = mine.all()[i];
    const size_t at = kFirst + kSize * i;
    const auto byte = [&](size_t o) { return theirs[at + o]; };
    const auto word = [&](size_t o) { return get<uint32_t>(theirs, at + o); };
    const auto same = [&](size_t o, float f) { return word(o) == std::bit_cast<uint32_t>(f); };
    if (!(word(0) == static_cast<uint32_t>(c.number) && word(4) == static_cast<uint32_t>(c.clip) && byte(8) == c.bit_8_2 && byte(9) == c.bits_4_27 && same(12, c.angle) && same(16, c.word_6) &&
          same(20, c.word_5) && same(24, c.word_3) && same(28, c.word_4) && byte(32) == c.bits_4_29 && byte(33) == c.bit_8_5 && byte(34) == c.second_kind && byte(35) == c.bit_8_4 &&
          byte(38) == c.bit_8_6 && word(40) == c.bits_4_15 && word(44) == c.bits_8_0 && word(48) == c.bits_4_23 && word(52) == c.bits_4_19))
      differ("dribble record", static_cast<long>(i), c.number, c.clip);
  }
  for (int g = 0; g < static_cast<int>(kGroups); ++g) {
    const auto group = mine.group(g / 36 / 13, g / 36 % 13, g / 18 % 2 != 0, g % 18);
    const size_t count = get<uint16_t>(theirs, 8 * static_cast<size_t>(g) + 4), first = get<uint32_t>(theirs, 8 * static_cast<size_t>(g));
    if (group.size() != count || (count != 0 && group.data() != mine.all().data() + first)) differ("dribble group", g, static_cast<long>(group.size()), static_cast<long>(count));
  }
}

// A mod: Animetable.bin with one other clip, in an archive that is mounted last.
void changed_archive(pes::vfs::Vfs& files, const std::vector<std::string>& names) {
  const std::string path = "common/anime/AnimeTable/bin/Animetable.bin";
  auto table = files.read(path);
  const size_t cell = 4 * (1331 * ClipChoices::kColumns + 9);
  const uint32_t word = 1234 + 1 + 0x2000;
  std::memcpy(table.data() + cell, &word, 4);
  const Bytes content(table.begin(), table.end());
  files.mount("mod.cpk", open_bytes(build_cpk({{"common/anime/AnimeTable/bin", "Animetable.bin", content, content.size()}}, true)));
  const AnimationData data = load_animation_data(files, names);
  if (data.choices.at(1331, 9).clip != 1234 || !data.choices.at(1331, 9).mirrored) differ("changed table", 1331, 9, data.choices.at(1331, 9).clip);
}

}  // namespace

int main() {
  const char *game = std::getenv("PES_DATA"), *root = std::getenv("PES_PRIVATE");
  if (!game || !*game || !root || !*root) return std::puts("PES_DATA or PES_PRIVATE unset: skipped"), 77;
  std::ifstream in(std::string(root) + "/me/anime/motion_data_2.bin", std::ios::binary);
  if (!in) return std::puts("no recording: skipped"), 77;
  pes::vfs::Vfs files;
  files.mount_game(game);
  const auto names = pes::platform::read_clip_names(std::string(game) + "/../PES2021.exe");
  if (names.empty()) return std::puts("clip names not read"), 1;
  const AnimationData data = load_animation_data(files, names);

  const auto rows = part(in);
  std::map<int, long> compared;
  for (size_t at = 0; at < rows.size(); at += sizeof(Row)) {
    const Row r = get<Row>(rows, at);
    const Answer a = answer(data.info, r);
    if (std::memcmp(a.v, r.out, sizeof a.v) != 0) differ("answer", r.kind, r.clip, r.index);
    ++compared[r.kind];
  }
  const auto cells = part(in);
  const int table_rows = static_cast<int>(cells.size()) / 3 / ClipChoices::kColumns;
  for (int i = 0; i < table_rows * ClipChoices::kColumns; ++i) {
    const int row = i / ClipChoices::kColumns, column = i % ClipChoices::kColumns;
    if (row == 1989 && column == 2) continue;  // replaced in the reader
    const Choice c = data.choices.at(row, column);
    if (c.clip != get<int16_t>(cells, 2 * static_cast<size_t>(i)) || c.mirrored != (cells[static_cast<size_t>(table_rows * ClipChoices::kColumns * 2 + i)] != 0)) differ("cell", row, column, c.clip);
  }
  if (data.choices.at(table_rows, 0).clip != -1) differ("rows", table_rows, 0, 0);
  compare_dribbles(data.dribbles, part(in));
  const auto sets = part(in);
  size_t at = 0;
  for (size_t i = 0; i < data.blends.size(); ++i) {
    if (get<uint32_t>(sets, at) != data.blends[i].size()) differ("blend set", static_cast<long>(i), 0, 0);
    at += 4;
    for (const BlendPart& p : data.blends[i]) {
      if (get<int16_t>(sets, at) != p.clip || get<uint32_t>(sets, at + 4) != std::bit_cast<uint32_t>(p.at) || (sets[at + 8] != 0) != p.mirrored) differ("blend part", static_cast<long>(i), p.clip, 0);
      at += 12;
    }
  }
  // The clips' own motion against the table's place of the root: two independent parts of the game's files.
  int near = 0, moving = 0;
  for (int clip = 0; clip < static_cast<int>(data.clips.size()); ++clip) {
    if (data.info.ends.of(clip).empty()) continue;
    const ClipEnd end = data.info.ends.at(clip);
    const Point way = data.clips[static_cast<size_t>(clip)].way_at(static_cast<float>(end.blend_out));
    ++moving, near += std::hypot(100 * way.x - end.way_at_blend_out.x, 100 * way.z - end.way_at_blend_out.z) < 0.5f;
  }
  if (moving != 4344 || near < 4300) differ("way of the clips", near, moving, 0);
  changed_archive(files, names);

  std::printf("way of %d of %d clips within 0.5 cm of the table\n", near, moving);
  std::printf("clips %zu, rows %zu in %zu kinds, cells %zu, dribble records %zu, blend sets %zu: %d differences\n", data.clips.size(), rows.size() / sizeof(Row), compared.size(),
              cells.size() / 3, data.dribbles.all().size(), data.blends.size(), differences);
  return differences != 0;
}
