// CRILAYLA decompressor. Format note: docs/formats/cpk.md
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pes::cpk {

// `in` is the whole stored entry (starts with "CRILAYLA"). Throws Error on any
// malformed stream. Output is 0x100 + header size bytes; the allocation is capped
// by `max_output` (the caller's declared extracted size) before it happens.
std::vector<uint8_t> crilayla_decompress(const uint8_t* in, size_t in_size, uint64_t max_output);

}  // namespace pes::cpk
