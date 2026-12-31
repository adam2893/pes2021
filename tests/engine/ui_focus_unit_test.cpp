// Synthetic tests (no game data) of moving the focus: the rhythm of a held button and the choice of the next rectangle.
#include <cstdio>
#include <vector>

#include "ui/focus.h"

using namespace pes::ui;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static Box at(float x, float y, float w = 100, float h = 100) { return {x, y, x + w, y + h}; }

int main() {
  constexpr Step up{Direction::up, true}, down{Direction::down, true}, left{Direction::left, true}, right{Direction::right, true};
  const auto held = [](Step s) { s.fresh = false; return s; };
  {
    // two rows: 0 1 2 / 3 4
    const std::vector<Box> b{at(100, 100), at(300, 100), at(500, 100), at(100, 300), at(300, 300)};
    CHECK(next_choice(b, 0, right, true) == 1u);
    CHECK(next_choice(b, 1, left, true) == 0u);
    CHECK(next_choice(b, 1, down, true) == 4u);
    CHECK(next_choice(b, 4, up, true) == 1u);
    CHECK(next_choice(b, 2, down, true) == 4u);          // nothing straight below: the nearest aside
    CHECK(next_choice(b, 2, right, true) == 0u);         // round to the other edge, in the same row
    CHECK(next_choice(b, 0, left, true) == 2u);
    CHECK(next_choice(b, 4, down, true) == 1u);          // round, in the same column
    CHECK(next_choice(b, 0, up, true) == 3u);
    CHECK(!next_choice(b, 2, held(right), true));        // a held button stops at the edge
    CHECK(!next_choice(b, 0, held(up), true));
    CHECK(next_choice(b, 0, held(right), true) == 1u);
    CHECK(!next_choice(b, 2, right, false));       // nor does a screen that does not go round
    CHECK(next_choice(b, 0, right, false) == 1u);
  }
  CHECK(!next_choice(std::vector<Box>{at(0, 0)}, 0, down, true));   // alone: round to itself = stays
  {
    // straight ahead but far, or aside but near: middle to middle counts double when it leads aside
    const std::vector<Box> b{at(0, 0), at(600, 0), at(150, 150)};
    CHECK(next_choice(b, 0, right, true) == 2u);         // aside: 2 * 212 - 150 = 274; straight: 500
    const std::vector<Box> c{at(0, 0), at(200, 0), at(150, 150)};
    CHECK(next_choice(c, 0, right, true) == 1u);
  }
  CHECK(!next_choice(std::vector<Box>{at(0, 0), at(0.9f, 300)}, 0, held(right), true));   // less than a unit aside is the same column
  {
    DirectionRepeat r;
    using B = DirectionRepeat::Buttons;
    const B none{}, d{false, true, false, false}, both{true, true, false, false};
    auto s = r.step(1000, d, d);
    CHECK(s && s->direction == Direction::down && s->fresh);
    CHECK(!r.step(1333, d, none));                 // more than 333, not 333
    s = r.step(1334, d, none);
    CHECK(s && !s->fresh);
    CHECK(!r.step(1400, d, none));
    CHECK(r.step(1401, d, none));
    CHECK(!r.step(1410, both, B{true}));           // a second button does not come before its time
    s = r.step(1468, both, none);
    CHECK(s && s->direction == Direction::up);     // up counts before down
    CHECK(!r.step(1469, none, none));
    CHECK(r.step(1470, d, d));                     // after letting go: at once
    CHECK(!r.step(1700, d, none));                 // and slow again
  }
  {   // The steps of the running original on its page of the game plan: a 4-2-3-1 and a list of 12 rows.
    enum { gk, kompany, kana, murillo, cobbaut, lokonga, zulj, doku, amuzu, vlap, joveljic, list };
    constexpr float places[11][2] = {{239, 537}, {189, 433}, {291, 433}, {393, 412}, {87, 412}, {189, 351}, {291, 351}, {393, 229}, {87, 229}, {240, 229}, {240, 107}};
    std::vector<Box> b;
    for (const auto& p : places) b.push_back({p[0] - 37.5f, p[1] - 43.5f, p[0] + 37.5f, p[1] + 43.5f});
    for (int i = 0; i < 12; ++i) b.push_back(at(504, 8 + 42 * float(i), 76, 40));
    const auto to = [&](size_t from, Direction d) { return next_around(b, from, d, list).value_or(from); };
    CHECK(to(gk, Direction::right) == murillo && to(gk, Direction::down) == gk);
    CHECK(to(murillo, Direction::right) == list + 9 && to(murillo, Direction::left) == kana && to(murillo, Direction::up) == doku);
    CHECK(to(kana, Direction::left) == kompany && to(kompany, Direction::left) == cobbaut && to(cobbaut, Direction::left) == cobbaut);
    CHECK(to(cobbaut, Direction::up) == amuzu && to(amuzu, Direction::up) == joveljic && to(joveljic, Direction::up) == joveljic);
    CHECK(to(joveljic, Direction::right) == doku && to(doku, Direction::right) == list + 5);
    CHECK(to(list + 9, Direction::left) == murillo && to(list + 9, Direction::right) == list + 9);
    for (size_t i = list; i + 1 < b.size(); ++i) CHECK(to(i, Direction::down) == i + 1 && to(i + 1, Direction::up) == i);
  }
  std::printf("ui focus: %s\n", failures ? "FAILED" : "ok");
  return failures != 0;
}
