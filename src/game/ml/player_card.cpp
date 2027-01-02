#include "ml/player_card.h"

#include <algorithm>
#include <cmath>

#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"
#include "ml/user_training.h"
#include "team/rating.h"

namespace pes::ml::view {
namespace {

constexpr int kNoSalaryA = 2, kNoSalaryB = 4;        // the state of a record whose salary the list leaves out (0x140AC9470)
constexpr uint8_t kAccepted = 4;                     // a contract's status
constexpr uint32_t kDash = 1638461;

int state_of(const World& w, uint32_t player) { return int(w.players[player].w13c & 0xF); }

// 0x140EE1E50: a new contract with him that both sides have accepted and that waits for its day.
uint32_t agreed_end(const World& w, uint32_t player) {
  if (const std::vector<uint16_t>* deal = queued_deal_of(w.deals, player))
    for (const uint16_t id : *deal)
      if (const Contract* c = find_contract(w.deals.station, id); c && c->kind == kContractPlayer && contract_player(*c) == player && c->status == kAccepted) return c->end;
  return kDateInvalid;
}

}  // namespace

// 0x14156BEF0, and 0x140AC8280 for a player on loan: his bar comes from the second value of the squad meter, none without a row.
int affection_of(const World& w, uint32_t player) {
  const Player& p = w.players[player];
  if (!detail::squad_holds(w, player)) return p.morale;
  const auto& rows = w.squad_meter.rows;
  const auto row = std::find_if(rows.begin(), rows.end(), [&](const SquadMeter::Row& r) { return r.player == player; });
  if (on_loan(p)) return row != rows.end() ? row->loan : 0;
  return p.morale + (row != rows.end() ? (100 - row->value) / 2 : 0);
}

PlayerCard player_card(const World& w, const MlTables& t, uint32_t player) {
  const Player& p = w.players.at(player);
  const pes::team::DevSamplePlayer& d = w.dev[player];
  PlayerCard c;
  c.player = player_view(w, t.development, player);
  c.country = int(p.f144 & 0xFFFF);
  c.league = first_league_regulation(w, p.team0);
  c.playing_style = playing_style_text(t.development.training, c.player.fields[59]);
  c.role = team_role_text(d.phase);
  if (phase_bucket_flag(t.development.dev, d.phase)) c.role_level = d.bucket;

  const int state = state_of(w, player);
  c.draws_salary = state != kNoSalaryA && state != kNoSalaryB;
  c.release_fee = p.team0 == kNoTeam && state != 1 ? std::optional<int64_t>(0) : std::optional<int64_t>(offer_fee_cap(w, t, player, p.team0));
  c.affection = affection_of(w, player);
  // 0x140AC7FF0. A record without an end or in the states 2, 3 and 6 has a dash.
  if (const uint32_t own = contract_date(p); own != kDateInvalid && state != 2 && state != 3 && state != 6) {
    const uint32_t next = agreed_end(w, player), end = next != kDateInvalid ? next : own;
    c.contract_end = day_of(end);
    c.final_season = days_between(end, w.date) < 365;
  }

  const World::TrainingEntry* entry = find_training_entry(w, player);
  c.trains = entry && detail::squad_holds(w, player) && !on_loan(p);
  if (c.trains) std::copy_n(entry->acc.begin(), c.progress.size(), c.progress.begin());
  for (int k = 0; k < int(c.positions.size()); ++k) {
    const int field = pes::team::position_field(k);
    c.positions[k] = c.player.fields[field];
    c.mastery[k] = entry ? entry->acc[field] : c.positions[k] * (kMostProgress / 2);   // 0x141508D40
  }
  for (size_t k = 0; k < c.personality.size(); ++k) c.personality[k] = d.pairs[k];
  c.impact = d.progress;
  return c;
}

std::vector<PlayerCard> squad_cards(const World& w, const MlTables& t, uint32_t team) {
  std::vector<PlayerCard> out;
  const Team* x = w.team_of(team);
  for (size_t i = 0; x && i < std::min(x->roster.size(), x->slots.size()); ++i)
    if (x->slots[i] < x->roster.size()) out.push_back(player_card(w, t, x->roster[x->slots[i]]));
  return out;
}

std::array<int, 6> ability_graph(const DevelopmentTables& t, const PlayerView& p) {
  const auto value = [&](int slot) { return p.fields[t.dev.ability_ids.at(slot)]; };
  // The slots of a corner: the one that counts twice, then one or two others (0x14297FAD0; 0x141513640).
  struct Parts { int main, second, third = -1; };
  Parts parts[6] = {{6, 12}, {4, 5}, {14, 13}, {18, 17, 19}, {10, 11}, {2, 15, 3}};
  std::array<int, 6> out{};
  for (int k = 0; k < 6; ++k) {
    int main = value(parts[k].main), other = value(parts[k].second);
    if (k == int(Corner::passing) && other > main) std::swap(main, other);
    if (k == int(Corner::defending) && p.position == Position::GK) {
      main = value(20);
      other = ((value(24) + value(22)) / 2 + (value(23) + value(21)) / 2) / 2;
    } else if (parts[k].third >= 0) {
      other = (other + value(parts[k].third)) / 2;
    }
    const float x = float(std::max(other + 2 * main, 146));
    out[k] = std::min(int(std::ceil((x - 145.0f) / 15.0f * 10.0f)), 100);   // 0x141513120
  }
  return out;
}

int inspire_stars(const PlayerView& p, Inspires what) {   // 0x141513A50
  const auto has = [&](int field) { return p.fields[field] != 0; };
  const int at = int(p.position);
  int needed = 83, value = 0;
  switch (what) {
    case Inspires::dribbling: {
      const int dribbling = p.fields[17], speed = p.fields[33], balance = p.fields[37];
      value = int(float(dribbling + speed + balance) / 3.0f + 0.5f);
      if (dribbling < 82 || speed < 82) value -= 2;
      int skills = 0;
      for (const int f : {67, 68, 69, 99, 104, 105}) skills += has(f);
      value += std::min(skills, 3);
      break;
    }
    case Inspires::low_pass:
      if (at <= 3 || at > 8) needed = 82;
      value = p.fields[21] + 3 * has(107) + 2 * has(79) + has(95);
      break;
    case Inspires::lofted_pass:
      if (at <= 1 || at > 8) needed = 82;
      value = p.fields[22] + 2 * has(80) + 2 * has(81) + has(84);
      break;
  }
  return value < needed ? 0 : value >= 88 ? 2 : 1;
}

int ability_class(Field f, int value) {   // 0x1434C3320; `value` as written_ability gives it
  static constexpr int kLimits[4][4] = {{74, 84, 94, 99}, {1, 4, 7, 8}, {1, 2, 3, 4}, {1, 2, 2, 3}};
  const int kind = f == Field::WeakFootUsage || f == Field::WeakFootAccuracy ? 2 : f == Field::Conditioning ? 1 : f == Field::InjuryResistance ? 3 : 0;
  for (int k = 0; k < 4; ++k) if (value <= kLimits[kind][k]) return k;
  return 0;
}

int written_ability(const PlayerView& p, Field f) {
  const bool from_one = f == Field::WeakFootUsage || f == Field::WeakFootAccuracy || f == Field::Conditioning || f == Field::InjuryResistance;
  return p.field(f) + from_one;
}

uint32_t personality_text(int scale, bool right) {
  static constexpr uint32_t kWords[4][2] = {{1835245, 1835246}, {1835232, 1835247}, {1835235, 1835111}, {1835249, 1835248}};
  return scale >= 0 && scale < 4 ? kWords[scale][right] : 0;
}

uint32_t style_key_text(size_t key) {   // 0x140EA67B0
  static constexpr uint32_t kNames[22] = {kDash,   23068693, 23068694, 23068699, 2424834, 2424926, 2424927, 2424937, 2424938, 23068681, 2424928,
                                          2424929, 2424930,  2424939,  23068731, 2424932, 2424940, 2424934, 2424933, 23068734, 2424935, 2424936};
  return key < 22 ? kNames[key] : kDash;
}

bool playing_style_active(const pes::team::TrainingTables& t, int style, int position) {   // 0x1414C0460, the groups 0x141E53880, the table 0x1429791F0
  static constexpr int kGroup[13] = {0, 1, 2, 2, 3, 4, 5, 5, 6, 8, 8, 7, 9};
  static constexpr uint32_t kStyles[10] = {3145728, 790528, 229376, 30720, 15872, 3488, 3620, 1574, 480, 30};
  const int key = style < 0 || size_t(style) >= t.style_keys.size() ? 0 : t.style_keys[size_t(style)];
  return key <= 0 || (key < 22 && position >= 0 && position < 13 && (kStyles[kGroup[position]] >> key & 1));
}
uint32_t playing_style_text(const pes::team::TrainingTables& t, int style) {
  const int key = style < 0 || size_t(style) >= t.style_keys.size() ? 0 : t.style_keys[size_t(style)];
  return style_key_text(key < 0 ? 0 : size_t(key));
}

namespace {
// A row: how strong the fan-favourite bonus, the players' condition, training and team spirit are (0 none, 2 (S), 3 (M), 4 (L)), then up to three traits
// and five special effects by number.
struct Row { std::array<uint8_t, 4> strengths; std::vector<uint8_t> traits, special; };
const std::array<Row, 23> kRows{{   // 0x142984F60
    {}, {{}, {}, {0, 2}}, {{}, {}, {1, 2}}, {{0, 0, 0, 2}, {}, {}}, {{3, 0, 0, 3}, {8, 6}, {}}, {{2, 0, 0, 0}, {}, {}}, {{0, 2, 0, 0}, {}, {}}, {{0, 3, 3, 0}, {1}, {}},
    {{0, 0, 2, 0}, {}, {}}, {{3, 0, 3, 0}, {3}, {}}, {{0, 3, 0, 3}, {1}, {}}, {{0, 0, 3, 3}, {8, 6}, {}}, {{3, 3, 0, 0}, {3}, {}}, {{3, 3, 3, 3}, {8, 7}, {}},
    {{4, 2, 3, 2}, {2}, {9, 12}}, {{3, 4, 2, 2}, {2}, {10}}, {{2, 2, 4, 3}, {5}, {8}}, {{2, 3, 2, 4}, {9}, {11}}, {{4, 4, 4, 4}, {8, 7, 1}, {3}},
    {{4, 4, 4, 4}, {8, 7, 4}, {3}}, {{}, {}, {1, 2, 5, 13}}, {{}, {}, {1, 2, 14, 6, 15}}, {{0, 3, 3, 0}, {}, {7}}}};
}  // namespace

std::array<int, 4> role_strengths(int phase) {   // 0x14153AA30, 0x140B786A0
  std::array<int, 4> out{};
  if (phase > 0 && phase < int(kRows.size())) for (size_t i = 0; i < 4; ++i) out[i] = std::max(kRows[size_t(phase)].strengths[i] - 1, 0);
  return out;
}

RoleEffects role_effects(int phase) {
  static constexpr std::array<uint32_t, 4> kBasic{18154273, 18154272, 18154275, 18154274}, kStrength{0, 18154280, 18154279, 18154278};   // 0x142985BD0, 0x142985BC0
  static constexpr std::array<uint32_t, 10> kTraits{18154250, 18154261, 18154262, 18154242, 18154243, 18154244, 18154263, 18154264, 18154255, 18154255};   // 0x142984E50
  static constexpr std::array<uint32_t, 16> kSpecial{18154256, 18154241, 18154265, 18154266, 18154268, 18154330, 18154238, 18154289,
                                                     18154245, 18154267, 18154237, 18154289, 18154329, 18154331, 18154332, 18154334};    // 0x142984EA0
  constexpr uint32_t kAllMatches = 18154276;
  RoleEffects out;
  if (phase <= 0 || phase >= int(kRows.size())) return out;
  const Row& row = kRows[size_t(phase)];
  const bool personality = phase >= 13 && phase <= 17;   // category 6 (0x14153CCB0)
  for (size_t i = 0; i < 4; ++i)
    if (row.strengths[i]) out.basic.push_back({i == 1 && personality ? kAllMatches : kBasic[i], kStrength[row.strengths[i] - 1u]});
  for (const uint8_t t : row.traits) out.special.push_back({kTraits[t], 0});
  for (const uint8_t e : row.special) out.special.push_back({kSpecial[e], 0});
  return out;
}

uint32_t team_role_text(int phase) {
  static constexpr uint32_t kNames[23] = {7077986, 1835189, 1835190, 1835205, 1835208, 1835191, 1835193, 1835194, 1835195, 1835196, 1835206, 1835209,
                                          1835207, 1835210, 1835192, 1835211, 1835213, 1835212, 1835197, 1835198, 1835214, 1835215, 1835216};
  return kNames[phase > 0 && phase < 23 ? phase : 0];
}

void sort_squad(std::vector<PlayerCard>& list, SquadOrder by, bool ascending, const std::function<std::string(uint32_t)>& name) {
  if (by == SquadOrder::none) return;
  if (by == SquadOrder::name) {   // by the bytes of the name alone
    std::vector<std::pair<std::string, PlayerCard>> named;
    for (PlayerCard& c : list) named.emplace_back(name(c.player.player), std::move(c));
    std::stable_sort(named.begin(), named.end(), [&](const auto& a, const auto& b) { return ascending ? a.first < b.first : b.first < a.first; });
    for (size_t k = 0; k < list.size(); ++k) list[k] = std::move(named[k].second);
    return;
  }
  const auto key = [by](const PlayerCard& c) -> int64_t {
    switch (by) {
      case SquadOrder::rating: return c.player.rating;
      case SquadOrder::value: return c.player.value;
      case SquadOrder::contract: {   // no end counts as the latest
        const Day d = c.contract_end ? c.contract_end : c.player.contract_until;
        return d ? d.year * 10000 + d.month * 100 + d.day : INT64_MAX;
      }
      case SquadOrder::nationality: return c.country;
      case SquadOrder::height: return c.player.field(Field::Height);
      case SquadOrder::age: return c.player.age;
      case SquadOrder::position: return int64_t(c.player.position);
      default: return 0;
    }
  };
  std::sort(list.begin(), list.end(), [&](const PlayerCard& a, const PlayerCard& b) {
    if (const int64_t x = key(a), y = key(b); x != y) return ascending ? x < y : x > y;
    if (a.player.rating != b.player.rating) return a.player.rating > b.player.rating;
    return a.player.player < b.player.player;
  });
}

}  // namespace pes::ml::view
