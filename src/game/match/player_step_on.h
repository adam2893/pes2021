// A few prepared steps with which a player goes on after a kick or after he got up, until he may move freely.
// Source: PES2021.exe 1.01.00, 0x1406DEED0 (how they begin) and 0x1406DE380 (one frame of them), 0x1406DEE50.
#pragma once

#include <optional>

#include "match/clip_times.h"

namespace pes::match {

struct StepOn {
  const MoveSituation& around;
  const PlayerMovement& motion;
  const MoveOrder& next;       // where he is to go
  float clip_seconds = 0;      // of the present clip that have been played
  float clip_speed = 1.0f;
  bool by_user = false;

  // Starts them out of the present clip; returns the direction they go in. Nothing if the clip gives no foot to go on with.
  std::optional<float> begin(BodyOrder& body, float fade, float speed) const;

  struct End {
    bool now = false;                    // plain movement (action 2) takes over
    std::optional<int32_t> speed_class;  // MoveSituation::speed_class for it
  };
  End go_on(BodyOrder& body) const;
};

// He has the last step of the frame before for a moment longer, then passes into the steps of the new clip.
BodyOrder::Glide carried_on(const PlayerMovement& motion, float rate);

}  // namespace pes::match
