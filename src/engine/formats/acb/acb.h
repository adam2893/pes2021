// Sound banks of CRI ADX2: a bank (.acb) says which waves a cue plays, when and how loud; its streamed waves lie in an .awb beside it; the project file
// (.acf) holds the volumes of the categories and buses and which category makes another one quieter. Format note: docs/formats/acb.md
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::acb {

struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

// The waves of an .awb, or of the part of a bank that holds its own.
struct WaveList {
  struct Place { uint64_t from = 0, size = 0; };
  std::map<uint32_t, Place> waves;   // by number, within the whole file
};
// bytes: the file from its beginning; it may be cut off behind the list, whose size wave_list_size tells from the first 16 bytes. `whole`: size of the file.
size_t wave_list_size(const uint8_t* first16, size_t n);
WaveList parse_wave_list(const uint8_t* bytes, size_t n, uint64_t whole);

struct Wave { uint32_t number = 0; bool streamed = false; uint8_t channels = 0; uint32_t rate = 0; };   // streamed: in the .awb, otherwise in Bank::own

// One wave of a cue.
struct Voice {
  size_t wave = 0;                       // of Bank::waves
  uint32_t start_ms = 0;
  std::optional<uint32_t> release_ms_at; // from here on it dies away, otherwise it plays to its end
  float gain = 1;
  float low = 0, high = 1;               // band that passes, on the scale of cutoff_hz; 0 and 1: all of it
  uint32_t attack_ms = 0, release_ms = 0;
  uint32_t again_ms = 0, times = 1;      // is asked for again after so long, so many times altogether; 0 times: for ever
  bool alone = false;                    // asked for again while it still plays, it is not
};

struct Cue {
  uint32_t number = 0, length_ms = 0;    // length: 0xFFFFFFFF when it has no end
  std::string name;
  std::vector<Voice> voices;
  std::vector<uint32_t> categories;
  std::map<std::string, float> sends;    // bus and level
  std::vector<uint16_t> not_read;        // commands that this reader passes over although they change the sound
};

struct Bank {
  std::string name;
  std::vector<Cue> cues;
  std::vector<Wave> waves;
  std::vector<uint8_t> own;              // an .awb of its own
  const Cue* cue(std::string_view name) const;
};
Bank parse_bank(const std::vector<uint8_t>& bytes);   // throws Error

struct Project {
  struct Category { std::string name; float volume = 1; };
  // While something of `from` plays, `to` goes down to `level` within `down_ms`, and comes back within `up_ms` after `hold_ms`.
  struct Reaction { uint32_t from = 0, to = 0; float level = 1; uint32_t down_ms = 0, up_ms = 0, hold_ms = 0; };
  std::map<uint32_t, Category> categories;   // by number
  std::vector<Reaction> reactions;
  std::map<std::string, float> buses;        // volume of the project's usual state
  const Category* category(std::string_view name, uint32_t* number = nullptr) const;
};
Project parse_project(const std::vector<uint8_t>& bytes);   // throws Error

// Of the scale that the banks give cut-off frequencies on: 0 is 24 Hz, 1 is 24 kHz, equal steps are equal ratios (the maker's public manual).
float cutoff_hz(float scale);

}  // namespace pes::acb
