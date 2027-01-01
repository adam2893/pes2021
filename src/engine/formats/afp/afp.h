// AFP menu package reader: WESYS wrapper, entry container, TXP2 package (NAMP names), TXDT textures,
// movie tag stream and name blob. Format notes: private-reference/ui/afp-format-2026-11-28.md
// (all fields labelled confirmed/probable there). Unknown fields stay raw; nothing here interprets
// tag payloads. Big-endian TXP2 data, little-endian wrapper and container.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace pes::afp {

// Every malformed-input failure in this library is thrown as this type.
struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// 16-byte wrapper (bytes 3..7 "WESYS") + zlib stream. Bytes 0 to 2 are flags and are ignored: FF 10 01 in the game, also 00 01 01 in files of mods.
std::vector<uint8_t> unwrap(const uint8_t* data, size_t size);

struct ContainerEntry {
  std::string name;
  size_t offset = 0, size = 0;  // payload span inside the unwrapped bytes
};
// Entry container (LE): count, table offset, {off,size,name_off} per entry.
std::vector<ContainerEntry> parse_container(const std::vector<uint8_t>& data);

// Ring-buffer LZSS used by TXDT blobs (4096 ring, write position starts 0xFEE, LSB-first flags,
// 1 = literal, 0 = two-byte match with absolute ring position). Output is not length-capped.
std::vector<uint8_t> lzss_decode(const uint8_t* src, size_t n);

// BC1 (8-byte blocks) and BC3 (16-byte blocks: BC4-style alpha, then colour) to RGBA8. The
// files hold the usual blocks with the bytes of every 16-bit word exchanged (BC3: equal to the original's textures on
// the graphics card; BC1 by analogy). Index 3 of a BC1 block with three colours is transparent,
// as on a graphics card: the credits lie on a picture of nothing else, and the original shows the page's background through it. Throws if data is short.
std::vector<uint8_t> bc1_to_rgba(const uint8_t* data, size_t size, uint32_t w, uint32_t h);
std::vector<uint8_t> bc3_to_rgba(const uint8_t* data, size_t size, uint32_t w, uint32_t h);
void exchange_bytes(std::vector<uint8_t>& words);   // of every 16-bit word: from the files' order to the usual one, and back

struct Texture {
  std::string name;
  uint32_t width = 0, height = 0;
  uint32_t format = 0;                // low byte of the TXDT format word: 0x15, 0x16, 0x18, 0x1a
  uint32_t format_word = 0;           // whole word at +0x14
  std::vector<uint8_t> rgba;          // width*height*4
  std::vector<uint8_t> bc3;           // instead of rgba, when asked for: its blocks in the usual byte order
};

struct Plate {                        // section 1 record; field meaning is probable only
  std::string name;
  uint16_t f[5] = {};                 // raw: tex_index, x0, y0, x1, y1 (guess)
};

struct Tag {
  uint32_t id = 0;
  uint32_t size = 0;                  // payload bytes, excludes the 4-byte word and the padding
  size_t offset = 0;                  // payload start inside the package bytes
};

struct Movie {
  std::string name;
  size_t offset = 0, size = 0;        // span inside the package bytes
  uint32_t magic = 0, width = 0, height = 0;   // header words 0x00, 0x10, 0x14 (width/height probable)
  uint32_t tag_begin = 0, tag_end = 0;         // header +0x24 (A) and +0x30 (B), movie-relative
  uint32_t blob_size = 0;                      // header +0x34
  bool scripts_small_first = false;            // the numbers of its scripts have the smallest byte first (byte_order.h)
  std::vector<Tag> tags;                       // top-level tags, [A + u32(A+0x14), B)
};

struct Shape {                        // section 5 record, raw GE2D bytes
  std::string name;
  size_t offset = 0, size = 0;
};

struct TextureRecord {                // section 0 record
  std::string name;
  size_t blob_offset = 0, record_size = 0;  // compressed TXDT blob inside the package bytes
};

class Package {
 public:
  explicit Package(std::vector<uint8_t> txp2);   // throws Error; needs TXP2 magic
  const std::vector<uint8_t>& bytes() const { return bytes_; }
  std::span<const uint8_t> span(size_t off, size_t n) const;   // throws Error if out of range
  std::vector<TextureRecord> texture_records;
  std::vector<Plate> plates;
  std::vector<Movie> movies;
  std::vector<Shape> shapes;
  uint32_t section_count[6] = {};     // descriptor counts, equal to the NAMP counts
  // Throws Error unless the decoded length matches exactly. `keep_bc3`: BC3 pictures stay as they are, a quarter of the size.
  Texture decode_texture(size_t i, bool keep_bc3 = false) const;
  // Plain bytes of the movie's name blob: plain[i] = (blob[i] - i - 0x80) & 0xFF.
  std::vector<uint8_t> name_blob(const Movie& m) const;
 private:
  std::vector<uint8_t> bytes_;
};

// True when off points at the first byte of a non-empty ASCII string in a decoded name blob.
bool is_string_start(const std::vector<uint8_t>& plain, size_t off);

}  // namespace pes::afp
