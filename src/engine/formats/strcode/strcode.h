// The key under which the game's archives know a name: CityHash64 1.0.3 with two seeds, the low 32 bits.
// CityHash: Copyright (c) 2011 Google, Inc. (MIT). The seeding follows pes-gani (MIT, Copyright (c) 2026 pes-gani contributors); see CREDITS.md.
// Checked: all 4,389 body clip names give the keys stored in the game's clip archives (anim_data_test).
#pragma once
#include <cstdint>
#include <string_view>

namespace pes {

uint32_t strcode32(std::string_view name);

}  // namespace pes
