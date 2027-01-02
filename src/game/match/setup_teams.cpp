#include "match/setup_teams.h"

#include <algorithm>
#include <span>

#include "match/setup_traits.h"
#include "team/inspire.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr size_t kPosition = 0;              // of SetupPlayer::fields
constexpr int kSwitchesAtOnce = 23;          // of his skills
// 0x1408C51F0
constexpr std::array<Role, 13> kRoles{Role::none, Role::centre_back, Role::full_back, Role::full_back, Role::defensive_midfielder, Role::centre_midfielder, Role::side_midfielder, Role::side_midfielder,
                                      Role::attacking_midfielder, Role::winger, Role::winger, Role::second_striker, Role::centre_forward};
// The playing styles that count in each role, a bit each. 0x142613D20
constexpr std::array<uint32_t, 10> kStylesOfRole{0x180000, 0xD000, 0x70000, 0x3C00, 0x3700, 0x6D0, 0x712, 0x113, 0xF0, 0xF};

// One coordinate: the pitch has seven strips of fifteen steps, and a place is in the middle of its step.
float along_strips(uint8_t step, float half) {
  const float strip = (half + half) / 7.0f, in_strip = static_cast<float>(step % 15), strips = static_cast<float>(step / 15);
  return (strip * strips - half) + ((strip / 15.0f) * 0.5f + (strip * in_strip) / 15.0f);
}

AdvancedInstruction instruction(const Setup& setup, size_t side, size_t n) {
  constexpr int kTargetsOpponent = 14;
  const pes::team::TacticBlock& block = setup.sides[side].tactics[0];
  const int kind = block.option(n);
  const bool attack = n < 2;
  if (attack ? kind < 1 || kind > 10 : kind < 11 || kind > 16) return {};
  if (kind != 8 && kind != 10 && kind != kTargetsOpponent && kind != 15) return {.kind = kind};
  const size_t whose = kind == kTargetsOpponent ? 1 - side : side;
  for (int man = 1; man < kShapeMen; ++man)
    if (setup.sides[whose].places[static_cast<size_t>(man)] == block.option_player(n)) return {.kind = kind, .player = man + kShapeMen * static_cast<int>(whose)};
  return {};                                 // for somebody who does not play. shortcut: the original may take over an instruction of the coach's usual tactics; add that with the coach's changes
}

TeamSheet sheet_of(const Setup& setup, size_t side, std::span<const PlayerTraits, kShapeMen> traits, const PitchMeasures& pitch) {
  const SetupSide& s = setup.sides[side];
  const pes::team::TacticBlock& block = s.tactics[0];
  TeamSheet sheet;
  sheet.fluid = block.fluid();
  for (size_t phase = 0; phase < sheet.plan.size(); ++phase) {
    const size_t formation = sheet.fluid ? phase : 0;
    std::array<uint8_t, kShapeMen> positions = block.positions(formation);
    correct_rows(positions);
    for (size_t man = 0; man < positions.size(); ++man) {
      sheet.plan[phase].roles[man] = positions[man] < kRoles.size() ? kRoles[positions[man]] : Role::none;
      sheet.plan[phase].places[man] = man == 0 ? Vec3{-50.0f, 0.0f, 0.0f} : place_in_plan(block.place(formation, man), pitch);
    }
  }
  for (size_t n = 0; n < sheet.instructions.size(); ++n) sheet.instructions[n] = block.flag(n);
  for (size_t n = 0; n < sheet.numbers.size(); ++n) sheet.numbers[n] = block.slider(n);
  for (size_t n = 0; n < sheet.advanced.size(); ++n) sheet.advanced[n] = instruction(setup, side, n);
  for (size_t n = 0; n < s.joins.size(); ++n)
    for (int man = 0; man < kShapeMen; ++man)
      if (s.joins[n] >= 0 && s.places[static_cast<size_t>(man)] == s.joins[n]) sheet.plan_forwards[n] = man;
  for (size_t man = 0; man < sheet.men.size(); ++man) {
    const int at = s.places[man];
    if (at < 0) continue;
    const PlayerTraits& his = traits[man];
    SheetMan& he = sheet.men[man];
    for (size_t role = 0; role < he.styles.size(); ++role) he.styles[role] = kStylesOfRole[role] & his.playing_style;
    he.in_air = {his.kicking.heading, his.jump, static_cast<uint8_t>(his.height)};
    he.defending = his.defensive_awareness, he.switches_at_once = (his.kicking.skills >> kSwitchesAtOnce & 1) != 0;
    const std::array<int, 108>& fields = s.squad[static_cast<size_t>(at)].fields;
    for (size_t n = 0; n < he.wishes.size(); ++n) he.wishes[n] = pes::team::inspire_stars(fields, fields[kPosition], static_cast<pes::team::Inspires>(n));
  }
  return sheet;
}
}  // namespace

Vec3 place_in_plan(const std::array<uint8_t, 2>& depth_and_across, const PitchMeasures& pitch) {
  return {along_strips(depth_and_across[0], pitch.goal.line), 0.0f, along_strips(depth_and_across[1], pitch.half_width)};
}

void correct_rows(std::array<uint8_t, kShapeMen>& positions) {
  constexpr uint8_t kCentreBack = 1, kCentreMidfielder = 5, kCentreForward = 12;
  const auto defends = [](uint8_t p) { return p >= 1 && p <= 3; };
  const auto midfield = [](uint8_t p) { return p >= 4 && p <= 8; };
  const auto attacks = [](uint8_t p) { return p >= 9 && p <= 12; };
  const auto count = [&](auto row) { return std::ranges::count_if(positions, row); };
  const auto at_most = [&](auto row, int most, uint8_t becomes) {
    for (int seen = 0; uint8_t& p : positions)
      if (row(p) && ++seen > most) p = becomes;
  };
  if (std::ranges::count(positions, uint8_t{0}) != 1) {
    for (uint8_t& p : positions) if (p == 0) p = kCentreBack;
    positions[0] = 0;
  }
  if (count(defends) < 2) {
    for (int given = 0; uint8_t& p : positions)
      if (p != 0 && given < 2) p = kCentreBack, ++given;
  } else {
    at_most(defends, 5, kCentreMidfielder);
  }
  if (count(midfield) == 0) {
    for (int seen = 0; uint8_t& p : positions) {
      if (p == 0 || (defends(p) && ++seen <= 2)) continue;
      p = kCentreMidfielder;
      break;
    }
  } else {
    at_most(midfield, 6, kCentreForward);
  }
  if (count(attacks) == 0) {
    for (int back = 0, middle = 0; uint8_t& p : positions) {
      if (p == 0 || (defends(p) && ++back <= 2) || (midfield(p) && ++middle <= 1)) continue;
      p = kCentreForward;
      break;
    }
  } else {
    at_most(attacks, 5, kCentreMidfielder);
  }
}

MatchTeams teams_of(const Setup& setup, const PitchMeasures& pitch) {
  MatchTeams teams;
  if (setup.level) teams.level = 100 * *setup.level;
  for (size_t side = 0; side < 2; ++side) {
    const SetupSide& s = setup.sides[side];
    const size_t first = kShapeMen * side;
    for (size_t man = 0; man < kShapeMen; ++man)
      if (const int at = s.places[man]; at >= 0) teams.traits[first + man] = traits_of(s.squad[static_cast<size_t>(at)]), teams.plays[first + man] = true;
    teams.sheets[side] = sheet_of(setup, side, std::span(teams.traits).subspan(first).first<kShapeMen>(), pitch);
  }
  return teams;
}

}  // namespace pes::match
