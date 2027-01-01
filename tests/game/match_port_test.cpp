// The match engine's ports (src/tools/me/match_port.cpp) against recorded calls of the original functions: the memory each call got and the
// memory it left behind, compared byte for byte. Recorded in the emulation oracle by src/tools/me/port_check.py.
// usage: match_port_test [calls.bin...]; default every *.bin in $PES_PRIVATE/me/port, port-b, port-c and port-d, skips (77) without one.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../../src/tools/me/match_port.h"

namespace {
class Reader {
 public:
  explicit Reader(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path);
    bytes_.assign(std::istreambuf_iterator<char>(in), {});
    const std::string kind(take(8), 8);
    if (kind != "MEPORT01" && kind != "MEPORT02") throw std::runtime_error("not a file of recorded calls: " + path);
    shares_ = kind == "MEPORT02";
  }
  const char* take(size_t n) {
    if (n > bytes_.size() - at_) throw std::runtime_error("file of recorded calls is truncated");
    at_ += n;
    return bytes_.data() + at_ - n;
  }
  uint32_t number() {
    uint32_t v;
    std::memcpy(&v, take(sizeof v), sizeof v);
    return v;
  }
  // The memory before and after a call. In MEPORT02 equal memory is stored once: the place of the first copy stands for it.
  std::pair<const char*, const char*> memory(size_t size) {
    const auto one = [&]() -> const char* {
      if (!shares_) return take(size);
      const uint32_t first = number();
      if (first == 0) return take(size);
      if (first > at_ || size > at_ - first) throw std::runtime_error("file of recorded calls is damaged");
      return bytes_.data() + first;
    };
    const char* before = one();
    return {before, one()};
  }
  bool done() const { return at_ == bytes_.size(); }

 private:
  bool shares_ = false;
  std::vector<char> bytes_;
  size_t at_ = 0;
};

// Two results that are not a number count as equal: their sign depends on the processor.
bool same(const uint8_t* got, const char* want, size_t size, size_t at) {
  if (got[at] == static_cast<uint8_t>(want[at])) return true;
  at &= ~size_t{3};
  if (at + 4 > size) return false;
  const auto not_a_number = [&](const void* from) {
    uint32_t word;
    std::memcpy(&word, static_cast<const char*>(from) + at, sizeof word);
    return (word & 0x7FFFFFFF) > 0x7F800000;
  };
  return not_a_number(got) && not_a_number(want);
}

struct Count {
  int calls = 0, failed = 0;
};

void replay(const std::string& path, std::map<std::string, Count>& counts) {
  Reader in(path);
  while (!in.done()) {
    const uint32_t length = in.number();
    const std::string name(in.take(length), length);
    std::vector<PortBlock> blocks(in.number());
    std::vector<std::vector<uint8_t>> memory;
    std::vector<const char*> after;
    for (PortBlock& b : blocks) {
      b.size = in.number();
      const auto [first, last] = in.memory(b.size);
      memory.emplace_back(first, first + b.size);
      b.data = memory.back().data();
      after.push_back(last);
    }
    Count& c = counts[name];
    ++c.calls;
    std::string wrong;
    if (const char* error = match_port_call(name.c_str(), blocks.data(), blocks.size())) wrong = error;
    for (size_t i = 0; i < blocks.size() && wrong.empty(); ++i)
      for (size_t at = 0; at < blocks[i].size && wrong.empty(); ++at)
        if (!same(blocks[i].data, after[i], blocks[i].size, at)) wrong = "block " + std::to_string(i) + " offset " + std::to_string(at);
    if (!wrong.empty() && c.failed++ < 3) std::printf("%s call %d: %s\n", name.c_str(), c.calls - 1, wrong.c_str());
  }
}
}  // namespace

int main(int argc, char** argv) try {
  std::vector<std::string> files(argv + 1, argv + argc);
  // port-b, port-c, port-d: slices B, C and D. A file takes the place of an older folder's file of the same name: the same calls, stored again after their layout changed.
  std::map<std::string, std::string> stored;
  if (const char* folder = std::getenv("PES_PRIVATE"); folder && files.empty())
    for (const char* part : {"/me/port", "/me/port-b", "/me/port-c", "/me/port-d"})
      if (std::filesystem::is_directory(std::string(folder) + part))
        for (const auto& f : std::filesystem::directory_iterator(std::string(folder) + part))
          if (f.path().extension() == ".bin") stored[f.path().filename().string()] = f.path().string();
  for (const auto& [name, path] : stored) files.push_back(path);
  if (files.empty()) {
    std::puts("SKIP: no recorded calls ($PES_PRIVATE/me/port*/*.bin)");
    return 77;
  }
  std::map<std::string, Count> counts;
  for (const std::string& f : files) replay(f, counts);
  int failed = 0;
  for (const auto& [name, c] : counts) {
    std::printf("%-24s %6d calls, %d differ\n", name.c_str(), c.calls, c.failed);
    failed += c.failed;
  }
  return failed != 0 || counts.empty();
} catch (const std::exception& e) {
  std::printf("%s\n", e.what());
  return 1;
}
