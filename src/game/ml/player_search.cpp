#include "ml/player_search.h"

#include "ml/general_settings.h"
#include <algorithm>
#include <limits>

#include "scout/day_calendar.h"
#include "team/rating.h"

namespace pes::ml::view {
namespace {

constexpr int64_t kNoLimit = std::numeric_limits<int64_t>::max();
constexpr uint32_t kFreeAgent = 2, kYouth = 3, kNoClubA = 4, kNoClubB = 5;           // the state of a record

bool within(const SearchRange& r, int64_t value) { return value >= r.low && value <= r.high; }
// 0x140EB7700, 0x140EB7180: from these values on an end of the range is open.
SearchRange open_ended(SearchRange r, int64_t low, int64_t high) { return {r.low <= low ? 0 : r.low, r.high >= high ? kNoLimit : r.high}; }

// Capital letters as the original makes them for a comparison of names (0x140EB8560): A to Z, Latin-1 and Latin Extended-A.
std::string capitals(std::string s) {
  for (size_t i = 0; i < s.size();) {
    const uint8_t a = uint8_t(s[i]);
    if (a < 0xC0) { if (a >= 'a' && a <= 'z') s[i] = char(a - 32); ++i; continue; }
    if (a >= 0xE0) { i += 3; continue; }
    if (i + 1 >= s.size()) break;
    unsigned c = unsigned(a & 0x1F) << 6 | (uint8_t(s[i + 1]) & 0x3F);
    if (c >= 0xE0 && c <= 0xFE) { if (c != 0xF7) c -= 32; }
    else if (c == 0xFF) c = 0x178;
    else if ((c >= 0x101 && c <= 0x137) || (c >= 0x14B && c <= 0x177)) c &= ~1u;
    else if (((c >= 0x13A && c <= 0x148) || (c >= 0x17A && c <= 0x17E)) && c % 2 == 0) --c;
    s[i] = char(0xC0 | c >> 6);
    s[i + 1] = char(0x80 | (c & 0x3F));
    i += 2;
  }
  return s;
}

// All of what is asked for, or one of it; nothing asked for lets everybody pass.
template <size_t N, class Has>
bool meets(const std::array<bool, N>& asked, SearchMethod by, Has has) {
  bool any = false, one = false;
  for (size_t i = 0; i < N; ++i) {
    if (!asked[i]) continue;
    any = true;
    if (has(i)) one = true;
    else if (by == SearchMethod::all) return false;
  }
  return !any || one;
}

}  // namespace

std::vector<uint32_t> search_players(const World& w, const MlTables& t, const SearchConditions& c,
                                     const std::function<std::string(uint32_t)>& name_of) {
  std::vector<std::string> issues;
  const pes::scout::DayCalendar calendar(w, false, issues);
  const std::string name = capitals(c.name);
  const std::vector<int32_t>& styles = t.development.training.style_keys;

  const auto special = [&](uint32_t player, const Player& p, uint32_t state) {
    switch (c.special) {   // 0x140EB7FB0
      case SpecialSearch::none: return true;
      case SpecialSearch::transfer_list: return transfer_listed(p);
      case SpecialSearch::loan_list: return loan_listed(p);
      case SpecialSearch::free_agents:
        return (state == kFreeAgent || pes::scout::transfer_fee_waived(w, calendar, player, w.date, issues)) && state != kYouth && !(p.w13c & 0x4000030);
      case SpecialSearch::other: return state == 1;
      case SpecialSearch::created: return state == 6;
    }
    return false;
  };

  std::vector<uint32_t> out;
  for (uint32_t player = 0; player < w.players.size(); ++player) {
    const Player& p = w.players[player];
    const uint32_t state = state_of(p);
    if (!exists(w, player) || state == kNoClubA || state == kNoClubB) continue;       // 0x140EB5C00
    if (c.club != kNoTeam && p.team0 != c.club) continue;
    if (c.country && int(p.f144 & 0xFFFF) != *c.country) continue;
    if (!special(player, p, state)) continue;
    const auto& d = w.dev[player];
    if (c.age && !within(open_ended(*c.age, kSearchedAges.low, kSearchedAges.high), p.age & 0xFF)) continue;
    if (std::find(c.roles.begin(), c.roles.end(), true) != c.roles.end() && !(d.phase >= 0 && size_t(d.phase) < kTeamRoles && c.roles[size_t(d.phase)])) continue;
    if (!name.empty() && capitals(name_of(player)).find(name) == std::string::npos) continue;

    const PlayerView v = player_view(w, t.development, player);
    if (!meets(c.positions, c.positions_by, [&](size_t k) { return v.fields[size_t(pes::team::position_field(int(k)))] != 0; })) continue;
    if (c.height && !within(open_ended(*c.height, 132, 220), v.field(Field::Height))) continue;
    if (c.rating && !within(*c.rating, v.rating)) continue;
    if (!meets(c.skills, c.skills_by, [&](size_t k) { return v.fields[size_t(t.development.dev.skill_ids.at(k))] == 1; })) continue;
    if (const int style = v.fields[59]; c.style && size_t(style >= 0 && size_t(style) < styles.size() ? styles[size_t(style)] : 0) != c.style) continue;
    bool able = true;
    for (size_t k = 0; able && k < c.abilities.size(); ++k) able = !c.abilities[k] || within(*c.abilities[k], v.fields[k]);
    if (!able) continue;
    std::array<bool, 3> stars{};
    for (size_t k = 0; k < stars.size(); ++k) stars[k] = c.inspires[k] != 0;
    if (!meets(stars, c.inspires_by, [&](size_t k) { return inspire_stars(v, Inspires(k)) == c.inspires[k]; })) continue;
    if (c.value && !within(*c.value, shown_money(w, v.value))) continue;
    if (c.salary && !within(*c.salary, shown_money(w, shown_salary(w, int32_t(v.salary))))) continue;
    out.push_back(player);
  }
  return out;
}

AbilityBounds ability_bounds(Field f) {   // 0x140CDB330, 0x140CDB2E0
  switch (f) {
    case Field::WeakFootAccuracy: case Field::WeakFootUsage: return {{0, 3}, 1};
    case Field::Conditioning: return {{0, 7}, 1};
    case Field::InjuryResistance: return {{0, 2}, 1};
    case Field::StrongerFoot: return {{0, 1}, 0};
    default: return {{40, 99}, 0};
  }
}

void set_end(SearchRange& r, bool most, int64_t value, SearchRange bounds) {
  value = std::clamp(value, bounds.low, bounds.high);
  (most ? r.high : r.low) = value;
  if (r.low > r.high) (most ? r.low : r.high) = value;
}

namespace {
// 0x1427D5920 as far as a wheel can have them, in its order (0x140EAD990). The countries: 0x140C950D0.
struct Known { int key; int country; };
constexpr int kAsianChampions = 30, kClassic = 5;
constexpr Known kKnown[] = {{88, 197}, {105, 203}, {7, 204}, {50, 204}, {8, 208}, {52, 208}, {9, 215}, {53, 215}, {10, 224}, {12, 228}, {91, 230}, {114, 232}, {11, 236}, {51, 236},
                            {94, 238}, {96, 190}, {16, -1}, {69, -1}, {75, -1}, {14, 144}, {13, 146}, {122, 146}, {15, 147}, {99, 148}, {17, -1}, {73, -1}, {102, 7}, {119, 36},
                            {kAsianChampions, -1}, {18, -1}, {70, -1}};

// `clubs_of` a key; `has_name`: whether the regulation with that period names the group.
template <class Clubs, class Named>
std::vector<ClubGroup> groups(const World& w, const MlTables& t, const Clubs& clubs_of, const Named& has_name) {
  using Part = ClubGroup::Part;
  struct Other { int key; uint32_t text; Part part; };
  static constexpr Other kOthers[] = {{69, 6684882, Part::europe}, {73, 6684883, Part::latin_america}, {75, 6684943, Part::africa}, {70, 6684942, Part::asia}};
  std::vector<ClubGroup> out;
  for (const auto& [key, country] : kKnown) {
    ClubGroup g{.key = key};
    if (country >= 0) g.country = country;
    const auto other = std::find_if(std::begin(kOthers), std::end(kOthers), [&](const Other& o) { return o.key == key; });
    if (other != std::end(kOthers)) g.text = other->text, g.part = other->part;
    else {
      const auto& rows = t.competitions.kickoff.rows;
      const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& r) {
        const auto words = w.reg_words.find(r.id);
        return r.key == key && words != w.reg_words.end() && has_name(key, words->second.period());
      });
      if (row == rows.end()) continue;
      g.regulation = row->id;
      g.league = key != kAsianChampions;
    }
    g.clubs = clubs_of(key);
    if (!g.clubs.empty()) out.push_back(std::move(g));
  }
  return out;
}
bool of_a_league(int period) { return period == 1 || period == 6 || period == 11; }

std::vector<uint32_t> entered(const World& w, int key) {   // 0x141518610, the branch of the files' lists
  std::vector<uint32_t> out;
  if (const auto list = w.entry_keys.find(key); list != w.entry_keys.end())
    for (const uint32_t id : list->second)
      if (const auto team = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& c) { return team_id(c.handle) == id; }); team != w.teams.end()) out.push_back(team->handle);
  return out;
}
}  // namespace

std::vector<ClubGroup> club_groups(const World& w, const MlTables& t) {
  return groups(w, t, [&](int key) {
    std::vector<uint32_t> out;
    for (const Team& c : w.teams) if (c.kind == key && !c.non_club) out.push_back(c.handle);   // 0x141518610: in the order of the records
    return out;
  }, [](int key, int period) { return key != kAsianChampions && of_a_league(period); });
}

// 0x141509DC0 for a match outside a career: the leagues, then the lists 69, 73, 30 and 70; not 75, the African clubs.
std::vector<ClubGroup> match_groups(const World& w, const MlTables& t) {
  return groups(w, t, [&](int key) { return key == 75 ? std::vector<uint32_t>{} : entered(w, key); },
                [](int key, int period) { return key == kAsianChampions || of_a_league(period); });
}

bool in_match_groups(int key) { return key == kClassic || (key != 75 && std::any_of(std::begin(kKnown), std::end(kKnown), [&](const Known& k) { return k.key == key; })); }

std::vector<uint32_t> classic_teams(const World& w) { return entered(w, kClassic); }

std::vector<uint32_t> listed_squad(const World& w, uint32_t club) {   // 0x140EC4EF0
  std::vector<uint32_t> out;
  const Team* c = w.team_of(club);
  if (!c) return out;
  for (size_t i = 0; i < c->slots.size() && i < c->roster.size(); ++i) if (c->slots[i] < c->roster.size()) out.push_back(c->roster[c->slots[i]]);
  return out;
}

std::vector<uint32_t> best_of_country(const World& w, const MlTables& t, int country, size_t most) {   // 0x140C9A210, sorted by 0x141564A80
  std::vector<std::pair<int, uint32_t>> found;
  for (uint32_t player = 0; player < w.players.size(); ++player) {
    const uint32_t state = state_of(w.players[player]);
    if (exists(w, player) && state != kNoClubA && state != kNoClubB && int(w.players[player].f144 & 0xFFFF) == country) found.emplace_back(-player_view(w, t.development, player).rating, player);
  }
  std::sort(found.begin(), found.end());
  std::vector<uint32_t> out;
  for (size_t i = 0; i < found.size() && i < most; ++i) out.push_back(found[i].second);
  return out;
}

std::optional<size_t> world_part(int confederation) {   // 0x14271F770
  switch (confederation) {
    case 2: return 0;
    case 5: return 1;
    case 6: return 2;
    case 4: return 3;
    case 3: case 7: return 4;
    default: return std::nullopt;
  }
}

std::vector<uint32_t> national_teams(const World& w, size_t part) {   // in the order of the records; their kind is the part (captured, all five)
  std::vector<uint32_t> out;
  for (const Team& t : w.teams) if (t.national && t.kind == part) out.push_back(t.handle);
  return out;
}

uint32_t world_part_text(size_t part) {   // 0x140EA08E0
  static constexpr uint32_t kTexts[kWorldParts] = {6684815, 6684799, 6684941, 6684825, 6684801};
  return kTexts[part];
}

uint32_t special_search_text(SpecialSearch s) {   // 0x14269FE90; of the fourth, "%s/%s", the two words are 1900852 and 7078015
  static constexpr uint32_t kTexts[] = {7077986, 1900793, 1900790, 7078164, 7078066, 7078162};
  return kTexts[size_t(s)];
}

uint32_t ability_help_text(size_t i) {   // 0x140EA66E0
  static constexpr uint32_t kTexts[] = {
      15335487, 15335491, 15335490, 15335530, 15335492, 15335493, 15335457, 15335462, 15335483, 15335495, 15335436, 15335480, 15335498, 15335464, 15335529,
      15335528, 15335433, 15335488, 15335494, 15335531, 15335489, 15335524, 15335525, 15335526, 15335527, 15269900, 15269901, 15335499, 15335500,
  };
  return kTexts[i];
}

uint32_t skill_help_text(size_t i) {   // 0x140EA67D0
  static constexpr uint32_t kTexts[] = {
      23134299, 23134327, 23134300, 23134301, 23134302, 23134328, 23134315, 23134316, 23134329, 23134317, 23134304, 23134330, 23134339, 23134305, 23134331,
      23134332, 23134306, 23134318, 23134307, 23134308, 23134338, 23134309, 23134310, 23134311, 23134319, 23134333, 23134320, 23134312, 23134334, 23134248,
      23134283, 23134335, 23134336, 23134321, 23134313, 23134270, 23134337, 23134322, 23134314, 23134256, 15335486,
  };
  return kTexts[i];
}

uint32_t team_role_help_text(size_t role) {   // 0x14153AD40; the first is "none"
  static constexpr uint32_t kTexts[] = {
      0, 18154066, 18154067, 18154219, 18154222, 18154068, 18154070, 18154071, 18154072, 18154073, 18154220, 18154223, 18154221, 18154224, 18154069, 18154225,
      18154227, 18154226, 18154074, 18154075, 18154228, 18154229, 18154230,
  };
  return kTexts[role];
}

}  // namespace pes::ml::view
