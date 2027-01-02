// Compares the ports of the Windows maths functions (src/engine/math/crt_math.h) and of the game's own (angle.h) with the original code. Research tool; build and use:
// src/tools/me/crt_check.sh. The x86-64 build runs the original functions from a saved image of ucrtbase.dll or of the game's ordinary code and
// constants (never part of the repository); either build runs the port.
//   crt_check fp <orig|port> <function> [image]           256 fingerprints, one per 2^24 consecutive inputs (all 2^32 inputs)
//   crt_check block <orig|port> <function> <n> [image]    the 2^24 results of block n, raw, to standard output
//   crt_check pairs <orig|port> <function> <millions> <seed> [image]    fingerprints of random and special argument pairs
//   crt_check slice <orig|port> <function> <1|2> <bits> [image]    argument 1 or 2 fixed at the value with these hexadecimal bits, the other
//                                                         takes all 2^32 values; 256 fingerprints
//   crt_check verify <file> [all]                         compares the port with stored fingerprints of the original (tests/game/crt_math.txt):
//                                                         a fixed part in a few seconds, or everything
//   crt_check list <orig|port> <function> [image]         reads pairs of 32-bit words from standard input, writes results
#ifdef __x86_64__
#include <sys/mman.h>
#endif

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "math/angle.h"
#include "math/crt_math.h"

namespace {
using Unary = float (*)(float);
using Binary = float (*)(float, float);
struct Function {
  const char* name;
  uint32_t at;  // offset in the image
  Unary unary;
  Binary binary;
  bool game = false;  // from the game's image, not the library's; NaN results count as equal whatever their bits
};
using namespace pes::math;
constexpr Function kFunctions[] = {
    {"sinf", 0x2fb30, crt_sin, nullptr},   {"cosf", 0x2a0d0, crt_cos, nullptr},     {"tanf", 0x30e10, crt_tan, nullptr},
    {"asinf", 0x31c20, crt_asin, nullptr}, {"acosf", 0x31750, crt_acos, nullptr},   {"atanf", 0x32b20, crt_atan, nullptr},
    {"expf", 0x2a9e0, crt_exp, nullptr},   {"logf", 0x2bfd0, crt_log, nullptr},     {"sqrtf", 0x34ce0, crt_sqrt, nullptr},
    {"floorf", 0x337c0, [](float x) { return std::floor(x); }, nullptr},            {"ceilf", 0x32e10, [](float x) { return std::ceil(x); }, nullptr},
    {"atan2f", 0x32720, nullptr, crt_atan2}, {"powf", 0x2da80, nullptr, crt_pow},   {"fmodf", 0x381c0, nullptr, crt_fmod},
    {"table_sine", 0xc80, nullptr, table_sine, true},                             {"rough_atan2", 0xd40, nullptr, rough_atan2, true}};

#ifdef __x86_64__
using WinUnary = float(__attribute__((ms_abi)) *)(float);
using WinBinary = float(__attribute__((ms_abi)) *)(float, float);
uint8_t* image = nullptr;
void load(const char* path, bool game) {
  FILE* f = std::fopen(path, "rb");
  const size_t size = game ? 0x1bc5000 : 0x100000;
  void* at = mmap(nullptr, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (!f || at == MAP_FAILED || std::fread(at, 1, size, f) != size) std::exit((std::perror(path), 2));
  std::fclose(f);
  // The error reporter returns its third argument after telling the C runtime; only the return is kept: movd xmm0, r8d; ret
  if (!game) std::memcpy(static_cast<uint8_t*>(at) + 0x33e60, "\x66\x41\x0f\x6e\xc0\xc3", 6);
  image = static_cast<uint8_t*>(at);
}
#endif

struct Runner {
  const Function& f;
  bool original;
  template <class Each>
  void unary(uint32_t first, uint32_t count, Each each) const {
#ifdef __x86_64__
    if (original) {
      const auto g = reinterpret_cast<WinUnary>(image + f.at);
      for (uint32_t i = 0; i < count; ++i) each(std::bit_cast<uint32_t>(g(std::bit_cast<float>(first + i))));
      return;
    }
#endif
    for (uint32_t i = 0; i < count; ++i) each(std::bit_cast<uint32_t>(f.unary(std::bit_cast<float>(first + i))));
  }
  uint32_t one(uint32_t a, uint32_t b) const {
    const uint32_t v = result(std::bit_cast<float>(a), std::bit_cast<float>(b));
    return f.game && (v & 0x7fffffff) > 0x7f800000 ? 0x7fc00000 : v;
  }

 private:
  uint32_t result(float x, float y) const {
#ifdef __x86_64__
    if (original) return std::bit_cast<uint32_t>(f.unary ? reinterpret_cast<WinUnary>(image + f.at)(x) : reinterpret_cast<WinBinary>(image + f.at)(x, y));
#endif
    return std::bit_cast<uint32_t>(f.unary ? f.unary(x) : f.binary(x, y));
  }
};

struct Hash {
  uint64_t h = 0xcbf29ce484222325;
  void add(uint32_t v) { h = (h ^ v) * 0x100000001b3; }
};

constexpr uint32_t kBlock = 1 << 24;
uint64_t unary_block(const Runner& run, int block) {
  Hash h;
  run.unary(static_cast<uint32_t>(block) << 24, kBlock, [&](uint32_t v) { h.add(v); });
  return h.h;
}
uint64_t slice_block(const Runner& run, int fixed, uint32_t value, int block) {
  Hash h;
  const uint32_t first = static_cast<uint32_t>(block) << 24;
  for (uint32_t i = 0; i < kBlock; ++i) h.add(fixed == 1 ? run.one(value, first + i) : run.one(first + i, value));
  return h.h;
}

template <class Work>
std::vector<uint64_t> parallel(int jobs, Work work) {
  std::vector<uint64_t> out(jobs);
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) threads.emplace_back([&, t] { for (int i = t; i < jobs; i += 4) out[i] = work(i); });
  for (auto& t : threads) t.join();
  return out;
}

struct Random {  // splitmix64
  uint64_t s;
  uint64_t next() {
    uint64_t z = (s += 0x9e3779b97f4a7c15);
    z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9, z = (z ^ z >> 27) * 0x94d049bb133111eb;
    return z ^ z >> 31;
  }
};

std::vector<uint32_t> special_values() {
  std::vector<uint32_t> v;
  // 0x3f843800 squared lies halfway between two floats: the last bit of every step of the power function counts.
  for (uint32_t centre : {0x3f843800u, 0x00000000u, 0x00800000u, 0x33800000u, 0x3d800000u, 0x3f000000u, 0x3f700000u, 0x3f800000u, 0x3f880000u, 0x40000000u, 0x40400000u,
                          0x40490fdbu, 0x3fc90fdbu, 0x42b17218u, 0x42ce8ed0u, 0x4b000000u, 0x4b800000u, 0x4f000000u, 0x7f7fffffu, 0x7f800000u, 0x7fc00000u})
    for (int d = -3; d <= 3; ++d)
      for (uint32_t sign : {0u, 0x80000000u}) v.push_back(((centre + d) & 0x7fffffff) | sign);
  return v;
}

// Pairs of a job: every fourth job draws all bit patterns, the others stay in the range the game uses, near 1, or with a whole exponent.
template <class Each>
void random_pairs(uint64_t seed, int job, uint32_t count, Each each) {
  Random r{seed * 1000003 + job};
  const auto real = [&](double low, double high) { return std::bit_cast<uint32_t>(static_cast<float>(low + (high - low) * (r.next() >> 11) * 0x1p-53)); };
  for (uint32_t i = 0; i < count; ++i) {
    const uint64_t n = r.next();
    switch (job & 3) {
      case 0: each(static_cast<uint32_t>(n), static_cast<uint32_t>(n >> 32)); break;
      case 1: { const uint32_t a = real(-120, 120); each(a, real(-120, 120)); break; }
      case 2: { const uint32_t a = real(0, 4); each(a, real(-8, 8)); break; }
      case 3: each(real(-2, 2), std::bit_cast<uint32_t>(static_cast<float>(static_cast<int>(n >> 40 & 63) - 32))); break;
    }
  }
}
uint64_t special_block(const Runner& run) {
  Hash h;
  const auto special = special_values();
  for (uint32_t a : special) for (uint32_t b : special) h.add(run.one(a, b));
  return h.h;
}
uint64_t pair_block(const Runner& run, uint64_t seed, int job) {
  Hash h;
  random_pairs(seed, job, 1000000, [&](uint32_t a, uint32_t b) { h.add(run.one(a, b)); });
  return h.h;
}

const Function* find(const std::string& name) {
  const auto f = std::find_if(std::begin(kFunctions), std::end(kFunctions), [&](const Function& x) { return x.name == name; });
  return f == std::end(kFunctions) ? nullptr : f;
}

// Lines of the file: "fp <function> <256 fingerprints>", "slice <function> <1|2> <bits> <256>", "pairs <function> <seed> <special> <n>".
int verify(const char* path, bool all) {
  // The part checked by default. One argument: zero and denormals, 2^-5 to 128, around 2^23, the largest values with infinity and NaN, both
  // signs. Slices: 0.5 to 8 and 128 to 512, both signs.
  const std::vector<int> whole{0, 61, 62, 63, 64, 65, 66, 75, 127, 191, 194, 203, 255}, slice{63, 64, 67, 191, 195};
  std::ifstream file(path);
  std::string line;
  int lines = 0, bad = 0;
  size_t compared = 0, stored = 0;
  while (std::getline(file, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    std::string kind, name;
    in >> kind >> name;
    const Function* f = find(name);
    int fixed = 0;
    uint32_t value = 0;
    uint64_t seed = 0;
    if (kind == "slice") in >> fixed >> std::hex >> value;
    if (kind == "pairs") in >> seed;
    std::vector<uint64_t> want;
    for (uint64_t h; in >> std::hex >> h;) want.push_back(h);
    const bool pairs = kind == "pairs";
    if (!f || pairs != (seed != 0) || (pairs ? want.size() < 5 : want.size() != 256) || (kind == "fp" ? !f->unary : !f->binary))
      return std::fprintf(stderr, "%s: bad line: %.60s\n", path, line.c_str()), 2;
    std::vector<int> blocks;
    const auto& part = kind == "slice" ? slice : whole;
    for (int i = 0; i < static_cast<int>(want.size()); ++i)
      if (all || (pairs ? i < 5 : std::find(part.begin(), part.end(), i) != part.end())) blocks.push_back(i);
    const Runner run{*f, false};
    const auto got = parallel(static_cast<int>(blocks.size()), [&](int i) {
      const int b = blocks[i];
      return kind == "fp" ? unary_block(run, b) : !pairs ? slice_block(run, fixed, value, b) : b == 0 ? special_block(run) : pair_block(run, seed, b - 1);
    });
    int differ = 0;
    for (size_t i = 0; i < blocks.size(); ++i) differ += got[i] != want[blocks[i]];
    if (differ) std::printf("%.40s: %d of %zu blocks differ\n", line.c_str(), differ, blocks.size());
    ++lines, bad += differ != 0, compared += blocks.size(), stored += want.size();
  }
  std::printf("%d comparisons, %d with differences; %zu of %zu stored blocks checked%s\n", lines, bad, compared, stored, all ? "" : " (partial run)");
  return lines == 0 || bad;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc > 2 && !std::strcmp(argv[1], "verify")) return verify(argv[2], argc > 3 && !std::strcmp(argv[3], "all"));
  if (argc < 4) return std::fprintf(stderr, "usage: see the head of crt_check.cpp\n"), 2;
  const std::string mode = argv[1];
  const bool original = !std::strcmp(argv[2], "orig");
  const Function* f = find(argv[3]);
  if (!f) return std::fprintf(stderr, "unknown function %s\n", argv[3]), 2;
  if (original) {
#ifdef __x86_64__
    load(argv[argc - 1], f->game);
#else
    return std::fprintf(stderr, "the original needs the x86-64 build\n"), 2;
#endif
  }
  const Runner run{*f, original};
  const auto print = [](uint64_t h) { std::printf("%016llx\n", static_cast<unsigned long long>(h)); };
  if (mode == "fp" && f->unary) {
    for (uint64_t h : parallel(256, [&](int i) { return unary_block(run, i); })) print(h);
  } else if (mode == "slice" && f->binary && argc > 5) {
    const int fixed = std::atoi(argv[4]);
    const uint32_t value = static_cast<uint32_t>(std::strtoul(argv[5], nullptr, 16));
    for (uint64_t h : parallel(256, [&](int i) { return slice_block(run, fixed, value, i); })) print(h);
  } else if (mode == "block" && f->unary && argc > 4) {
    std::vector<uint32_t> v;
    v.reserve(kBlock);
    run.unary(static_cast<uint32_t>(std::atoi(argv[4])) << 24, kBlock, [&](uint32_t x) { v.push_back(x); });
    std::fwrite(v.data(), 4, v.size(), stdout);
  } else if (mode == "pairs" && f->binary && argc > 5) {
    print(special_block(run));
    const uint64_t seed = std::strtoull(argv[5], nullptr, 10);
    for (uint64_t h : parallel(std::atoi(argv[4]), [&](int i) { return pair_block(run, seed, i); })) print(h);
  } else if (mode == "list") {
    uint32_t p[2];
    while (std::fread(p, 4, 2, stdin) == 2) { const uint32_t v = run.one(p[0], p[1]); std::fwrite(&v, 4, 1, stdout); }
  } else {
    return std::fprintf(stderr, "usage: see the head of crt_check.cpp\n"), 2;
  }
}
