// Track C host skeleton (guide milestone 2): SDL3 window, input, GPU-cleared screen.
// The only place OS and graphics APIs appear (guide section 10.2).
// --frames N exits after N presented frames so the skeleton can be checked without a person.
// Milestone 4: --data <dir> --show <vfs path> mounts the CPKs, reads an ftex through the VFS and
// blits it (scaled to fit) onto the swapchain. --snapshot <bmp> also writes the last frame
// (rendered a second time into an offscreen RGBA8 texture) so pixels can be checked without a person.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "formats/ftex/ftex.h"
#include "career_cli.h"
#include "group_cli.h"
#include "season_cli.h"
#include "construct_cli.h"
#include "match_cli.h"
#include "ml_cli.h"
#include "vfs/vfs.h"

static const float kClear[4] = {0.05f, 0.30f, 0.12f, 1.0f};  // pitch green

static bool bc_format(pes::ftex::PixelFormat f, SDL_GPUTextureFormat* out) {
    using F = pes::ftex::PixelFormat;
    switch (f) {
        case F::BC1: *out = SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM; return true;
        case F::BC2: *out = SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM; return true;
        case F::BC3: *out = SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM; return true;
        case F::BC4: *out = SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM; return true;
        case F::BC5: *out = SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM; return true;
        case F::BC7: *out = SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM; return true;
        default: return false;
    }
}

// Aspect-preserving fit of (w,h) into (tw,th), centred.
static SDL_Rect fit_rect(uint32_t w, uint32_t h, uint32_t tw, uint32_t th) {
    const double s = std::min(double(tw) / w, double(th) / h);
    const int dw = std::max(1, int(w * s)), dh = std::max(1, int(h * s));
    return SDL_Rect{int(tw - dw) / 2, int(th - dh) / 2, dw, dh};
}

static void blit(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src, uint32_t sw, uint32_t sh, SDL_GPUTexture* dst,
                 uint32_t dw, uint32_t dh) {
    const SDL_Rect r = fit_rect(sw, sh, dw, dh);
    SDL_GPUBlitInfo b{};
    b.source.texture = src;
    b.source.w = sw;
    b.source.h = sh;
    b.destination.texture = dst;
    b.destination.x = uint32_t(r.x);
    b.destination.y = uint32_t(r.y);
    b.destination.w = uint32_t(r.w);
    b.destination.h = uint32_t(r.h);
    b.load_op = SDL_GPU_LOADOP_LOAD;
    b.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(cmd, &b);
}

// Renders the same frame into an offscreen RGBA8 texture, downloads it, prints checksum and the
// number of pixels that differ from the clear colour, optionally saves a BMP.
static bool snapshot(SDL_GPUDevice* gpu, SDL_GPUTexture* src, uint32_t sw, uint32_t sh, uint32_t w, uint32_t h,
                     const char* bmp) {
    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = w;
    ti.height = h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    SDL_GPUTexture* off = SDL_CreateGPUTexture(gpu, &ti);
    SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, w * h * 4, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(gpu, &bi);
    if (!off || !tb) {
        std::fprintf(stderr, "snapshot setup: %s\n", SDL_GetError());
        return false;
    }
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUColorTargetInfo ct{};
    ct.texture = off;
    ct.clear_color = {kClear[0], kClear[1], kClear[2], kClear[3]};
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr));
    if (src) blit(cmd, src, sw, sh, off, w, h);
    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion reg{};
    reg.texture = off;
    reg.w = w;
    reg.h = h;
    reg.d = 1;
    SDL_GPUTextureTransferInfo xi{tb, 0, 0, 0};
    SDL_DownloadFromGPUTexture(cp, &reg, &xi);
    SDL_EndGPUCopyPass(cp);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(gpu, fence);
    const uint8_t* px = static_cast<const uint8_t*>(SDL_MapGPUTransferBuffer(gpu, tb, false));
    if (!px) {
        std::fprintf(stderr, "snapshot map: %s\n", SDL_GetError());
        return false;
    }
    uint8_t bg[3];
    for (int i = 0; i < 3; ++i) bg[i] = uint8_t(kClear[i] * 255.0f + 0.5f);
    uint64_t fnv = 1469598103934665603ull, diff = 0;
    for (size_t i = 0; i < size_t(w) * h; ++i) {
        const uint8_t* p = px + i * 4;
        for (int k = 0; k < 4; ++k) fnv = (fnv ^ p[k]) * 1099511628211ull;
        bool same = true;
        for (int k = 0; k < 3; ++k) same = same && std::abs(int(p[k]) - int(bg[k])) <= 1;
        if (!same) ++diff;
    }
    std::printf("snapshot %ux%u fnv1a64=%016llx non-background pixels=%llu of %llu\n", w, h,
                (unsigned long long)fnv, (unsigned long long)diff, (unsigned long long)w * h);
    bool ok = true;
    if (bmp) {
        SDL_Surface* sf = SDL_CreateSurfaceFrom(int(w), int(h), SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(px), int(w * 4));
        ok = sf && SDL_SaveBMP(sf, bmp);
        if (!ok) std::fprintf(stderr, "SDL_SaveBMP: %s\n", SDL_GetError());
        else std::printf("wrote %s\n", bmp);
        SDL_DestroySurface(sf);
    }
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    SDL_ReleaseGPUTransferBuffer(gpu, tb);
    SDL_ReleaseGPUTexture(gpu, off);
    return ok;
}

int main(int argc, char** argv) {
    long max_frames = -1;
    const char *data_dir = nullptr, *show = nullptr, *snap_path = nullptr, *season = nullptr, *keys = nullptr, *groups = nullptr, *records = nullptr, *knockouts = nullptr, *continental = nullptr, *kick = nullptr, *saves = nullptr, *script = nullptr, *language = nullptr;
    bool career = false;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--frames") == 0) max_frames = std::strtol(argv[i + 1], nullptr, 10);
        if (std::strcmp(argv[i], "--data") == 0) data_dir = argv[i + 1];
        if (std::strcmp(argv[i], "--show") == 0) show = argv[i + 1];
        if (std::strcmp(argv[i], "--snapshot") == 0) snap_path = argv[i + 1];
        if (std::strcmp(argv[i], "--season") == 0) season = argv[i + 1];
        if (std::strcmp(argv[i], "--keys") == 0) keys = argv[i + 1];
        if (std::strcmp(argv[i], "--groups") == 0) groups = argv[i + 1];
        if (std::strcmp(argv[i], "--records") == 0) records = argv[i + 1];
        if (std::strcmp(argv[i], "--knockouts") == 0) knockouts = argv[i + 1];
        if (std::strcmp(argv[i], "--continental") == 0) continental = argv[i + 1];
        if (std::strcmp(argv[i], "--kick") == 0) kick = argv[i + 1];
        if (std::strcmp(argv[i], "--saves") == 0) saves = argv[i + 1];
        if (std::strcmp(argv[i], "--script") == 0) script = argv[i + 1];
        if (std::strcmp(argv[i], "--language") == 0) language = argv[i + 1];
    }
    for (int i = 1; i < argc; ++i) career = career || std::strcmp(argv[i], "--career") == 0;
    if (career) {  // a career in the terminal (docs/career-program.md): no window, no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--career needs --data <dir>, the Data folder of the installed game\n");
            return 2;
        }
        pes::platform::CareerProgram p{data_dir, saves ? saves : "", script ? script : ""};
        if (language) p.language = language;
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "--plain") == 0) p.editing = false;
            if (std::strcmp(argv[i], "--no-log") == 0) p.log = false;
        }
        if (!saves) {  // the place the system gives a program for its files
            char* own = SDL_GetPrefPath("pes_host", "career");
            if (!own) {
                std::fprintf(stderr, "no folder for the saves (%s); name one with --saves <dir>\n", SDL_GetError());
                return 1;
            }
            p.saves_dir = own;
            SDL_free(own);
        }
        return pes::platform::run_career(p);
    }
    for (int i = 1; i + 2 < argc; ++i)
        if (std::strcmp(argv[i], "--construct") == 0) {  // headless: --data <dir> --construct <base dump> <club id> (hybrid World, K5w)
            if (!data_dir) {
                std::fprintf(stderr, "--construct needs --data <dir>\n");
                return 2;
            }
            return pes::platform::run_construct(data_dir, argv[i + 1], uint32_t(std::strtoul(argv[i + 2], nullptr, 10)), 1);
        }
    for (int i = 1; i + 2 < argc; ++i)
        if (std::strcmp(argv[i], "--ml-days") == 0) {  // headless: --data <dir> --ml-days <dump> <n>
            if (!data_dir) {
                std::fprintf(stderr, "--ml-days needs --data <dir>\n");
                return 2;
            }
            return pes::platform::run_ml_days(data_dir, argv[i + 1], int(std::strtol(argv[i + 2], nullptr, 10)));
        }
    if (season) {  // headless: no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--season needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_season(data_dir, season, keys ? keys : "");
    }
    if (kick) {  // headless: no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--kick needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_kick(data_dir, kick);
    }
    if (continental) {  // headless: no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--continental needs --data <dir> (optional --records <club_ranking fixture>)\n");
            return 2;
        }
        return pes::platform::run_continental(data_dir, continental, records ? records : "");
    }
    if (knockouts) {  // headless: no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--knockouts needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_knockouts(data_dir, knockouts);
    }
    if (groups) {  // headless: no SDL init
        if (!data_dir) {
            std::fprintf(stderr, "--groups needs --data <dir> (optional --records <club_ranking fixture>)\n");
            return 2;
        }
        return pes::platform::run_groups(data_dir, groups, records ? records : "");
    }
    if (show && !data_dir) {
        std::fprintf(stderr, "--show needs --data <dir>\n");
        return 2;
    }
    pes::ftex::Texture tex;
    if (data_dir) {
        try {
            pes::vfs::Vfs vfs;
            vfs.mount_game(data_dir);
            std::printf("vfs: %zu archives, %zu files, %zu duplicate paths overridden, %zu failed\n", vfs.archive_count(),
                        vfs.file_count(), vfs.duplicate_count(), vfs.failed().size());
            for (const auto& f : vfs.failed()) std::printf("  failed: %s\n", f.c_str());
            if (show) {
                const auto bytes = vfs.read(show);
                tex = pes::ftex::parse(bytes.data(), bytes.size());
                std::printf("ftex %s: %ux%u, %u mips, from %s\n", show, tex.width, tex.height, tex.mip_count,
                            vfs.source(show).c_str());
                if (tex.cube || tex.depth != 1 || tex.mips.empty()) throw std::runtime_error("not a plain 2D texture");
            }
        } catch (const std::exception& e) {
            std::fprintf(stderr, "load failed: %s\n", e.what());
            return 1;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("pes host", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_GPUDevice* gpu = SDL_CreateGPUDevice(
        SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL,
        false, nullptr);
    if (!window || !gpu || !SDL_ClaimWindowForGPUDevice(gpu, window)) {
        std::fprintf(stderr, "window/GPU setup: %s\n", SDL_GetError());
        return 1;
    }
    std::printf("gpu driver: %s\n", SDL_GetGPUDeviceDriver(gpu));

    SDL_GPUTexture* shown = nullptr;
    if (show) {
        SDL_GPUTextureFormat fmt;
        if (!bc_format(tex.format, &fmt) ||
            !SDL_GPUTextureSupportsFormat(gpu, fmt, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
            std::fprintf(stderr, "GPU cannot sample ftex format id %u (BC format unsupported); no CPU decoder yet\n",
                         tex.raw_format);
            return 3;
        }
        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = fmt;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = tex.width;
        ti.height = tex.height;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;  // mip 0 only
        shown = SDL_CreateGPUTexture(gpu, &ti);
        const auto& m0 = tex.mips[0];
        SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(m0.size()), 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(gpu, &bi);
        void* dst = tb ? SDL_MapGPUTransferBuffer(gpu, tb, false) : nullptr;
        if (!shown || !dst) {
            std::fprintf(stderr, "texture upload setup: %s\n", SDL_GetError());
            return 1;
        }
        std::memcpy(dst, m0.data(), m0.size());
        SDL_UnmapGPUTransferBuffer(gpu, tb);
        SDL_GPUCommandBuffer* up = SDL_AcquireGPUCommandBuffer(gpu);
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(up);
        SDL_GPUTextureTransferInfo src{tb, 0, 0, 0};
        SDL_GPUTextureRegion reg{};
        reg.texture = shown;
        reg.w = tex.width;
        reg.h = tex.height;
        reg.d = 1;
        SDL_UploadToGPUTexture(cp, &src, &reg, false);
        SDL_EndGPUCopyPass(cp);
        SDL_SubmitGPUCommandBuffer(up);
        SDL_ReleaseGPUTransferBuffer(gpu, tb);
    }
    int exit_code = 0;

    long frames = 0;
    bool running = true;
    while (running && (max_frames < 0 || frames < max_frames)) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) running = false;
        }
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) {
            std::fprintf(stderr, "command buffer: %s\n", SDL_GetError());
            return 1;
        }
        SDL_GPUTexture* target = nullptr;
        uint32_t tw = 0, th = 0;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, &tw, &th)) {
            std::fprintf(stderr, "swapchain: %s\n", SDL_GetError());
            return 1;
        }
        if (target) {  // null while minimised
            SDL_GPUColorTargetInfo color{};
            color.texture = target;
            color.clear_color = {kClear[0], kClear[1], kClear[2], kClear[3]};
            color.load_op = SDL_GPU_LOADOP_CLEAR;
            color.store_op = SDL_GPU_STOREOP_STORE;
            SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &color, 1, nullptr));
            if (shown) blit(cmd, shown, tex.width, tex.height, target, tw, th);
            ++frames;
            if ((show || snap_path) && frames == max_frames) {
                SDL_SubmitGPUCommandBuffer(cmd);
                cmd = nullptr;
                if (!snapshot(gpu, shown, tex.width, tex.height, tw, th, snap_path)) exit_code = 1;
            }
        }
        if (cmd) SDL_SubmitGPUCommandBuffer(cmd);
    }
    std::printf("presented %ld frames\n", frames);
    SDL_WaitForGPUIdle(gpu);
    if (shown) SDL_ReleaseGPUTexture(gpu, shown);
    SDL_ReleaseWindowFromGPUDevice(gpu, window);
    SDL_DestroyGPUDevice(gpu);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exit_code;
}
