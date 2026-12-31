// pesdb table readers (Player, Team, Competition, CompetitionEntry, CompetitionKind, CompetitionRegulation, Country,
// SpecialPlayerAssignment).
// Format-level records only: unknown bytes are kept raw, not named. Notes: docs/formats/pesdb.md
// Field layouts come from FootballLife (MIT, Matozanato); see CREDITS.md.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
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
                 kEntrySize = 12, kKindSize = 88, kRegulationSize = 2352, kDerbySize = 12,
                 kAssignmentSize = 16, kCountrySize = 1420, kCoachSize = 100, kSpecialAssignmentSize = 16, kTacticSize = 12, kTacticSlotSize = 12;

struct Player {  // Player.bin record, 312 bytes
  uint32_t home_club = 0;      // +0x00, a club team id, 0 = none -> record +0x14C as id << 14 (Pesdb_LoadPlayerRecord 0x1414F8420; 17,289 of 17,289, probe 64)
  uint32_t loan_owner = 0;     // +0x04, owning club team id, 0 = no loan (probable: probes 22/23)
  uint32_t loan_end = 0;       // +0x10 low 25 bits, decimal YYYYMMDD (probable)
  uint32_t id = 0;             // +0x08
  uint32_t contract_end = 0;   // +0x0C low 25 bits, decimal YYYYMMDD, 0 = none (probable: creation contracts, FINDINGS 2026-11-20)
  uint32_t playing_style = 0;  // bit 155 w5
  uint32_t height_cm = 0;      // bit 216 w7 +100
  uint32_t nationality = 0;    // bit 233 w9
  uint32_t weight_kg = 0;      // bit 256 w7 +30
  uint32_t age = 0;            // bit 408 w6 +15
  uint32_t registered_position = 0;  // bit 434 w4, 0 GK .. 12 CF
  bool phase_19 = false;             // dword +0x3C bit 18: the loader sets the development phase (+0x150) to 0x13 (Pesdb_LoadPlayerRecord)
  uint32_t field_0x30 = 0;           // bit 451 w3, 0..7 (club strength adds min(v,7); probable: 555/555 ranking capture)
  // Copied into the new-career player record (probe 52 creation dump, 17,289 of 17,289 players each; FINDINGS 2026-11-20):
  uint32_t stored_value = 0;   // bits 160..183 -> record +0x174, the value Finance_Player_Value returns while the rating is unchanged
  uint32_t value_bonus = 0;    // bits 184..191 (byte 0x17) -> record +0x149, adds value_bonus / 500 to the wage and value factors
  uint32_t stored_wage = 0;    // bits 192..215 -> record +0x170, a wage used as is instead of the wage rule (29 players non-zero)
  // Further fields the new-career player record holds (probe 52 creation dump, 17,289 of 17,289 players each; FINDINGS 2026-11-20, K1):
  uint32_t field_0x28 = 0;     // bit 438 w3: Player_GetField 0x28's companion, memory dword 5 bits 28-30
  uint32_t injury_res = 0;     // bit 458 w2: Player_GetField 0x29
  uint32_t field_0x2c = 0;     // bit 454 w2: Player_GetField 0x2C
  uint64_t skills = 0;         // the 64 skill flags of Player_GetField 0x40..0x7F, bit k = flag 0x40 + k (44 used; see kSkillBits in pesdb.cpp)
  std::array<std::string, 4> names;  // +0x44, 4 x 61 bytes UTF-8: full, shirt, screen, printed
  std::array<uint8_t, kPlayerSize> raw{};  // whole record; use bit_field() for the other fields
};

struct Team {  // Team.bin record, 1532 bytes
  uint32_t coach = 0;        // +0x00: Coach.bin id (659 of 659 coach records of the captures)
  uint32_t id = 0;           // +0x08
  uint32_t country = 0;      // bit 562 w9 (probable: 80 of 80 continental-draw keys)
  uint32_t category = 0;     // bits 636-639 (dword +0x4C >> 28; vanilla uses 0-7): 2 other European club, 6 other South American, 7 other, 1 classics, 5 ML default, 0 rest (probable: ML record order)
  uint32_t tier = 0;         // bit 571 w4 -> team record +0x63C bits 5..8 (confirmed: 659 of 659 clubs, probe 23)
  // Bits 416..439 (the u32 at byte 0x34, low 24 bits) -> team record +0x644, the preset transfer budget (0 = computed from the squad):
  // 659 of 659 clubs (probe 52). Widths 22 to 24 all fit (bits 22 and 23 are 0 in every record); the top byte of that u32 is
  // another field whose meaning is not known.
  uint32_t preset_transfer = 0;
  // Bit 671: set on exactly the 102 national teams, clear on the 557 other ML teams (probable: probe 52, 659 of 659 against
  // team record +0x420 bits 26-28 == 1). Pesdb_LoadTeams reads this bit into team +0x420 bits 26-28 (value 1).
  bool national = false;
  // Bit 669: set on World Selection only (id 5129), the one team whose record +0x420 bits 26-28 hold 2 at the career setup entry (probable:
  // probe 54, 669 of 669 teams: class 1 when bit 671 is set, 2 when bit 669 is set, 0 otherwise; a single class-2 example).
  bool selection = false;
  bool pool_first = false;  // bit 675 (dword 0x15 bit 3): Pesdb_LoadTeams copies it to team record +0x420 bit 25
  bool favoured_coach = false;  // bit 672: Pesdb_LoadTeams copies it to the coach record, +0x38 bit 14 (ml/coaches.h)
  // u16 at byte 0x3C -> team record +0x294, the home stadium (confirmed for 656 of 659; the 3 records holding 0 are 29 in memory).
  uint16_t stadium = 0;
  std::string name;          // +0x170, 70 bytes
  std::vector<uint8_t> raw;
};

struct Competition {  // Competition.bin record, 36 bytes
  uint8_t area = 0;    // byte 3 >> 3 (25 = national-team competitions: FIFA_WORLD_CUP, EURO, COPA_AMERICA)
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

struct Derby {  // Derby.bin record, 12 bytes: related club pair (ids, not handles)
  uint32_t team_a = 0;  // +0
  uint32_t team_b = 0;  // +4
  uint32_t c = 0;       // +8 raw
  uint32_t x = 0;       // c & 0x1ff
  uint32_t kind = 0;    // (c >> 10) & 3; 2 and 3 do not count as related for the league order
};

struct PlayerAssignment {  // PlayerAssignment.bin record, 16 bytes: one player on one team's roster
  uint32_t row_id = 0;     // +0
  uint32_t player_id = 0;  // +4
  uint32_t team_id = 0;    // +8
  uint32_t shirt = 0;      // dword at +0xC bits 0-9
  uint32_t order = 0;      // dword at +0xC bits 10-15 (squad order; first 11 start)
  bool captain = false;    // dword at +0xC bit 21: the team's captain (the team loader makes the first such row of a team the captain)
  uint8_t takes = 0;       // bit i: set-piece role i (PlayerAssignment_GetRoleFlag 0x1414F06A0); the first such row of a team as with the captain
};

// SpecialPlayerAssignment.bin record, 16 bytes: one player on one special list. The kinds are named in SpecialPlayerAssignmentKind.bin
// (136-byte records, kind byte at +1, code at +4): 1 ML_NEWFACE_EURO, 2 ML_NEWFACE_SAMERICA, 3 ML_NEWFACE_ASIA, 4 ML_NEWFACE_J_LEAGUE,
// 5 EXTRA, 6 MONTAGE_PRESET, 7 JAPAN_RESERVE, 8 ML_COACH, 9 ML_COACH_LEGEND. The game holds kind k as the sorted id list k - 1 at EditData
// +0x184DB1C (confirmed: probe 54, the nine lists equal the file's rows).
struct SpecialPlayerAssignment {
  uint32_t player_id = 0;  // +0
  uint32_t field4 = 0;     // +4: 0 except on 86 EXTRA rows (meaning not known)
  uint32_t order = 0;      // +8
  uint32_t kind = 0;       // +0xC
};

// Tactics.bin record, 12 bytes (two per team in vanilla: 1338 of them). The team loader FUN_1414F5120 keys them by team id and writes
// each into one of the two tactic blocks of the team's formation record (+0x40 + 0xA0 * block). confirmed: both blocks' sliders equal
// the creation dump for 659 of 659 teams (probe 52).
struct Tactic {
  uint32_t id = 0;       // +0, the key of its TacticsFormation rows
  uint32_t team_id = 0;  // +4
  uint32_t bits = 0;     // +8: bit 24 the block; sliders (each stored + 1): bits 4-7, 19-20, 8-11, 0-3, 21-22 (more flags, not used here)
  int block() const { return int(bits >> 24 & 1); }
  uint32_t field(int shift, int width) const { return bits >> shift & ((1u << width) - 1); }
};

// TacticsFormation.bin record, 12 bytes: one formation slot of one tactic (66 per team in vanilla: 3 kinds x 11 slots x 2 blocks).
// The loader writes the position code and the (x, y) pair of slot `slot` in sub-block `kind` (0, 1, 2) of the tactic's block.
// confirmed: kind 0 of block 0 is the dump's formation positions (+0x40, 11 bytes) for 659 of 659 teams (probe 52).
struct TacticSlot {
  uint32_t tactic_id = 0;  // +0
  uint32_t position = 0;   // +4: raw position code
  uint8_t x = 0, y = 0;    // +8, +9
  uint8_t slot = 0;        // dword +8 bits 16-19
  uint8_t kind = 0;        // dword +8 bits 20-21
};

struct Coach {  // Coach.bin record, 100 bytes (677 of them): a manager
  uint32_t id = 0;            // +0
  uint16_t country = 0;       // +4 bits 0..8, as Country::id
  std::string name;           // +0x36, UTF-8 (a Japanese one stands before it)
};

struct Country {  // Country.bin record, 1420 bytes (214 records)
  uint16_t id = 0;            // bits 10..18: the country id Team.bin bit 562 and Player.bin bit 233 use (probable: 102 of 102 nations)
  uint16_t place = 0;         // bits 0..9: its place in the original's lists
  uint8_t region = 0;         // byte 4: 1 Asia, 2 Europe, 3 Africa, 4 North America, 5 South America, 6 Oceania (guess, from names)
  std::map<std::string, std::string> names;  // by the folder of a language's texts ("eng", "use", ...); slots of 0x46 bytes from 0x4E on
  uint8_t confederation = 0;  // byte 5: 2 UEFA, 3 AFC, 4 CONMEBOL, 5 CAF, 6 CONCACAF, 7 OFC (probable: the nations' ML kinds, 102 of 102)
};

struct CompetitionKind {  // CompetitionKind.bin record, 88 bytes
  uint8_t id = 0;        // +0, 1..9
  std::string name;      // +0x04, 61 bytes (Japanese UTF-8)
  std::string code;      // +0x41, 23 bytes, e.g. "PLAYOFF"
  std::array<uint8_t, 3> unknown{};  // +1..+3 (byte 1 varies per row; meaning unknown)
};

struct CompetitionRegulation {  // CompetitionRegulation.bin record, 2352 bytes
  uint16_t id = 0;       // +0x02; replicas are master + (group+1) * 1024
  uint8_t parent = 0;    // +0x06, parent regulation (0 = main row)
  uint8_t comp_id = 0;   // +0x08, Competition.id
  uint8_t group = 0;     // +0x0a, 0xff = main row
  uint8_t teams = 0;     // +0x0b bits 0-5
  bool seeded = false;   // +0x0b bit 6
  uint8_t ml_class = 0;  // 6 bits at bit 108 (+0x0d bit 4); meaning unknown, 49-53 on the KONAMI rows
  uint8_t date_mode = 0; // 3 bits at bit 137 (+0x11 bit 1); the fixture-date filter mode (in-memory +0x300 >> 29)
  // 2 bits at bit 143: non-zero exactly for the regulations whose in-memory type (+0x308 >> 23 & 0x3F) passes the league test of
  // 0x1414CF750 (mask 0xF9C2), over the 199 live regulations of probe 52 (probable as a test; the field's own meaning is a guess).
  uint8_t league_bits = 0;
  std::string name_en;   // +0x1e0 (one of ~12 language slots)
  std::string code;      // +0x41f, 32 bytes, e.g. "ENGLAND_D1_LEAGUE"
  std::vector<uint8_t> raw;
};

// Ability values by getter id 0..0x28 (the order the exe's player getter uses; fidelity: probable, verified
// only through the 330 team ratings): 0 registered position, 1..0xd position ratings, rest abilities (+40).
constexpr size_t kGetterCount = 0x29;
std::array<int32_t, kGetterCount> player_getters(const Player& p);

// Each takes the table file as stored (wrapped or already unwrapped). Throws Error when the
// unwrapped size is not a whole number of records.
std::vector<Player> parse_players(const uint8_t* data, size_t size);
std::vector<Team> parse_teams(const uint8_t* data, size_t size);
std::vector<Competition> parse_competitions(const uint8_t* data, size_t size);
std::vector<CompetitionEntry> parse_entries(const uint8_t* data, size_t size);
std::vector<PlayerAssignment> parse_assignments(const uint8_t* data, size_t size);
std::vector<Derby> parse_derbies(const uint8_t* data, size_t size);
std::vector<CompetitionKind> parse_kinds(const uint8_t* data, size_t size);
// The competition's name in a language, by its folder in the game's files ("eng", "use"); "" for a folder that is not known.
std::string regulation_name(const CompetitionRegulation& r, const std::string& language);
std::vector<CompetitionRegulation> parse_regulations(const uint8_t* data, size_t size);
std::vector<Country> parse_countries(const uint8_t* data, size_t size);
std::vector<Coach> parse_coaches(const uint8_t* data, size_t size);
std::vector<SpecialPlayerAssignment> parse_special_assignments(const uint8_t* data, size_t size);
std::vector<Tactic> parse_tactics(const uint8_t* data, size_t size);
std::vector<TacticSlot> parse_tactic_slots(const uint8_t* data, size_t size);

}  // namespace pes::pesdb
