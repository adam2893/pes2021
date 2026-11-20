// Field-by-field comparison of two Master League worlds (Gate D, constructor stage K0, docs/ml-constructor-plan-2026-11-20.md).
// Explicit fields only, never raw memory: players and their development records by record id (Player::id30), teams by handle, match records
// by record index, the rest by key. Player references inside teams, matches and the squad meter are compared as record ids, so two worlds
// with the same players in a different record order still compare equal there.
//
// Every field has a class. Deterministic fields must be equal; drawn fields differ between two careers created with different seeds;
// provisional fields hold a constructor's stand-in values. A difference in a deterministic field is unexplained.
#pragma once
#include <cstddef>
#include <set>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

enum class FieldClass { Deterministic, Drawn, Provisional };

struct FieldStat {
  std::string field;                  // e.g. "player.wage", "team.roster", "match.date", "finance.fans"
  FieldClass cls = FieldClass::Deterministic;
  size_t compared = 0, equal = 0;     // items present in both worlds, and how many agree
  size_t only_ref = 0, only_got = 0;  // items (players, teams, records, keys) present in one world only (on the field's key)
  std::vector<std::string> examples;  // the first few differences, "key: ref -> got"
  bool same() const { return compared == equal && only_ref == 0 && only_got == 0; }
};

struct WorldDiff {
  std::vector<FieldStat> fields;  // in a fixed order
  size_t exact() const;           // fields with no difference
  // Differences by class: drawn (expected between seeds), provisional (stand-ins), unexplained (deterministic fields that differ).
  std::vector<const FieldStat*> differing(FieldClass c) const;
};

// The fields that differ between two careers of the same club and settings with different seeds (probe 52, Arsenal runs 1 and 2 at the
// 1 July 2020 creation boundary; tests/game/world_diff_test.cpp checks that this list is exactly what differs there).
const std::set<std::string>& drawn_fields();

// `provisional`: fields the caller marks as stand-ins (a constructor's defaults); they take the Provisional class.
WorldDiff compare_worlds(const World& ref, const World& got, const std::set<std::string>& provisional = {});

// A plain-text report: one line per field, grouped exact / drawn / provisional / unexplained, with the examples.
std::string format_diff(const WorldDiff& d);

}  // namespace pes::ml
