// Club relation lookups for the user-league ordering (Team_GetRelation, Competition_Season_IsRivalEligible).
// Data comes from the caller: parsed Derby.bin records and the rival pair table. fidelity: exact for the
// lookups; the sort over the related list is not ported (see league_order.h).
#pragma once
#include <cstdint>
#include <optional>
#include <span>

#include "formats/pesdb/pesdb.h"

namespace pes::competition {

struct Relation { uint32_t x; uint32_t kind; };
struct RivalPair { int32_t a, b; };

// Team handle -> team id.
constexpr uint32_t team_id(uint32_t handle) { return handle >> 14; }

// Team_FindDerby (0x1414BB110): the last record whose {team_a, team_b} equals {user, t} in either order. Handles in, ids compared.
inline std::optional<Relation> get_relation(std::span<const pesdb::Derby> recs, uint32_t user, uint32_t t) {
  const uint32_t a = team_id(user), b = team_id(t);
  std::optional<Relation> out;
  for (const auto& r : recs)
    if ((r.team_a == a && r.team_b == b) || (r.team_a == b && r.team_b == a)) out = Relation{r.x, r.kind};
  return out;
}

// League order treats a club as related when a record exists and its kind is not 2 or 3.
inline bool is_related(std::span<const pesdb::Derby> recs, uint32_t user, uint32_t t) {
  const auto r = get_relation(recs, user, t);
  return r && r->kind != 2 && r->kind != 3;
}

// True iff (user id, t id) is in the pair table (ordered match); ids are (handle >> 14) & 0x23FFF.
inline bool rival_eligible(std::span<const RivalPair> pairs, uint32_t user, uint32_t t) {
  const int32_t a = int32_t(team_id(user) & 0x23FFF), b = int32_t(team_id(t) & 0x23FFF);
  for (const auto& p : pairs)
    if (p.a == a && p.b == b) return true;
  return false;
}

}  // namespace pes::competition
