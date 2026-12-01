// Owner objectives: the 100 records of 0x2C bytes the game keeps at EditData +0x1818404 (ids 0..88 used). FINDINGS 2026-11-27,
// 2026-11-28 and 2026-12-01 (B7). One record per objective id; the record index is the id.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pes::ml {

struct OwnerObjective {
  enum State : int32_t { Idle = 0, Active = 1, Achieved = 2, Failed = 3 };  // 4 and 5 are read by the code, never seen in a capture
  static constexpr uint32_t kNoDate = 0x0000FFFF;

  int32_t state = Idle;          // +0x00
  uint32_t started = kNoDate;    // +0x04 activation date
  uint32_t decided = kNoDate;    // +0x08 result date (the 30-day reset counts from it)
  uint16_t reg = 0xFFFF;         // +0x0C regulation the objective refers to (the assigner writes 4/6/10/0x10 by club category)
  uint32_t team = 0xFFFFFFFF;    // +0x10 team handle (14 bits used)
  uint64_t squad_ref = 0xFFFF;   // +0x14
  uint32_t id_bits = 0;          // +0x1C: id in bits 2..8, bit 1 = kept past 30 days, bits 10..27 the definition's fields
  uint32_t news = 0;             // +0x20: bits 6..11 the news parameter, low bits from the definition
  uint8_t flag = 0;              // +0x24: 0 season task (55..88), 1 event-list task (1..40), 2 middle task (41..54)
  uint32_t bits = 0;             // +0x28: bit 0 changed, bits 2..9 a counter (ids 1, 35-37, 41-47, 50, 51)
};

using OwnerObjectives = std::array<OwnerObjective, 100>;

// What one pass of the objective cycle did (objectives_cycle.h), record ids per outcome.
struct ObjectiveDayReport {
  std::vector<int> activated, achieved, failed, reset;
  std::vector<std::string> unsupported;  // "judge <class> id N", "request <class> id N", "request input <class> id N", "rederive id N"
};

}  // namespace pes::ml
