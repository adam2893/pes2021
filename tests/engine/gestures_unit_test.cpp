// Which finger and face clips show while a body clip plays: the tables' layout, the choice at a time, the change of clip, and turns; eyes that shut, lids, and the
// shape of a face. Made-up data only.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "scene/faces.h"
#include "scene/gestures.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes::scene;

static bool is(float a, float b) { return std::abs(a - b) < 1e-4f; }
static bool shows(const Showing& s, int clip, float seconds, float share) { return s.clip == clip && is(s.seconds, seconds) && is(s.share, share); }
static void row(std::vector<uint8_t>& file, std::initializer_list<uint32_t> words) {
  for (const uint32_t w : words) for (int i = 0; i < 4; ++i) file.push_back(uint8_t(w >> 8 * i));
}

int main() {
  // Two lines that overlap from 1 to 2 s, a gap from 3 to 4 s, and a last one that goes on after its end.
  const std::vector<Sequences::Line> lines{{1, 0, 2, 0, 1}, {2, 1, 3, 0, 1}, {3, 4, 5, 2, 3}};
  Layers l = playing(lines, 0.5f);
  CHECK(l.count == 1 && shows(l.on[0], 1, 0.25f, 1));
  l = playing(lines, 1.25f);
  CHECK(l.count == 2 && shows(l.on[0], 1, 0.625f, 0.75f) && shows(l.on[1], 2, 0.125f, 0.25f));
  l = playing(lines, 3.25f);
  CHECK(l.count == 2 && shows(l.on[0], 2, 1, 0.75f) && shows(l.on[1], 3, 2, 0.25f));
  l = playing(lines, 6);
  CHECK(l.count == 1 && shows(l.on[0], 3, 4, 1));
  CHECK(playing(lines, -1).count == 0 && playing({}, 1).count == 0);
  const std::vector<Sequences::Line> adds{{5, 1, 3, 0, 2, 0.5f, 0.5f, 1}};
  CHECK(adds_playing(adds, 0.5f).count == 0 && shows(adds_playing(adds, 1.25f).on[0], 5, 0.25f, 0.25f));
  CHECK(shows(adds_playing(adds, 1.75f).on[0], 5, 0.75f, 0.5f) && shows(adds_playing(adds, 2.5f).on[0], 5, 1.5f, 0.25f));

  // Files: body clips 10 and 11 with hands of their own, 12 and 13 take shared ones of kind 3 in turn, and the general ones for the moods, each a second long.
  std::vector<uint8_t> none, faces, left, right, hits, about;
  const auto hand = [](int body, int clip, int first, int last) { return std::array<uint32_t, 3>{uint32_t(body + 216), uint32_t(clip << 20 | (first + 11) << 10 | (last + 8)), 1u << 5}; };
  const auto put = [&](const std::array<uint32_t, 3>& r) { row(left, {r[0], r[1], r[2]}); };
  put(hand(10, 20, 0, 30)), put(hand(11, 21, 0, 30));
  row(right, {10 + 216, 30u << 20 | 11 << 10 | 39, 0});
  row(faces, {0, 27u << 20 | 37u << 10 | 29, 0}), row(faces, {1, 27u << 20 | 37u << 10 | 29, 0}), row(faces, {2, 27u << 20 | 37u << 10 | 29, 0});
  put(hand(-216, 40, 0, 30)), put(hand(-215, 41, 0, 30)), put(hand(-214, 42, 0, 30));  // the first is of kind 0
  for (size_t i = 0; i < Sequences::kGeneral.size(); ++i) {
    bool again = false;
    for (size_t k = 0; k < i; ++k) again |= Sequences::kGeneral[k][0] == Sequences::kGeneral[i][0];
    if (again) continue;
    put(hand(-200 + int(i), 100 + int(i), 0, 30));
    row(faces, {uint32_t(-200 + int(i) + 216), 27u << 20 | 37u << 10 | 29, uint32_t(i) << 10});  // its time is the one that the change goes by
  }
  const auto tell = [&](int body, int number, int kind, uint32_t flags) { row(about, {uint32_t(body + 216) | uint32_t(number) << 13 | uint32_t(kind) << 25 | flags, 0}); };
  tell(-215, 1, 3, 0), tell(-214, 2, 3, 0), tell(12, 3, 3, 1u << 31), tell(13, 4, 3, 1u << 31);
  for (size_t i = 0; i < Sequences::kGeneral.size(); ++i) tell(-200 + int(i), Sequences::kGeneral[i][0], 0, 0);
  row(hits, {uint32_t(-215 + 216), 15}), row(hits, {uint32_t(12 + 216), 6});
  tell(-215, 1, 3, 0), tell(12, 3, 3, 1u << 31);
  const Sequences all({none, faces, left, right, hits, about});
  CHECK(all.of(10) && all.of(10)->left.size() == 1 && all.of(10)->right.size() == 1 && !all.of(14) && !all.of(-1));
  CHECK(all.of(10)->left[0].clip == 20 && is(all.of(10)->left[0].last, 1) && all.of(10)->right[0].clip == 30);

  Gestures his;
  his.follow(all, 10, 0.5f, false, Gestures::calm, 0);
  CHECK(shows(his.hand(all, false).on[0], 20, 0, 1) && his.hand(all, true).on[0].clip == 30);
  Gestures other_way;
  other_way.follow(all, 10, 0.5f, true, Gestures::calm, 0);
  CHECK(other_way.hand(all, false).on[0].clip == 30 && other_way.hand(all, true).on[0].clip == 20);
  // The next clip comes in within 0.275 s.
  his.follow(all, 11, 0, false, Gestures::calm, 0.01f);
  his.follow(all, 11, 0.055f, false, Gestures::calm, 0.055f);
  l = his.hand(all, false);
  CHECK(l.count == 2 && shows(l.on[0], 20, 0, 0.8f) && shows(l.on[1], 21, 0, 0.2f));
  his.follow(all, 11, 0.3f, false, Gestures::calm, 0.245f);
  CHECK(his.hand(all, false).count == 1);
  // Shared ones in turn: of the kind 3 first the second of the list, then the third, then the second again; its touch is 9 frames later than his.
  his.follow(all, 12, 0, false, Gestures::calm, 1);
  his.follow(all, 12, 0.5f, false, Gestures::calm, 0.5f);
  CHECK(his.hand(all, false).count == 1 && his.hand(all, false).on[0].clip == 41);
  for (const int clip : {42, 41}) {
    his.follow(all, clip == 42 ? 13 : 12, 0, false, Gestures::calm, 1);
    his.follow(all, clip == 42 ? 13 : 12, 0.5f, false, Gestures::calm, 0.5f);
    CHECK(his.hand(all, false).on[0].clip == clip);
  }
  // No sequence of its own: the first of his mood, the next one after its end, another at once when the mood changes, but not within 0.2 s.
  his.follow(all, 500, 0, false, Gestures::calm, 0);
  his.follow(all, 500, 0, false, Gestures::calm, 0.9f);
  CHECK(his.hand(all, false).on[0].clip == 100);
  his.follow(all, 500, 0, false, Gestures::calm, 0.2f), his.follow(all, 500, 0, false, Gestures::near_ball, 0.1f);
  CHECK(his.hand(all, false).on[1].clip == 102);
  his.follow(all, 500, 0, false, Gestures::near_ball, 0.15f), his.follow(all, 500, 0, false, Gestures::near_ball, 0.5f);
  CHECK(his.hand(all, false).count == 1 && his.hand(all, false).on[0].clip == 107);

  // Eyes: open for the time of the table (0.5 s at the start), then two frames on the way, three shut, two on the way back. Never while he may not.
  Blink eyes;
  int first = 0, shut = 0, seen = 0;
  for (int i = 1; i <= 60; ++i) {
    eyes.step(true, 0, 0.02f);
    if (eyes.share > 0) ++seen, first = first ? first : i;
    if (eyes.share == 1) ++shut;
  }
  CHECK(first == 2 && shut == 6 && seen == 14);  // at once after the start, for there was nothing to wait for; then after 0.5 s
  for (int i = 0; i < 200; ++i) eyes.step(false, 0, 0.02f);
  CHECK(eyes.share == 0);
  for (int i = 0; i < 20; ++i) { eyes.step(true, 0.3f, 0.02f); CHECK(eyes.share == 0); }  // 2.5 s to wait, the fourth of the table

  // Lids: 25 degrees is open and 0 shut on every face, whatever turn his own model has them open at.
  for (const float open : {25.0f, 30.0f, 20.0f}) CHECK(is(lid_of(25, open, false), 25) && is(lid_of(50, open, false), 75 - open) && is(lid_of(60, open, false), 85 - open) && is(lid_of(0, open, false), 25 - open));
  for (const float open : {-5.0f, -7.0f}) CHECK(is(lid_of(-5, open, true), -5) && is(lid_of(-35, open, true), -40 - open) && is(lid_of(0, open, true), -5 - open) && is(lid_of(10, open, true), 5 - open));

  std::vector<uint8_t> face;
  const auto number = [&](float f) { uint32_t w; std::memcpy(&w, &f, 4); row(face, {w}); };
  row(face, {0x45434146, 5});
  for (int i = 0; i < 16; ++i) number(float(i));
  row(face, {33, 6});
  for (uint32_t i = 0; i < 33; ++i) row(face, {212 + 12 * (32 - i)});  // the last bone first
  for (int i = 0; i < 99; ++i) number(float(i));
  const FaceShape shape = read_face_shape(face);
  CHECK(shape.eyes.y == 1 && shape.lids[0] == 9 && shape.lids[3] == 12 && shape.mouth.x == 13 && shape.moved.size() == 33 && shape.moved[32].z == 2 && shape.moved[0].x == 96);
  for (const bool cut : {false, true}) {
    bool refused = false;
    std::vector<uint8_t> wrong = face;
    if (cut) wrong.resize(300);
    else wrong[4] = 9;
    try { read_face_shape(wrong); } catch (const std::runtime_error&) { refused = true; }
    CHECK(refused);
  }

  bool refused = false;
  try { put(hand(5000, 1, 0, 1)); Sequences wrong({none, faces, left, right, hits, about}); } catch (const std::runtime_error&) { refused = true; }
  CHECK(refused);
  if (failures == 0) std::puts("gestures: ok");
  return failures != 0;
}
