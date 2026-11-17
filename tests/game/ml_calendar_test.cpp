// The game's calendar has no 29 February (see ml_day.cpp): day numbers and day-of-year follow 365-day years in leap years too.
#include <cstdio>
#include "ml/ml_day.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

// The game's own conversions, transcribed from the decompiles: Date_ToDayIndex (0x1414C90F0) looks the month up in the table at 0x142979940 (12 triples
// {month, first day index, last day index}, read from the exe: 1/0/30, 2/31/58, 3/59/89, ... 12/334/364) and returns first + day - 1;
// Date_FromYearDay (0x1414C9270) finds the month whose range holds the index and returns day = index - first + 1.
static const int kGame[12][3] = {{1, 0, 30}, {2, 31, 58}, {3, 59, 89}, {4, 90, 119}, {5, 120, 150}, {6, 151, 180},
                                 {7, 181, 211}, {8, 212, 242}, {9, 243, 272}, {10, 273, 303}, {11, 304, 333}, {12, 334, 364}};
static int game_to_day_index(int month, int day) { for (const auto& r : kGame) if (r[0] == month) return r[1] + day - 1; return 0; }
static uint32_t game_from_year_day(int year, int idx) {
  for (const auto& r : kGame) if (idx >= r[1] && idx <= r[2]) return make_date(year, r[0], idx - r[1] + 1);
  return 0;
}

int main() {
  for (int y : {2023, 2024, 2025})
    for (int idx = 0; idx < 365; ++idx) {
      const uint32_t g = game_from_year_day(y, idx);
      CHECK(g != 0 && game_to_day_index(int(g >> 16 & 0xFF), int(g >> 24)) == idx);
      CHECK(day_of_year(g) == idx);                                                       // the engine's day word equals the game's day index
      CHECK(date_from_day_number(day_number(make_date(y, 1, 1)) + idx) == g);              // and the date it advances to
    }
  // The pairs asked for: 28 February, 1 March, 31 December of a leap year (2024) and its neighbours.
  CHECK(day_of_year(make_date(2024, 2, 28)) == 58 && day_of_year(make_date(2024, 3, 1)) == 59 && day_of_year(make_date(2024, 12, 31)) == 364);
  CHECK(date_from_day_number(day_number(make_date(2024, 12, 31)) + 1) == make_date(2025, 1, 1));
  for (int y : {2021, 2024, 2028}) {
    CHECK(day_of_year(make_date(y, 3, 1)) == 59);
    CHECK(day_of_year(make_date(y, 12, 31)) == 364);
    CHECK(day_number(make_date(y + 1, 1, 1)) - day_number(make_date(y, 1, 1)) == 365);
  }
  CHECK(day_of_year(make_date(2021, 7, 1)) == 181);  // the game's ML creation day counter
  CHECK(date_from_day_number(day_number(make_date(2024, 2, 28)) + 1) == make_date(2024, 3, 1));
  int64_t n = day_number(make_date(2019, 1, 1));
  for (int k = 0; k < 365 * 12; ++k, ++n) {
    const uint32_t d = date_from_day_number(n);
    if (day_number(d) != n) { CHECK(false); break; }
  }
  return fails ? 1 : 0;
}
