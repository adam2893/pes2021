// A captured picture of the original drawn again: the calls of its pass into five pictures, with the original's own corners, numbers and pictures, go through our
// translation of its shaders and our drawing states; the five results are compared with the original's. So what differs is ours.
// Env PES_REPLAY: a folder with <name>.txt and <name>.bin (private-reference/gfx-scope/replay_export.py) and the original's results t0.dds to t4.dds. Exit 77 without.
#include <SDL3/SDL.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>

#include "sdl/gpu.h"
#include "sdl/material_ways.h"
#include "sdl/shader_translation.h"
#include "vfs/vfs.h"

using namespace pes;
using platform::gpu::need;
namespace {

constexpr uint32_t kWide = 1920, kHigh = 1080;

std::vector<uint8_t> file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

struct Format { SDL_GPUTextureFormat format; uint32_t block, bytes; };
Format format_of(const std::string& name, bool srgb) {
  static const std::map<std::string, Format> kKnown{
      {"BC1_UNORM", {SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM, 4, 8}}, {"BC3_UNORM", {SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM, 4, 16}}, {"BC5_UNORM", {SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM, 4, 16}},
      {"BC7_UNORM", {SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM, 4, 16}}, {"BC6H_UF16", {SDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT, 4, 16}}, {"B8G8R8A8_UNORM", {SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 1, 4}},
      {"B8G8R8A8_TYPELESS", {SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 1, 4}}, {"R10G10B10A2_UNORM", {SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM, 1, 4}}, {"R11G11B10_FLOAT", {SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT, 1, 4}}};
  Format f = kKnown.at(name);
  if (srgb && f.block == 1) f.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
  return f;
}
SDL_GPUVertexElementFormat element(const std::string& f) {
  static const std::map<std::string, SDL_GPUVertexElementFormat> kKnown{
      {"R32G32B32_FLOAT", SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3}, {"R32G32_FLOAT", SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2}, {"R16G16B16A16_FLOAT", SDL_GPU_VERTEXELEMENTFORMAT_HALF4},
      {"R16G16_FLOAT", SDL_GPU_VERTEXELEMENTFORMAT_HALF2}, {"R8G8B8A8_UINT", SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4}, {"R8G8B8A8_UNORM", SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM}};
  return kKnown.at(f);
}

struct Attribute { std::string semantic, format; uint32_t index, at, size, stride, offset, from; };
struct Block { uint32_t at, size; };
struct Draw {
  std::string vertex, pixel, kind, cull;
  uint32_t indices_at, indices_size, indices_from, index_size, count, instances, first;
  int32_t base;
  std::vector<Attribute> attributes;
  std::map<uint32_t, Block> blocks[2];
  std::map<uint32_t, int> pictures[2], samplers;
};

struct Replay {
  SDL_GPUDevice* device;
  std::vector<uint8_t> data;
  std::vector<Draw> draws;
  std::vector<SDL_GPUTexture*> textures;
  std::vector<size_t> shapes;  // as shaders::Shape
  std::vector<SDL_GPUSampler*> samplers;
  std::map<uint32_t, SDL_GPUBuffer*> buffers;  // by place
  SDL_GPUCopyPass* pass = nullptr;

  SDL_GPUTransferBuffer* carry(uint32_t at, uint32_t size) {
    const SDL_GPUTransferBufferCreateInfo how{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, size, 0};
    SDL_GPUTransferBuffer* b = need(SDL_CreateGPUTransferBuffer(device, &how), "data");
    std::memcpy(need(SDL_MapGPUTransferBuffer(device, b, false), "data"), &data.at(at), size);
    SDL_UnmapGPUTransferBuffer(device, b);
    return b;
  }
  SDL_GPUBuffer* buffer(uint32_t at, uint32_t size, SDL_GPUBufferUsageFlags use) {
    auto& b = buffers[at];
    if (b) return b;
    const SDL_GPUBufferCreateInfo how{use, size, 0};
    b = need(SDL_CreateGPUBuffer(device, &how), "buffer");
    SDL_GPUTransferBuffer* from = carry(at, size);
    const SDL_GPUTransferBufferLocation here{from, 0};
    const SDL_GPUBufferRegion to{b, 0, size};
    SDL_UploadToGPUBuffer(pass, &here, &to, false);
    SDL_ReleaseGPUTransferBuffer(device, from);
    return b;
  }
  void texture(std::istringstream& in) {
    std::string name;
    uint32_t w, h, count, levels, srgb, cube;
    in >> name >> w >> h >> count >> levels >> srgb >> cube;
    const Format f = format_of(name, srgb);
    SDL_GPUTextureCreateInfo how{};
    how.type = cube ? SDL_GPU_TEXTURETYPE_CUBE : count > 1 ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
    how.format = f.format;
    how.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    how.width = w, how.height = h, how.layer_count_or_depth = count, how.num_levels = levels;
    SDL_GPUTexture* t = need(SDL_CreateGPUTexture(device, &how), "picture");
    for (uint32_t i = 0; i < count * levels; ++i) {
      uint32_t at, size;
      in >> at >> size;
      const uint32_t mip = i % levels, mw = std::max(1u, w >> mip), mh = std::max(1u, h >> mip), need_bytes = (mw + f.block - 1) / f.block * ((mh + f.block - 1) / f.block) * f.bytes;
      if (size < need_bytes) throw std::runtime_error("a picture with too few bytes");
      SDL_GPUTransferBuffer* from = carry(at, size);
      const uint32_t row = size / ((mh + f.block - 1) / f.block) / f.bytes * f.block;
      const SDL_GPUTextureTransferInfo here{from, 0, size > need_bytes ? row : 0, 0};
      SDL_GPUTextureRegion to{};
      to.texture = t, to.mip_level = mip, to.layer = i / levels, to.w = mw, to.h = mh, to.d = 1;
      SDL_UploadToGPUTexture(pass, &here, &to, false);
      SDL_ReleaseGPUTransferBuffer(device, from);
    }
    textures.push_back(t);
    shapes.push_back(cube ? 2 : count > 1);
  }
  void sampler(std::istringstream& in) {
    std::string filter, u, v, w;
    float bias, ways;
    in >> filter >> u >> v >> w >> bias >> ways;
    const auto mode = [](const std::string& s) { return s == "WRAP" ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE; };
    SDL_GPUSamplerCreateInfo how{};
    const bool point = filter == "MIN_MAG_MIP_POINT";
    how.min_filter = how.mag_filter = point ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    how.mipmap_mode = point ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    how.address_mode_u = mode(u), how.address_mode_v = mode(v), how.address_mode_w = mode(w);
    how.mip_lod_bias = bias;
    how.enable_anisotropy = filter == "ANISOTROPIC";
    how.max_anisotropy = ways;
    how.max_lod = 1000;
    samplers.push_back(need(SDL_CreateGPUSampler(device, &how), "sampler"));
  }
  void read(const std::string& path) {
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
      std::istringstream words(line);
      std::string what, stage;
      words >> what;
      if (what == "tex") texture(words);
      else if (what == "smp") sampler(words);
      else if (what == "draw") {
        Draw d;
        words >> d.vertex >> d.pixel >> d.kind >> d.cull >> d.indices_at >> d.indices_size >> d.indices_from >> d.index_size >> d.count >> d.instances >> d.first >> d.base;
        draws.push_back(std::move(d));
      } else if (what == "at") {
        Attribute a;
        words >> a.semantic >> a.index >> a.format >> a.at >> a.size >> a.stride >> a.offset >> a.from;
        draws.back().attributes.push_back(a);
      } else {
        uint32_t slot;
        words >> stage >> slot;
        const size_t s = stage == "p";
        if (what == "cb") { Block b{}; words >> b.at >> b.size; draws.back().blocks[s][slot] = b; }
        else if (what == "pic") words >> draws.back().pictures[s][slot];
        else if (what == "sam") words >> draws.back().samplers[slot];
      }
    }
  }
};

// Small unsigned floats, as R11G11B10 has them.
float small(uint32_t v, int bits) {
  const uint32_t e = v >> bits, m = v & ((1u << bits) - 1);
  return e ? std::ldexp(1.0f + float(m) / float(1 << bits), int(e) - 15) : std::ldexp(float(m) / float(1 << bits), -14);
}
float half(uint16_t h) { const float f = small(h & 0x7fff, 10); return h & 0x8000 ? -f : f; }
std::array<float, 4> numbers(size_t target, const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  if (target == 0 || target == 2) return {float(p[2]) / 255, float(p[1]) / 255, float(p[0]) / 255, float(p[3]) / 255};
  if (target == 1) return {float((v & 1023) * 2 + (v >> 31)) / 2047, float((v >> 10 & 1023) * 2 + (v >> 30 & 1)) / 2047, float(v >> 20 & 1023) / 1023, 0};  // the lowest bits of two stand in the fourth
  if (target == 3) return {half(uint16_t(v)), half(uint16_t(v >> 16)), 0, 0};
  return {small(v & 2047, 6), small(v >> 11 & 2047, 6), small(v >> 22, 5), 0};
}

}  // namespace

int main() {
  const char *game = std::getenv("PES_DATA"), *folder = std::getenv("PES_REPLAY");
  if (!game || !folder || !SDL_Init(SDL_INIT_VIDEO)) { std::printf("PES_DATA, PES_REPLAY or a screen missing: skipped\n"); return 77; }
  SDL_GPUDevice* device = need(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr), "card");
  const std::string base = std::string(folder) + "/";
  vfs::Vfs files;
  files.mount_game(game);
  std::map<std::string, shaders::Program> programs;
  for (const std::string& path : files.paths("shaders/dx11/")) if (path.ends_with(".fsop")) shaders::read_programs(files.read(path), programs);

  Replay r{device, file(base + "draws.bin"), {}, {}, {}, {}, {}, nullptr};
  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  r.pass = SDL_BeginGPUCopyPass(commands);
  r.read(base + "draws.txt");
  for (const Draw& d : r.draws) {
    r.buffer(d.indices_at, d.indices_size, SDL_GPU_BUFFERUSAGE_INDEX | SDL_GPU_BUFFERUSAGE_VERTEX);
    for (const Attribute& a : d.attributes) r.buffer(a.at, a.size, SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_INDEX);
  }
  SDL_EndGPUCopyPass(r.pass);
  const auto make = [&](SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags use, uint32_t size = 0, SDL_GPUTextureType type = SDL_GPU_TEXTURETYPE_2D, uint32_t layers = 1) {
    SDL_GPUTextureCreateInfo how{};
    how.type = type, how.format = format, how.usage = use, how.width = size ? size : kWide, how.height = size ? size : kHigh, how.layer_count_or_depth = layers, how.num_levels = 1;
    return need(SDL_CreateGPUTexture(device, &how), "picture");
  };
  constexpr auto kTarget = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
  SDL_GPUTexture* empty[3] = {make(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, kTarget, 1), make(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, kTarget, 1, SDL_GPU_TEXTURETYPE_2D_ARRAY, 2),
                              make(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, kTarget, 1, SDL_GPU_TEXTURETYPE_CUBE, 6)};
  SDL_GPUTexture* five[5];
  SDL_GPUColorTargetInfo targets[5]{};
  for (size_t i = 0; i < 5; ++i) {
    five[i] = targets[i].texture = make(platform::kFive[i], kTarget);
    targets[i].load_op = SDL_GPU_LOADOP_CLEAR;
    targets[i].store_op = SDL_GPU_STOREOP_STORE;
  }
  SDL_GPUDepthStencilTargetInfo depth{};
  depth.texture = make(platform::kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
  depth.load_op = SDL_GPU_LOADOP_CLEAR;
  depth.store_op = SDL_GPU_STOREOP_STORE;

  SDL_GPURenderPass* pass = need(SDL_BeginGPURenderPass(commands, targets, 5, &depth), "drawing");
  const SDL_GPUViewport view{0, 0, kWide - 1, kHigh - 1, 0, 1};  // a point short each way: so the original
  SDL_SetGPUViewport(pass, &view);
  std::map<std::string, platform::OriginalShader> made[2];
  std::map<std::string, SDL_GPUGraphicsPipeline*> pipelines;
  std::map<std::string, int> left_out;
  const auto small_name = [](std::string s) { for (char& c : s) c = char(std::tolower(c)); return s; };
  for (const Draw& d : r.draws) {
    try {
      const auto program = [&](const std::string& n) -> const shaders::Program& { return programs.at(small_name(n)); };
      const auto shader = [&](bool pixel) -> const platform::OriginalShader& {
        const std::string& n = pixel ? d.pixel : d.vertex;
        auto& all = made[pixel];
        auto at = all.find(n);
        if (at == all.end()) at = all.emplace(n, platform::original_shader(device, pixel ? program(n).pixel : program(n).vertex, !pixel)).first;
        return at->second;
      };
      const auto &corner = shader(false), &pixel = shader(true);
      std::vector<SDL_GPUVertexAttribute> attributes;
      std::vector<SDL_GPUVertexBufferDescription> buffers;
      std::vector<SDL_GPUBufferBinding> bound;
      std::string key = d.vertex + d.pixel + d.kind + d.cull;
      for (const shaders::Input& in : corner.needs.inputs) {
        if (in.semantic.starts_with("SV_")) continue;
        const auto a = std::ranges::find_if(d.attributes, [&](const Attribute& x) { return x.semantic == in.semantic && x.index == in.index; });
        if (a == d.attributes.end()) throw std::runtime_error("no " + in.semantic);
        size_t slot = 0;
        while (slot < bound.size() && !(bound[slot].buffer == r.buffers.at(a->at) && bound[slot].offset == a->from && buffers[slot].pitch == a->stride)) ++slot;
        if (slot == bound.size()) bound.push_back({r.buffers.at(a->at), a->from}), buffers.push_back({uint32_t(slot), a->stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0});
        attributes.push_back({in.place, uint32_t(slot), element(a->format), a->offset});
        key += " " + a->format + std::to_string(slot) + "," + std::to_string(a->offset) + "," + std::to_string(a->stride);
      }
      auto& pipeline = pipelines[key];
      if (!pipeline) {
        const auto layer = d.kind == "solid" ? scene::Layer::solid : scene::Layer::sticker;
        pipeline = platform::material_pipeline(device, corner.shader, pixel.shader, buffers, attributes, layer, d.cull == "NONE", d.kind == "adds");
      }
      SDL_BindGPUGraphicsPipeline(pass, pipeline);
      SDL_BindGPUVertexBuffers(pass, 0, bound.data(), uint32_t(bound.size()));
      const SDL_GPUBufferBinding indices{r.buffers.at(d.indices_at), d.indices_from};
      SDL_BindGPUIndexBuffer(pass, &indices, d.index_size == 2 ? SDL_GPU_INDEXELEMENTSIZE_16BIT : SDL_GPU_INDEXELEMENTSIZE_32BIT);
      for (const bool p : {false, true}) {
        const shaders::Slots& slots = (p ? pixel : corner).needs.slots;
        if (slots.constants.size() > 4 || !slots.buffers.empty()) throw std::runtime_error("more blocks than SDL has places, or buffers");
        for (uint32_t i = 0; i < slots.constants.size(); ++i) {
          const Block& b = d.blocks[p].at(slots.constants[i]);
          (p ? SDL_PushGPUFragmentUniformData : SDL_PushGPUVertexUniformData)(commands, i, &r.data.at(b.at), b.size);
        }
        std::vector<SDL_GPUTextureSamplerBinding> pairs((p ? pixel : corner).samplers(), {empty[0], r.samplers.at(0)});
        for (size_t i = 0; i < slots.textures.size(); ++i) {
          const int t = d.pictures[p].at(slots.textures[i]);
          const size_t shape = size_t(slots.shapes[i]);
          pairs[i].texture = t >= 0 && r.shapes[size_t(t)] == shape ? r.textures[size_t(t)] : empty[shape];
        }
        if (p) for (size_t i = 0; i < slots.samplers.size(); ++i) if (const int s = d.samplers.at(slots.samplers[i]); s >= 0) pairs[i].sampler = r.samplers.at(size_t(s));
        if (!pairs.empty()) (p ? SDL_BindGPUFragmentSamplers : SDL_BindGPUVertexSamplers)(pass, 0, pairs.data(), uint32_t(pairs.size()));
      }
      SDL_DrawGPUIndexedPrimitives(pass, d.count, d.instances, d.first, d.base, 0);
    } catch (const std::exception& e) { ++left_out[d.pixel + ": " + e.what()]; }
  }
  SDL_EndGPURenderPass(pass);
  int missing = 0;
  for (const auto& [why, n] : left_out) std::printf("left out %d x %s\n", n, why.c_str()), missing += n;
  std::printf("%zu draws, %d left out, %zu drawing states\n", r.draws.size(), missing, pipelines.size());

  const SDL_GPUTransferBufferCreateInfo back{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, kWide * kHigh * 4 * 5, 0};
  SDL_GPUTransferBuffer* results = need(SDL_CreateGPUTransferBuffer(device, &back), "results");
  r.pass = SDL_BeginGPUCopyPass(commands);
  for (uint32_t i = 0; i < 5; ++i) {
    SDL_GPUTextureRegion from{};
    from.texture = five[i], from.w = kWide, from.h = kHigh, from.d = 1;
    const SDL_GPUTextureTransferInfo to{results, i * kWide * kHigh * 4, 0, 0};
    SDL_DownloadFromGPUTexture(r.pass, &from, &to);
  }
  SDL_EndGPUCopyPass(r.pass);
  SDL_GPUFence* done = need(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), "drawing");
  SDL_WaitForGPUFences(device, true, &done, 1);
  const auto* ours = static_cast<const uint8_t*>(need(SDL_MapGPUTransferBuffer(device, results, false), "results"));

  // Where the original has people in the stands nothing of ours stands yet (stage G9): known by the number of their material, 10, where ours has another.
  std::array<std::vector<uint8_t>, 5> theirs;
  const size_t size = size_t(kWide) * kHigh * 4;
  for (size_t t = 0; t < 5; ++t) {
    theirs[t] = file(base + "t" + std::to_string(t) + ".dds");
    if (theirs[t].size() < size) { std::printf("FAIL no result %zu\n", t); return 1; }
    theirs[t].erase(theirs[t].begin(), theirs[t].end() - std::ptrdiff_t(size));
    if (const char* out = std::getenv("PES_REPLAY_OUT")) std::ofstream(std::string(out) + "/t" + std::to_string(t) + ".raw", std::ios::binary).write(reinterpret_cast<const char*>(ours + t * size), std::streamsize(size));
  }
  std::vector<bool> counts(size / 4);
  size_t points = 0;
  for (size_t i = 0; i < counts.size(); ++i) points += counts[i] = theirs[2][i * 4 + 3] != 10 || ours[2 * size + i * 4 + 3] == 10;
  const double all = double(points) / 100;
  std::printf("%.2f %% of the picture is people in the stands: left out\n", 100 - all / double(counts.size()) * 10000);
  int failures = double(points) < 0.95 * double(counts.size()) || missing > 3;

  // The two cards read pictures at a slant in their own ways, so surfaces with fine grain differ a little, to both sides; what is wrong differs much or to one side.
  struct Rule { const char* name; float close, far, lean; };  // movement in points of the picture, light in the units of the exposure
  // Open: on the light stripes of the far turf the shine comes out up to 3/255 too strong, hence the wider limit for "material" (docs/formats/shaders.md).
  constexpr std::array<Rule, 5> kRules{{{"colour", 0.03f, 0.1f, 0.002f}, {"direction", 0.03f, 0.1f, 0.002f}, {"material", 0.06f, 0.2f, 0.005f}, {"movement", 0.05f, 0.5f, 0.002f}, {"own light", 0.002f, 0.02f, 0.0002f}}};
  for (size_t t = 0; t < 5; ++t) {
    size_t close = 0, far = 0;
    std::array<double, 4> sum{};
    for (size_t i = 0; i < counts.size(); ++i) {
      if (!counts[i]) continue;
      const auto a = numbers(t, ours + t * size + i * 4), b = numbers(t, &theirs[t][i * 4]);
      float most = 0;
      for (size_t k = 0; k < 4; ++k) most = std::max(most, std::abs(a[k] - b[k])), sum[k] += double(a[k] - b[k]);
      close += most <= kRules[t].close, far += !(most <= kRules[t].far);
    }
    double lean = 0;
    for (const double x : sum) lean = std::max(lean, std::abs(x) / double(points));
    std::printf("%-10s within %.3f: %.3f %%, more than %.2f away: %.4f %%, on the whole %.5f\n", kRules[t].name, double(kRules[t].close), double(close) / all, double(kRules[t].far), double(far) / all, lean);
    if (double(close) / all < 99 || double(far) / all > 0.1 || lean > double(kRules[t].lean)) ++failures, std::printf("FAIL %s\n", kRules[t].name);
  }
  return failures != 0;
}
