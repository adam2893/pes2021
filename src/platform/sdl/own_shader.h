// Makes a shader of our own from scene_shaders.h, which has each in the languages of both graphics systems.
#pragma once
#include <cstring>

#include "gpu.h"
#include "scene_shaders.h"

namespace pes::platform {

struct OwnCode { const char* metal; const uint32_t* vulkan; size_t vulkan_size; };
#define OWN_CODE(name) ::pes::platform::OwnCode{::pes::platform::shaders::name##_metal, ::pes::platform::shaders::name##_vulkan, sizeof ::pes::platform::shaders::name##_vulkan}

inline SDL_GPUShader* own_shader(SDL_GPUDevice* device, const OwnCode& code, bool vertex, uint32_t samplers, uint32_t uniforms) {
  const bool metal = SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL;
  SDL_GPUShaderCreateInfo info{};
  info.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  info.format = metal ? SDL_GPU_SHADERFORMAT_MSL : SDL_GPU_SHADERFORMAT_SPIRV;
  info.entrypoint = metal ? "main0" : "main";
  info.code = metal ? reinterpret_cast<const Uint8*>(code.metal) : reinterpret_cast<const Uint8*>(code.vulkan);
  info.code_size = metal ? std::strlen(code.metal) : code.vulkan_size;
  info.num_samplers = samplers;
  info.num_uniform_buffers = uniforms;
  return gpu::need(SDL_CreateGPUShader(device, &info), "shader");
}

}  // namespace pes::platform
