// Lists every CPK in a dir whose TOC contains a path substring. Local scratch tool.
#include <cstdio>
#include <filesystem>
#include <string>
#include "formats/cpk/cpk.h"
int main(int argc, char** argv) {
  for (auto& f : std::filesystem::directory_iterator(argv[1])) {
    if (f.path().extension() != ".cpk") continue;
    try {
      auto a = pes::cpk::Archive::open(f.path().string());
      for (auto& e : a.entries()) if (e.path().find(argv[2]) != std::string::npos) std::printf("%s\t%s\n", f.path().filename().c_str(), e.path().c_str());
    } catch (std::exception& ex) { std::printf("%s\tERR %s\n", f.path().filename().c_str(), ex.what()); }
  }
}
