#include "formats/hca/hca.h"

#include <algorithm>

extern "C" {
#include "formats/hca/clhca.h"
}

namespace pes::hca {

void Wave::Free::operator()(clHCA* p) const { clHCA_delete(p); }

Wave::Wave(Bytes bytes) : bytes_(std::move(bytes)), decoder_(clHCA_new()) {
  if (!bytes_ || bytes_->size() < 8 || bytes_->size() > UINT32_MAX) throw Error("not an HCA wave");
  const int head = clHCA_isOurFile(bytes_->data(), unsigned(bytes_->size()));
  if (head < 0 || size_t(head) > bytes_->size() || clHCA_DecodeHeader(decoder_.get(), bytes_->data(), unsigned(head)) < 0) throw Error("not an HCA wave");
  clHCA_stInfo i{};
  if (clHCA_getInfo(decoder_.get(), &i) < 0 || i.channelCount == 0 || i.channelCount > 8 || i.samplingRate == 0 || i.samplesPerBlock == 0 || i.blockSize == 0) throw Error("an HCA wave of an unknown kind");
  if (i.encryptionEnabled) throw Error("an HCA wave with a key");
  channels_ = i.channelCount; rate_ = i.samplingRate; head_ = i.headerSize; block_size_ = i.blockSize; per_block_ = i.samplesPerBlock;
  blocks_ = std::min<uint64_t>(i.blockCount, (bytes_->size() - head_) / block_size_);   // one that is cut off ends earlier
  skip_ = i.encoderDelay;
  const uint64_t all = blocks_ * per_block_, pad = uint64_t(i.encoderDelay) + i.encoderPadding;
  if (all <= pad) throw Error("an HCA wave without samples");
  length_ = all - pad;
  // Its places of the loop leave out the samples before the first already.
  if (i.loopEnabled && i.loopEndSample > i.loopStartSample && i.loopStartSample < all - skip_) { loop_from_ = i.loopStartSample; loop_to_ = std::min<uint64_t>(i.loopEndSample, all - skip_); }
  samples_.resize(per_block_ * channels_);
  block_.resize(block_size_);
}

void Wave::seek(uint64_t sample) { at_ = std::min(sample, length_); }

void Wave::decode(uint64_t block) {
  // Every block leans on the one before it; after a jump that one is decoded first.
  if (block != decoded_ + 1 && block > 0) { clHCA_DecodeReset(decoder_.get()); decoded_ = block - 2; decode(block - 1); }
  else if (block == 0) clHCA_DecodeReset(decoder_.get());
  const uint8_t* from = bytes_->data() + head_ + block * block_size_;
  std::copy(from, from + block_size_, block_.begin());   // the decoder may write into what it is given
  if (clHCA_DecodeBlock(decoder_.get(), block_.data(), unsigned(block_size_)) < 0) std::fill(samples_.begin(), samples_.end(), 0.0f);
  else clHCA_ReadSamples(decoder_.get(), samples_.data());
  decoded_ = block;
}

size_t Wave::read(float* out, size_t samples) {
  size_t done = 0;
  while (done < samples) {
    const uint64_t end = loops() ? loop_to_ : length_;
    if (at_ >= end) { if (!loops()) break; at_ = loop_from_; }
    const uint64_t place = at_ + skip_, block = place / per_block_;
    if (block >= blocks_) break;
    if (block != decoded_) decode(block);
    const size_t in = size_t(place % per_block_), n = size_t(std::min<uint64_t>({samples - done, per_block_ - in, end - at_}));
    std::copy_n(&samples_[in * channels_], n * channels_, out + done * channels_);
    done += n;
    at_ += n;
  }
  return done;
}

}  // namespace pes::hca
