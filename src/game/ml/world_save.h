// The host's Master League save (Gate E; engineering audit 2026-12-01 item 1): every field of a pes::ml::World plus the generator states, so
// a loaded career continues exactly as the saved one would have (tests/game/season_run_test.cpp criterion 6). Our own format, versioned; not
// the game's save file.
//
// Session state: the World also holds state the game keeps in the process, not in its save (World::objective_latch, renew_thr, agents) and
// the second generator is the game's clock-seeded process object. All of it is saved, so loading resumes the session as it was. What the game
// does after an executable restart (latch zeroed, the second generator reseeded) is not modelled by this format.
//
// Layout: "PESMLSAV", u32 version, payload, u64 FNV-1a of the payload. The payload holds every field in declaration order; integers are
// little-endian at their declared width, bools one byte (0 / 1), container sizes u64. Portable: no platform types, no struct images.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "competition/league_order.h"
#include "competition/xorshift_alt.h"
#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr uint32_t kWorldSaveVersion = 1;

struct WorldSave {
  World world;
  pes::competition::Xorshift128 rng;                 // `trace` is not saved: null after a load
  std::optional<pes::competition::XorshiftAlt> alt;  // MlOptions::alt_random's state; empty = the host ran without one
};

std::vector<uint8_t> save_world(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt* alt);

// Throws std::runtime_error on anything but a complete save of this version: bad magic, other version, checksum mismatch, truncation,
// trailing bytes, a bool other than 0 / 1 or a duplicate map key.
WorldSave load_world(const std::vector<uint8_t>& bytes);

}  // namespace pes::ml
