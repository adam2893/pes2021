#include "../audio_output.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <utility>
#include <vector>

namespace pes::platform {
namespace {

class SdlOutput final : public AudioOutput {
 public:
  explicit SdlOutput(std::function<void(float*, size_t)> next) : next_(std::move(next)) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    begun_ = true;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &SdlOutput::more, this);
    if (stream_) SDL_ResumeAudioStreamDevice(stream_);
  }
  ~SdlOutput() override {
    if (stream_) SDL_DestroyAudioStream(stream_);
    if (begun_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  bool works() const { return stream_ != nullptr; }

 private:
  static void SDLCALL more(void* self, SDL_AudioStream* stream, int additional, int) {
    if (additional <= 0) return;
    auto& me = *static_cast<SdlOutput*>(self);
    const size_t samples = (size_t(additional) + 2 * sizeof(float) - 1) / (2 * sizeof(float));
    me.block_.resize(2 * samples);
    me.next_(me.block_.data(), samples);
    SDL_PutAudioStreamData(stream, me.block_.data(), int(me.block_.size() * sizeof(float)));
  }

  std::function<void(float*, size_t)> next_;
  std::vector<float> block_;
  SDL_AudioStream* stream_ = nullptr;
  bool begun_ = false;
};

}  // namespace

std::unique_ptr<AudioOutput> open_audio_output(std::function<void(float*, size_t)> next) {
  auto out = std::make_unique<SdlOutput>(std::move(next));
  if (out->works()) return out;
  std::printf("no sound: %s\n", SDL_GetError());
  return nullptr;
}

}  // namespace pes::platform
