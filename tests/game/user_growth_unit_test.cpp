// MLUser_TrainingTable_Accumulate (FUN_1412DB3A0, ml::growth_accumulate): the three id ranges as read from the decompile
// (private-reference/b10/dec5/0x1412db3a0.c). No data needed.
#include <cstdio>

#include "ml/user_growth.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static bool step(int16_t start, int id, int n, int16_t after, int carry) {
  int16_t a = start;
  const int c = pes::ml::growth_accumulate(a, id, n);
  return a == after && c == carry;
}

int main() {
  // ids 0 and 14..59: carry by 10000, remainder kept in 0..9999 (with the game's -10000 quirk)
  CHECK(step(5145, 20, -13, 5132, 0));
  CHECK(step(9990, 20, 25, 15, 1));
  CHECK(step(9990, 20, 20015, 5, 3));
  CHECK(step(5, 20, -10, 9995, -1));
  CHECK(step(0, 20, -10000, 10000, -2));
  CHECK(step(100, 0, 50, 150, 0));
  // ids 1..13: capped at 10000; 1 when crossing 5000 from below, 2 when reaching the cap
  CHECK(step(4990, 5, 20, 5010, 1));
  CHECK(step(4000, 5, 500, 4500, 0));
  CHECK(step(4000, 5, 7000, 10000, 2));
  CHECK(step(6000, 5, 3000, 9000, 0));
  CHECK(step(6000, 5, 5000, 10000, 2));
  CHECK(step(10000, 5, -50, 10000, 0));
  // ids 60..107: capped at 10000, 1 on reaching it
  CHECK(step(9000, 60, 999, 9999, 0));
  CHECK(step(9000, 60, 1000, 10000, 1));
  CHECK(step(10000, 0x6B, 5, 10000, 0));
  // above 0x6B: nothing
  CHECK(step(7, 0x6C, 5, 7, 0));
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
