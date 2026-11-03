#include "formats/cpk/crilayla.h"

#include "formats/cpk/error.h"

namespace pes::cpk {
namespace {

constexpr size_t kHeader = 0x10;
constexpr size_t kPrefix = 0x100;
constexpr uint64_t kMaxOutput = 256ull << 20;

uint32_t le32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Reads bits MSB first, from the last byte of the region towards the first.
class BackBits {
 public:
  BackBits(const uint8_t* base, size_t n) : base_(base), left_(n) {}
  uint32_t get(int bits) {
    uint32_t v = 0;
    while (bits > 0) {
      if (avail_ == 0) {
        if (left_ == 0) throw Error("crilayla: bit stream ended early");
        cur_ = base_[--left_];
        avail_ = 8;
      }
      int take = bits < avail_ ? bits : avail_;
      v = (v << take) | ((cur_ >> (avail_ - take)) & ((1u << take) - 1));
      avail_ -= take;
      bits -= take;
    }
    return v;
  }

 private:
  const uint8_t* base_;
  size_t left_;
  uint32_t cur_ = 0;
  int avail_ = 0;
};

}  // namespace

std::vector<uint8_t> crilayla_decompress(const uint8_t* in, size_t in_size, uint64_t max_output) {
  static const char magic[8] = {'C', 'R', 'I', 'L', 'A', 'Y', 'L', 'A'};
  if (in_size < kHeader) throw Error("crilayla: shorter than header");
  for (int i = 0; i < 8; ++i)
    if (in[i] != uint8_t(magic[i])) throw Error("crilayla: bad magic");
  const uint64_t body = le32(in + 8);          // bytes after the 0x100 prefix
  const uint64_t stream_len = le32(in + 12);   // compressed stream length
  if (stream_len > in_size - kHeader || in_size - kHeader - stream_len < kPrefix)
    throw Error("crilayla: stream/prefix extends past entry");
  if (body + kPrefix > max_output) throw Error("crilayla: declared size exceeds entry extracted size");
  if (body + kPrefix > kMaxOutput) throw Error("crilayla: declared size exceeds output cap");
  // Worst case one stream byte expands to about 256 output bytes.
  if (body > stream_len * 300 + 64) throw Error("crilayla: implausible expansion");

  std::vector<uint8_t> out(kPrefix + size_t(body));
  for (size_t i = 0; i < kPrefix; ++i) out[i] = in[kHeader + stream_len + i];

  uint8_t* buf = out.data() + kPrefix;
  const size_t n = size_t(body);
  BackBits bits(in + kHeader, size_t(stream_len));
  size_t done = 0;  // bytes produced, filling buf from its end
  while (done < n) {
    if (!bits.get(1)) {
      buf[n - 1 - done++] = uint8_t(bits.get(8));
      continue;
    }
    const size_t offset = bits.get(13) + 3;
    size_t len = 3;
    static const int first[4] = {2, 3, 5, 8};
    for (int i = 0;; ++i) {
      const int w = i < 4 ? first[i] : 8;
      const uint32_t c = bits.get(w);
      len += c;
      if (c != (1u << w) - 1) break;
    }
    if (offset > done) throw Error("crilayla: back reference before start of output");
    if (len > n - done) throw Error("crilayla: back reference runs past output");
    for (size_t k = 0; k < len; ++k, ++done) buf[n - 1 - done] = buf[n - 1 - done + offset];
  }
  return out;
}

}  // namespace pes::cpk
