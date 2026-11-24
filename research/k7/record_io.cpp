#include "record_io.h"

#include <cstring>
#include <stdexcept>

#include "pc/editdata.h"

namespace pes::research::k7 {

namespace {
template <class T> T get(const std::vector<uint8_t>& e, size_t o) {
  if (o + sizeof(T) > e.size()) throw std::runtime_error("EditData read out of range");
  T v;
  std::memcpy(&v, &e[o], sizeof(T));
  return v;
}
template <class T> void put(std::vector<uint8_t>& e, size_t o, T v) {
  if (o + sizeof(T) > e.size()) throw std::runtime_error("EditData write out of range");
  std::memcpy(&e[o], &v, sizeof(T));
}
}  // namespace

std::vector<ContractRecord> decode_records(const std::vector<uint8_t>& e) {
  const auto dev = pes::platform::load_dev_players(e);  // Player_GetField decode (0x2D age, 0x30)
  std::vector<ContractRecord> out(dev.size());
  for (size_t i = 0; i < out.size(); ++i) {
    const size_t p = i * kPlayerSize;
    ContractRecord& r = out[i];
    r.ref = get<uint64_t>(e, p + 0x2C);
    r.team0 = get<uint32_t>(e, p + 0x12C);
    r.contract = get<uint32_t>(e, p + 0x138);
    r.w13c = get<uint32_t>(e, p + 0x13C);
    r.w140 = get<uint32_t>(e, p + 0x140);
    r.w144 = get<uint32_t>(e, p + 0x144);
    r.w148 = get<uint32_t>(e, p + 0x148);
    r.wage = get<int32_t>(e, p + 0x15C);
    r.loan_owner = get<uint32_t>(e, p + 0x160);
    r.w168 = get<uint32_t>(e, p + 0x168);
    r.loan_end = get<uint32_t>(e, p + 0x16C);
    r.age = dev[i].f[0x2D];
    r.f30 = dev[i].f[0x30];
  }
  return out;
}

void encode_records(const std::vector<ContractRecord>& records, std::vector<uint8_t>& e) {
  for (size_t i = 0; i < records.size(); ++i) {
    const size_t p = i * kPlayerSize;
    const ContractRecord& r = records[i];
    put(e, p + 0x2C, r.ref);
    put(e, p + 0x12C, r.team0);
    put(e, p + 0x138, r.contract);
    put(e, p + 0x13C, r.w13c);
    put(e, p + 0x140, r.w140);
    put(e, p + 0x144, r.w144);
    put(e, p + 0x148, r.w148);
    put(e, p + 0x15C, r.wage);
    put(e, p + 0x160, r.loan_owner);
    put(e, p + 0x168, r.w168);
    put(e, p + 0x16C, r.loan_end);
    // age and f30 are read-only inputs (packed in ability words): not written back.
  }
}

}  // namespace pes::research::k7
