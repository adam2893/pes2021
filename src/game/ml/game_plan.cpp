#include "ml/game_plan.h"

#include <algorithm>

#include "ml/career_formations.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "team/rating.h"

namespace pes::ml::plan {
namespace {

using pes::team::kNoTaker;
using pes::team::TacticBlock;

constexpr uint8_t kGoalkeeper = 0, kCentreForward = 12;

int starter_slot(const Team& t, uint8_t player) {  // -1: not in the eleven
  const auto end = t.slots.begin() + 11;
  const auto it = std::find(t.slots.begin(), end, player);
  return it == end || player == kNoTaker ? -1 : int(it - t.slots.begin());
}

size_t formation_in_use(const TacticBlock& b) { return b.fluid() ? 1 : 0; }  // what the exchange looks at (0x1408EC600)

int role_score(const World& w, const Team& t, uint8_t player, size_t role, const pes::team::RatingTables& rating) {
  return player < t.roster.size() ? role_ability(w, t.roster[player], role, rating) : 0;
}
bool can_play(const World& w, const Team& t, uint8_t player) { return player < t.roster.size() && w.players[t.roster[player]].days_out == 0; }

// The slot with the highest score, the first of equals; slot 0 when all score 0.
template <class Score> uint8_t best_starter(const Team& t, Score score) {
  size_t best = 0;
  int high = 0;
  for (size_t s = 0; s < 11; ++s)
    if (const int x = score(s); x > high) high = x, best = s;
  return t.slots[best];
}

// 0x1408E3040: roles 1 and 2 cannot have the same player; the other of the two is then chosen anew, by the ability for the role that is set.
void give_role(const World& w, Team& t, size_t role, uint8_t player, const pes::team::RatingTables& rating) {
  auto& takers = t.tactics.takers;
  const auto renew = [&](size_t other) {
    takers[other] = best_starter(t, [&](size_t s) {
      const uint8_t k = t.slots[s];
      return k == player || !can_play(w, t, k) ? 0 : role_score(w, t, k, role, rating);
    });
  };
  if (role == 1 && takers[2] == player) renew(2);
  if (role == 2 && takers[1] == player) renew(1);
  takers[role] = player;
}

void leave_joins(Team& t, uint8_t player) {
  auto& joins = t.tactics.joins;
  const auto it = std::find(joins.begin(), joins.end(), player);
  if (it == joins.end() || player == kNoTaker) return;
  std::copy(it + 1, joins.end(), it);
  joins.back() = kNoTaker;
}

void copy_formation(TacticBlock& to, size_t f, const TacticBlock& from, size_t source) {   // 0x1408ECAB0
  for (size_t s = 0; s < 11; ++s) to.set_slot(f, s, from.position(source, s), from.place(source, s)[0], from.place(source, s)[1]);
}
void same_formations(TacticBlock& block, size_t formation) {   // a block that is not fluid has one formation, three times
  if (block.fluid()) return;
  for (size_t f = 0; f < TacticBlock::kFormations; ++f)
    if (f != formation) copy_formation(block, f, block, formation);
}

}  // namespace

Positions positions_at(const TacticBlock& block, size_t formation, size_t slot, uint8_t depth, uint8_t across) {
  static constexpr uint8_t kSide[] = {1, 5, 11}, kMiddle[] = {2, 3, 4, 6, 7, 8, 9, 10, 12};
  if (pes::team::zone_holds(kGoalkeeper, depth, across)) return {kGoalkeeper, kNoPosition};
  const auto free = [&](uint8_t position) {
    if (position == 4 || position == 8 || position == kCentreForward) return true;
    for (size_t s = 0; s < 11; ++s)
      if (s != slot && block.position(formation, s) == position) return false;
    return true;
  };
  Positions out;
  for (const uint8_t p : kSide)
    if (pes::team::zone_holds(p, depth, across)) { out.side = p; break; }
  for (const uint8_t p : kMiddle)
    if (pes::team::zone_holds(p, depth, across) && free(p)) { out.middle = p; break; }
  return out;
}

bool place_slot(TacticBlock& block, size_t formation, size_t slot, uint8_t depth, uint8_t across, uint8_t position) {
  if (formation >= TacticBlock::kFormations || slot == 0 || slot >= 11 || depth < 4 || depth > 47 || across < 5 || across > 99) return false;
  const Positions p = positions_at(block, formation, slot, depth, across);
  if (position == kNoPosition || (position != p.side && position != p.middle)) return false;
  block.set_slot(formation, slot, position, depth, across);
  same_formations(block, formation);
  return true;
}

bool exchange_places(TacticBlock& block, size_t formation, size_t a, size_t b) {   // 0x1409046E0
  if (formation >= TacticBlock::kFormations || a == 0 || b == 0 || a >= 11 || b >= 11 || a == b) return false;
  const auto place = block.place(formation, a);
  const uint8_t position = block.position(formation, a);
  block.set_slot(formation, a, block.position(formation, b), block.place(formation, b)[0], block.place(formation, b)[1]);
  block.set_slot(formation, b, position, place[0], place[1]);
  return true;
}

bool lines_allow(const TacticBlock& block, size_t formation, uint8_t from, uint8_t to) {   // 0x1408EE030
  static constexpr int kFewest[3] = {2, 1, 1}, kMost[3] = {5, 6, 5};
  const auto line = [](uint8_t p) { return p == kGoalkeeper || p >= kNoPosition ? -1 : p < 4 ? 0 : p < 9 ? 1 : 2; };
  const int a = line(from), b = line(to);
  if (a == b) return true;
  std::array<int, 3> men{};
  for (const uint8_t p : block.positions(formation)) if (line(p) >= 0) ++men[size_t(line(p))];
  return (a < 0 || men[size_t(a)] > kFewest[a]) && (b < 0 || men[size_t(b)] < kMost[b]);
}

std::string formation_text(const TacticBlock& block, size_t formation, bool whole) {   // 0x14150F220, 0x1408E95B0
  std::array<int, 4> lines{};
  for (size_t s = 0; s < 11; ++s) {
    const uint8_t p = block.position(formation, s);
    if (p != kGoalkeeper && p < kNoPosition) ++lines[p < 4 ? 0 : p < 6 ? 1 : p < 9 ? 2 : 3];
  }
  std::string out = std::to_string(lines[0]);
  for (size_t i = 1; i < 4; ++i) if (lines[i] || i == 3) out += "-" + std::to_string(lines[i]);
  if (!whole) return out;
  return std::to_string(lines[0]) + "-" + std::to_string(lines[1] + lines[2]) + "-" + std::to_string(lines[3]) + " ( " + out + " )";
}

std::vector<Zone> dark_zones(const std::array<int, 13>& can_play, bool dragged) {   // 0x140903750, 0x1408ED310
  static constexpr Zone kZones[12] = {{0, 3, 0, 104}, {4, 15, 0, 20}, {4, 15, 21, 83}, {4, 15, 84, 104}, {16, 34, 0, 20}, {16, 25, 21, 83}, {26, 34, 21, 83}, {16, 34, 84, 104},
                                      {35, 47, 0, 20}, {35, 40, 21, 83}, {41, 47, 21, 83}, {35, 47, 84, 104}};
  // By position, a bit for each zone: 0x142619FB8 and, for the wider choice of one who is dragged, 0x142619F80.
  static constexpr uint16_t kTaken[13] = {0, 4, 2, 8, 32, 96, 16, 128, 64, 256, 2048, 512, 1024}, kDragged[13] = {0, 14, 2, 8, 32, 240, 16, 128, 64, 256, 2048, 3840, 1024};
  unsigned bright = 0;
  for (size_t p = 0; p < can_play.size(); ++p) if (can_play[p]) bright |= dragged ? kDragged[p] : kTaken[p];
  std::vector<Zone> out;
  for (size_t z = 0; z < 12; ++z) if (!(bright >> z & 1)) out.push_back(kZones[z]);
  return out;
}

size_t formation_rows(const TacticBlock& block) { return pes::team::kChosenPresets + (block.fluid() ? 3 : 1); }

bool choose_formation(TacticBlock& block, const TacticBlock& stored, size_t shown, size_t row) {
  const bool fluid = block.fluid();
  if (row >= formation_rows(block) || shown >= TacticBlock::kFormations) return false;
  for (size_t f = 0; f < TacticBlock::kFormations; ++f) {
    if (fluid && f != shown) continue;
    if (row == 0) copy_formation(block, f, stored, f);
    else if (!fluid) pes::team::apply_formation_preset(block, row - 1, f);
    else if (row >= 3) pes::team::apply_formation_preset(block, row - 3, f);
    else copy_formation(block, f, TacticBlock(block), row == 1 ? (shown == 0 ? 1 : 0) : (shown == 2 ? 1 : 2));
  }
  return true;
}

bool choose_style(TacticBlock& block, size_t style) {
  // Preset of the first, second and third formation; without "Fluid Formation" only the first is set (0x1408FC0C0).
  static constexpr uint8_t kFormation[kStyles][3] = {{5, 6, 15}, {6, 6, 6}, {0, 0, 0}, {2, 2, 16}, {14, 14, 17}, {6, 6, 18}, {0, 0, 19}, {8, 8, 20}, {4, 4, 21}};
  // Attack: flags 0 to 3, sliders 0 and 1; defence: flags 4 to 6, sliders 2 to 4 (0x142621500). -1 leaves the value.
  static constexpr int8_t kValues[kStyles][12] = {{0, 0, -1, -1, 10, -1, 1, -1, -1, -1, -1, -1}, {0, 1, -1, -1, 1, -1, 0, -1, 0, 8, -1, -1},
                                                  {1, 1, -1, -1, 1, -1, 0, -1, 0, 8, -1, -1},     {-1, -1, -1, -1, -1, -1, 1, -1, 1, 3, -1, -1},
                                                  {0, -1, -1, -1, -1, 2, -1, -1, -1, -1, -1, 0},  {-1, -1, 0, -1, -1, 1, -1, -1, -1, 8, -1, 1},
                                                  {-1, -1, 0, -1, -1, 0, -1, -1, -1, 3, -1, 2},   {-1, -1, 1, -1, -1, 1, -1, -1, -1, 8, -1, 1},
                                                  {-1, -1, 1, -1, -1, 0, -1, -1, -1, 3, -1, 2}};
  if (style >= kStyles) return false;
  for (size_t f = 0; f < (block.fluid() ? size_t(3) : 1); ++f) pes::team::apply_formation_preset(block, kFormation[style][f], f);
  for (size_t i = 0; i < 12; ++i) {
    const int8_t v = kValues[style][i];
    if (v < 0) continue;
    if (i < 4) block.flag(i) = uint8_t(v);
    else if (i < 6) block.slider(i - 4) = uint8_t(v + (i == 5));
    else if (i < 9) block.flag(i - 2) = uint8_t(v);
    else block.slider(i - 7) = uint8_t(v + (i == 11));
  }
  return true;
}

std::span<const uint8_t> instructions(size_t option) {
  static constexpr uint8_t kAttack[] = {0, 10, 9, 8, 1, 4, 5, 6, 2, 7, 3}, kDefence[] = {0, 16, 14, 12, 11, 15, 13};
  if (option < 2) return kAttack;
  return kDefence;
}

Names instruction_names(uint8_t code) { return code == 14 ? Names::opponent : code == 8 || code == 10 || code == 15 ? Names::own_player : Names::nobody; }

bool set_instruction(Team& plan, size_t block, size_t option, uint8_t code, std::optional<uint8_t> player) {
  if (block >= plan.tactics.blocks.size() || option >= TacticBlock::kOptions) return false;
  const auto known = instructions(option);
  if (std::find(known.begin(), known.end(), code) == known.end()) return false;
  const Names names = instruction_names(code);
  if (names == Names::opponent || (names == Names::own_player) != player.has_value()) return false;
  if (player && starter_slot(plan, *player) <= 0) return false;
  plan.tactics.blocks[block].option(option) = code;
  plan.tactics.blocks[block].option_player(option) = player.value_or(0);
  return true;
}

void drop_lost_instructions(Team& plan) {
  for (TacticBlock& b : plan.tactics.blocks)
    for (size_t i = 0; i < TacticBlock::kOptions; ++i)
      if (instruction_names(b.option(i)) == Names::own_player && starter_slot(plan, b.option_player(i)) <= 0) b.option(i) = b.option_player(i) = 0;
}

bool set_switch(TacticBlock& block, size_t flag, bool on) {
  if (flag >= TacticBlock::kFlags) return false;
  block.flag(flag) = on;
  return true;
}

bool set_slider(TacticBlock& block, size_t slider, uint8_t value) {
  if (slider >= TacticBlock::kSliders || value < 1 || value > (slider == 1 || slider == 4 ? 3 : 10)) return false;
  block.slider(slider) = value;
  return true;
}

bool exchange(const World& w, Team& plan, size_t block, size_t a, size_t b, const pes::team::RatingTables& rating) {
  if (a >= plan.slots.size() || b >= plan.slots.size() || a == b || block >= plan.tactics.blocks.size()) return false;
  const pes::match::SimTeam sim = sim_team(w, plan);
  const uint8_t pa = plan.slots[a], pb = plan.slots[b];
  if (pa >= sim.roster.size() || pb >= sim.roster.size()) return false;
  const bool fit_a = can_play(w, plan, pa), fit_b = can_play(w, plan, pb);
  if (!((fit_a && fit_b) || (a < 11 && b < 11)) || (a == 0 && !fit_b) || (b == 0 && !fit_a)) return false;
  if (block == 0) {  // who becomes the goalkeeper no longer joins the attack
    const TacticBlock& t = plan.tactics.blocks[0];
    if (b < 11 && t.position(formation_in_use(t), b) == kGoalkeeper) leave_joins(plan, pa);
    if (a < 11 && t.position(formation_in_use(t), a) == kGoalkeeper) leave_joins(plan, pb);
  }
  std::swap(plan.slots[a], plan.slots[b]);
  if (starter_slot(plan, plan.captain) < 0)
    plan.captain = best_starter(plan, [&](size_t s) { return plan.slots[s] < sim.roster.size() ? sim.roster[plan.slots[s]].captain_score : 0; });
  auto& takers = plan.tactics.takers;
  for (size_t role = 0; role < takers.size(); ++role)
    if (starter_slot(plan, takers[role]) < 0)
      takers[role] = best_starter(plan, [&](size_t s) { return (role == 3 || role == 4) && s == 0 ? 0 : role_score(w, plan, plan.slots[s], role, rating); });
  for (uint8_t& j : plan.tactics.joins)
    if (starter_slot(plan, j) < 0) j = kNoTaker;
  if (takers[1] == takers[2]) give_role(w, plan, 1, takers[1], rating);
  return true;
}

int rating_at(const World& w, uint32_t player, int position, const pes::team::RatingTables& rating) {   // 0x1408E1C60
  std::array<int32_t, pes::team::kGetters> g{};
  std::copy_n(w.dev[player].f.begin(), g.size(), g.begin());
  return pes::team::position_rating(g, rating, position, 2) & 0xFF;
}

int role_ability(const World& w, uint32_t player, size_t role, const pes::team::RatingTables& rating) {   // 0x1408E1CC0
  const auto& f = w.dev[player].f;
  return pes::team::taker_score(int(role), [&](int field) { return f[size_t(field)]; }, rating);
}

bool set_captain(Team& plan, uint8_t player) {
  if (starter_slot(plan, player) < 0) return false;
  plan.captain = player;
  return true;
}

bool set_taker(const World& w, Team& plan, size_t role, uint8_t player, const pes::team::RatingTables& rating) {
  if (role >= pes::team::kTakers || starter_slot(plan, player) < 0) return false;
  give_role(w, plan, role, player, rating);
  return true;
}

bool set_joins(Team& plan, size_t place, uint8_t player) {
  auto& joins = plan.tactics.joins;
  if (place >= joins.size()) return false;
  if (player != kNoTaker && (starter_slot(plan, player) <= 0 || std::find(joins.begin(), joins.end(), player) != joins.end())) return false;
  joins[place] = player;
  return true;
}

void choose_lineup(const World& w, Team& plan, size_t block, int mode, const pes::team::RatingTables& rating, int cap) {
  // The choice looks at the first formation of the tactics in use, wherever they stand.
  auto& blocks = plan.tactics.blocks;
  if (block >= blocks.size()) block = 0;
  std::swap(blocks[0], blocks[block]);
  if (mode <= pes::match::kLineupRepair) repair_team_lineup(w, plan, rating, cap, true);
  else rebuild_team_lineup(w, plan, rating, cap, mode, true);
  std::swap(blocks[0], blocks[block]);
}

World::StoredPlan store(const World& w, const Team& plan) {
  World::StoredPlan out;
  out.used = true;
  out.team = plan.handle;
  out.blocks = plan.tactics.blocks;
  out.support = plan.tactics.support;
  const auto id_of = [&](uint8_t k) { return k < plan.roster.size() ? w.players[plan.roster[k]].id30 : 0; };
  const auto slot_of = [&](uint8_t k) {
    const auto it = std::find(plan.slots.begin(), plan.slots.end(), k);
    return k == kNoTaker || it == plan.slots.end() ? kNoTaker : uint8_t(it - plan.slots.begin());
  };
  std::transform(plan.slots.begin(), plan.slots.end(), out.players.begin(), id_of);
  for (size_t b = 0; b < out.blocks.size(); ++b)
    for (size_t i = 0; i < TacticBlock::kOptions; ++i)
      if (instruction_names(out.blocks[b].option(i)) == Names::own_player) out.named[b][i] = id_of(out.blocks[b].option_player(i));
  std::transform(plan.tactics.takers.begin(), plan.tactics.takers.end(), out.takers.begin(), slot_of);
  std::transform(plan.tactics.joins.begin(), plan.tactics.joins.end(), out.joins.begin(), slot_of);
  out.captain = slot_of(plan.captain);
  return out;
}

void load(const World& w, Team& plan, const World::StoredPlan& from, const pes::team::RatingTables& rating) {
  if (!from.used) return;
  const auto roster_index = [&](uint32_t id) {  // of a player in one of the 40 slots
    for (const uint8_t k : plan.slots)
      if (id != 0 && k < plan.roster.size() && w.players[plan.roster[k]].id30 == id) return k;
    return kNoTaker;
  };
  const auto at_slot = [&](uint8_t s) { return s < from.players.size() ? roster_index(from.players[s]) : kNoTaker; };
  plan.tactics.blocks = from.blocks;
  plan.tactics.support = from.support;
  if (from.support.switch_preset == 0) plan.tactics.support.change_preset = 0;
  if (const uint8_t k = at_slot(from.captain); k != kNoTaker) plan.captain = k;
  for (size_t role = 0; role < from.takers.size(); ++role)
    if (const uint8_t k = at_slot(from.takers[role]); k != kNoTaker) give_role(w, plan, role, k, rating);
  for (size_t i = 0; i < from.joins.size(); ++i)
    if (const uint8_t k = at_slot(from.joins[i]); k != kNoTaker) plan.tactics.joins[i] = k;
  for (size_t s = 0; s < from.players.size(); ++s)
    if (const uint8_t k = roster_index(from.players[s]); k != kNoTaker) std::iter_swap(plan.slots.begin() + long(s), std::find(plan.slots.begin(), plan.slots.end(), k));
  choose_lineup(w, plan, 0, pes::match::kLineupRepair, rating);
  for (size_t b = 0; b < from.blocks.size(); ++b)
    for (size_t i = 0; i < TacticBlock::kOptions; ++i) {
      TacticBlock& t = plan.tactics.blocks[b];
      const Names names = instruction_names(t.option(i));
      if (names == Names::nobody) continue;
      const uint8_t k = names == Names::own_player ? roster_index(from.named[b][i]) : kNoTaker;
      if (k == kNoTaker) t.option(i) = 0;
      t.option_player(i) = k == kNoTaker ? uint8_t{0} : k;
    }
}

void restore_default(const World& w, Team& plan, const Team& stored, const pes::team::RatingTables& rating) {
  plan.tactics.blocks = stored.tactics.blocks;
  plan.tactics.support.switch_preset = 0;
  choose_lineup(w, plan, 0, pes::match::kLineupRebuild, rating);
}

}  // namespace pes::ml::plan

namespace pes::ml {

bool set_game_plan(World& w, const Team& plan) {
  const Team* manager = detail::manager_team(w);
  const bool nobody = !manager && w.national_job == pes::competition::kInvalidTeamHandle;   // no career: whoever plays may change both teams
  const bool his = nobody || (manager && manager->handle == plan.handle) || w.national_job == plan.handle;
  Team* team = his ? w.team_of(plan.handle) : nullptr;
  if (!team || team->roster != plan.roster) return false;
  std::array<bool, 256> seen{};
  for (const uint8_t k : plan.slots) {
    if (k == squad_detail::kEmpty) continue;
    if (k >= plan.roster.size() || seen[k]) return false;
    seen[k] = true;
  }
  team->tactics = plan.tactics;
  team->slots = plan.slots;
  team->captain = plan.captain;
  return true;
}

void set_simple_plan(World& w, bool simple) { w.simple_plan = simple; }

bool store_game_plan(World& w, size_t place, const Team& plan) {
  if (place >= w.stored_plans.size()) return false;
  w.stored_plans[place] = plan::store(w, plan);
  return true;
}

}  // namespace pes::ml
