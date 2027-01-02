// Waves of CRI's HCA: one wave as samples, from any place on, with its loop. The decoding is clHCA (clhca.c, notice in COPYING); files with a key are
// refused, the game's menus have none.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

struct clHCA;

namespace pes::hca {

struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
using Bytes = std::shared_ptr<const std::vector<uint8_t>>;

class Wave {
 public:
  explicit Wave(Bytes bytes);          // the whole wave; throws Error
  size_t channels() const { return channels_; }
  uint32_t rate() const { return rate_; }
  uint64_t length() const { return length_; }   // samples of each channel
  bool loops() const { return loop_to_ > loop_from_; }
  void seek(uint64_t sample);
  // The next samples, the channels side by side. Fewer than asked for: the wave is over, which one with a loop never is. A damaged block is silence.
  size_t read(float* out, size_t samples);

 private:
  struct Free { void operator()(clHCA* p) const; };
  void decode(uint64_t block);
  Bytes bytes_;
  std::unique_ptr<clHCA, Free> decoder_;
  size_t channels_ = 0, head_ = 0, block_size_ = 0, per_block_ = 0;
  uint32_t rate_ = 0;
  uint64_t blocks_ = 0, skip_ = 0, length_ = 0, loop_from_ = 0, loop_to_ = 0;   // skip_: samples that the coding puts before the first
  uint64_t at_ = 0, decoded_ = UINT64_MAX;                                       // next sample; block in samples_
  std::vector<float> samples_;
  std::vector<uint8_t> block_;
};

}  // namespace pes::hca
