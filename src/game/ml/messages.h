#pragma once
// The manager's message store (World::messages, manager record +0x80A98): the record operations of the S1d message lifecycle.
// fidelity: exact for the operations below (read from the disassembly, checked against the dumps in their comments); the posters and
// the read / reply paths are not ported (docs/s1d-inventory.md).

#include <cstdint>
#include <array>
#include <span>

#include "ml/ml_day.h"

namespace pes::ml {

// FUN_140AC6EA0: a record cleared to the free image: id 0xFF, the three payloads SquadRef_Invalid (index 0xFFFF, id 0), team
// Team_InvalidHandle, +0x20 the six bytes of DAT_14351AE48 (0xFFFF, 0, 0xFFFFFFFF), +0x28/+0x2A 0, +0x2C Date_Invalid, +0x30 0xFFFF,
// +0x34 Date_Invalid. Every free record of the captured dumps has exactly these 0x38 bytes (1,091 of 1,091 in probes 42 and 74).
void message_clear(World::Message& m);

// Clears every record whose id is not in `keep` (a free record is cleared again, to the same image); records keep their slots.
// FUN_1414DC910 with a non-empty list, and FUN_1412F8780 with its fixed list.
void messages_keep_only(World& w, std::span<const uint32_t> keep);

// FUN_1412F8780's fixed keep list (bit mask 0x80000008000008 for ids up to 0x37, then 0x6E..0x70): the stop purge that
// MLScene_MatchDayPrep_StoreStatusDate (0x1412F8E60) runs on the manager's store when EditData +0x178950D is set, just before it
// stores today into +0x1789474 (World::duty_from). Probes 38-75: on all 118 dump pairs whose +0x1789474 changed, no record outside
// this list survived unchanged (private-reference/s1d/stop_pairs.py).
inline constexpr std::array<uint32_t, 6> kStopPurgeKeep = {3, 0x1B, 0x37, 0x6E, 0x6F, 0x70};

}  // namespace pes::ml
