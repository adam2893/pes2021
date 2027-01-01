// The situation that walk_live.py packs, for the ports of whoever decides out of it.
#pragma once

#include <array>
#include <optional>

#include "match/ball_meeting.h"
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

// The original's own answers for the one place that is asked for.
struct Answers : pes::match::RunTimes {
  std::array<int32_t, 4> frames{};
  float rate = 54;
  std::optional<float> seconds_to(const pes::match::Vec3&, int32_t pace) override {
    const int32_t n = frames.at(static_cast<size_t>(pace - 1));
    return n == 0 ? std::nullopt : std::optional<float>((static_cast<float>(n) + 0.25f) / rate);
  }
};
