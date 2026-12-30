// What a goalkeeper asks his body for once he has decided on a save: where and when he meets the ball. Worked out anew in every frame, until he has done it or gives it up.
// Source: PES2021.exe 1.01.00, what the behaviours KeeperCatching (0x1409D58B0), KeeperPunching (0x1409D69F0), KeeperDeflect (0x1440ECF40), KeeperTackle (0x1409D8BD0),
// KeeperScoopOut (0x1440F68E0), KeeperSnapUnder (0x1409D98F0) and KeeperBlockLate (0x1409D8680) write into the action request; the kinds of action from the table 0x1426486A0.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (save_request_check.py). Not ported: penalties (slice E), a save that a user
// steers, and the early block, which nobody decides on yet.
#pragma once

#include <cstdint>
#include <optional>

#include "match/save_decision.h"

namespace pes::match {

// What stays of it from frame to frame. A new task begins it afresh.
struct SaveWork {
  KeeperTask task = KeeperTask::none;
  int32_t stage = 0;               // the original's numbers: 0 begins, 1 goes on, 2 also looks where the ball leaves the pitch
  Vec3 meets;                      // on the pitch
  int32_t waits = 0;               // match frames until he meets it, for the tasks that count them down
  int32_t began = 0;               // frame of the match
  int32_t may_hold = false;
};

struct SaveRequest {
  std::optional<SaveOrder> order;
  bool leaves = false;             // PlayerOrder::leaves_save
};

// `may_handle`: as SaveDecisionView. `last_touch`: the frame of the match in which somebody touched the ball last.
SaveRequest ask_for_save(const SaveSituation& s, const SaveJudgeView& v, const KeeperDecision& d, bool may_handle, int32_t last_touch, SaveWork& work);

}  // namespace pes::match
