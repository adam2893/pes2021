// EditData adapter for the K7 research port: player records <-> ContractRecord. PC memory layout lives here only (as in
// src/platform/pc/editdata.cpp); fields with a game accessor (Player_GetField 0x2D, 0x30) use the production adapter's decode.
#pragma once

#include <cstdint>
#include <vector>

#include "contract_remap.h"

namespace pes::research::k7 {

constexpr size_t kPlayerSize = 0x17C, kPlayerCount = 0xD0BCE8;

std::vector<ContractRecord> decode_records(const std::vector<uint8_t>& edit);
// Writes back every field ContractRecord holds; other bytes are untouched.
void encode_records(const std::vector<ContractRecord>& records, std::vector<uint8_t>& edit);

}  // namespace pes::research::k7
