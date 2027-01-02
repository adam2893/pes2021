#include "material_ways.h"

#include <algorithm>
#include <cstddef>
#include <future>
#include <stdexcept>

#include "own_shader.h"
#include "shader_translation.h"

namespace pes::platform {
namespace {

using gpu::need;
using scene::Layer;
using V = fmdl::Vertex;

// Where a shader finds what it asks of a corner.
SDL_GPUVertexAttribute attribute(const pes::shaders::Input& in) {
  const auto at = [&](SDL_GPUVertexElementFormat format, size_t offset) { return SDL_GPUVertexAttribute{in.place, 0, format, uint32_t(offset)}; };
  if (in.semantic == "POSITION" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(V, at));
  if (in.semantic == "NORMAL" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(V, normal));
  if (in.semantic == "TANGENT" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(V, tangent));
  if (in.semantic == "COLOR" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(V, colour));
  if (in.semantic == "BLENDWEIGHT" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(V, weights));
  if (in.semantic == "BLENDINDICES" && !in.index) return at(SDL_GPU_VERTEXELEMENTFORMAT_USHORT4, offsetof(V, bones));
  if (in.semantic == "TEXCOORD" && in.index < 4) return at(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(V, uv) + in.index * sizeof(V::uv[0]));
  throw std::runtime_error("corners without " + in.semantic + std::to_string(in.index));
}

// What the renderer can hand to a shader of the original: see SceneRenderer::draw_part.
void check(const pes::shaders::Needs& n, bool vertex) {
  for (const uint32_t b : n.slots.constants) if (b > 6 || b == 1 || b == 3 || (!vertex && b > 4)) throw std::runtime_error("constant block " + std::to_string(b));
  if (n.slots.constants.size() > 4) throw std::runtime_error("more than four constant blocks");  // as many as SDL has places
  if (!n.slots.buffers.empty()) throw std::runtime_error("buffers");
  for (size_t i = 0; i < n.slots.textures.size(); ++i) {
    const uint32_t slot = n.slots.textures[i];
    if ((slot > 7 && slot != 9 && slot != 12 && slot != 15) || n.slots.shapes[i] > (vertex ? pes::shaders::Shape::flat : pes::shaders::Shape::cube)) throw std::runtime_error("picture " + std::to_string(slot));
  }
}

}  // namespace

SDL_GPUGraphicsPipeline* material_pipeline(SDL_GPUDevice* device, SDL_GPUShader* corner, SDL_GPUShader* pixel, std::span<const SDL_GPUVertexBufferDescription> buffers,
                                           const std::vector<SDL_GPUVertexAttribute>& attributes, Layer layer, bool both_sides, bool adds) {
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corner;
  info.fragment_shader = pixel;
  info.vertex_input_state = {buffers.data(), uint32_t(buffers.size()), attributes.data(), uint32_t(attributes.size())};
  info.rasterizer_state.enable_depth_clip = true;
  info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;  // as in the original's files
  info.rasterizer_state.cull_mode = both_sides ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
  info.depth_stencil_state.enable_depth_test = true;
  info.depth_stencil_state.enable_depth_write = layer == Layer::solid;
  info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
  SDL_GPUColorTargetDescription targets[5]{};
  for (size_t i = 0; i < 5; ++i) {
    targets[i].format = kFive[i];
    auto& blend = targets[i].blend_state;
    if (layer != Layer::sticker) continue;
    constexpr SDL_GPUColorComponentFlags kRed = SDL_GPU_COLORCOMPONENT_R, kGreen = SDL_GPU_COLORCOMPONENT_G, kBlue = SDL_GPU_COLORCOMPONENT_B;
    blend.enable_blend = blend.enable_color_write_mask = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    blend.dst_color_blendfactor = adds ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.color_write_mask = i > 2 ? 0 : i == 1 ? kRed | kGreen : kRed | kGreen | kBlue;
  }
  if (layer == Layer::clear) {
    targets[0].format = kLight;
    auto& blend = targets[0].blend_state;
    blend.enable_blend = true;
    blend.src_color_blendfactor = blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  }
  info.target_info = {targets, layer == Layer::clear ? 1u : 5u, kDepth, true, 0, 0, 0};
  return need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
}

std::vector<SDL_GPUVertexAttribute> own_attributes() {
  return {attribute({"POSITION", 0, 0}), attribute({"NORMAL", 0, 1}), attribute({"TANGENT", 0, 2}), attribute({"TEXCOORD", 0, 3}), attribute({"BLENDWEIGHT", 0, 4}), attribute({"BLENDINDICES", 0, 5})};
}

std::vector<SDL_GPUVertexAttribute> attributes_of(const pes::shaders::Needs& corner) {
  std::vector<SDL_GPUVertexAttribute> out;
  for (const pes::shaders::Input& in : corner.inputs) if (in.semantic.rfind("SV_", 0) != 0) out.push_back(attribute(in));
  return out;
}

MaterialWays::MaterialWays(SDL_GPUDevice* device) : device_(device) {}
MaterialWays::~MaterialWays() {
  for (auto& [key, way] : ways_) SDL_ReleaseGPUGraphicsPipeline(device_, way.pipeline);
}

MaterialWays::Key MaterialWays::key_of(const scene::Surface& s) {
  const bool adds = s.shading.layer == Layer::sticker && s.material.technique.find("_Wet") != std::string::npos;
  return {s.shading.program, s.shading.layer, s.two_sided, adds};
}

const Way& MaterialWays::of(const scene::Surface& surface) const { return ways_.at(key_of(surface)); }

void MaterialWays::prepare(const std::vector<const scene::Surface*>& surfaces) {
  struct Made { Way way; std::string technique, why; };
  std::map<Key, std::string> missing;
  for (const scene::Surface* s : surfaces) if (const Key key = key_of(*s); !ways_.contains(key)) missing.emplace(key, s->material.technique);
  std::vector<std::pair<Key, std::future<Made>>> work;
  const auto take = [&] {
    for (auto& [key, made] : work) {
      Made m = made.get();
      if (!m.why.empty()) stood_in_.emplace(m.technique, m.why);
      ways_.emplace(key, std::move(m.way));
    }
    work.clear();
  };
  for (const auto& [key, technique] : missing) {
    work.emplace_back(key, std::async(std::launch::async, [this, key = key, technique = technique]() -> Made {
      try { return {make(key), technique, {}}; }
      catch (const std::exception& e) { return {make({nullptr, std::get<1>(key), std::get<2>(key), std::get<3>(key)}), technique, e.what()}; }
    }));
    if (work.size() == 8) take();
  }
  take();
}

Way MaterialWays::make(const Key& key) const {
  const auto& [program, layer, both_sides, adds] = key;
  Way w;
  const auto finish = [&, layer = layer, both_sides = both_sides, adds = adds](SDL_GPUShader* corner, SDL_GPUShader* pixel, const std::vector<SDL_GPUVertexAttribute>& attributes) {
    const std::shared_ptr<SDL_GPUShader> keep[] = {{corner, [&](SDL_GPUShader* s) { SDL_ReleaseGPUShader(device_, s); }}, {pixel, [&](SDL_GPUShader* s) { SDL_ReleaseGPUShader(device_, s); }}};
    w.pipeline = material_pipeline(device_, corner, pixel, {&kCorners, 1}, attributes, layer, both_sides, adds);
  };
  if (!program) {
    w.own = true;
    w.corner_blocks = {2, 5, 6}, w.blocks = {0, 4}, w.slots = {0, 1, 2};
    if (layer == Layer::clear) w.slots = {0};
    w.shapes.assign(w.slots.size(), pes::shaders::Shape::flat);
    w.samplers = w.slots;
    SDL_GPUShader* corner = own_shader(device_, OWN_CODE(v_scene), true, 0, 3);
    SDL_GPUShader* pixel = layer == Layer::clear ? own_shader(device_, OWN_CODE(p_clear), false, 1, 2) : own_shader(device_, OWN_CODE(p_scene), false, 3, 2);
    finish(corner, pixel, own_attributes());
    return w;
  }
  const pes::shaders::Needs of_corner = pes::shaders::needs(program->vertex), of_pixel = pes::shaders::needs(program->pixel);
  check(of_corner, true);
  check(of_pixel, false);
  const OriginalShader corner = original_shader(device_, program->vertex, true), pixel = original_shader(device_, program->pixel, false);
  finish(corner.shader, pixel.shader, attributes_of(of_corner));
  w.corner_blocks = of_corner.slots.constants;
  w.blocks = of_pixel.slots.constants;
  w.slots = of_pixel.slots.textures;
  w.shapes = of_pixel.slots.shapes;
  w.samplers = of_pixel.slots.samplers;
  w.corner_slots = of_corner.slots.textures;
  w.corner_samplers = of_corner.slots.samplers;
  return w;
}

}  // namespace pes::platform
