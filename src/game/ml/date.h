// Date words of the Master League and the game's calendar: one implementation for the whole ML code.
//
// A date word is u16 year | u8 month << 16 | u8 day << 24. The calendar has no 29 February. Every date addition in the ML code uses
// February = 28 (inline month-length masks; Date_DaysBetween 0x140AC53D0). The month table at 0x142979940 maps a date to a day index
// 0..364 (FUN_1414c90f0, February 31..58), and the per-day record table at edit+0x16038A8 holds 365 slots (0x16D). So years have 365
// days, and 1 March is day 59 in every year, leap years included.
//
// Supported domain: valid dates (year below 0xFFFF, month 1-12, day 1 to the month's length) and the exact Date_Invalid word. The
// callers build their dates from the calendar's events and from contract years and months, so they stay inside it. Outside it the game's
// own day count is defined by its stepping loop, and for some words that loop never ends (FINDINGS 2026-11-25, K7 stage 3), so
// days_between does not reproduce it.
#pragma once
#include <cstdint>

namespace pes::ml {

// Date_Invalid (0x1437F47F8, set by the static initialiser 0x140222210): year 0xFFFF, month 0, day 0. The game compares all four bytes.
constexpr uint32_t kDateInvalid = 0x0000FFFFu;

constexpr uint32_t make_date(int y, int m, int d) { return uint32_t(y) | uint32_t(m) << 16 | uint32_t(d) << 24; }
// A decimal YYYYMMDD date of the pesdb files (Player.bin contract and loan ends); 0 = none -> Date_Invalid.
constexpr uint32_t date_from_yyyymmdd(uint32_t v) { return v == 0 ? kDateInvalid : make_date(int(v / 10000), int(v / 100 % 100), int(v % 100)); }
constexpr int date_year(uint32_t d) { return int(d & 0xFFFF); }
constexpr int date_month(uint32_t d) { return int(d >> 16 & 0xFF); }
constexpr int date_day(uint32_t d) { return int(d >> 24); }
// Year 0xFFFF: no date (Date_Invalid and the other words the game stores for a cleared date, such as 0xFFFFFFFF).
constexpr bool has_date(uint32_t d) { return date_year(d) != 0xFFFF; }

// February 28; April, June, September and November 30 (Date_DaysBetween's mask 0xA50); the other months 31.
constexpr int month_length(int m) { return m == 2 ? 28 : (m >= 0 && m < 12 && (0xA50 >> m & 1)) ? 30 : 31; }
constexpr bool is_invalid_date(uint32_t d) { return d == kDateInvalid; }
// The game's date order: year, then month, then day, each unsigned (Date_Invalid, year 0xFFFF, is after every date).
constexpr bool date_before(uint32_t a, uint32_t b) {
  if (date_year(a) != date_year(b)) return date_year(a) < date_year(b);
  if (date_month(a) != date_month(b)) return date_month(a) < date_month(b);
  return date_day(a) < date_day(b);
}
constexpr bool is_supported_date(uint32_t d) {
  return has_date(d) && date_month(d) >= 1 && date_month(d) <= 12 && date_day(d) >= 1 && date_day(d) <= month_length(date_month(d));
}

// Days since 1 January of year 0 on the 365-day calendar (only differences and the inverse matter); the month is clamped to 1-12.
int64_t day_number(uint32_t date);
uint32_t date_from_day_number(int64_t n);
int day_of_year(uint32_t date);  // 0-based

// Date_DaysBetween (0x140AC53D0): the days between two dates, without sign (the game does not tell past from future). 0 when the words
// are equal or either is Date_Invalid, as in the game. Also 0 when either word is outside the supported domain; on valid dates this is
// the game's day-by-day count (spec_date_days.py: equal on every valid pair).
int days_between(uint32_t a, uint32_t b);

}  // namespace pes::ml
