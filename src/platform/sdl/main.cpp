// Track C host skeleton (guide milestone 2): SDL3 window, input, GPU-cleared screen.
// The only place OS and graphics APIs appear (guide section 10.2).
// --frames N exits after N presented frames so the skeleton can be checked without a person.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    long max_frames = -1;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "--frames") == 0) max_frames = std::strtol(argv[i + 1], nullptr, 10);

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
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, nullptr, nullptr)) {
            std::fprintf(stderr, "swapchain: %s\n", SDL_GetError());
            return 1;
        }
        if (target) {  // null while minimised
            SDL_GPUColorTargetInfo color{};
            color.texture = target;
            color.clear_color = {0.05f, 0.30f, 0.12f, 1.0f};  // pitch green
            color.load_op = SDL_GPU_LOADOP_CLEAR;
            color.store_op = SDL_GPU_STOREOP_STORE;
            SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &color, 1, nullptr));
            ++frames;
        }
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    std::printf("presented %ld frames\n", frames);
    SDL_ReleaseWindowFromGPUDevice(gpu, window);
    SDL_DestroyGPUDevice(gpu);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
