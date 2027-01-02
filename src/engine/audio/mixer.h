// Everything that sounds: cues of the sound banks are started, stopped and mixed into blocks of samples. It knows no clock, no loudspeaker and no files: the
// same calls and blocks give the same samples. One thread may start and stop while another one fetches the blocks.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "formats/acb/acb.h"
#include "formats/hca/hca.h"

namespace pes::audio {

// A cue with the waves it needs, ready to play.
struct Sound {
  acb::Cue cue;
  std::vector<hca::Bytes> waves;   // of each of cue.voices
};

// The filter of a voice: one section, a Butterworth band of the first order (6 dB for an octave on each side), out = b * (in - in two ago) - a1 * out before - a2 * out two
// ago. Checked against the original's own routine (FINDINGS 3 January 2027). A band that is empty lets nothing through.
struct BandPass { float b, a1, a2; };
BandPass band_pass(float from_hz, float to_hz, float rate);

class Mixer {
 public:
  static constexpr uint32_t kRate = 48000;   // of what it gives: two channels, left and right side by side
  using Handle = uint32_t;                   // 0: nothing

  explicit Mixer(acb::Project project);
  ~Mixer();

  // Throws hca::Error for a wave it cannot play; nothing sounds then. from_ms: the waves begin there. fade_ms: comes in so long.
  Handle start(const Sound& sound, uint32_t from_ms = 0, uint32_t fade_ms = 0);
  void stop(Handle h, uint32_t fade_ms = 0);          // it dies away within fade_ms, and no faster than its own way of ending asks
  bool plays(Handle h) const;
  std::optional<uint32_t> position_ms(Handle h) const;   // within its first wave
  // The user's volume of a category by its name, 0 to 1. Unknown names are passed over: a project of a mod may not have them.
  void set_volume(std::string_view category, float volume);
  // How far a category is held down by what else plays; 1: not at all.
  float held(std::string_view category) const;

  void render(float* stereo, size_t samples);         // overwrites

 private:
  struct Playing;
  struct Duck { acb::Project::Reaction rule; float now = 1; uint64_t held_until = 0; };
  float level(const Playing& p) const;
  void step_ducks(size_t samples);

  mutable std::mutex lock_;
  acb::Project project_;
  std::map<uint32_t, float> user_;
  std::vector<Duck> ducks_;
  std::vector<std::unique_ptr<Playing>> playing_;
  Handle last_ = 0;
  uint64_t now_ = 0;                                  // samples given so far
  std::vector<float> block_;
};

}  // namespace pes::audio
