#include <cstdio>
#include <stdexcept>

#include "formats/afp/afp.h"
#include "scene/built_face.h"

namespace pes::scene {
namespace {

constexpr uint32_t kSide = 512;

uint32_t bits(uint32_t word, int from, int count) { return word >> from & ((1u << count) - 1); }

std::string numbered(const char* form, unsigned a, unsigned b = 0) {
  char out[48];
  std::snprintf(out, sizeof out, form, a, b);
  return out;
}

// A hundred numbers for each colour of skin; 0 is the first colour too.
unsigned skin_colour(AppearanceRow a) { const unsigned c = bits(a[8], 8, 3); return c ? c : 1; }
std::string skin_of(AppearanceRow a, const char* form) {
  const unsigned shape = bits(a[8], 11, 5), colour = skin_colour(a);
  return numbered(form, (shape >= 6 || colour >= 7 ? 0 : shape) + 100 * colour);
}

// Six bits of each colour, the rest 0.
std::array<uint8_t, 3> colour_at(uint32_t word, int red, int green, int blue) {
  return {uint8_t(4 * bits(word, red, 6)), uint8_t(4 * bits(word, green, 6)), uint8_t(4 * bits(word, blue, 6))};
}

// Red, green, blue, opacity at 512 x 512. The files have that size or twice it, without smaller ones: drawn at half their size each point is the middle of four.
std::vector<uint8_t> points_of(const ftex::Texture& t, const std::string& name) {
  const bool bc1 = t.format == ftex::PixelFormat::BC1;
  if ((!bc1 && t.format != ftex::PixelFormat::BC3) || t.width != t.height || (t.width != kSide && t.width != 2 * kSide))
    throw std::runtime_error("a picture for faces in a format or size that is not read: " + name);
  std::vector<uint8_t> blocks = t.mips.at(0);
  afp::exchange_bytes(blocks);  // the reader takes them as the menus' files have them
  std::vector<uint8_t> all = (bc1 ? afp::bc1_to_rgba : afp::bc3_to_rgba)(blocks.data(), blocks.size(), t.width, t.height);
  if (t.width == kSide) return all;
  std::vector<uint8_t> out(size_t(kSide) * kSide * 4);
  const size_t row = size_t(t.width) * 4;
  for (size_t y = 0; y < kSide; ++y)
    for (size_t x = 0; x < size_t(kSide) * 4; ++x) {
      const uint8_t* p = &all[2 * y * row + x / 4 * 8 + x % 4];
      out[y * kSide * 4 + x] = uint8_t((p[0] + p[4] + p[row] + p[row + 4] + 2) / 4);
    }
  return out;
}

}  // namespace

std::vector<FaceLayer> face_layers(AppearanceRow a) {
  const unsigned colour = skin_colour(a), wrinkles = bits(a[8], 24, 3), hair = 3 * bits(a[9], 16, 5) + bits(a[11], 30, 2);
  constexpr std::array kBrows{"Middle", "Thick", "Thin"};
  std::vector<FaceLayer> out{{skin_of(a, "face_skin/FaceSKIN%uMontage")}};
  out.push_back({numbered("eyelid/EyelidU%02uC%u", bits(a[8], 27, 5) + 1, colour)});
  out.push_back({numbered("eyelid/EyelidL%02uC%u", bits(a[9], 0, 4) + 1, colour)});
  if (wrinkles >= 1 && wrinkles <= 4) out.push_back({numbered("wrinkles/Wrinkles%02u", (wrinkles + 1) / 2), uint8_t(wrinkles % 2 ? 127 : 255)});
  out.push_back({numbered("forehead/Forehead%02uC%u", bits(a[8], 16, 3) + 1, colour)});
  if (bits(a[9], 21, 3) == 3) out.push_back({"chin/cleft_chin"});
  const unsigned brow = 3 * hair + bits(a[11], 14, 2);
  out.push_back({numbered("eyebrow/Eyebrow%03u", brow / 3 + 1) + kBrows[brow % 3], uint8_t(64 * bits(a[11], 22, 2) + 63), true, colour_at(a[11], 8, 16, 24)});
  out.push_back({numbered("beard/Beard%02u", bits(a[8], 19, 5)), 255, true, colour_at(a[12], 12, 18, 24), int(bits(a[12], 30, 2)) + 1});
  return out;
}

std::string face_normals(AppearanceRow a) { return skin_of(a, "face_skin/FaceSKIN%uMontageNml"); }

Picture painted_face(std::span<const FaceLayer> layers, const PatternFile& file) {
  std::vector<uint8_t> out;
  for (const FaceLayer& layer : layers) {
    const Picture picture = file(layer.file);
    if (!picture) {
      if (out.empty()) throw std::runtime_error("no skin for a face: " + layer.file);
      continue;
    }
    std::vector<uint8_t> points = points_of(*picture, layer.file);
    if (out.empty()) {
      out = std::move(points);
      for (size_t i = 0; i < out.size(); i += 4) std::swap(out[i], out[i + 2]), out[i + 3] = 255;
      continue;
    }
    for (size_t i = 0; i < out.size(); i += 4) {
      const int covers = (points[i + 3] * layer.opacity + 127) / 255;
      if (!covers) continue;
      for (size_t c = 0; c < 3; ++c) {
        int shown = points[i + c];
        if (layer.tinted) {
          const int tint = layer.colour[c];
          shown = 2 * shown < 255 ? (2 * shown * tint + 127) / 255 : 255 - (2 * (255 - shown) * (255 - tint) + 127) / 255;
        }
        uint8_t& under = out[i + 2 - c];
        for (int n = 0; n < layer.times; ++n) under = uint8_t((shown * covers + under * (255 - covers) + 127) / 255);
      }
    }
  }
  return with_levels(kSide, kSide, std::move(out));
}

}  // namespace pes::scene
