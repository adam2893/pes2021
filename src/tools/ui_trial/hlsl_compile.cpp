// Stage UI-2, Windows only: compiles HLSL files with the system's own compiler. usage: hlsl_compile <file.hlsl | folder>...   Beside x.hlsl it writes x.dxbc.
// A file is a vertex shader when its name begins with "v" or holds ".vert"; ".50." in the name asks for shader model 5.0 instead of 5.1. Prints how many were compiled and refused.
#include <windows.h>
#include <d3dcompiler.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc, char** argv) {
  namespace fs = std::filesystem;
  std::vector<fs::path> files;
  for (int i = 1; i < argc; ++i) {
    if (!fs::is_directory(argv[i])) { files.emplace_back(argv[i]); continue; }
    for (const auto& e : fs::directory_iterator(argv[i])) if (e.path().extension() == ".hlsl") files.push_back(e.path());
  }
  int good = 0, bad = 0;
  for (const fs::path& p : files) {
    std::ifstream f(p, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(f), {}}, name = p.filename().string();
    ID3DBlob *code = nullptr, *errors = nullptr;
    const bool vertex = name[0] == 'v' || name.find(".vert") != std::string::npos, old = name.find(".50.") != std::string::npos;
    if (SUCCEEDED(D3DCompile(text.data(), text.size(), name.c_str(), nullptr, nullptr, "main", old ? (vertex ? "vs_5_0" : "ps_5_0") : vertex ? "vs_5_1" : "ps_5_1", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors))) {
      ++good;
      std::ofstream(fs::path(p).replace_extension(".dxbc"), std::ios::binary).write(static_cast<const char*>(code->GetBufferPointer()), std::streamsize(code->GetBufferSize()));
      code->Release();
    } else if (++bad <= 8) std::printf("%s: %.300s\n", name.c_str(), errors ? static_cast<const char*>(errors->GetBufferPointer()) : "no message");
    if (errors) errors->Release();
  }
  std::printf("compiled %d, refused %d\n", good, bad);
  return bad != 0;
}
