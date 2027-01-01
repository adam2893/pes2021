// The situation that walk_live.py packs, for the ports of whoever decides out of it.
#pragma once

#include "match/walk_sight.h"
#include "port_memory.h"

// Blocks: the sight of the shape, the tuning section, the shape as published, the rest of the sight, the players on the pitch, the distances that the match keeps.
struct WalkScene {
  explicit WalkScene(std::span<const PortBlock, 6> blocks);
  WalkScene(const WalkScene&) = delete;
  WalkScene& operator=(const WalkScene&) = delete;

  pes::match::TeamShape published;
  pes::match::ShapeSight team;
  pes::match::PitchView pitch;
  pes::match::KeptDistances kept;
  pes::match::WalkSight sight;
};
