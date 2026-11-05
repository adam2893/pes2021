// usage: extract_pesdb <out_dir> <name>... <-- cpk paths on stdin; writes <out>/<cpk>__<name> for every match (local, read-only on the archives)
#include "formats/cpk/cpk.h"
#include <fstream>
#include <iostream>
#include <string>
int main(int argc, char** argv) {
  std::string cpk;
  while (std::getline(std::cin, cpk)) {
    try {
      auto a = pes::cpk::Archive::open(cpk);
      for (const auto& e : a.entries())
        for (int i = 2; i < argc; ++i)
          if (e.path() == std::string("common/etc/pesdb/") + argv[i]) {
            auto b = a.extract(e);
            std::string base = cpk.substr(cpk.find_last_of('/') + 1);
            std::ofstream(std::string(argv[1]) + "/" + base + "__" + argv[i], std::ios::binary).write((const char*)b.data(), b.size());
            std::cout << base << " " << argv[i] << " " << b.size() << "\n";
          }
    } catch (const std::exception& ex) { std::cerr << cpk << ": " << ex.what() << "\n"; }
  }
}
