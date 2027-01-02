#include "light_passes.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include "material_ways.h"
#include "shader_translation.h"

namespace pes::platform {
namespace {

using gpu::need;

constexpr uint32_t kNear = 1024, kFar = 4096;
constexpr SDL_GPUTextureFormat kSoft = SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT, kShare = SDL_GPU_TEXTUREFORMAT_R8_UNORM, kFour = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUTextureUsageFlags kDrawn = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, kDeep = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;

// A pass on whole pictures. `keeps`: what is there already stays.
struct Target { SDL_GPUTexture* texture; SDL_GPUTextureFormat format; bool keeps = false; float cleared = 0; };
SDL_GPURenderPass* begin(SDL_GPUCommandBuffer* commands, std::span<const Target> targets, const SDL_GPUViewport& part) {
  std::array<SDL_GPUColorTargetInfo, 4> infos{};
  for (size_t i = 0; i < targets.size(); ++i) {
    infos[i].texture = targets[i].texture;
    infos[i].load_op = targets[i].keeps ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
    infos[i].store_op = SDL_GPU_STOREOP_STORE;
    infos[i].clear_color = {targets[i].cleared, targets[i].cleared, targets[i].cleared, targets[i].cleared};
  }
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, infos.data(), uint32_t(targets.size()), nullptr), "drawing");
  SDL_SetGPUViewport(pass, &part);
  return pass;
}
SDL_GPUDepthStencilTargetInfo deep(SDL_GPUTexture* texture) {
  SDL_GPUDepthStencilTargetInfo info{};
  info.texture = texture;
  info.clear_depth = 0;  // the farthest from the sun
  info.load_op = SDL_GPU_LOADOP_CLEAR;
  info.store_op = SDL_GPU_STOREOP_STORE;
  info.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
  return info;
}
// The part of the picture that a lamp can reach; none when it lies wholly beside it.
std::optional<SDL_Rect> reached(const scene::Lamp& l, const scene::Affine& view, const SceneBlock& scene, const SDL_GPUViewport& part) {
  // A ball round the cone: through its tip and its rim when it is narrow, through its rim when it is wide.
  const float side = std::sqrt(1 - l.edge * l.edge), along = l.edge > 0.7071f ? l.reach / (2 * l.edge) : std::max(l.edge, 0.0f) * l.reach, ball = l.edge > 0.7071f ? along : l.edge > 0 ? side * l.reach : l.reach;
  const scene::Point middle = scene::moved(view, {l.at.x + l.towards.x * along, l.at.y + l.towards.y * along, l.at.z + l.towards.z * along});
  const float nearest = scene.size[2], first = middle.z - ball, last = middle.z + ball;
  const SDL_Rect all{0, 0, int(std::ceil(part.w)), int(std::ceil(part.h))};
  if (last < nearest) return std::nullopt;
  if (first < nearest) return all;
  const auto span = [&](float at, float scale, float size) {  // of the picture, in points
    const float low = std::min((at - ball) / first, (at - ball) / last), high = std::max((at + ball) / first, (at + ball) / last), a = (low * scale * 0.5f + 0.5f) * size, b = (high * scale * 0.5f + 0.5f) * size;
    return std::pair{std::clamp(std::floor(std::min(a, b)), 0.0f, size), std::clamp(std::ceil(std::max(a, b)), 0.0f, size)};
  };
  const auto [left, right] = span(middle.x, 1 / scene.lens[0], part.w);
  const auto [top, bottom] = span(middle.y, -1 / scene.lens[1], part.h);
  if (right <= left || bottom <= top) return std::nullopt;
  return SDL_Rect{int(left), int(top), int(right - left), int(bottom - top)};
}
template <class T> std::span<const std::byte> bytes_of(const T& one) { return std::as_bytes(std::span(&one, 1)); }

}  // namespace

LightPasses::~LightPasses() {
  for (SDL_GPUTexture* t : {near_, far_, mirrored_, shadow_, on_pitch_, on_pitch_soft_}) SDL_ReleaseGPUTexture(device_, t);
  for (const PitchLamp& l : pitch_ways_) for (SDL_GPUGraphicsPipeline* p : {l.bends, l.stiff}) SDL_ReleaseGPUGraphicsPipeline(device_, p);
}

void LightPasses::match_size(uint32_t width, uint32_t height) {
  if (width == width_ && height == height_) return;
  for (SDL_GPUTexture* t : {mirrored_, shadow_, on_pitch_, on_pitch_soft_}) SDL_ReleaseGPUTexture(device_, t);
  mirrored_ = make_texture(device_, kFive[4], kDrawn, width, height);
  shadow_ = make_texture(device_, kShare, kDrawn, width, height);
  on_pitch_ = make_texture(device_, kFour, kDrawn, width, height);
  on_pitch_soft_ = make_texture(device_, kFour, kDrawn, width, height);
  width_ = width;
  height_ = height;
}

void LightPasses::shade_far(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const Draw& still) {
  far_box_ = scene::far_sun(how.to_sun);
  if (!far_) far_ = make_texture(device_, kSoft, kDrawn, kFar, kFar);
  // Needed only now, so they do not stay: 200 MB.
  SDL_GPUTexture *depth = make_texture(device_, kDepth, kDeep, kFar, kFar), *other = make_texture(device_, kSoft, kDrawn, kFar, kFar), *clear = make_texture(device_, kShare, kDrawn, kFar, kFar);
  const SDL_GPUDepthStencilTargetInfo info = deep(depth);
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, nullptr, 0, &info), "drawing");
  still(pass, far_box_);
  SDL_EndGPURenderPass(pass);

  const SDL_GPUViewport whole{0, 0, float(kFar), float(kFar), 0, 1};
  const Target white{clear, kShare, false, 1};  // the original has here what one can half look through, such as nets and glass (placeholder PH-G2)
  SDL_EndGPURenderPass(begin(commands, {&white, 1}, whole));

  ObjectBlock object{};
  SystemBlock system{};
  SceneBlock scene{};
  system.info = {float(kFar - 1), float(kFar - 1), 0, 0};
  system.size = {float(kFar), float(kFar), 1.0f / kFar, 1.0f / kFar};
  ScreenPasses::Feed feed;
  feed.blocks[0] = bytes_of(system);
  feed.blocks[2] = bytes_of(scene);
  feed.blocks[5] = bytes_of(object);
  feed.pictures[1] = clear;
  const auto step = [&](size_t n, SDL_GPUTexture* from, SDL_GPUTexture* to) {
    const Target target{to, kSoft};
    feed.pictures[0] = from;
    SDL_GPURenderPass* drawing = begin(commands, {&target, 1}, whole);
    passes_.draw(commands, drawing, how.soft[n], {&kSoft, 1}, ScreenPasses::Mix::replaces, feed);
    SDL_EndGPURenderPass(drawing);
  };
  step(0, depth, far_);
  object.local[0] = {2.5f, 0, 3, 0};  // GrShadowSettings: how wide the blur is, its contrast, and how wide that of what one can half look through
  step(1, far_, other);
  step(2, other, far_);
  for (SDL_GPUTexture* t : {depth, other, clear}) SDL_ReleaseGPUTexture(device_, t);
}

void LightPasses::shade_near(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const scene::Camera& camera, float shape, const Draw& moving) {
  near_boxes_ = scene::near_sun(camera, shape, how.to_sun, kNear);
  if (!near_) near_ = make_texture(device_, kDepth, kDeep, kNear, 3 * kNear);
  SDL_GPUDepthStencilTargetInfo info = deep(near_);
  info.cycle = true;
  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, nullptr, 0, &info), "drawing");
  for (size_t i = 0; i < 3; ++i) {
    const SDL_GPUViewport part{0, float(i * kNear), float(kNear), float(kNear), 0, 1};
    SDL_SetGPUViewport(pass, &part);
    moving(pass, near_boxes_[i]);
  }
  SDL_EndGPURenderPass(pass);
}

SDL_GPUGraphicsPipeline* LightPasses::pitch_way(const ScreenPasses::Program& program, uint32_t channel) const {
  const std::vector<SDL_GPUVertexAttribute> attributes = attributes_of(pes::shaders::needs(program->vertex));
  const auto release = [this](SDL_GPUShader* s) { SDL_ReleaseGPUShader(device_, s); };
  const std::unique_ptr<SDL_GPUShader, decltype(release)> corner(original_shader(device_, program->vertex, true).shader, release), pixel(original_shader(device_, program->pixel, false).shader, release);
  SDL_GPUColorTargetDescription target{};
  target.format = kFour;
  auto& blend = target.blend_state;
  blend.enable_blend = blend.enable_color_write_mask = true;
  blend.src_color_blendfactor = blend.dst_color_blendfactor = blend.src_alpha_blendfactor = blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
  blend.color_blend_op = blend.alpha_blend_op = SDL_GPU_BLENDOP_MAX;
  blend.color_write_mask = SDL_GPUColorComponentFlags(1u << channel);
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corner.get();
  info.fragment_shader = pixel.get();
  info.vertex_input_state = {&kCorners, 1, attributes.data(), uint32_t(attributes.size())};
  info.target_info.color_target_descriptions = &target;
  info.target_info.num_color_targets = 1;
  return need(SDL_CreateGPUGraphicsPipeline(device_, &info), "drawing state");
}

void LightPasses::shade_pitch(SDL_GPUCommandBuffer* commands, const scene::Lighting::OnPitch& how, const SDL_GPUViewport& part, uint32_t width, uint32_t height, SDL_GPUTexture* share, const DrawOnPitch& moving) {
  match_size(width, height);
  const Target sharp{on_pitch_, kFour};
  SDL_GPURenderPass* pass = begin(commands, {&sharp, 1}, part);
  ObjectBlock object{};
  object.local[0] = {1.2f, 0.5f, 0.25f, 0};  // how dark a shadow is, and how fast it fades with the way from what throws it
  const SDL_GPUTextureSamplerBinding picture{share, passes_.sampler(11)};
  for (uint32_t i = 0; i < 4; ++i) {
    PitchLamp& lamp = pitch_ways_[i];
    if (!lamp.bends) lamp = {pitch_way(how.bends, i), pitch_way(how.stiff, i), {}};
    lamp.local = {object.local[0], {0.2f, 1, 0, 0}, {how.lamps[i].x, how.lamps[i].y, how.lamps[i].z, 1}};
    SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
    SDL_PushGPUFragmentUniformData(commands, 0, &object, sizeof object);
    moving(pass, lamp);
  }
  SDL_EndGPURenderPass(pass);
  SystemBlock system{};
  system.info = {float(width - 1), float(height - 1), 0, 0};
  system.size = {float(width), float(height), 1 / float(width), 1 / float(height)};
  object.local[0] = {0.5f, 0, 0, 0};
  ScreenPasses::Feed feed;
  feed.blocks[0] = bytes_of(system);
  feed.blocks[5] = bytes_of(object);
  feed.pictures[0] = on_pitch_;
  const Target soft{on_pitch_soft_, kFour};
  pass = begin(commands, {&soft, 1}, part);
  passes_.draw(commands, pass, how.blur, {&kFour, 1}, ScreenPasses::Mix::replaces, feed);
  SDL_EndGPURenderPass(pass);
}

// Every number that is not explained is as in a captured match by day.
void LightPasses::light(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const SceneBlock& seen, const SDL_GPUViewport& part, const Five& five, const Find& find, SDL_GPUTexture* white, SDL_GPUTexture* target) {
  match_size(uint32_t(seen.size[0]), uint32_t(seen.size[1]));
  const scene::Affine view{seen.view[0], seen.view[1], seen.view[2]}, back = scene::inverse(view);
  SceneBlock scene = seen;
  scene.exposure = {how.exposure / 4, 4, how.exposure, 0};
  SystemBlock system{};
  system.info = {seen.size[0] - 1, seen.size[1] - 1, 0, 0};
  system.size = {seen.size[0], seen.size[1], 1 / seen.size[0], 1 / seen.size[1]};
  ObjectBlock object{};
  Numbers numbers{};
  std::array<Row, 11> lamp{};
  ScreenPasses::Feed feed;
  feed.blocks[0] = bytes_of(system);
  feed.blocks[2] = bytes_of(scene);
  feed.blocks[3] = bytes_of(lamp);
  feed.blocks[4] = bytes_of(numbers);
  feed.blocks[5] = bytes_of(object);

  // From all sides. The rows 12 to 14 lead from the camera to the pitch; then the sizes of the volumes: here each holds one value.
  scene.world_before = whole(back);
  object.local[0] = {1, 1, 1, 1};
  object.local[1] = {0, 0, 0, 1};
  object.local[2] = {1 / 256.0f, 1 / 256.0f, 1 / 256.0f, 0.25f};
  object.local[3] = {1 / 32.0f, 1 / 32.0f, 1 / 32.0f, 1 / 32.0f};
  feed.pictures = {find(how.where), find(how.indirect[0]), find(how.indirect[1]), find(how.indirect[2]), find(how.there), five.depth, five.normals, white};
  const Target lit{five.light, kFive[4], true};
  SDL_GPURenderPass* pass = begin(commands, {&lit, 1}, part);
  passes_.draw(commands, pass, how.around, {&kFive[4], 1}, ScreenPasses::Mix::adds, feed);
  SDL_EndGPURenderPass(pass);

  // The lamps: first those that show a gloss.
  const auto turned = [&](const scene::Point& p) { return scene::Point{view[0][0] * p.x + view[0][1] * p.y + view[0][2] * p.z, view[1][0] * p.x + view[1][1] * p.y + view[1][2] * p.z, view[2][0] * p.x + view[2][1] * p.y + view[2][2] * p.z}; };
  feed.pictures = {five.normals, five.matter, five.depth, white};  // the last: what shades a lamp (placeholder PH-G2)
  feed.pictures[9] = find(how.flat);
  feed.pictures[10] = find(how.matters);
  const SDL_GPUTextureFormat two[] = {kFive[4], kFive[4]};
  for (const bool mirrors : {true, false}) {
    const Target targets[] = {lit, {mirrored_, kFive[4]}};
    const size_t count = mirrors ? 2 : 1;
    pass = begin(commands, {targets, count}, part);
    std::vector<const scene::Lamp*> far;
    for (const scene::Lamp& l : how.lamps) {
      if (l.mirrors != mirrors) continue;
      const auto where = reached(l, view, seen, part);
      if (!where) continue;
      if (l.reach > 80) { far.push_back(&l); continue; }  // the original chooses so in both captured matches
      const scene::Point at = scene::moved(view, l.at), towards = turned(l.towards);
      const float last = std::pow(l.reach, -4.0f);
      lamp[3] = {at.x, at.y, at.z, 0};
      lamp[4] = {l.colour[0], l.colour[1], l.colour[2], l.size};
      lamp[5] = {towards.x, towards.y, towards.z, 0};
      lamp[6] = {0, 0, 1, last};
      lamp[7] = {l.edge, l.sharp, l.fall, 0};
      lamp[8] = {l.mirrors ? 1.0f : 0.0f, 1, 0, 0};
      numbers[7] = {l.inner, 0, 0, l.inner > 0 ? 1 / (l.inner * l.inner) - l.inner * l.inner * last : 1e9f};
      SDL_SetGPUScissor(pass, &*where);
      passes_.draw(commands, pass, mirrors ? how.lamp : how.plain_lamp, {two, count}, ScreenPasses::Mix::adds, feed);
    }
    const SDL_Rect all{0, 0, int(seen.size[0]), int(seen.size[1])};
    SDL_SetGPUScissor(pass, &all);
    for (size_t first = 0; first < far.size(); first += 6) {  // three rows a lamp: two lamps in the block 3, two in 4, two in 5
      lamp = {};
      numbers = {};
      object = {};
      for (size_t i = 0; i < 6; ++i) {
        Row* rows = i < 2 ? &lamp[i * 3] : i < 4 ? &numbers[(i - 2) * 3] : &object.local[(i - 4) * 3];
        if (first + i >= far.size()) { rows[1] = {0, 0, 1, 1}; continue; }
        const scene::Lamp& l = *far[first + i];
        const scene::Point at = scene::moved(view, l.at), towards = turned(l.towards);
        rows[0] = {l.colour[0], l.colour[1], l.colour[2], std::pow(l.reach, -4.0f)};
        rows[1] = {at.x, at.y, at.z, l.sharp};
        rows[2] = {towards.x, towards.y, towards.z, l.fall};
      }
      passes_.draw(commands, pass, mirrors ? how.six_lamps : how.six_plain_lamps, {two, count}, ScreenPasses::Mix::adds, feed);
    }
    SDL_EndGPURenderPass(pass);
  }
  lamp = {};
  numbers = {};

  if (how.on_pitch) {  // what the shadows of the night's four lamps leave of all the light up to here
    object = {};
    object.local[0] = {0.1f, -0.005f, 0.01f, 0};
    object.local[1] = {1 / seen.size[0], 1 / seen.size[1], 0.2f, 2048};  // the third: the least light
    object.local[2] = back[1];                                           // from the camera to the height over the pitch
    object.local[3] = {-10, 0.001f, 0, 0};                               // between which heights they fall
    scene.world_before = {Row{0, 0, 0, 9}, Row{0, 0, 0, 9}, Row{0, 0, 0, 0}, Row{0, 0, 0, 1}};  // beside the picture of the shadows of players on themselves (placeholder PH-G2)
    feed.pictures = {on_pitch_soft_, five.depth, near_ ? near_ : white};
    const Target both[] = {lit, {mirrored_, kFive[4], true}};
    pass = begin(commands, both, part);
    passes_.draw(commands, pass, how.on_pitch->join, two, ScreenPasses::Mix::dims, feed);
    SDL_EndGPURenderPass(pass);
  }

  // The sun. Rows 12 to 14: from the camera to the smallest box of its shadows, all three numbers from -1 to 1; 16 to 19: from there to the two others, and how far a place
  // is moved along its normal against shadows on itself.
  const scene::Affine& first = near_boxes_[0];
  const auto length = [](const Row& r) { return std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]); };
  scene::Affine box = first;
  for (float& v : box[2]) v *= 32;
  box[2][3] -= 1;
  scene.world_before = whole(scene::after(box, back));
  scene.seen_before = {};
  for (size_t i = 1; i < 3; ++i) {
    const scene::Affine& other = near_boxes_[i];
    const float scale = length(other[0]) / length(first[0]);
    scene.seen_before[3][i - 1] = scale;
    for (size_t k = 0; k < 2; ++k) scene.seen_before[k][i - 1] = other[k][3] - scale * first[k][3];
    scene.seen_before[2][i - 1] = 32 * other[2][3] - 1 - scale * box[2][3];
  }
  scene.seen_before[0][3] = 1 / 32.0f;
  scene.seen_before[1][3] = 1;
  scene.seen_before[3][3] = -0.0225f;
  scene.shadow_sizes = {float(kNear), float(kNear), 2048, 1024};
  const scene::Point towards = turned(how.to_sun);
  lamp[0] = {towards.x, towards.y, towards.z, 0};
  lamp[1] = {how.sun[0], how.sun[1], how.sun[2], 0.0436194f};  // and how large the sun is
  lamp[6] = {1, -319, 1.44322f, 0};
  lamp[8] = {502.257f, 399.5f, 0, 0};                          // how far away its shadows end
  object = {};
  const Matrix far = whole(scene::after(far_box_, back));      // here in columns
  for (size_t i = 0; i < 4; ++i) for (size_t k = 0; k < 4; ++k) object.local[i][k] = far[k][i];
  object.local[4] = {0, 0.75f, 0.0001f, 0.8f};
  feed.pictures = {five.normals, five.matter, five.depth, near_, far_, white};
  feed.pictures[9] = find(how.flat);
  feed.pictures[10] = find(how.matters);
  feed.pictures[13] = white;
  const bool day = how.sun[0] > 0;
  const Target sunny[] = {lit, {mirrored_, kFive[4], true}, {shadow_, kShare, false, day ? 0.0f : 1.0f}};
  const SDL_GPUTextureFormat formats[] = {kFive[4], kFive[4], kShare};
  pass = begin(commands, sunny, part);
  if (day) passes_.draw(commands, pass, how.direct, formats, ScreenPasses::Mix::adds, feed);
  SDL_EndGPURenderPass(pass);

  // Light on the colours. Skin and grass have rules of their own, for which most of these numbers are. The haze takes the last of its two places behind everything.
  const float farthest = seen.size[3];
  scene.mist[1] = {0, 0.5f, 0.55f, 0};
  scene.mist[2] = {1000, 1000, -1000 * std::log(farthest * 0.98f), 1};
  numbers[0] = {7.71605f, 0.7f, 0.36f, 2.5f};
  numbers[1] = {1, 10, 0.4f, 0};
  if (day) {
    numbers[2] = {-towards.x, -towards.y, -towards.z, 1};
    numbers[3] = {1.2f, 1.55f, 2, 2};
    numbers[4] = {0.5f, 0.5f, 0, 0};
    numbers[5] = {0.45f, 1, 0, 0};
  } else {
    const scene::Point up = turned({0, 1, 0});
    numbers[2] = {up.x, up.y, up.z, 0};
    numbers[3] = {1, 0.7f, 0, 1};
    numbers[4] = {0, 5, 0.85f, 0};
    numbers[5] = {0.49f, 1, 0, 0};
  }
  numbers[6] = {view[0][0], view[1][0], view[2][0], 0};
  numbers[7] = {-view[2][0], -view[2][1], -view[2][2], 0};
  feed.pictures = {five.normals, five.matter};
  feed.pictures[8] = five.colours;
  feed.coded = 8;
  feed.pictures[9] = five.light;
  feed.pictures[10] = mirrored_;
  feed.pictures[11] = five.depth;
  feed.pictures[12] = find(how.haze);
  feed.pictures[13] = white;
  feed.pictures[14] = shadow_;
  const Target joined{target, kLight};
  pass = begin(commands, {&joined, 1}, part);
  passes_.draw(commands, pass, how.join, {&kLight, 1}, ScreenPasses::Mix::replaces, feed);
  SDL_EndGPURenderPass(pass);
}

}  // namespace pes::platform
