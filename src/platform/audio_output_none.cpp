#include "audio_output.h"

namespace pes::platform {
std::unique_ptr<AudioOutput> open_audio_output(std::function<void(float*, size_t)>) { return nullptr; }
}  // namespace pes::platform
