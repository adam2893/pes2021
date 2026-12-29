// K7 research port: the Master League setup's contract remap and loan-end normalisation (not linked by production; see
// docs/oracle-poc-2026-11-24.md). Reconstructed from the read of three functions (addresses in db/seeds):
//   MLSetup_RemapContracts  0x14156B980 (first loop only: the per-player contract, wage, confederation and loan fixes, the +0x144 draw)
//   MLSetup_ContractYears   0x14156CE00 (years of contract a player keeps or draws)
//   MLSetup_NormalizeLoanEnds 0x141574A20
// The game functions read their world through EditData; here every input is a typed field or a RemapEnv query, so the logic can run on
// any state representation. Dates are the game's date words: year | month << 16 | day << 24.
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "competition/league_order.h"  // Xorshift128

namespace pes::research::k7 {

using DateWord = uint32_t;
constexpr DateWord kDateInvalid = 0x0000FFFFu;  // Date_Invalid: year 0xFFFF, month 0, day 0 (static initialiser 0x140222210)

constexpr DateWord make_date(int year, int month, int day) {
  return uint32_t(year & 0xFFFF) | uint32_t(month & 0xFF) << 16 | uint32_t(day & 0xFF) << 24;
}
constexpr int date_year(DateWord d) { return int(d & 0xFFFF); }
constexpr int date_month(DateWord d) { return int(d >> 16 & 0xFF); }
constexpr int date_day(DateWord d) { return int(d >> 24); }
// The game's date order: year, then month, then day (bytes compared unsigned).
constexpr bool date_before(DateWord a, DateWord b) {
  if (date_year(a) != date_year(b)) return date_year(a) < date_year(b);
  if (date_month(a) != date_month(b)) return date_month(a) < date_month(b);
  return date_day(a) < date_day(b);
}

// The player-record fields the three functions read or write (record offsets as comments).
struct ContractRecord {
  uint64_t ref = 0;           // +0x2C: the record's own squad ref (index | id << 32)
  uint32_t team0 = 0;         // +0x12C: team handle in squad slot 0
  DateWord contract = kDateInvalid;  // +0x138: contract end
  uint32_t w13c = 0;          // +0x13C: bits 0-3 the contract state (2, 3: no club contract)
  uint32_t w140 = 0;          // +0x140: bits 27-29 the club's confederation
  uint32_t w144 = 0;          // +0x144: bit 30 set by the draw of MLSetup_FlagPlayer (0x141574970)
  uint32_t w148 = 0;          // +0x148: bit 16 on loan (the league check of MLSetup_FlagPlayer tests it as byte +0x14A bit 0)
  int32_t wage = 0;           // +0x15C
  uint32_t loan_owner = 0;    // +0x160: the owning club while on loan
  DateWord w168 = 0;          // +0x168: a date the remap sets (2020-01-01 or 2020-07-01; meaning not read)
  DateWord loan_end = kDateInvalid;  // +0x16C
  int age = 0;                // Player_GetField 0x2D
  int f30 = 0;                // Player_GetField 0x30
};

// What the functions ask the rest of the game. Each query names the game function it stands for.
struct RemapEnv {
  uint64_t invalid_ref = 0;            // the invalid squad ref (.data 0x14351AE30: u16 low, u32 high at +4)
  uint32_t invalid_team = 0;           // Team_InvalidHandle
  DateWord season_start = 0;           // EditData +0x178946C
  int setup_setting = 0;               // EditData +0x1795D20 (0 or 3: "late" dates)
  uint64_t user_ref = 0;               // EditData +0x1819540 (a player ref; only id 0 matched on vanilla)
  int game_kind = 9;                   // GameMode_GetKind (9 = Master League)
  std::function<int32_t(uint64_t ref, uint32_t team)> wage;          // FUN_1415683B0 -> Finance_Player_WageValue
  std::function<uint32_t(uint32_t team)> confederation;              // Competition_Team_Confederation 0x1415111C0
  std::function<int(uint32_t team)> league_regulation;              // Competition_Team_GetLeagueRegulation 0x141510280, mode 0
  std::function<int(int regulation)> calendar_type;                 // Regulation_GetCalendarType 0x1415762A0
  std::function<DateWord(int event_type)> event_date;               // Date_FromMonthDay 0x141575680
};

// Years of contract (MLSetup_ContractYears): a contract that is missing or ends on or before the season start draws 1 + below(2, 3, 5 or 2
// by age); a later one keeps the whole years from the season start to its end moved onto the window dates (event types 5 and 8).
int contract_years(const ContractRecord& p, const RemapEnv& env, pes::competition::Xorshift128& rng);

// The first loop of MLSetup_RemapContracts over the player table in order. Records whose ref is the invalid ref are skipped.
void remap_contracts(std::span<ContractRecord> players, const RemapEnv& env, pes::competition::Xorshift128& rng);

// MLSetup_NormalizeLoanEnds: loan ends moved onto the window dates (event types 0x11 and 0xF), stepped back a year at a time while after the
// contract end; with `drop`, a loan ending before the season start is dropped; an invalid loan is cleared.
void normalize_loan_ends(std::span<ContractRecord> players, const RemapEnv& env, bool drop);

}  // namespace pes::research::k7
