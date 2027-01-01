#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>

#include "gpu.h"
#include "scene_shaders.h"

namespace pes::platform {
namespace {

using gpu::need;
using scene::Point;

constexpr auto kLight = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
constexpr auto kDepth = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
constexpr auto kSamples = SDL_GPU_SAMPLECOUNT_4;
constexpr auto kPrint = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
constexpr uint32_t kShadow = 2048;
constexpr float kShadowDepth = 60;  // metres towards the sun and away from it
constexpr float kExposure = 0.62f;

struct Code { const char* metal; const uint32_t* vulkan; size_t vulkan_size; };
#define CODE(name) Code{shaders::name##_metal, shaders::name##_vulkan, sizeof shaders::name##_vulkan}

SDL_GPUShader* make_shader(SDL_GPUDevice* device, const Code& code, bool vertex, uint32_t samplers, uint32_t uniforms, uint32_t buffers = 0) {
  const bool metal = SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL;
  SDL_GPUShaderCreateInfo info{};
  info.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  info.format = metal ? SDL_GPU_SHADERFORMAT_MSL : SDL_GPU_SHADERFORMAT_SPIRV;
  info.entrypoint = metal ? "main0" : "main";
  info.code = metal ? reinterpret_cast<const Uint8*>(code.metal) : reinterpret_cast<const Uint8*>(code.vulkan);
  info.code_size = metal ? std::strlen(code.metal) : code.vulkan_size;
  info.num_samplers = samplers;
  info.num_uniform_buffers = uniforms;
  info.num_storage_buffers = buffers;
  return need(SDL_CreateGPUShader(device, &info), "shader");
}

using Row = std::array<float, 4>;
using Matrix = std::array<Row, 4>;
Point minus(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point cross(const Point& a, const Point& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Point unit(const Point& a) { const float l = std::sqrt(dot(a, a)); return {a.x / l, a.y / l, a.z / l}; }
Row row(const Point& axis, const Point& from, float scale = 1) { return {axis.x * scale, axis.y * scale, axis.z * scale, -dot(axis, from) * scale}; }

Matrix seen_by(const scene::Camera& c, float shape) {
  const Point back = unit(minus(c.eye, c.target)), right = unit(cross({0, 1, 0}, back)), up = cross(back, right);
  const float scale = 1 / std::tan(c.angle * 0.00872664626f), depth = c.farthest / (c.nearest - c.farthest);
  Matrix m{row(right, c.eye, scale / shape), row(up, c.eye, scale), row(back, c.eye, depth), row(back, c.eye, -1)};
  m[2][3] += depth * c.nearest;
  return m;
}
Matrix seen_by_sun(const scene::Scene& s) {
  const Point sun = unit(s.light.to_sun), right = unit(cross(std::abs(sun.z) < 0.9f ? Point{0, 0, 1} : Point{0, 1, 0}, sun)), up = cross(sun, right);
  // The middle moves in whole points of the shadow picture, so that edges do not crawl.
  const float point = 2 * s.shadow_reach / kShadow;
  Matrix m{row(right, {}, 1 / s.shadow_reach), row(up, {}, 1 / s.shadow_reach), row(sun, s.shadow_middle, -0.5f / kShadowDepth), {0, 0, 0, 1}};
  m[0][3] = -std::round(dot(right, s.shadow_middle) / point) * point / s.shadow_reach;
  m[1][3] = -std::round(dot(up, s.shadow_middle) / point) * point / s.shadow_reach;
  m[2][3] += 0.5f;
  return m;
}

SDL_GPUTextureFormat format_of(const ftex::Texture& t, bool colours) {
  switch (t.format) {
    case ftex::PixelFormat::BGRA8: return colours ? SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB : SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case ftex::PixelFormat::R8: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case ftex::PixelFormat::BC1: return colours ? SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB : SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case ftex::PixelFormat::BC2: return colours ? SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB : SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
    case ftex::PixelFormat::BC3: return colours ? SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB : SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    case ftex::PixelFormat::BC4: return SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM;
    case ftex::PixelFormat::BC5: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case ftex::PixelFormat::BC7: return colours ? SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB : SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    default: throw std::runtime_error("a model's picture has a format that is not drawn yet: " + std::to_string(t.raw_format));
  }
}

SDL_GPUTexture* make_texture(SDL_GPUDevice* device, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, uint32_t width, uint32_t height, uint32_t levels = 1,
                             SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1) {
  SDL_GPUTextureCreateInfo info{};
  info.format = format;
  info.usage = usage;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = 1;
  info.num_levels = levels;
  info.sample_count = samples;
  return need(SDL_CreateGPUTexture(device, &info), "texture");
}

SDL_GPUTransferBuffer* carry(SDL_GPUDevice* device, const void* data, size_t size) {
  const SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(size), 0};
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device, &info), "upload buffer");
  std::memcpy(need(SDL_MapGPUTransferBuffer(device, buffer, false), "upload buffer"), data, size);
  SDL_UnmapGPUTransferBuffer(device, buffer);
  return buffer;
}

}  // namespace

bool SceneRenderer::Before::operator()(const PictureKey& a, const PictureKey& b) const {
  if (a.first.owner_before(b.first)) return true;
  return !b.first.owner_before(a.first) && a.second < b.second;
}

SceneRenderer::SceneRenderer(SDL_GPUDevice* device, SDL_GPUTextureFormat format) : device_(device) {
  SDL_GPUShader *corner = make_shader(device, CODE(v_scene), true, 0, 2, 1), *pixel = make_shader(device, CODE(p_scene), false, 6, 2);
  SDL_GPUShader *shade_corner = make_shader(device, CODE(v_shade), true, 0, 2, 1), *shade_pixel = make_shader(device, CODE(p_shade), false, 1, 1);
  SDL_GPUShader *whole = make_shader(device, CODE(v_full), true, 0, 0), *last = make_shader(device, CODE(p_final), false, 1, 1);

  using V = fmdl::Vertex;
  const SDL_GPUVertexBufferDescription buffer{0, sizeof(V), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
  const SDL_GPUVertexAttribute attributes[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(V, at)},      {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(V, normal)},
                                               {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(V, tangent)}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(V, uv)},
                                               {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(V, weights)}, {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT4, offsetof(V, bones)}};
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corner;
  info.fragment_shader = pixel;
  info.vertex_input_state = {&buffer, 1, attributes, 6};
  info.rasterizer_state.enable_depth_clip = true;
  info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;  // as in the original's files
  info.depth_stencil_state.enable_depth_test = true;
  info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
  SDL_GPUColorTargetDescription target{};
  target.format = kLight;
  info.target_info = {&target, 1, kDepth, true, 0, 0, 0};
  info.multisample_state.sample_count = kSamples;
  for (const Way w : {one_side, both_sides, over}) {
    info.rasterizer_state.cull_mode = w == one_side ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    info.multisample_state.enable_alpha_to_coverage = w == both_sides;  // soft edges of what is cut out
    info.depth_stencil_state.enable_depth_write = w != over;
    info.rasterizer_state.enable_depth_bias = w == over;
    info.rasterizer_state.depth_bias_constant_factor = -2;
    info.rasterizer_state.depth_bias_slope_factor = -2;
    auto& blend = target.blend_state;
    blend.enable_blend = w == over;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    ways_[w] = need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
  }
  info.vertex_shader = shade_corner;
  info.fragment_shader = shade_pixel;
  info.rasterizer_state = {};
  info.rasterizer_state.enable_depth_bias = true;
  info.rasterizer_state.depth_bias_slope_factor = 1.5f;
  info.depth_stencil_state.enable_depth_write = true;
  info.multisample_state = {};
  info.target_info.num_color_targets = 0;
  shade_ = need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
  SDL_GPUGraphicsPipelineCreateInfo show{};
  target = {};
  target.format = format;
  show.vertex_shader = whole;
  show.fragment_shader = last;
  show.target_info.color_target_descriptions = &target;
  show.target_info.num_color_targets = 1;
  final_ = need(SDL_CreateGPUGraphicsPipeline(device, &show), "drawing state");
  // Prints: transparent white, and each piece laid over it.
  SDL_GPUShader *piece_corner = make_shader(device, CODE(v_stamp), true, 0, 1), *piece = make_shader(device, CODE(p_stamp), false, 1, 0);
  target = {};
  target.format = kPrint;
  target.blend_state.enable_blend = true;
  target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
  target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
  target.blend_state.dst_color_blendfactor = target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  show.vertex_shader = piece_corner;
  show.fragment_shader = piece;
  show.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
  stamp_ = need(SDL_CreateGPUGraphicsPipeline(device, &show), "drawing state");
  for (SDL_GPUShader* s : {corner, pixel, shade_corner, shade_pixel, whole, last, piece_corner, piece}) SDL_ReleaseGPUShader(device, s);

  SDL_GPUSamplerCreateInfo smooth{};
  smooth.min_filter = smooth.mag_filter = SDL_GPU_FILTER_LINEAR;
  smooth.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
  smooth.max_lod = 1000;
  smooth.enable_anisotropy = true;
  smooth.max_anisotropy = 8;
  round_ = need(SDL_CreateGPUSampler(device, &smooth), "sampler");
  smooth.enable_anisotropy = false;
  smooth.address_mode_u = smooth.address_mode_v = smooth.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  clamped_ = need(SDL_CreateGPUSampler(device, &smooth), "sampler");
  smooth.enable_compare = true;
  smooth.compare_op = SDL_GPU_COMPAREOP_LESS;
  nearer_ = need(SDL_CreateGPUSampler(device, &smooth), "sampler");
  shadow_ = make_texture(device, kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, kShadow, kShadow);

  ftex::Texture white;
  white.format = ftex::PixelFormat::BGRA8;
  white.width = white.height = 1;
  white.mips = {{255, 255, 255, 255}};
  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  white_ = upload(pass, white, false).texture;
  SDL_EndGPUCopyPass(pass);
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("upload");
}

SceneRenderer::~SceneRenderer() {  // a constructor that throws ends the program: what it had made goes with the device
  for (auto& [key, t] : pictures_) SDL_ReleaseGPUTexture(device_, t.texture);
  for (auto& [key, t] : markings_) SDL_ReleaseGPUTexture(device_, t.texture);
  for (auto& [key, m] : meshes_) SDL_ReleaseGPUBuffer(device_, m.vertices), SDL_ReleaseGPUBuffer(device_, m.indices);
  for (SDL_GPUGraphicsPipeline* p : {ways_[0], ways_[1], ways_[2], shade_, final_, stamp_}) SDL_ReleaseGPUGraphicsPipeline(device_, p);
  for (SDL_GPUTexture* t : {shadow_, white_, samples_, depth_, light_}) SDL_ReleaseGPUTexture(device_, t);
  for (SDL_GPUSampler* s : {round_, clamped_, nearer_}) SDL_ReleaseGPUSampler(device_, s);
  SDL_ReleaseGPUBuffer(device_, bones_);
  SDL_ReleaseGPUTransferBuffer(device_, bones_upload_);
}

SDL_GPUBuffer* SceneRenderer::upload(SDL_GPUCopyPass* pass, const void* data, size_t size, SDL_GPUBufferUsageFlags usage) {
  const SDL_GPUBufferCreateInfo info{usage, uint32_t(size), 0};
  SDL_GPUBuffer* made = need(SDL_CreateGPUBuffer(device_, &info), "model");
  SDL_GPUTransferBuffer* buffer = carry(device_, data, size);
  const SDL_GPUTransferBufferLocation from{buffer, 0};
  const SDL_GPUBufferRegion to{made, 0, uint32_t(size)};
  SDL_UploadToGPUBuffer(pass, &from, &to, false);
  SDL_ReleaseGPUTransferBuffer(device_, buffer);
  return made;
}

SceneRenderer::Texture SceneRenderer::upload(SDL_GPUCopyPass* pass, const ftex::Texture& picture, bool colours) {
  const SDL_GPUTextureFormat format = format_of(picture, colours);
  if (!SDL_GPUTextureSupportsFormat(device_, format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER)) throw std::runtime_error("this graphics card does not take the original's packed pictures");
  Texture made{make_texture(device_, format, SDL_GPU_TEXTUREUSAGE_SAMPLER, picture.width, picture.height, uint32_t(picture.mips.size())), 0};
  for (uint32_t level = 0; level < picture.mips.size(); ++level) {
    const auto& data = picture.mips[level];
    SDL_GPUTransferBuffer* buffer = carry(device_, data.data(), data.size());
    const SDL_GPUTextureTransferInfo from{buffer, 0, 0, 0};
    SDL_GPUTextureRegion to{};
    to.texture = made.texture;
    to.mip_level = level;
    to.w = std::max(1u, picture.width >> level);
    to.h = std::max(1u, picture.height >> level);
    to.d = 1;
    SDL_UploadToGPUTexture(pass, &from, &to, false);
    SDL_ReleaseGPUTransferBuffer(device_, buffer);
    made.bytes += data.size();
  }
  return made;
}

// Makes the picture of what is printed on clothes, with its smaller sizes. The pieces' own pictures are on the card already.
SceneRenderer::Texture SceneRenderer::put_together(SDL_GPUCommandBuffer* commands, const scene::Marking& marking) {
  const uint32_t levels = uint32_t(std::bit_width(std::max(marking.width, marking.height)));
  const Texture made{make_texture(device_, kPrint, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, marking.width, marking.height, levels),
                     size_t(marking.width) * marking.height * 16 / 3};
  SDL_GPUColorTargetInfo target{};
  target.texture = made.texture;
  target.clear_color = {1, 1, 1, 0};
  target.load_op = SDL_GPU_LOADOP_CLEAR;
  target.store_op = SDL_GPU_STOREOP_STORE;
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, &target, 1, nullptr), "drawing");
  SDL_BindGPUGraphicsPipeline(pass, stamp_);
  for (const scene::Stamp& s : marking.stamps) {
    const SDL_GPUTextureSamplerBinding picture{texture_of(s.picture, true), clamped_};
    SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
    SDL_PushGPUVertexUniformData(commands, 0, &s.corners, sizeof s.corners);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
  }
  SDL_EndGPURenderPass(pass);
  SDL_GenerateMipmapsForGPUTexture(commands, made.texture);
  return made;
}

void SceneRenderer::bring(const scene::Scene& scene) {
  for (auto it = pictures_.begin(); it != pictures_.end();) {
    if (!it->first.first.expired()) { ++it; continue; }
    SDL_ReleaseGPUTexture(device_, it->second.texture);
    bytes_ -= it->second.bytes;
    it = pictures_.erase(it);
  }
  for (auto it = markings_.begin(); it != markings_.end();) {
    if (!it->first.expired()) { ++it; continue; }
    SDL_ReleaseGPUTexture(device_, it->second.texture);
    bytes_ -= it->second.bytes;
    it = markings_.erase(it);
  }
  for (auto it = meshes_.begin(); it != meshes_.end();) {
    if (!it->first.expired()) { ++it; continue; }
    SDL_ReleaseGPUBuffer(device_, it->second.vertices);
    SDL_ReleaseGPUBuffer(device_, it->second.indices);
    bytes_ -= it->second.bytes;
    it = meshes_.erase(it);
  }
  SDL_GPUCommandBuffer* commands = nullptr;
  SDL_GPUCopyPass* pass = nullptr;
  std::vector<std::shared_ptr<const scene::Marking>> printed;
  for (const scene::Instance& one : scene.instances) {
    if (one.model->indices.empty() || meshes_.contains(one.model)) continue;  // its pictures came with it
    if (!pass) commands = need(SDL_AcquireGPUCommandBuffer(device_), "commands"), pass = SDL_BeginGPUCopyPass(commands);
    const auto& m = *one.model;
    const size_t vertices = m.vertices.size() * sizeof m.vertices[0], indices = m.indices.size() * sizeof m.indices[0];
    meshes_[one.model] = {upload(pass, m.vertices.data(), vertices, SDL_GPU_BUFFERUSAGE_VERTEX), upload(pass, m.indices.data(), indices, SDL_GPU_BUFFERUSAGE_INDEX), vertices + indices};
    bytes_ += vertices + indices;
    const auto picture = [&](const scene::Picture& one, bool colours) {
      if (!one || pictures_.contains({one, colours})) return;
      const Texture t = upload(pass, *one, colours);
      pictures_.emplace(PictureKey{one, colours}, t);
      bytes_ += t.bytes;
    };
    for (const scene::Part& p : m.parts) {
      const scene::Surface& s = p.surface;
      picture(s.base, true), picture(s.normal, false), picture(s.gloss, false), picture(s.grain, false);
      if (!s.marking || markings_.contains(s.marking)) continue;
      for (const scene::Stamp& piece : s.marking->stamps) picture(piece.picture, true);
      markings_.emplace(s.marking, Texture{});
      printed.push_back(s.marking);
    }
  }
  if (!pass) return;
  SDL_EndGPUCopyPass(pass);
  for (const auto& one : printed) bytes_ += (markings_[one] = put_together(commands, *one)).bytes;
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("upload");
}

void SceneRenderer::bring_bones(SDL_GPUCommandBuffer* commands, const scene::Scene& scene) {
  size_t count = 0;
  for (const auto& one : scene.instances) {
    if (one.bones.size() != one.model->bones) throw std::runtime_error("a model with another number of bones than its skeleton");
    count += one.bones.size();
  }
  const uint32_t size = uint32_t(std::max<size_t>(count, 1) * sizeof(scene::Affine));
  if (size > bone_room_) {
    SDL_ReleaseGPUBuffer(device_, bones_);
    SDL_ReleaseGPUTransferBuffer(device_, bones_upload_);
    bone_room_ = size + size / 2;
    const SDL_GPUBufferCreateInfo buffer{SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, bone_room_, 0};
    const SDL_GPUTransferBufferCreateInfo from{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bone_room_, 0};
    bones_ = need(SDL_CreateGPUBuffer(device_, &buffer), "bones");
    bones_upload_ = need(SDL_CreateGPUTransferBuffer(device_, &from), "bones");
  }
  auto* to = static_cast<scene::Affine*>(need(SDL_MapGPUTransferBuffer(device_, bones_upload_, true), "bones"));
  for (const auto& one : scene.instances) to = std::copy(one.bones.begin(), one.bones.end(), to);
  SDL_UnmapGPUTransferBuffer(device_, bones_upload_);
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  const SDL_GPUTransferBufferLocation from{bones_upload_, 0};
  const SDL_GPUBufferRegion into{bones_, 0, size};
  SDL_UploadToGPUBuffer(pass, &from, &into, true);
  SDL_EndGPUCopyPass(pass);
}

void SceneRenderer::match_size(uint32_t width, uint32_t height) {
  if (width == width_ && height == height_) return;
  for (SDL_GPUTexture* t : {samples_, depth_, light_}) SDL_ReleaseGPUTexture(device_, t);
  samples_ = make_texture(device_, kLight, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, width, height, 1, kSamples);
  depth_ = make_texture(device_, kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width, height, 1, kSamples);
  light_ = make_texture(device_, kLight, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  width_ = width;
  height_ = height;
}

SDL_GPUTexture* SceneRenderer::texture_of(const scene::Picture& picture, bool colours) const {
  return picture ? pictures_.find({picture, colours})->second.texture : white_;
}

void SceneRenderer::draw_parts(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const scene::Scene& scene, bool shadows, bool laid_over) {
  uint32_t first = 0;  // row of the instance's first bone
  SDL_BindGPUVertexStorageBuffers(pass, 0, &bones_, 1);
  for (const scene::Instance& one : scene.instances) {
    const uint32_t which[4] = {std::exchange(first, first + uint32_t(one.bones.size()) * 3)};
    const scene::Model& m = *one.model;
    if (m.indices.empty()) continue;
    SDL_PushGPUVertexUniformData(commands, 1, which, sizeof which);
    const Mesh& mesh = meshes_.find(one.model)->second;
    const SDL_GPUBufferBinding vertices{mesh.vertices, 0}, indices{mesh.indices, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
    SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    for (const scene::Part& p : m.parts) {
      const scene::Surface& s = p.surface;
      if (shadows ? !s.casts : !s.seen || s.blended != laid_over) continue;
      if (shadows) {
        const SDL_GPUTextureSamplerBinding picture{texture_of(s.base, true), round_};
        SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
        const float cut[4] = {s.cut_out ? 1.0f : 0.0f};
        SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
      } else {
        SDL_BindGPUGraphicsPipeline(pass, ways_[s.blended ? over : s.two_sided || s.cut_out ? both_sides : one_side]);
        const SDL_GPUTextureSamplerBinding pictures[] = {
            {texture_of(s.base, true), round_}, {texture_of(s.normal, false), round_}, {texture_of(s.gloss, false), round_}, {texture_of(s.grain, false), round_}, {shadow_, nearer_},
            {s.marking ? markings_.find(s.marking)->second.texture : white_, clamped_}};
        SDL_BindGPUFragmentSamplers(pass, 0, pictures, 6);
        // A normal map has its two parts in red and green (BC5) or, in the other formats, in opacity and green.
        const float packed = !s.normal ? 0 : s.normal->format == ftex::PixelFormat::BC5 ? 1 : 2;
        float material[24] = {s.repeat[0], s.repeat[1], float(s.kind), s.blended ? 2.0f : s.cut_out ? 1.0f : 0.0f, packed, s.gloss ? 1.0f : 0.0f, s.grain ? 1.0f : 0.0f, 0};
        if (const scene::Marking* m = s.marking.get()) {
          material[7] = m->shirt ? 1 : 2;
          for (size_t i = 0; i < 4; ++i) material[8 + i] = m->back[i], material[12 + i] = m->name[i], material[16 + i] = m->chest[i];
        }
        std::copy(s.tint.begin(), s.tint.end(), material + 20);
        SDL_PushGPUFragmentUniformData(commands, 1, material, sizeof material);
      }
      SDL_DrawGPUIndexedPrimitives(pass, p.count, 1, p.first, 0, 0);
    }
  }
}

void SceneRenderer::draw(SDL_GPUCommandBuffer* commands, const scene::Scene& scene, SDL_GPUTexture* target, uint32_t width, uint32_t height) {
  bring(scene);
  bring_bones(commands, scene);
  match_size(width, height);
  const std::array<Matrix, 2> seen{seen_by(scene.camera, float(width) / float(height)), seen_by_sun(scene)};
  SDL_PushGPUVertexUniformData(commands, 0, &seen, sizeof seen);

  SDL_GPUDepthStencilTargetInfo depth{};
  depth.texture = shadow_;
  depth.clear_depth = 1;
  depth.load_op = SDL_GPU_LOADOP_CLEAR;
  depth.store_op = SDL_GPU_STOREOP_STORE;
  depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
  depth.cycle = true;
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, nullptr, 0, &depth), "drawing");
  SDL_BindGPUGraphicsPipeline(pass, shade_);
  draw_parts(commands, pass, scene, true, false);
  SDL_EndGPURenderPass(pass);

  const scene::Light& l = scene.light;
  const Point sun = unit(l.to_sun);
  const float frame[20] = {scene.camera.eye.x, scene.camera.eye.y, scene.camera.eye.z, 1.0f / kShadow, sun.x, sun.y, sun.z, 0, l.sun[0], l.sun[1], l.sun[2], 0,
                           l.sky[0], l.sky[1], l.sky[2], 0, l.ground[0], l.ground[1], l.ground[2], 0};
  SDL_PushGPUFragmentUniformData(commands, 0, frame, sizeof frame);
  SDL_GPUColorTargetInfo colour{};
  colour.texture = samples_;
  colour.clear_color = {l.sky[0] * 0.5f, l.sky[1] * 0.5f, l.sky[2] * 0.5f, 1};
  colour.load_op = SDL_GPU_LOADOP_CLEAR;
  colour.store_op = SDL_GPU_STOREOP_RESOLVE;
  colour.resolve_texture = light_;
  colour.cycle = colour.cycle_resolve_texture = true;
  depth.texture = depth_;
  depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
  pass = need(SDL_BeginGPURenderPass(commands, &colour, 1, &depth), "drawing");
  draw_parts(commands, pass, scene, false, false);
  draw_parts(commands, pass, scene, false, true);
  SDL_EndGPURenderPass(pass);

  colour = {};
  colour.texture = target;
  colour.load_op = SDL_GPU_LOADOP_DONT_CARE;
  colour.store_op = SDL_GPU_STOREOP_STORE;
  pass = need(SDL_BeginGPURenderPass(commands, &colour, 1, nullptr), "drawing");
  SDL_BindGPUGraphicsPipeline(pass, final_);
  const SDL_GPUTextureSamplerBinding light{light_, clamped_};
  SDL_BindGPUFragmentSamplers(pass, 0, &light, 1);
  const float rule[4] = {kExposure};
  SDL_PushGPUFragmentUniformData(commands, 0, rule, sizeof rule);
  SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
  SDL_EndGPURenderPass(pass);
}

std::array<float, 3> on_screen(const scene::Camera& camera, float shape, const scene::Point& place) {
  const Matrix m = seen_by(camera, shape);
  const auto along = [&](size_t n) { return dot({m[n][0], m[n][1], m[n][2]}, place) + m[n][3]; };
  const float far = along(3);
  return {0.5f + along(0) / far / 2, 0.5f - along(1) / far / 2, far};
}

std::vector<uint8_t> scene_picture(SDL_GPUDevice* device, const scene::Scene& scene, uint32_t width, uint32_t height) {
  SceneRenderer renderer(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
  return gpu::picture_of(device, width, height, [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target) { renderer.draw(commands, scene, target, width, height); });
}

}  // namespace pes::platform
