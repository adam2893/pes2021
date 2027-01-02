#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>

#include "own_shader.h"
#include "scene_blocks.h"

namespace pes::platform {
namespace {

using gpu::need;
using scene::Point;

constexpr auto kPrint = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
constexpr uint32_t kShadow = 2048;
constexpr float kShadowDepth = 60;  // metres towards the sun and away from it
constexpr float kExposure = 0.62f;
constexpr SDL_GPUTextureFormat kGlow = SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT;

Point minus(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point cross(const Point& a, const Point& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Point unit(const Point& a) { const float l = std::sqrt(dot(a, a)); return {a.x / l, a.y / l, a.z / l}; }
Row row(const Point& axis, const Point& from, float scale = 1) { return {axis.x * scale, axis.y * scale, axis.z * scale, -dot(axis, from) * scale}; }

// As the original has it: in the space of the camera x is to the left, y up and z ahead; the depth is 1 at the nearest place and 0 at the farthest.
using Eye = SceneRenderer::Eye;
Eye eye_of(const scene::Camera& c, float shape) {
  const Point ahead = unit(minus(c.target, c.eye)), left = unit(cross({0, 1, 0}, ahead)), up = cross(ahead, left);
  const float scale = 1 / std::tan(c.angle * 0.00872664626f), depth = c.nearest / (c.farthest - c.nearest);
  Eye e;
  e.view = {row(left, c.eye), row(up, c.eye), row(ahead, c.eye), Row{0, 0, 0, 1}};
  e.projection = {Row{-scale / shape, 0, 0, 0}, Row{0, scale, 0, 0}, Row{0, 0, -depth, c.farthest * depth}, Row{0, 0, 1, 0}};
  for (size_t i = 0; i < 4; ++i)
    for (size_t k = 0; k < 4; ++k) {
      e.both[i][k] = 0;
      for (size_t n = 0; n < 4; ++n) e.both[i][k] += e.projection[i][n] * e.view[n][k];
    }
  return e;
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

// Every picture goes to the card as it is: what its numbers mean is the shaders' business.
SDL_GPUTextureFormat format_of(const ftex::Texture& t) {
  switch (t.format) {
    case ftex::PixelFormat::BGRA8: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case ftex::PixelFormat::R8: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case ftex::PixelFormat::BC1: return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case ftex::PixelFormat::BC2: return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
    case ftex::PixelFormat::BC3: return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    case ftex::PixelFormat::BC4: return SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM;
    case ftex::PixelFormat::BC5: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case ftex::PixelFormat::BC6H: return SDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT;
    case ftex::PixelFormat::BC7: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    case ftex::PixelFormat::RGBA16F: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case ftex::PixelFormat::RGBA32F: return SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    case ftex::PixelFormat::RGB10A2: return SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;
    case ftex::PixelFormat::RG11B10F: return SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT;
  }
  throw std::runtime_error("a model's picture has a format that is not drawn yet: " + std::to_string(t.raw_format));
}

SDL_GPUTransferBuffer* carry(SDL_GPUDevice* device, const void* data, size_t size) {
  const SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(size), 0};
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device, &info), "upload buffer");
  std::memcpy(need(SDL_MapGPUTransferBuffer(device, buffer, false), "upload buffer"), data, size);
  SDL_UnmapGPUTransferBuffer(device, buffer);
  return buffer;
}

// The pattern by which the original lets through what is half there: each of the numbers 0 to 63 once in 8 x 8 points, spread as evenly as can be.
ftex::Texture pattern() {
  ftex::Texture t;
  t.format = ftex::PixelFormat::BGRA8;
  t.width = t.height = 8;
  t.mips.resize(1);
  for (uint32_t y = 0; y < 8; ++y)
    for (uint32_t x = 0; x < 8; ++x) {
      uint32_t v = 0;
      for (uint32_t k = 0; k < 3; ++k) v = v * 4 + (((x ^ y) >> k & 1) * 2 | (y >> k & 1));
      for (const uint32_t c : {1u, 1u, v * 4 + 2, v * 2 + 1}) t.mips[0].push_back(uint8_t(c));
    }
  return t;
}
ftex::Texture one_point(std::array<uint8_t, 4> bgra, bool cube = false) {
  ftex::Texture t;
  t.format = ftex::PixelFormat::BGRA8;
  t.width = t.height = 1;
  t.cube = cube;
  t.mips.assign(cube ? 6 : 1, {bgra.begin(), bgra.end()});
  return t;
}

// What a shader of ours reads as the numbers of a material.
Numbers own_numbers(const scene::Surface& s) {
  Numbers o{};
  o[0] = {1, 1, 1, 1};
  for (const char* name : {"SelfColor", "TempolaryBaseColor"}) if (const auto* c = s.material.parameter(name)) o[0] = {(*c)[0], (*c)[1], (*c)[2], 1};
  if (s.shading.layer == scene::Layer::clear) o[1] = s.material.technique.find("Constant") != std::string::npos ? Row{1, 1, 1, 0} : Row{1.6f, 1.7f, 1.8f, 0};
  else o[1] = {s.picture("NormalMap_Tex_NRM") ? 1.0f : 0.0f, s.picture("SpecularMap_Tex_LIN") ? 1.0f : 0.0f, 0, 0};
  return o;
}

// The picture that a slot of the shader takes.
struct Wanted { scene::Picture picture; bool marking = false; };
Wanted wanted(const scene::Surface& s, const Way& way, uint32_t slot) {
  if (way.own) return {slot == 0 ? s.base() : slot == 1 ? s.picture("NormalMap_Tex_NRM") : s.picture("SpecularMap_Tex_LIN")};
  if (slot >= s.shading.roles.size()) return {};
  const std::string& role = s.shading.roles[slot];
  if (role == "Marking_Tex_LIN" || role == "Number_Tex_LIN") return {nullptr, s.marking != nullptr};
  return {s.picture(role)};
}
pes::shaders::Shape shape_of(const ftex::Texture& t) { return t.cube ? pes::shaders::Shape::cube : t.layers > 1 ? pes::shaders::Shape::layers : t.depth > 1 ? pes::shaders::Shape::solid : pes::shaders::Shape::flat; }

SDL_GPUGraphicsPipeline* over_all(SDL_GPUDevice* device, const OwnCode& code, uint32_t samplers, SDL_GPUTextureFormat format) {  // one triangle over the whole picture
  SDL_GPUShader *corner = own_shader(device, OWN_CODE(v_full), true, 0, 0), *pixel = own_shader(device, code, false, samplers, 1);
  SDL_GPUColorTargetDescription target{};
  target.format = format;
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corner;
  info.fragment_shader = pixel;
  info.target_info.color_target_descriptions = &target;
  info.target_info.num_color_targets = 1;
  SDL_GPUGraphicsPipeline* made = need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
  SDL_ReleaseGPUShader(device, corner);
  SDL_ReleaseGPUShader(device, pixel);
  return made;
}

}  // namespace

SceneRenderer::SceneRenderer(SDL_GPUDevice* device, SDL_GPUTextureFormat format) : device_(device), ways_(device), format_(format) {
  compose_ = over_all(device, OWN_CODE(p_light), 6, kLight);
  final_ = over_all(device, OWN_CODE(p_final), 1, format);
  for (SDL_GPUGraphicsPipeline** made : {&shade_, &shade_back_}) {  // the second with depths that grow towards the sun, as the original has them
    SDL_GPUShader *corner = own_shader(device, OWN_CODE(v_scene), true, 0, 3), *pixel = own_shader(device, OWN_CODE(p_shade), false, 1, 1);
    const auto attributes = own_attributes();
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = corner;
    info.fragment_shader = pixel;
    info.vertex_input_state = {&kCorners, 1, attributes.data(), uint32_t(attributes.size())};
    info.rasterizer_state.enable_depth_bias = true;
    info.rasterizer_state.depth_bias_slope_factor = made == &shade_ ? 1.5f : -1.5f;
    info.depth_stencil_state.enable_depth_test = info.depth_stencil_state.enable_depth_write = true;
    info.depth_stencil_state.compare_op = made == &shade_ ? SDL_GPU_COMPAREOP_LESS_OR_EQUAL : SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    info.target_info.depth_stencil_format = kDepth;
    info.target_info.has_depth_stencil_target = true;
    *made = need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
    SDL_ReleaseGPUShader(device, corner);
    SDL_ReleaseGPUShader(device, pixel);
  }
  {  // prints: transparent white, and each piece laid over it
    SDL_GPUShader *corner = own_shader(device, OWN_CODE(v_stamp), true, 0, 1), *pixel = own_shader(device, OWN_CODE(p_stamp), false, 1, 0);
    SDL_GPUColorTargetDescription target{};
    target.format = kPrint;
    target.blend_state.enable_blend = true;
    target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    target.blend_state.dst_color_blendfactor = target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = corner;
    info.fragment_shader = pixel;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    stamp_ = need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
    SDL_ReleaseGPUShader(device, corner);
    SDL_ReleaseGPUShader(device, pixel);
  }

  // As the original's: for a material's pictures, and the eight its shaders know by number (8 to 15).
  const auto sampler = [&](SDL_GPUFilter filter, bool repeats, float bias = 0, float ways = 0, bool compares = false) {
    SDL_GPUSamplerCreateInfo how{};
    how.min_filter = how.mag_filter = filter;
    how.mipmap_mode = filter == SDL_GPU_FILTER_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    how.address_mode_u = how.address_mode_v = how.address_mode_w = repeats ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    how.mip_lod_bias = bias;
    how.max_anisotropy = ways;
    how.enable_anisotropy = ways > 0;
    how.enable_compare = compares;
    how.compare_op = SDL_GPU_COMPAREOP_LESS;
    how.max_lod = 1000;
    return need(SDL_CreateGPUSampler(device, &how), "sampler");
  };
  constexpr auto kLinear = SDL_GPU_FILTER_LINEAR, kPoint = SDL_GPU_FILTER_NEAREST;
  fixed_ = {sampler(kPoint, true), sampler(kPoint, false), sampler(kLinear, true), sampler(kLinear, false), sampler(kLinear, true, -0.25f, 4), sampler(kLinear, false, -0.25f, 4), sampler(kLinear, true, -0.25f, 16),
            sampler(kLinear, false, 0, 0, true)};
  points_ = fixed_[0], points_clamped_ = fixed_[1], clamped_ = fixed_[3], round_ = fixed_[4], printed_ = fixed_[5], nearer_ = fixed_[7];
  passes_ = std::make_unique<ScreenPasses>(device, fixed_);
  lamps_ = std::make_unique<LightPasses>(device, *passes_);
  shadow_ = make_texture(device, kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, kShadow, kShadow);

  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  const ftex::Texture none = one_point({0, 0, 0, 0});
  empty_[0] = upload(pass, none, pes::shaders::Shape::flat).texture;
  empty_[1] = upload(pass, none, pes::shaders::Shape::layers).texture;
  empty_[2] = upload(pass, one_point({0, 0, 0, 0}, true), pes::shaders::Shape::cube).texture;
  clear_air_ = upload(pass, one_point({0, 0, 0, 255}), pes::shaders::Shape::flat).texture;
  white_ = upload(pass, one_point({255, 255, 255, 255}), pes::shaders::Shape::flat).texture;
  pattern_ = upload(pass, pattern(), pes::shaders::Shape::flat).texture;
  SDL_EndGPUCopyPass(pass);
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("upload");
}

SceneRenderer::~SceneRenderer() {  // a constructor that throws ends the program: what it had made goes with the device
  for (auto& [key, t] : pictures_) SDL_ReleaseGPUTexture(device_, t.texture);
  for (auto& [key, t] : markings_) SDL_ReleaseGPUTexture(device_, t.texture);
  for (auto& [key, m] : meshes_) SDL_ReleaseGPUBuffer(device_, m.vertices), SDL_ReleaseGPUBuffer(device_, m.indices);
  for (SDL_GPUGraphicsPipeline* p : {compose_, shade_, shade_back_, final_, stamp_}) SDL_ReleaseGPUGraphicsPipeline(device_, p);
  for (SDL_GPUTexture* t : {shadow_, empty_[0], empty_[1], empty_[2], clear_air_, white_, pattern_, five_[0], five_[1], five_[2], five_[3], five_[4], depth_, light_, small_, glow_[0], glow_[1], glow_[2]}) SDL_ReleaseGPUTexture(device_, t);
  lamps_.reset();
  passes_.reset();
  for (SDL_GPUSampler* s : fixed_) SDL_ReleaseGPUSampler(device_, s);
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

SceneRenderer::Texture SceneRenderer::upload(SDL_GPUCopyPass* pass, const ftex::Texture& picture, pes::shaders::Shape shape) {
  const SDL_GPUTextureFormat format = format_of(picture);
  const SDL_GPUTextureType type = shape == pes::shaders::Shape::cube ? SDL_GPU_TEXTURETYPE_CUBE : shape == pes::shaders::Shape::layers ? SDL_GPU_TEXTURETYPE_2D_ARRAY
                                  : shape == pes::shaders::Shape::solid ? SDL_GPU_TEXTURETYPE_3D : SDL_GPU_TEXTURETYPE_2D;
  if (!SDL_GPUTextureSupportsFormat(device_, format, type, SDL_GPU_TEXTUREUSAGE_SAMPLER)) throw std::runtime_error("this graphics card does not take the original's packed pictures");
  const uint32_t layers = picture.cube ? 6 : picture.layers, levels = uint32_t(picture.mips.size()) / layers;
  Texture made{make_texture(device_, format, SDL_GPU_TEXTUREUSAGE_SAMPLER, picture.width, picture.height, levels, type, picture.depth > 1 ? picture.depth : layers), 0};
  for (uint32_t i = 0; i < picture.mips.size(); ++i) {
    const auto& data = picture.mips[i];
    SDL_GPUTransferBuffer* buffer = carry(device_, data.data(), data.size());
    const SDL_GPUTextureTransferInfo from{buffer, 0, 0, 0};
    SDL_GPUTextureRegion to{};
    to.texture = made.texture;
    to.mip_level = i % levels;
    to.layer = i / levels;
    to.w = std::max(1u, picture.width >> to.mip_level);
    to.h = std::max(1u, picture.height >> to.mip_level);
    to.d = std::max(1u, picture.depth >> to.mip_level);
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
    const SDL_GPUTextureSamplerBinding picture{pictures_.at(s.picture).texture, clamped_};
    SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
    SDL_PushGPUVertexUniformData(commands, 0, &s.corners, sizeof s.corners);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
  }
  SDL_EndGPURenderPass(pass);
  SDL_GenerateMipmapsForGPUTexture(commands, made.texture);
  return made;
}

void SceneRenderer::bring(const scene::Scene& scene) {
  const auto forget = [&](auto& kept, auto&& release) {
    for (auto it = kept.begin(); it != kept.end();) {
      if (!it->first.expired()) { ++it; continue; }
      release(it->second);
      bytes_ -= it->second.bytes;
      it = kept.erase(it);
    }
  };
  forget(pictures_, [&](const Texture& t) { SDL_ReleaseGPUTexture(device_, t.texture); });
  forget(markings_, [&](const Texture& t) { SDL_ReleaseGPUTexture(device_, t.texture); });
  forget(meshes_, [&](const Mesh& m) { SDL_ReleaseGPUBuffer(device_, m.vertices), SDL_ReleaseGPUBuffer(device_, m.indices); });

  std::vector<const scene::Model*> fresh;
  std::vector<const scene::Surface*> surfaces;
  for (const scene::Instance& one : scene.instances) {
    if (one.bones.size() != one.model->bones) throw std::runtime_error("a model with another number of bones than its skeleton");
    if (one.model->indices.empty() || meshes_.contains(one.model)) continue;  // its pictures came with it
    meshes_[one.model] = {};
    fresh.push_back(one.model.get());
    for (const scene::Part& p : one.model->parts) if (p.surface.seen) surfaces.push_back(&p.surface);
  }
  std::vector<scene::Picture> tables;  // of the light
  if (scene.light.finish) tables.push_back(scene.light.finish->colours);
  if (const auto& l = scene.light.lighting) tables.insert(tables.end(), {l->matters, l->flat, l->where, l->there, l->indirect[0], l->indirect[1], l->indirect[2], l->haze, l->on_pitch ? l->on_pitch->share : nullptr});
  std::erase(tables, nullptr);
  if (fresh.empty() && std::ranges::all_of(tables, [&](const scene::Picture& t) { return pictures_.contains(t); })) return;
  ways_.prepare(surfaces);

  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device_), "commands");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  const auto picture = [&](const scene::Picture& one) {
    if (!one || pictures_.contains(one)) return;
    const Texture t = upload(pass, *one, shape_of(*one));
    pictures_.emplace(one, t);
    bytes_ += t.bytes;
  };
  for (const scene::Picture& t : tables) picture(t);
  std::vector<std::shared_ptr<const scene::Marking>> printed;
  for (auto& [key, mesh] : meshes_) {
    const auto model = key.lock();
    if (mesh.vertices || !model) continue;
    const size_t vertices = model->vertices.size() * sizeof model->vertices[0], indices = model->indices.size() * sizeof model->indices[0];
    mesh = {upload(pass, model->vertices.data(), vertices, SDL_GPU_BUFFERUSAGE_VERTEX), upload(pass, model->indices.data(), indices, SDL_GPU_BUFFERUSAGE_INDEX), vertices + indices, {}};
    bytes_ += mesh.bytes;
    for (const scene::Part& p : model->parts) {
      mesh.boxes.push_back(scene::boxes_of(*model, p));
      const scene::Surface& s = p.surface;
      picture(s.base());  // for its shadow
      if (!s.seen) continue;
      const Way& way = ways_.of(s);
      for (const auto* slots : {&way.slots, &way.corner_slots}) for (const uint32_t slot : *slots) picture(wanted(s, way, slot).picture);
      if (!s.marking || markings_.contains(s.marking)) continue;
      for (const scene::Stamp& piece : s.marking->stamps) picture(piece.picture);
      markings_.emplace(s.marking, Texture{});
      printed.push_back(s.marking);
    }
  }
  SDL_EndGPUCopyPass(pass);
  for (const auto& one : printed) bytes_ += (markings_[one] = put_together(commands, *one)).bytes;
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("upload");
}

void SceneRenderer::match_size(uint32_t width, uint32_t height) {
  if (width == width_ && height == height_) return;
  for (size_t i = 0; i < 5; ++i) {
    SDL_ReleaseGPUTexture(device_, five_[i]);
    five_[i] = make_texture(device_, kFive[i], SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  }
  for (SDL_GPUTexture* t : {depth_, light_, small_, glow_[0], glow_[1], glow_[2]}) SDL_ReleaseGPUTexture(device_, t);
  depth_ = make_texture(device_, kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  light_ = make_texture(device_, kLight, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  for (SDL_GPUTexture** t : {&small_, &glow_[0], &glow_[1], &glow_[2]})
    *t = make_texture(device_, kGlow, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, std::max(2u, width / 4), std::max(2u, height / 4));
  width_ = width;
  height_ = height;
}

// The picture for a slot, and how it is read when the shader takes the sampler of the same number: as the original does it.
SceneRenderer::Bound SceneRenderer::bound(const scene::Surface& s, const Way& way, uint32_t slot, pes::shaders::Shape shape) const {
  if (slot == 9) return {white_, clamped_};  // what shades hollows: part of the light (placeholder PH-G2)
  if (slot == 12) return {clear_air_, clamped_};
  if (slot == 15) return {pattern_, points_};
  const Wanted w = wanted(s, way, slot);
  if (w.marking) return {markings_.find(s.marking)->second.texture, printed_};
  if (!w.picture) return {empty_[size_t(shape)], points_clamped_};
  const auto is = shape_of(*w.picture);
  return {is == shape ? pictures_.find(w.picture)->second.texture : empty_[size_t(shape)], is == pes::shaders::Shape::cube ? clamped_ : round_};
}

// The camera and the brightness of a picture, for the shaders.
SceneBlock SceneRenderer::block_of(const scene::Scene& scene, const Eye& eye, const Eye& before) const {
  SceneBlock seen{eye.both, eye.projection, eye.view, {}, before.both, {}, {}, {}, {}, {}, {}, {}, {}};
  seen.eye = {scene.camera.eye.x, scene.camera.eye.y, scene.camera.eye.z, 1};
  seen.lens = {1 / eye.projection[0][0], 1 / eye.projection[1][1], eye.projection[2][3], eye.projection[2][2]};
  seen.size = {float(width_), float(height_), scene.camera.nearest, scene.camera.farthest};
  const float unit = scene.light.lighting ? scene.light.lighting->exposure : scene.light.unit * (scene.light.finish ? kExposure : 1);
  seen.exposure = {unit / 4, 4, unit, 0};
  return seen;
}

// Draws the parts of one layer, or what throws a shadow, as the sun sees it.
void SceneRenderer::draw_parts(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const scene::Scene& scene, const Eye& eye, const Eye& before, scene::Layer layer, Shadows shadows, const LightPasses::PitchLamp* lamp) {
  SceneBlock seen = block_of(scene, eye, before);
  SystemBlock system{};
  system.info = {float(width_ - 1), float(height_ - 1), 0, 0};
  system.size = {float(width_), float(height_), 1 / float(width_), 1 / float(height_)};
  // What lies beside the picture is left out. Nothing is by its distance: the card draws it at the nearest or the farthest place, and shadows come from any height.
  std::array<Row, 4> sides;
  for (size_t i = 0; i < 4; ++i)
    for (size_t k = 0; k < 4; ++k) sides[i][k] = eye.both[3][k] + (i % 2 ? -1 : 1) * eye.both[i / 2][k];
  const Way* last = nullptr;
  for (size_t n = 0; n < scene.instances.size(); ++n) {
    const scene::Instance& one = scene.instances[n];
    const scene::Model& m = *one.model;
    if (m.indices.empty() || (shadows == Shadows::of_still && !one.still) || ((shadows == Shadows::of_moving || lamp) && one.still)) continue;
    const std::vector<scene::Affine>& then = n < before_.size() && before_[n].first.lock() == one.model ? before_[n].second : one.bones;
    const Mesh& mesh = meshes_.find(one.model)->second;
    bool ready = false;
    for (size_t i = 0; i < m.parts.size(); ++i) {
      const scene::Part& p = m.parts[i];
      const scene::Surface& s = p.surface;
      if (shadows != Shadows::none ? !s.casts : !s.seen || s.shading.layer != layer) continue;
      if (!lamp && !scene::may_be_seen(mesh.boxes[i], p, one.bones, sides)) continue;
      const Way* way = shadows != Shadows::none ? nullptr : &ways_.of(s);
      if (way && way != last) SDL_BindGPUGraphicsPipeline(pass, way->pipeline), last = way;
      if (!ready) {
        const SDL_GPUBufferBinding vertices{mesh.vertices, 0}, indices{mesh.indices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
        SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        ready = true;
      }

      const bool bends = !p.bones.empty();
      if (lamp) SDL_BindGPUGraphicsPipeline(pass, bends ? lamp->bends : lamp->stiff);
      std::array<scene::Affine, 2 * scene::kPartBones> bones;
      for (size_t i = 0; i < p.bones.size(); ++i) bones[i] = one.bones[p.bones[i]], bones[scene::kPartBones + i] = then[p.bones[i]];
      ObjectBlock object{};
      const scene::Affine place = bends ? scene::kStill : one.bones[0], before_place = bends ? scene::kStill : then[0];  // bones hold the place on the pitch already
      object.world = whole(place);
      seen.world_before = whole(before_place);
      const scene::Affine view{eye.view[0], eye.view[1], eye.view[2]};
      object.view_world = whole(scene::after(view, place));
      object.weights = {bends ? 4.0f : 0.0f, 0, 0, 1};  // the last: how much of it is there
      if (lamp) std::ranges::copy(lamp->local, object.local);
      system.param[3] = s.cut_out ? 1 : s.faint ? 1 / 255.0f : 0;
      Numbers numbers{};
      if (way && way->own) numbers = own_numbers(s);
      else std::memcpy(numbers.data(), s.shading.numbers.data(), std::min(sizeof numbers, s.shading.numbers.size() * sizeof(float)));
      static const std::vector<uint32_t> kOwnBlocks{2, 5, 6};
      const auto& corner_blocks = way ? way->corner_blocks : kOwnBlocks;
      for (uint32_t i = 0; i < corner_blocks.size(); ++i) {
        if (corner_blocks[i] == 2) SDL_PushGPUVertexUniformData(commands, i, &seen, sizeof seen);
        else if (corner_blocks[i] == 5) SDL_PushGPUVertexUniformData(commands, i, &object, sizeof object);
        else if (corner_blocks[i] == 4) SDL_PushGPUVertexUniformData(commands, i, &numbers, sizeof numbers);
        else if (corner_blocks[i] == 0) SDL_PushGPUVertexUniformData(commands, i, &system, sizeof system);
        else SDL_PushGPUVertexUniformData(commands, i, bones.data(), bends ? sizeof bones : sizeof bones[0]);
      }
      if (lamp) {  // its picture is bound
        SDL_DrawGPUIndexedPrimitives(pass, p.count, 1, p.first, 0, 0);
        continue;
      }
      if (shadows != Shadows::none) {
        const auto base = s.base();
        const SDL_GPUTextureSamplerBinding picture{base ? pictures_.find(base)->second.texture : empty_[0], round_};
        SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
        const float cut[4] = {s.cut_out && base ? 1.0f : 0.0f};
        SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
      } else {
        for (uint32_t i = 0; i < way->blocks.size(); ++i) {
          if (way->blocks[i] == 0) SDL_PushGPUFragmentUniformData(commands, i, &system, sizeof system);
          else if (way->blocks[i] == 2) SDL_PushGPUFragmentUniformData(commands, i, &seen, sizeof seen);
          else SDL_PushGPUFragmentUniformData(commands, i, &numbers, sizeof numbers);
        }
        // SDL hands over pictures and samplers in pairs; the shaders number them apart, so the n-th picture goes with the n-th sampler only by place.
        std::array<SDL_GPUTextureSamplerBinding, 16> pairs;
        const auto pair = [&](const std::vector<uint32_t>& slots, const std::vector<pes::shaders::Shape>& shapes, const std::vector<uint32_t>& samplers) {
          const size_t count = std::max(slots.size(), samplers.size());
          for (size_t i = 0; i < count; ++i) {
            const Bound b = i < slots.size() ? bound(s, *way, slots[i], shapes.empty() ? pes::shaders::Shape::flat : shapes[i]) : Bound{empty_[0], points_clamped_};
            const uint32_t number = i < samplers.size() ? samplers[i] : 8;
            pairs[i] = {b.texture, number < 8 ? bound(s, *way, number, pes::shaders::Shape::flat).sampler : fixed_[number - 8]};
          }
          return uint32_t(count);
        };
        if (const uint32_t count = pair(way->corner_slots, {}, way->corner_samplers)) SDL_BindGPUVertexSamplers(pass, 0, pairs.data(), count);
        if (const uint32_t count = pair(way->slots, way->shapes, way->samplers)) SDL_BindGPUFragmentSamplers(pass, 0, pairs.data(), count);
      }
      SDL_DrawGPUIndexedPrimitives(pass, p.count, 1, p.first, 0, 0);
    }
  }
}

// From light to the screen in the original's way: what is brighter than a mark glows, blurred eight times and each time wider; then its table of colours. Every
// number is as in a captured match (docs/formats/light.md).
void SceneRenderer::finish(SDL_GPUCommandBuffer* commands, const scene::Finish& how, SDL_GPUTexture* target) {
  const float across = float(std::max(2u, width_ / 4)), down = float(std::max(2u, height_ / 4));
  ObjectBlock object{};
  SystemBlock system{};
  const auto pass = [&](const scene::Finish::Program& program, SDL_GPUTexture* from, SDL_GPUTexture* to, SDL_GPUTextureFormat format, bool adds = false) {
    const bool small = to != target;
    const Row size = small ? Row{across, down, 1 / across, 1 / down} : Row{float(width_), float(height_), 1 / float(width_), 1 / float(height_)};
    system.info = {size[0] - 1, size[1] - 1, 0, 0};
    system.size = size;
    SDL_GPUColorTargetInfo one{};
    one.texture = to;
    one.load_op = adds ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
    one.store_op = SDL_GPU_STOREOP_STORE;
    one.cycle = !adds && small;
    SDL_GPURenderPass* drawing = need(SDL_BeginGPURenderPass(commands, &one, 1, nullptr), "drawing");
    const SDL_GPUViewport part{0, 0, small ? size[0] - 1 : size[0], small ? size[1] - 1 : size[1], 0, 1};
    SDL_SetGPUViewport(drawing, &part);
    ScreenPasses::Feed feed;
    feed.pictures[0] = from;
    feed.pictures[6] = pictures_.find(how.colours)->second.texture;
    feed.pictures[7] = glow_[2];
    feed.blocks[0] = std::as_bytes(std::span(&system, 1));
    feed.blocks[5] = std::as_bytes(std::span(&object, 1));
    passes_->draw(commands, drawing, program, {&format, 1}, adds ? ScreenPasses::Mix::adds : ScreenPasses::Mix::replaces, feed);
    SDL_EndGPURenderPass(drawing);
  };
  const auto inside = [](float w, float h) { return std::array{1 - 1.5f / w, 1 - 1.5f / h}; };  // no reading beyond the part that is drawn on
  const auto large = inside(float(width_), float(height_)), less = inside(across, down);
  object.local[2] = {0, 0, large[0], large[1]};
  pass(how.smaller, light_, small_, kGlow);
  object.local[0] = {how.glow_from, 0, 0, 0};
  pass(how.bright, small_, glow_[0], kGlow);
  constexpr int kBlurs = 8;
  for (int i = 0; i < kBlurs; ++i) {
    const float x = (float(i) + 0.5f) / across, y = (float(i) + 0.5f) / down;
    object.local[0] = {-x, x, -y, y};
    object.local[2] = {0, 0, less[0], less[1]};
    object.local[3] = {1 / across, 1 / down, i ? 1 : how.glow, how.glow / kBlurs};
    pass(how.blur, glow_[0], glow_[1], kGlow);
    pass(how.blur, glow_[1], glow_[0], kGlow);
    pass(how.sum, glow_[0], glow_[2], kGlow, i > 0);
  }
  // The first 1: no quarter of the brightness, which the original's later passes undo. Then: how far red and blue of the glow part; contrast and brightness;
  // and white at 300 candela, with the brightest light bent to fit below 400 (in the scale of the table: SMPTE ST 2084).
  object.local[1] = {1, 0.999999f, 1, 0.5f};
  object.local[2] = {large[0], large[1], less[0], less[1]};
  object.local[4] = {1, 1, 0, 0};
  object.local[5] = {300, 0.652578f, 0.647081f, 1.24371f};
  pass(how.curve, light_, target, format_);
}

void SceneRenderer::draw(SDL_GPUCommandBuffer* commands, const scene::Scene& scene, SDL_GPUTexture* target, uint32_t width, uint32_t height) {
  bring(scene);
  // The original's shaders count with one point less each way than the pictures they draw on have: ours are one larger than what is seen.
  const bool same_size = width + 1 == width_ && height + 1 == height_;
  match_size(width + 1, height + 1);
  const SDL_GPUViewport part{0, 0, float(width), float(height), 0, 1};
  const Eye eye = eye_of(scene.camera, float(width) / float(height));
  if (!same_size || before_.empty()) eye_before_ = eye;

  const scene::Lighting* lighting = scene.light.lighting.get();
  const auto seen_from_sun = [&](const scene::Affine& box) { Eye e = eye; e.both = whole(box); return e; };
  Eye sun_eye = eye;
  SDL_GPUDepthStencilTargetInfo depth{};
  depth.load_op = SDL_GPU_LOADOP_CLEAR;
  depth.store_op = SDL_GPU_STOREOP_STORE;
  depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
  depth.cycle = true;
  SDL_GPURenderPass* pass = nullptr;
  if (lighting) {
    const auto throws = [&](Shadows which) {
      return [&, which](SDL_GPURenderPass* to, const scene::Affine& box) {
        const Eye e = seen_from_sun(box);
        SDL_BindGPUGraphicsPipeline(to, shade_back_);
        draw_parts(commands, to, scene, e, e, scene::Layer::solid, which);
      };
    };
    std::vector<std::weak_ptr<const scene::Model>> still;
    for (const scene::Instance& i : scene.instances) if (i.still) still.push_back(i.model);
    const auto same = [](const auto& a, const auto& b) { return !a.owner_before(b) && !b.owner_before(a); };
    if (const std::shared_ptr<const scene::Lighting> before = far_light_.lock(); lighting->sun[0] > 0 && (before != scene.light.lighting || !std::ranges::equal(still, far_of_, same))) {
      lamps_->shade_far(commands, *lighting, throws(Shadows::of_still));
      far_light_ = scene.light.lighting;
      far_of_ = std::move(still);
    }
    if (lighting->sun[0] > 0) lamps_->shade_near(commands, *lighting, scene.camera, float(width) / float(height), throws(Shadows::of_moving));
    if (lighting->on_pitch) {
      const auto& how = *lighting->on_pitch;
      lamps_->shade_pitch(commands, how, part, width_, height_, pictures_.find(how.share)->second.texture,
                          [&](SDL_GPURenderPass* to, const LightPasses::PitchLamp& lamp) { draw_parts(commands, to, scene, eye, eye, scene::Layer::solid, Shadows::on_pitch, &lamp); });
    }
  } else {
    sun_eye.both = seen_by_sun(scene);
    depth.texture = shadow_;
    depth.clear_depth = 1;
    pass = need(SDL_BeginGPURenderPass(commands, nullptr, 0, &depth), "drawing");
    SDL_BindGPUGraphicsPipeline(pass, shade_);
    draw_parts(commands, pass, scene, sun_eye, sun_eye, scene::Layer::solid, Shadows::of_all);
    SDL_EndGPURenderPass(pass);
  }

  SDL_GPUColorTargetInfo five[5]{};
  for (size_t i = 0; i < 5; ++i) {
    five[i].texture = five_[i];
    five[i].load_op = SDL_GPU_LOADOP_CLEAR;
    five[i].store_op = SDL_GPU_STOREOP_STORE;
    five[i].cycle = true;
  }
  depth.texture = depth_;
  depth.clear_depth = 0;
  pass = need(SDL_BeginGPURenderPass(commands, five, 5, &depth), "drawing");
  const SDL_GPUViewport whole{0, 0, float(width_), float(height_), 0, 1};
  SDL_SetGPUViewport(pass, &part);
  draw_parts(commands, pass, scene, eye, eye_before_, scene::Layer::solid);
  draw_parts(commands, pass, scene, eye, eye_before_, scene::Layer::sticker);
  SDL_EndGPURenderPass(pass);

  const scene::Light& l = scene.light;
  SDL_GPUColorTargetInfo one{};
  one.texture = light_;
  one.load_op = SDL_GPU_LOADOP_DONT_CARE;
  one.store_op = SDL_GPU_STOREOP_STORE;
  one.cycle = true;
  if (lighting) {
    const auto find = [&](const scene::Picture& p) { return pictures_.find(p)->second.texture; };
    lamps_->light(commands, *lighting, block_of(scene, eye, eye_before_), part, {five_[0], five_[1], five_[2], five_[4], depth_}, find, white_, light_);
  } else {
    const Point sun = unit(l.to_sun);
    const float k = l.finish ? kExposure : 1;  // the original's light is exposed when it is drawn, not at the end
    const auto colour = [k](const std::array<float, 3>& c, float last = 0) { return Row{c[0] * k, c[1] * k, c[2] * k, last}; };
    const Row frame[] = {eye.view[0], eye.view[1], eye.view[2], {scene.camera.eye.x, scene.camera.eye.y, scene.camera.eye.z, 1.0f / kShadow},
                         {1 / eye.projection[0][0], 1 / eye.projection[1][1], eye.projection[2][3], eye.projection[2][2]},
                         sun_eye.both[0], sun_eye.both[1], sun_eye.both[2], {sun.x, sun.y, sun.z, float(width_) / part.w}, colour(l.sun, float(height_) / part.h), colour(l.sky), colour(l.ground)};
    pass = need(SDL_BeginGPURenderPass(commands, &one, 1, nullptr), "drawing");
    SDL_BindGPUGraphicsPipeline(pass, compose_);
    const SDL_GPUTextureSamplerBinding pictures[] = {{shadow_, nearer_}, {five_[0], points_}, {five_[1], points_}, {five_[2], points_}, {five_[4], points_}, {depth_, points_}};
    SDL_BindGPUFragmentSamplers(pass, 0, pictures, 6);
    SDL_PushGPUFragmentUniformData(commands, 0, frame, sizeof frame);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
  }

  one.load_op = SDL_GPU_LOADOP_LOAD;
  one.cycle = false;
  depth.load_op = SDL_GPU_LOADOP_LOAD;
  depth.cycle = false;
  pass = need(SDL_BeginGPURenderPass(commands, &one, 1, &depth), "drawing");
  SDL_SetGPUViewport(pass, &part);
  draw_parts(commands, pass, scene, eye, eye_before_, scene::Layer::clear);
  SDL_EndGPURenderPass(pass);

  if (l.finish) finish(commands, *l.finish, target);
  else {
    one.texture = target;
    one.load_op = SDL_GPU_LOADOP_DONT_CARE;
    pass = need(SDL_BeginGPURenderPass(commands, &one, 1, nullptr), "drawing");
    SDL_BindGPUGraphicsPipeline(pass, final_);
    SDL_SetGPUViewport(pass, &whole);  // point for point; the one too many falls off the edge
    const SDL_GPUTextureSamplerBinding light{light_, clamped_};
    SDL_BindGPUFragmentSamplers(pass, 0, &light, 1);
    const float rule[4] = {kExposure};
    SDL_PushGPUFragmentUniformData(commands, 0, rule, sizeof rule);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
  }

  eye_before_ = eye;
  before_.clear();
  for (const scene::Instance& i : scene.instances) before_.emplace_back(i.model, i.bones);
}

std::array<float, 3> on_screen(const scene::Camera& camera, float shape, const scene::Point& place) {
  const Matrix m = eye_of(camera, shape).both;
  const auto along = [&](size_t n) { return dot({m[n][0], m[n][1], m[n][2]}, place) + m[n][3]; };
  const float far = along(3);
  return {0.5f + along(0) / far / 2, 0.5f - along(1) / far / 2, far};
}

std::vector<uint8_t> scene_picture(SDL_GPUDevice* device, const scene::Scene& scene, uint32_t width, uint32_t height) {
  SceneRenderer renderer(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
  return gpu::picture_of(device, width, height, [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target) { renderer.draw(commands, scene, target, width, height); });
}

}  // namespace pes::platform
