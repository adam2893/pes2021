#include "formats/pesdb/pesdb.h"

#include <zlib.h>

#include <cstring>
#include <map>

namespace pes::pesdb {
namespace {

constexpr size_t kMaxOut = 256u << 20;

uint32_t u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }

// NUL-terminated string inside a fixed slot.
std::string cstr(const uint8_t* p, size_t n) {
  const void* z = std::memchr(p, 0, n);
  return std::string(reinterpret_cast<const char*>(p), z ? static_cast<const uint8_t*>(z) - p : n);
}

// Unwraps and checks the size; returns the raw table.
std::vector<uint8_t> table(const uint8_t* d, size_t n, size_t rec, const char* what) {
  auto raw = unwrap(d, n);
  if (raw.size() % rec != 0) throw Error(std::string(what) + ": size is not a multiple of the record size");
  return raw;
}

}  // namespace

std::vector<uint8_t> unwrap(const uint8_t* d, size_t n) {
  if (n < 8 || std::memcmp(d + 3, "WESYS", 5) != 0) return std::vector<uint8_t>(d, d + n);
  if (n < 16) throw Error("WESYS: truncated header");
  const uint32_t zsize = u32(d + 8), usize = u32(d + 12);
  if (zsize != n - 16) throw Error("WESYS: compressed size does not match file size");
  if (usize > kMaxOut) throw Error("WESYS: output too large");
  std::vector<uint8_t> out(usize);
  uLongf got = usize;
  if (uncompress(out.data(), &got, d + 16, zsize) != Z_OK || got != usize) throw Error("WESYS: bad zlib stream");
  return out;
}

uint32_t bit_field(const uint8_t* rec, size_t rec_size, size_t bit, unsigned width) {
  if (width == 0 || width > 32 || bit + width > rec_size * 8) throw Error("bit_field out of range");
  uint64_t v = 0;  // at most 5 bytes touched
  const size_t first = bit / 8, last = (bit + width - 1) / 8;
  for (size_t i = last + 1; i-- > first;) v = (v << 8) | rec[i];
  return static_cast<uint32_t>((v >> (bit % 8)) & ((uint64_t(1) << width) - 1));
}

// Player.bin bit of skill flag k (Player_GetField 0x40 + k), k = 0..43; flags 44..63 are never set. Each matches the in-memory flag for
// 17,289 of 17,289 players of the probe 52 creation dump (FINDINGS 2026-11-20, K1).
static const unsigned kSkillBits[44] = {529, 447, 520, 519, 485, 497, 482, 528, 525, 495, 527, 513, 524, 505, 511, 507, 484, 483, 493, 515, 488, 490,
                                        521, 522, 491, 504, 517, 530, 492, 516, 486, 512, 501, 502, 506, 500, 494, 499, 496, 503, 523, 287, 518, 487};

std::vector<Player> parse_players(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kPlayerSize, "Player");
  std::vector<Player> out(raw.size() / kPlayerSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kPlayerSize];
    Player& p = out[i];
    std::memcpy(p.raw.data(), r, kPlayerSize);
    p.id = u32(r + 8);
    p.home_club = u32(r + 0);
    p.loan_owner = u32(r + 4);
    p.phase_19 = (u32(r + 0x3C) >> 18 & 1) != 0;
    p.loan_end = u32(r + 0x10) & 0x1ffffff;
    p.contract_end = u32(r + 0x0C) & 0x1ffffff;
    p.playing_style = bit_field(r, kPlayerSize, 155, 5);
    p.height_cm = bit_field(r, kPlayerSize, 216, 7) + 100;
    p.nationality = bit_field(r, kPlayerSize, 233, 9);
    p.weight_kg = bit_field(r, kPlayerSize, 256, 7) + 30;
    p.age = bit_field(r, kPlayerSize, 408, 6) + 15;
    p.registered_position = bit_field(r, kPlayerSize, 434, 4);
    p.field_0x30 = bit_field(r, kPlayerSize, 451, 3);
    p.stored_value = bit_field(r, kPlayerSize, 160, 24);
    p.value_bonus = bit_field(r, kPlayerSize, 184, 8);
    p.stored_wage = bit_field(r, kPlayerSize, 192, 24);
    p.field_0x28 = bit_field(r, kPlayerSize, 438, 3);
    p.injury_res = bit_field(r, kPlayerSize, 458, 2);
    p.field_0x2c = bit_field(r, kPlayerSize, 454, 2);
    for (size_t k = 0; k < sizeof kSkillBits / sizeof kSkillBits[0]; ++k)
      if (bit_field(r, kPlayerSize, kSkillBits[k], 1)) p.skills |= uint64_t(1) << k;
    for (size_t k = 0; k < 4; ++k) p.names[k] = cstr(r + 0x44 + k * 0x3d, 0x3d);
  }
  return out;
}

std::vector<Team> parse_teams(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kTeamSize, "Team");
  std::vector<Team> out(raw.size() / kTeamSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kTeamSize];
    out[i].coach = u32(r);
    out[i].id = u32(r + 8);
    out[i].country = bit_field(r, kTeamSize, 562, 9);
    out[i].category = bit_field(r, kTeamSize, 636, 4);  // dword +0x4C >> 28, as Pesdb_BuildEntryTable reads it
    out[i].tier = bit_field(r, kTeamSize, 571, 4);
    out[i].preset_transfer = bit_field(r, kTeamSize, 416, 24);
    out[i].national = bit_field(r, kTeamSize, 671, 1) != 0;
    out[i].selection = bit_field(r, kTeamSize, 669, 1) != 0;
    out[i].pool_first = bit_field(r, kTeamSize, 675, 1) != 0;
    out[i].favoured_coach = bit_field(r, kTeamSize, 672, 1) != 0;
    out[i].stadium = uint16_t(r[0x3c] | r[0x3d] << 8);
    out[i].name = cstr(r + 0x170, 70);
    out[i].raw.assign(r, r + kTeamSize);
  }
  return out;
}

std::vector<Competition> parse_competitions(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kCompetitionSize, "Competition");
  std::vector<Competition> out(raw.size() / kCompetitionSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kCompetitionSize];
    std::memcpy(out[i].raw.data(), r, kCompetitionSize);
    out[i].area = r[3] >> 3;
    out[i].parent = r[4];
    out[i].id = r[5];
    out[i].flags = r[6];
    out[i].code = cstr(r + 8, 28);
  }
  return out;
}

std::vector<CompetitionEntry> parse_entries(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kEntrySize, "CompetitionEntry");
  std::vector<CompetitionEntry> out(raw.size() / kEntrySize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kEntrySize];
    const uint32_t cs = u32(r + 8);
    out[i] = {u32(r), u32(r + 4), cs & 0xff, cs >> 8};
  }
  return out;
}

std::vector<PlayerAssignment> parse_assignments(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kAssignmentSize, "PlayerAssignment");
  std::vector<PlayerAssignment> out(raw.size() / kAssignmentSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kAssignmentSize];
    const uint32_t c = u32(r + 0xc);
    static constexpr int kRoleBit[6] = {19, 17, 17, 18, 16, 20};
    uint8_t takes = 0;
    for (int role = 0; role < 6; ++role) takes = uint8_t(takes | (c >> kRoleBit[role] & 1) << role);
    out[i] = {u32(r), u32(r + 4), u32(r + 8), c & 0x3ff, (c >> 10) & 0x3f, (c >> 21 & 1) != 0, takes};
  }
  return out;
}

std::vector<SpecialPlayerAssignment> parse_special_assignments(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kSpecialAssignmentSize, "SpecialPlayerAssignment");
  std::vector<SpecialPlayerAssignment> out(raw.size() / kSpecialAssignmentSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kSpecialAssignmentSize];
    out[i] = {u32(r), u32(r + 4), u32(r + 8), u32(r + 0xc)};
  }
  return out;
}

std::vector<Tactic> parse_tactics(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kTacticSize, "Tactics");
  std::vector<Tactic> out(raw.size() / kTacticSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kTacticSize];
    out[i] = {u32(r), u32(r + 4), u32(r + 8)};
  }
  return out;
}

std::vector<TacticSlot> parse_tactic_slots(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kTacticSlotSize, "TacticsFormation");
  std::vector<TacticSlot> out(raw.size() / kTacticSlotSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kTacticSlotSize];
    const uint32_t c = u32(r + 8);
    out[i] = {u32(r), u32(r + 4), r[8], r[9], uint8_t(c >> 16 & 0xF), uint8_t(c >> 20 & 3)};
  }
  return out;
}

std::array<int32_t, kGetterCount> player_getters(const Player& p) {
  // {bit, width, add} per getter id, from the Player.bin field map (RE-INVENTORY 2.4).
  static constexpr struct { uint16_t bit; uint8_t w, add; } kMap[kGetterCount] = {
      {434, 4, 0}, {470, 2, 0}, {478, 2, 0}, {472, 2, 0}, {476, 2, 0}, {464, 2, 0}, {414, 2, 0}, {456, 2, 0}, {466, 2, 0},
      {460, 2, 0}, {468, 2, 0}, {318, 2, 0}, {474, 2, 0}, {350, 2, 0}, {370, 6, 40}, {275, 6, 40}, {326, 6, 40}, {352, 6, 40},
      {281, 6, 40}, {416, 6, 40}, {396, 6, 40}, {263, 6, 40}, {402, 6, 40}, {288, 6, 40}, {312, 6, 40}, {384, 6, 40},
      {250, 6, 40}, {332, 6, 40}, {364, 6, 40}, {269, 6, 40}, {320, 6, 40}, {300, 6, 40}, {462, 2, 0}, {306, 6, 40},
      {390, 6, 40}, {376, 6, 40}, {358, 6, 40}, {344, 6, 40}, {294, 6, 40}, {338, 6, 40}, {438, 3, 0}};
  std::array<int32_t, kGetterCount> a{};
  for (size_t i = 0; i < kGetterCount; ++i)
    a[i] = int32_t(bit_field(p.raw.data(), kPlayerSize, kMap[i].bit, kMap[i].w) + kMap[i].add);
  return a;
}

std::vector<Derby> parse_derbies(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kDerbySize, "Derby");
  std::vector<Derby> out(raw.size() / kDerbySize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kDerbySize];
    const uint32_t c = u32(r + 8);
    out[i] = {u32(r), u32(r + 4), c, c & 0x1ff, (c >> 10) & 3};
  }
  return out;
}

std::vector<CompetitionKind> parse_kinds(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kKindSize, "CompetitionKind");
  std::vector<CompetitionKind> out(raw.size() / kKindSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kKindSize];
    out[i].id = r[0];
    std::memcpy(out[i].unknown.data(), r + 1, 3);
    out[i].name = cstr(r + 4, 61);
    out[i].code = cstr(r + 0x41, 23);
  }
  return out;
}

std::vector<CompetitionRegulation> parse_regulations(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kRegulationSize, "CompetitionRegulation");
  std::vector<CompetitionRegulation> out(raw.size() / kRegulationSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kRegulationSize];
    CompetitionRegulation& g = out[i];
    g.id = static_cast<uint16_t>(r[2] | (r[3] << 8));
    g.parent = r[6];
    g.comp_id = r[8];
    g.group = r[0xa];
    g.teams = r[0xb] & 0x3f;
    g.seeded = (r[0xb] >> 6) & 1;
    g.ml_class = (r[0xd] >> 4 | r[0xe] << 4) & 0x3f;
    g.date_mode = (r[0x11] >> 1) & 7;
    g.league_bits = uint8_t(bit_field(r, kRegulationSize, 143, 2));
    g.name_en = cstr(r + 0x1e0, 0x75);  // shortcut: slot length assumed from the next language's start
    g.code = cstr(r + 0x41f, 32);
    g.raw.assign(r, r + kRegulationSize);
  }
  return out;
}

std::string regulation_name(const CompetitionRegulation& r, const std::string& language) {
  // Slots of 0x73 bytes; which language each holds was found by comparing "Testimonial" with the languages' own texts.
  static const std::map<std::string, size_t> slots{{"kor", 0x14}, {"jpn", 0x87}, {"mex", 0xFA}, {"eng", 0x1E0}, {"tur", 0x253}, {"fra", 0x2C6},
      {"spa", 0x339}, {"por", 0x3AC}, {"ger", 0x43F}, {"bra", 0x4B2}, {"nld", 0x525}, {"chi", 0x598}, {"swe", 0x60B}, {"gre", 0x67E}, {"ita", 0x6F1}, {"zha", 0x764}, {"rus", 0x7D7},
      {"ara", 0x84A}, {"use", 0x8BD}};
  const auto it = slots.find(language);
  return it == slots.end() || r.raw.size() < it->second + 0x73 ? std::string() : cstr(&r.raw[it->second], 0x73);
}

std::vector<Coach> parse_coaches(const uint8_t* d, size_t n) {
  const auto raw = table(d, n, kCoachSize, "Coach");
  std::vector<Coach> out(raw.size() / kCoachSize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kCoachSize];
    out[i] = {u32(r), uint16_t(bit_field(r, kCoachSize, 32, 9)), cstr(r + 0x36, kCoachSize - 0x36)};
  }
  return out;
}

std::vector<Country> parse_countries(const uint8_t* d, size_t n) {
  // Which language a slot holds was read from the names themselves; Mexico and Spain, Portugal and Brazil, Germany and Sweden stand in the order that
  // the regulations have (probable).
  static constexpr std::pair<const char*, size_t> kNames[] = {{"jpn", 0x4E}, {"mex", 0x94}, {"ita", 0xDA}, {"eng", 0x120}, {"spa", 0x166}, {"fra", 0x1AC}, {"tur", 0x1F2}, {"por", 0x238},
      {"ger", 0x27E}, {"bra", 0x2CE}, {"chi", 0x314}, {"nld", 0x35A}, {"swe", 0x3E6}, {"gre", 0x42C}, {"rus", 0x4B8}, {"use", 0x4FE}};
  const auto raw = table(d, n, kCountrySize, "Country");
  std::vector<Country> out(raw.size() / kCountrySize);
  for (size_t i = 0; i < out.size(); ++i) {
    const uint8_t* r = &raw[i * kCountrySize];
    out[i].id = uint16_t(bit_field(r, kCountrySize, 10, 9));
    out[i].place = uint16_t(bit_field(r, kCountrySize, 0, 10));
    out[i].region = r[4];
    out[i].confederation = r[5];
    for (const auto& [language, at] : kNames) out[i].names.emplace(language, cstr(&r[at], 0x46));
  }
  return out;
}

}  // namespace pes::pesdb
