// pesdb table readers (Player, Team, Competition, CompetitionEntry, CompetitionKind).
// Format-level records only: unknown bytes are kept raw, not named. Notes: docs/formats/pesdb.md
// Field layouts come from FootballLife (MIT, Matozanato); see CREDITS.md.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace pes::pesdb {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// A table file is "ff 10 81 'WESYS' u32 zsize u32 usize" + zlib stream (zsize+16 == file size).
// Input without the WESYS tag is returned unchanged. Output capped at 256 MiB. Throws Error.
std::vector<uint8_t> unwrap(const uint8_t* data, size_t size);

// Little-endian bit field: bit 0 is the lowest bit of byte 0. width <= 32. Throws if out of range.
uint32_t bit_field(const uint8_t* rec, size_t rec_size, size_t bit, unsigned width);

constexpr size_t kPlayerSize = 312, kTeamSize = 1532, kCompetitionSize = 36,
                 kEntrySize = 12, kKindSize = 88;

struct Player {  // Player.bin record, 312 bytes
  uint32_t id = 0;             // +0x08
  uint32_t playing_style = 0;  // bit 155 w5
  uint32_t height_cm = 0;      // bit 216 w7 +100
  uint32_t nationality = 0;    // bit 233 w9
  uint32_t weight_kg = 0;      // bit 256 w7 +30
  uint32_t age = 0;            // bit 408 w6 +15
  uint32_t registered_position = 0;  // bit 434 w4, 0 GK .. 12 CF
  std::array<std::string, 4> names;  // +0x44, 4 x 61 bytes UTF-8: full, shirt, screen, printed
  std::array<uint8_t, kPlayerSize> raw{};  // whole record; use bit_field() for the other fields
};

struct Team {  // Team.bin record, 1532 bytes
  uint32_t first_dword = 0;  // +0x00 (manager Coach id per inventory, unverified)
  uint32_t id = 0;           // +0x08
  std::string name;          // +0x170, 70 bytes
  std::vector<uint8_t> raw;
};

struct Competition {  // Competition.bin record, 36 bytes
  uint8_t area = 0;    // byte 3 >> 3
  uint8_t parent = 0;  // byte 4
  uint8_t id = 0;      // byte 5
  uint8_t flags = 0;   // byte 6
  std::string code;    // +0x08, 28 bytes
  std::array<uint8_t, kCompetitionSize> raw{};
};

struct CompetitionEntry {  // CompetitionEntry.bin record, 12 bytes
  uint32_t team_id = 0;  // +0
  uint32_t row_id = 0;   // +4
  uint32_t comp_id = 0;  // low byte of dword at +8
  uint32_t slot = 0;     // dword at +8 >> 8 (1-based)
};

struct CompetitionKind {  // CompetitionKind.bin record, 88 bytes
  uint8_t id = 0;        // +0, 1..9
  std::string name;      // +0x04, 61 bytes (Japanese UTF-8)
  std::string code;      // +0x41, 23 bytes, e.g. "PLAYOFF"
  std::array<uint8_t, 3> unknown{};  // +1..+3 (byte 1 varies per row; meaning unknown)
};

// Each takes the table file as stored (wrapped or already unwrapped). Throws Error when the
// unwrapped size is not a whole number of records.
std::vector<Player> parse_players(const uint8_t* data, size_t size);
std::vector<Team> parse_teams(const uint8_t* data, size_t size);
std::vector<Competition> parse_competitions(const uint8_t* data, size_t size);
std::vector<CompetitionEntry> parse_entries(const uint8_t* data, size_t size);
std::vector<CompetitionKind> parse_kinds(const uint8_t* data, size_t size);

}  // namespace pes::pesdb
