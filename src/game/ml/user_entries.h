// A7 path I stage I2a-0 (session 122; docs/a7-path-i-criteria-2026-12-12.md 7.1a): the user club tracker's held contracts at career
// creation. The setup pass 0x140F0A230 (called by MLSetup_TransferSteps_Run 0x140F68300 right after the loan returns; PS4 twin 0x1285A20
// read, same fields and order) gives every user-squad player an entry and every loan of the user club its TeamContract, each registered
// at the station with status 5 at once (0x10C0004; MessageQueue_Post is synchronous, so ids follow the post order). fidelity: exact as
// read (static, probable); verification: the creation tests on the gate fixture (user_entries_test).
//
// Not modelled (criteria 7.1a item 7): the top-up UserClub_Tracker_CreateSquadEntries 0x140F087B0 (every session start; the port keeps
// its own saved state), AddSlot's 40-slot table (entry_state holds only the non-zero states), the job change's second call of the pass.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// The setup pass on a created World. `record_168[i]` is record +0x168 of player i as MLSetup_RemapContracts left it (the contracts'
// status date; ml/career_contracts.h remap_contracts); an index past its end is reported and the date left invalid. Marks the entries
// known (UserDeals::entries_known).
void create_setup_entries(World& w, const MlTables& t, const std::vector<uint32_t>& record_168, std::vector<std::string>* issues = nullptr);

}  // namespace pes::ml
