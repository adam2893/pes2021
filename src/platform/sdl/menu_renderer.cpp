#include "menu_renderer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

#include "menu_shaders.h"
#include "ui/blur.h"

namespace pes::platform {
namespace {

using ui::Mask;

constexpr float kStageWidth = 1920, kStageHeight = 1080;
constexpr uint32_t kWholeStage = 3, kStepCorners = 6;   // the corners before the list's own: the whole stage, then the steps of the blur
constexpr size_t kUploadsAtOnce = size_t(16) << 20;   // bytes; a menu's pictures all at once would need their whole size a second time

[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }

template <class T>
T* need(T* made, const char* what) {
  if (!made) fail(what);
  return made;
}

enum class Program { corners, picture, blur };

SDL_GPUShader* make_shader(SDL_GPUDevice* device, Program program) {
  const bool corners = program == Program::corners, blur = program == Program::blur;
  SDL_GPUShaderCreateInfo info{};
  info.stage = corners ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  info.num_samplers = info.num_uniform_buffers = corners ? 0 : 1;
  if (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL) {
    const char* text = corners ? shaders::v_menu_metal : blur ? shaders::p_blur_metal : shaders::p_menu_metal;
    info.format = SDL_GPU_SHADERFORMAT_MSL;
    info.entrypoint = "main0";
    info.code = reinterpret_cast<const Uint8*>(text);
    info.code_size = std::strlen(text);
  } else {
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.entrypoint = "main";
    info.code = reinterpret_cast<const Uint8*>(corners ? shaders::v_menu_vulkan : blur ? shaders::p_blur_vulkan : shaders::p_menu_vulkan);
    info.code_size = corners ? sizeof shaders::v_menu_vulkan : blur ? sizeof shaders::p_blur_vulkan : sizeof shaders::p_menu_vulkan;
  }
  return need(SDL_CreateGPUShader(device, &info), "shader");
}

SDL_GPUGraphicsPipeline* make_pipeline(SDL_GPUDevice* device, SDL_GPUShader* corners, SDL_GPUShader* pixels, SDL_GPUTextureFormat format, SDL_GPUTextureFormat mask_format, Mask mask) {
  const bool writes_mask = mask == Mask::open || mask == Mask::close;
  SDL_GPUColorTargetDescription target{};
  target.format = format;
  auto& blend = target.blend_state;
  blend.enable_blend = true;
  blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
  blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
  blend.dst_color_blendfactor = blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  blend.color_blend_op = blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  blend.enable_color_write_mask = writes_mask;   // with an empty mask: no colour

  const SDL_GPUVertexBufferDescription buffer{0, sizeof(ui::Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
  const SDL_GPUVertexAttribute attributes[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(ui::Vertex, x)},
                                               {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(ui::Vertex, u)},
                                               {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(ui::Vertex, colour)}};
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corners;
  info.fragment_shader = pixels;
  info.vertex_input_state = {&buffer, 1, attributes, 3};
  info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  info.rasterizer_state.enable_depth_clip = true;
  auto& test = info.depth_stencil_state;
  test.enable_stencil_test = mask != Mask::none;
  test.compare_mask = test.write_mask = 0xFF;
  test.front_stencil_state = {SDL_GPU_STENCILOP_KEEP, writes_mask ? SDL_GPU_STENCILOP_REPLACE : SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP,
                              writes_mask ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_EQUAL};
  test.back_stencil_state = test.front_stencil_state;
  info.target_info.color_target_descriptions = &target;
  info.target_info.num_color_targets = 1;
  info.target_info.depth_stencil_format = mask_format;
  info.target_info.has_depth_stencil_target = true;
  return need(SDL_CreateGPUGraphicsPipeline(device, &info), "drawing state");
}

}  // namespace

SDL_GPUDevice* menu_device() { return need(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr), "no graphics card that this program can use"); }

StagePlace stage_place(uint32_t width, uint32_t height) {
  const float scale = std::min(float(width) / kStageWidth, float(height) / kStageHeight), w = kStageWidth * scale, h = kStageHeight * scale;
  return {std::floor((float(width) - w) / 2), std::floor((float(height) - h) / 2), w, h};   // whole pixels, so that nothing is blurred by the shift
}

MenuRenderer::MenuRenderer(SDL_GPUDevice* device, SDL_GPUTextureFormat format) : device_(device), format_(format) {
  mask_format_ = SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT;   // every device has this one or the next
  if (!SDL_GPUTextureSupportsFormat(device, mask_format_, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) mask_format_ = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
  SDL_GPUSamplerCreateInfo smooth{};
  smooth.min_filter = smooth.mag_filter = SDL_GPU_FILTER_LINEAR;
  smooth.address_mode_u = smooth.address_mode_v = smooth.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  sampler_ = need(SDL_CreateGPUSampler(device, &smooth), "sampler");
  smooth.address_mode_u = smooth.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
  round_ = need(SDL_CreateGPUSampler(device, &smooth), "sampler");
  SDL_GPUShader *corners = make_shader(device, Program::corners), *pixels = make_shader(device, Program::picture), *blur = make_shader(device, Program::blur);
  for (int m = 0; m < 4; ++m) pipelines_[m] = make_pipeline(device, corners, pixels, format, mask_format_, Mask(m));
  blur_ = make_pipeline(device, corners, blur, format, mask_format_, Mask::none);
  SDL_ReleaseGPUShader(device, corners);
  SDL_ReleaseGPUShader(device, pixels);
  SDL_ReleaseGPUShader(device, blur);
  takes_bc3_ = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
  white_ = upload({1, 1, {255, 255, 255, 255}, "white"});
}

MenuRenderer::~MenuRenderer() {   // a constructor that throws ends the program: what it had made goes with the device
  submit_uploads();
  for (auto& [image, t] : pictures_) SDL_ReleaseGPUTexture(device_, t.texture);
  for (SDL_GPUGraphicsPipeline* p : pipelines_) SDL_ReleaseGPUGraphicsPipeline(device_, p);
  SDL_ReleaseGPUGraphicsPipeline(device_, blur_);
  SDL_ReleaseGPUTexture(device_, white_.texture);
  for (SDL_GPUTexture* t : {stage_, second_[0], second_[1]}) SDL_ReleaseGPUTexture(device_, t);
  SDL_ReleaseGPUTexture(device_, mask_);
  SDL_ReleaseGPUSampler(device_, sampler_);
  SDL_ReleaseGPUSampler(device_, round_);
  SDL_ReleaseGPUBuffer(device_, corner_buffer_);
  SDL_ReleaseGPUTransferBuffer(device_, corner_upload_);
}

SDL_GPUTexture* MenuRenderer::make_texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, uint32_t width, uint32_t height) {
  SDL_GPUTextureCreateInfo info{};
  info.format = format;
  info.usage = usage;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = info.num_levels = 1;
  return need(SDL_CreateGPUTexture(device_, &info), "texture");
}

MenuRenderer::Texture MenuRenderer::upload(const ui::Image& picture) {
  const bool packed = picture.form == ui::Image::Form::bc3, unpack = packed && !takes_bc3_;
  const std::vector<uint8_t> unpacked = unpack ? pixels(picture) : std::vector<uint8_t>();
  const std::vector<uint8_t>& data = unpack ? unpacked : picture.bytes;
  const uint32_t bytes = uint32_t(data.size()), width = uint32_t(picture.width), height = uint32_t(picture.height);
  SDL_GPUTexture* texture = make_texture(packed && !unpack ? SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  const SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device_, &info), "upload buffer");
  std::memcpy(need(SDL_MapGPUTransferBuffer(device_, buffer, false), "upload buffer"), data.data(), bytes);
  SDL_UnmapGPUTransferBuffer(device_, buffer);
  if (!uploads_) uploads_ = need(SDL_AcquireGPUCommandBuffer(device_), "commands");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(uploads_);
  const SDL_GPUTextureTransferInfo from{buffer, 0, 0, 0};
  SDL_GPUTextureRegion to{};
  to.texture = texture;
  to.w = width;
  to.h = height;
  to.d = 1;
  SDL_UploadToGPUTexture(pass, &from, &to, false);
  SDL_EndGPUCopyPass(pass);
  SDL_ReleaseGPUTransferBuffer(device_, buffer);   // SDL keeps it until the commands have run
  if ((waiting_ += bytes) >= kUploadsAtOnce) {     // and here they do, before more is brought
    SDL_GPUFence* done = need(SDL_SubmitGPUCommandBufferAndAcquireFence(std::exchange(uploads_, nullptr)), "upload");
    SDL_WaitForGPUFences(device_, true, &done, 1);
    SDL_ReleaseGPUFence(device_, done);
    waiting_ = 0;
  }
  return {texture, bytes};
}

void MenuRenderer::submit_uploads() {
  if (uploads_) SDL_SubmitGPUCommandBuffer(std::exchange(uploads_, nullptr));
  waiting_ = 0;
}

void MenuRenderer::bring_pictures(const ui::DrawList& list) {
  for (auto it = pictures_.begin(); it != pictures_.end();) {
    if (!it->first.expired()) { ++it; continue; }
    SDL_ReleaseGPUTexture(device_, it->second.texture);
    picture_bytes_ -= it->second.bytes;
    it = pictures_.erase(it);
  }
  for (const ui::Draw& d : list) {
    if (!d.image || pictures_.contains(d.image)) continue;
    const Texture t = upload(*d.image);
    pictures_.emplace(d.image, t);
    picture_bytes_ += t.bytes;
  }
  submit_uploads();
}

void MenuRenderer::bring_corners(SDL_GPUCommandBuffer* commands, const ui::DrawList& list) {
  corners_.assign({{0, 0}, {2 * kStageWidth, 0}, {0, 2 * kStageHeight}});   // the whole stage, for Mask::close
  for (const ui::BlurStep& s : ui::kBlurSteps) { const auto c = ui::corners(s); corners_.insert(corners_.end(), c.begin(), c.end()); }
  for (const ui::Draw& d : list) {
    const auto& c = d.softens ? ui::softened(d.vertices) : d.vertices;
    corners_.insert(corners_.end(), c.begin(), c.end());
  }
  const uint32_t bytes = uint32_t(corners_.size() * sizeof(ui::Vertex));
  if (bytes > corner_room_) {
    SDL_ReleaseGPUBuffer(device_, corner_buffer_);
    SDL_ReleaseGPUTransferBuffer(device_, corner_upload_);
    corner_room_ = bytes + bytes / 2;
    const SDL_GPUBufferCreateInfo buffer{SDL_GPU_BUFFERUSAGE_VERTEX, corner_room_, 0};
    const SDL_GPUTransferBufferCreateInfo from{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, corner_room_, 0};
    corner_buffer_ = need(SDL_CreateGPUBuffer(device_, &buffer), "corners");
    corner_upload_ = need(SDL_CreateGPUTransferBuffer(device_, &from), "corners");
  }
  std::memcpy(need(SDL_MapGPUTransferBuffer(device_, corner_upload_, true), "corners"), corners_.data(), bytes);
  SDL_UnmapGPUTransferBuffer(device_, corner_upload_);
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  const SDL_GPUTransferBufferLocation from{corner_upload_, 0};
  const SDL_GPUBufferRegion to{corner_buffer_, 0, bytes};
  SDL_UploadToGPUBuffer(pass, &from, &to, true);
  SDL_EndGPUCopyPass(pass);
}

void MenuRenderer::match_size(uint32_t width, uint32_t height) {
  if (mask_ && width == width_ && height == height_) return;
  SDL_ReleaseGPUTexture(device_, mask_);
  mask_ = nullptr;
  mask_ = make_texture(mask_format_, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width, height);
  width_ = width;
  height_ = height;
}

void MenuRenderer::match_second_pictures(uint32_t width, uint32_t height) {
  if (stage_ && width == stage_width_ && height == stage_height_) return;
  for (SDL_GPUTexture** t : {&stage_, &second_[0], &second_[1]}) {
    SDL_ReleaseGPUTexture(device_, *t);
    *t = nullptr;
    *t = make_texture(format_, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
  }
  stage_width_ = width;
  stage_height_ = height;
}

SDL_GPURenderPass* MenuRenderer::begin(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, const StagePlace& at, bool fresh) {
  SDL_GPUColorTargetInfo colour{};
  colour.texture = target;
  colour.clear_color = {0, 0, 0, 1};
  colour.load_op = fresh ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
  colour.store_op = SDL_GPU_STOREOP_STORE;
  SDL_GPUDepthStencilTargetInfo mask{};
  mask.texture = mask_;
  mask.load_op = mask.stencil_load_op = SDL_GPU_LOADOP_CLEAR;
  mask.store_op = mask.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, &colour, 1, &mask), "drawing");
  const SDL_GPUViewport viewport{at.x, at.y, at.width, at.height, 0, 1};
  SDL_SetGPUViewport(pass, &viewport);
  const SDL_Rect inside{int(at.x), int(at.y), int(std::ceil(at.width)), int(std::ceil(at.height))};
  SDL_SetGPUScissor(pass, &inside);
  const SDL_GPUBufferBinding corners{corner_buffer_, 0};
  SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
  return pass;
}

void MenuRenderer::make_second_picture(SDL_GPUCommandBuffer* commands, const StagePlace& at) {
  uint32_t first = kWholeStage;
  bool fresh = true;
  for (const ui::BlurStep& s : ui::kBlurSteps) {
    if (!s.of_screen) {   // a step cannot read what it writes into: it reads a copy
      SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
      SDL_GPUTextureLocation from{}, to{};
      from.texture = second_[0];
      to.texture = second_[1];
      SDL_CopyGPUTextureToTexture(copy, &from, &to, stage_width_, stage_height_, 1, false);
      SDL_EndGPUCopyPass(copy);
    }
    SDL_GPURenderPass* pass = begin(commands, second_[0], at, std::exchange(fresh, false));
    SDL_BindGPUGraphicsPipeline(pass, s.of_screen ? pipelines_[int(Mask::none)] : blur_);
    const SDL_GPUTextureSamplerBinding read{s.of_screen ? stage_ : second_[1], s.of_screen ? sampler_ : round_};
    SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
    const float rule[8] = {1, 1, 1, 1, 0, 0, 0, 0}, step[4] = {s.step_u, s.step_v, 0, 0};
    SDL_PushGPUFragmentUniformData(commands, 0, s.of_screen ? rule : step, s.of_screen ? sizeof rule : sizeof step);
    SDL_DrawGPUPrimitives(pass, kStepCorners, 1, first, 0);
    SDL_EndGPURenderPass(pass);
    first += kStepCorners;
  }
}

void MenuRenderer::draw(SDL_GPUCommandBuffer* commands, const ui::DrawList& list, SDL_GPUTexture* target, uint32_t width, uint32_t height) {
  bring_pictures(list);
  bring_corners(commands, list);
  const StagePlace place = stage_place(width, height);
  const uint32_t stage_width = uint32_t(std::ceil(place.width)), stage_height = uint32_t(std::ceil(place.height));
  const bool softens = std::any_of(list.begin(), list.end(), [](const ui::Draw& d) { return d.softens; });
  if (softens) match_second_pictures(stage_width, stage_height);
  match_size(softens ? stage_width : width, softens ? stage_height : height);
  SDL_GPUTexture* const drawn = softens ? stage_ : target;
  const StagePlace at = softens ? StagePlace{0, 0, place.width, place.height} : place;

  SDL_GPURenderPass* pass = begin(commands, drawn, at, true);
  uint32_t first = kWholeStage + uint32_t(std::size(ui::kBlurSteps)) * kStepCorners;
  for (const ui::Draw& d : list) {
    const uint32_t count = uint32_t(d.vertices.size()), start = std::exchange(first, first + count);
    const bool close = d.mask == Mask::close;
    if (count == 0 && !close) continue;
    if (d.softens) {
      SDL_EndGPURenderPass(pass);
      make_second_picture(commands, at);
      pass = begin(commands, drawn, at, false);
    }
    SDL_BindGPUGraphicsPipeline(pass, pipelines_[int(d.mask)]);
    SDL_SetGPUStencilReference(pass, close ? 0 : 1);
    const SDL_GPUTextureSamplerBinding picture{d.softens ? second_[0] : d.image ? pictures_.find(d.image)->second.texture : white_.texture, sampler_};
    SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
    float rule[8];
    std::copy_n(d.mul, 4, rule);
    std::copy_n(d.add, 4, rule + 4);
    SDL_PushGPUFragmentUniformData(commands, 0, rule, sizeof rule);
    SDL_DrawGPUPrimitives(pass, close ? kWholeStage : count, 1, close ? 0 : start, 0);
  }
  SDL_EndGPURenderPass(pass);
  if (!softens) return;
  SDL_GPUBlitInfo show{};
  show.source.texture = stage_;
  show.source.w = show.destination.w = stage_width;
  show.source.h = show.destination.h = stage_height;
  show.destination.texture = target;
  show.destination.x = uint32_t(place.x);
  show.destination.y = uint32_t(place.y);
  show.load_op = SDL_GPU_LOADOP_CLEAR;
  show.clear_color = {0, 0, 0, 1};
  show.filter = SDL_GPU_FILTER_NEAREST;
  SDL_BlitGPUTexture(commands, &show);
}

std::vector<uint8_t> menu_picture(SDL_GPUDevice* device, const ui::DrawList& list, uint32_t width, uint32_t height) {
  MenuRenderer renderer(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
  SDL_GPUTextureCreateInfo info{};
  info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = info.num_levels = 1;
  const SDL_GPUTransferBufferCreateInfo back{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, width * height * 4, 0};
  SDL_GPUTexture* target = need(SDL_CreateGPUTexture(device, &info), "picture");
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device, &back), "picture");
  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  renderer.draw(commands, list, target, width, height);
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  SDL_GPUTextureRegion from{};
  from.texture = target;
  from.w = width;
  from.h = height;
  from.d = 1;
  const SDL_GPUTextureTransferInfo to{buffer, 0, 0, 0};
  SDL_DownloadFromGPUTexture(pass, &from, &to);
  SDL_EndGPUCopyPass(pass);
  SDL_GPUFence* done = need(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), "drawing");
  SDL_WaitForGPUFences(device, true, &done, 1);
  SDL_ReleaseGPUFence(device, done);
  std::vector<uint8_t> out(size_t(width) * height * 4);
  std::memcpy(out.data(), need(SDL_MapGPUTransferBuffer(device, buffer, false), "picture"), out.size());
  SDL_UnmapGPUTransferBuffer(device, buffer);
  SDL_ReleaseGPUTransferBuffer(device, buffer);
  SDL_ReleaseGPUTexture(device, target);
  return out;
}

}  // namespace pes::platform
