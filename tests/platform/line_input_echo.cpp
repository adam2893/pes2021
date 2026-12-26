// Repeats every line LineInput reads, for line_input_test.py. With an argument: editing switched off.
#include <cstdio>

#include "line_input.h"

int main(int argc, char**) {
  pes::platform::LineInput in(argc < 2, [](const std::string& before, const std::string& word) {
    std::vector<std::string> out;
    for (const char* w : {"clubs", "counter", "fee="}) if (std::string(w).compare(0, word.size(), word) == 0 && (before.empty() || w[0] == 'f')) out.push_back(w);
    return out;
  });
  std::printf("%s\n", in.editing() ? "editing" : "plain");
  while (const auto line = in.read("> ")) std::printf("got [%s]\n", line->c_str());
  std::printf("end\n");
}
