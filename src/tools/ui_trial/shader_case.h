// Stage UI-2, trial for the choice of the renderer (UI-R1): the original's pixel shaders with made-up, always equal input. Shared by the three programs that run them:
// shaders_d3d11.cpp (the untouched code, the reference), shaders_sdl.cpp, shaders_bgfx.cpp. The list comes from a private script; it names places only.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace pes::ui::trial {

constexpr uint32_t kSide = 32;        // of the picture and of every texture
constexpr float kNothing = -7.0f;     // background: shows what a shader discards

struct Buffer { uint32_t slot, size; };             // size in groups of four numbers
struct Texture { uint32_t slot; std::string kind; };  // 2d, 2darray, cube, 3d; depth and deptharray: what a shadow lookup compares with
struct Sampler { uint32_t slot; bool compares; };
struct Rows { uint32_t slot, stride; };                              // a structured buffer
struct Input { uint32_t place; bool whole; std::string name; uint32_t index; };   // of a corner; whole: whole numbers
struct Output { uint32_t picture; std::string name; uint32_t index, first, count; };  // which picture shows it; first and count: of the four parts
struct Case {
  std::string name;
  uint32_t targets = 0;
  std::vector<Buffer> buffers;      // in the order of the translated shader
  std::vector<Texture> textures;
  std::vector<Sampler> samplers;
  std::vector<Rows> rows;           // these three only for vertex shaders
  std::vector<Input> inputs;
  std::vector<Output> outputs;
};

inline std::vector<Case> read_cases(const std::string& path) {
  std::ifstream f(path);
  if (!f) throw std::runtime_error("cannot open " + path);
  std::vector<Case> out;
  for (std::string line, word; std::getline(f, line);) {
    std::istringstream in(line);
    Case c;
    in >> c.name >> c.targets;
    while (in >> word) {
      if (word[0] == 'i' || word[0] == 'o') {
        for (char& k : word) if (k == ':') k = ' ';
        std::istringstream part(word.substr(1));
        std::string kind;
        if (word[0] == 'i') { Input i{}; part >> i.place >> kind >> i.name >> i.index; i.whole = kind == "u"; c.inputs.push_back(i); }
        else { Output o{}; part >> o.picture >> o.name >> o.index >> o.first >> o.count; c.outputs.push_back(o); }
        continue;
      }
      const uint32_t slot = uint32_t(std::stoul(word.substr(1)));
      const std::string rest = word.find(':') == std::string::npos ? "" : word.substr(word.find(':') + 1);
      if (word[0] == 'b') c.buffers.push_back({slot, uint32_t(std::stoul(rest))});
      if (word[0] == 'r') c.rows.push_back({slot, uint32_t(std::stoul(rest))});
      if (word[0] == 't') c.textures.push_back({slot, rest});
      if (word[0] == 's') c.samplers.push_back({slot, rest == "compare"});
    }
    out.push_back(std::move(c));
  }
  return out;
}

inline uint32_t mix(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;
  h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u;
  return h ^ h >> 15;
}

inline std::vector<float> buffer_data(const Buffer& b) {   // 0.1 to 1
  std::vector<float> out(b.size * 4);
  for (uint32_t i = 0; i < out.size(); ++i) out[i] = 0.1f + 0.9f * float(mix(b.slot, i, 1) & 0xFFFF) / 65536.0f;
  return out;
}

constexpr uint32_t kRows = 64;
inline std::vector<uint8_t> rows_data(const Rows& r) {   // rows of four bytes are numbers of other rows
  std::vector<uint32_t> out(r.stride / 4 * kRows);
  for (uint32_t i = 0; i < out.size(); ++i) {
    const float f = 0.1f + 0.9f * float(mix(r.slot, i, 8) & 0xFFFF) / 65536.0f;
    if (r.stride == 4) out[i] = mix(r.slot, i, 8) % kRows;
    else std::memcpy(&out[i], &f, 4);
  }
  std::vector<uint8_t> bytes(out.size() * 4);
  std::memcpy(bytes.data(), out.data(), bytes.size());
  return bytes;
}

// One corner for each place of the picture, sixteen bytes for each input.
inline std::vector<uint32_t> corner_data(const Case& c) {
  std::vector<uint32_t> out;
  for (uint32_t v = 0; v < kSide * kSide; ++v)
    for (const Input& i : c.inputs)
      for (uint32_t k = 0; k < 4; ++k) {
        const uint32_t h = mix(i.place, v * 4 + k, 9);
        const float f = 0.1f + 0.9f * float(h & 0xFFFF) / 65536.0f;
        uint32_t bits = h % 16;
        if (!i.whole) std::memcpy(&bits, &f, 4);
        out.push_back(bits);
      }
  return out;
}

inline uint32_t layers(const std::string& kind) { return kind == "cube" ? 6 : kind == "2darray" || kind == "deptharray" ? 4 : 1; }
inline uint32_t depth(const std::string& kind) { return kind == "3d" ? kSide : 1; }

// Smooth waves in whole numbers, the same on every machine; one layer (or the whole of a 3d texture) after the other.
inline std::vector<uint8_t> texture_data(const Texture& t) {
  std::vector<uint8_t> out;
  const uint32_t n = layers(t.kind) * depth(t.kind);
  for (uint32_t z = 0; z < n; ++z)
    for (uint32_t y = 0; y < kSide; ++y)
      for (uint32_t x = 0; x < kSide; ++x)
        for (uint32_t c = 0; c < 4; ++c) {
          const uint32_t at = (x * (1 + (mix(t.slot, c, 2) & 1)) + y * (1 + (mix(t.slot, c, 3) & 1)) + z + (mix(t.slot, c, 4) & 31)) % kSide;
          out.push_back(uint8_t(40 + 11 * (at < kSide / 2 ? at : kSide - at)));
        }
  return out;
}

inline bool is_depth(const Texture& t) { return t.kind.starts_with("depth"); }

inline std::vector<float> depth_data(const Texture& t) {   // the first of the four waves, 0 to 1
  const auto bytes = texture_data(t);
  std::vector<float> out;
  for (size_t i = 0; i < bytes.size(); i += 4) out.push_back(float(bytes[i]) / 256.0f);
  return out;
}

inline std::string read_file(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  return {std::istreambuf_iterator<char>(f), {}};
}

// Results: name, number of pictures (0 = refused) and the numbers of all pictures.
struct Results {
  std::ofstream f;
  explicit Results(const std::string& path) : f(path, std::ios::binary) { if (!f) throw std::runtime_error("cannot write " + path); }
  void put(const std::string& name, uint32_t pictures, const std::vector<float>& numbers) {
    char n[40] = {};
    name.copy(n, sizeof n - 1);
    f.write(n, sizeof n).write(reinterpret_cast<const char*>(&pictures), 4).write(reinterpret_cast<const char*>(numbers.data()), std::streamsize(numbers.size() * 4));
  }
};

}  // namespace pes::ui::trial
