// The loudspeaker: it asks for the next block of samples when it needs one, from a thread of its own. No type of a sound library: sdl/audio_output.cpp, or
// audio_output_none.cpp in a build without SDL3.
#pragma once
#include <cstddef>
#include <functional>
#include <memory>

namespace pes::platform {

class AudioOutput {
 public:
  virtual ~AudioOutput() = default;   // no block is asked for any more afterwards
};
// 48,000 samples a second, left and right side by side. Null when this computer has no sound; the program then goes on without.
std::unique_ptr<AudioOutput> open_audio_output(std::function<void(float* stereo, size_t samples)> next);

}  // namespace pes::platform
