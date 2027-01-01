#include "formats/afp/byte_order.h"

#include <algorithm>

#include "formats/afp/afp.h"

namespace pes::afp {
namespace {

struct Exchange {
  std::span<uint8_t> b;

  // Exchanges the numbers from `at` on, whose sizes `fields` names, and returns the place behind them.
  size_t turn(size_t at, const char* fields) {
    for (; *fields; ++fields) {
      const size_t n = size_t(*fields - '0');
      check(at, n);
      std::reverse(b.begin() + long(at), b.begin() + long(at + n));
      at += n;
    }
    return at;
  }
  void table(size_t from, size_t to, const char* row) {   // rows of four bytes
    check(from, to >= from ? to - from : b.size() + 1);
    for (; from + 4 <= to; from += 4) turn(from, row);
  }
  // Labels are pairs (frame, name); a frame is one number: how many tags it has, and in the lower 20 bits the first of them.
  void labels_and_frames(size_t labels, size_t frames, size_t tags) { table(labels, frames, "22"); table(frames, tags, "4"); }
  uint32_t word(size_t at) const {   // of a place that has been turned
    check(at, 4);
    return uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3];
  }
  void check(size_t at, size_t n) const { if (at > b.size() || n > b.size() - at) throw Error("afp: a movie with the smallest byte first is cut short"); }

  void command(size_t at) {   // movie.h, parse_command
    const size_t body = turn(at, "422");
    const uint32_t flags = word(at);
    const auto has = [&](int bit) { return flags >> bit & 1; };
    size_t p = body;
    if (has(1)) p = turn(p, "22");
    if (has(5) && (has(4) || has(6) || has(17))) p = turn(p, "22");   // not in the one layout at hand; its upper half is used by itself
    for (const int bit : {8, 9, 10, 12}) if (has(bit)) p = turn(p, "44");
    for (const int bit : {13, 14}) if (has(bit)) p = turn(p, "4");    // a colour is one number
    for (const int bit : {18, 19}) if (has(bit)) p = turn(p, "22");
  }

  void tags(size_t p, size_t end, int depth) {
    while (p < end) {
      turn(p, "4");
      const uint32_t w = word(p), id = w >> 22;
      const size_t at = p + 4, size = w & 0x3fffff;
      check(at, size);
      if (at + size > end) throw Error("afp: a tag overruns its stream");
      if (id == 0x7f) command(at);
      else if (id == 0x83) turn(at, "422");
      else if (id == 0x80 || id == 0x84) table(at, at + size, "22");
      else if (id == 0x79) {
        if (depth) throw Error("afp: a clip inside a clip");
        turn(at, "22" "4" "22" "44444");
        const size_t inner = 8 + size_t(word(at + 0x1c));
        if (inner > size) throw Error("afp: a clip's tags lie outside it");
        labels_and_frames(at + 8 + word(at + 0x14), at + 8 + word(at + 0x18), at + inner);
        tags(at + inner, at + size, depth + 1);
      }
      p = at + ((size + 3) & ~size_t(3));
    }
  }
};

}  // namespace

void exchange_movie(std::span<uint8_t> movie) {
  Exchange m{movie};
  m.turn(0, "44" "22" "4" "2222" "4444444444");
  const size_t classes = m.word(0x38), scripts = m.word(0x3c), begin = m.word(0x24), end = m.word(0x30);
  m.table(classes, scripts, "22");   // (0, their number), then (clip, name)
  m.turn(begin, "444444");
  const size_t first = begin + size_t(m.word(begin + 0x14));
  m.labels_and_frames(begin + m.word(begin + 0xc), begin + m.word(begin + 0x10), first);
  m.check(0, end);
  m.tags(first, end, 0);
}

}  // namespace pes::afp
