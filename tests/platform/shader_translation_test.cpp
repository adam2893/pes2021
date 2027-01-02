// Every shader of the game that draws a material, translated here and accepted by the graphics card. Exit 77 without a card.
// Env PES_DATA; argv: part, parts (several run side by side).
#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>

#include "sdl/shader_translation.h"
#include "vfs/vfs.h"

using namespace pes;

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (argc < 3 || !data) return 77;
  if (!SDL_Init(SDL_INIT_VIDEO)) return 77;
  SDL_GPUDevice* device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr);
  if (!device) return 77;
  vfs::Vfs files;
  files.mount_game(data);
  std::map<std::string, shaders::Program> programs;
  for (const std::string& path : files.paths("shaders/dx11/")) if (path.ends_with(".fsop")) shaders::read_programs(files.read(path), programs);
  const auto begin = std::chrono::steady_clock::now();
  const int part = std::atoi(argv[1]), parts = std::atoi(argv[2]);
  std::set<shaders::Code> seen;
  int number = 0, made = 0, failures = 0;
  for (const auto& [name, p] : programs)
    for (const bool vertex : {true, false}) {
      const shaders::Code& code = vertex ? p.vertex : p.pixel;
      if (!seen.insert(code).second || number++ % parts != part) continue;
      const auto needs = shaders::needs(code);
      if (needs.slots.constants.size() > 4) continue;  // SDL has no room for a fifth block; lights only (docs/formats/shaders.md)
      if (!vertex && needs.outputs.empty()) continue;  // writes no colour
      try {
        const auto one = platform::original_shader(device, code, vertex);
        SDL_ReleaseGPUShader(device, one.shader);
        ++made;
      } catch (const std::exception& e) {
        std::printf("FAIL %s %s: %s\n", vertex ? "vertex" : "pixel", name.c_str(), e.what());
        ++failures;
      }
    }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
  std::printf("%d shaders made, %d failed, %.1f ms each\n", made, failures, ms / std::max(made, 1));
  SDL_DestroyGPUDevice(device);
  return failures || !made;
}
