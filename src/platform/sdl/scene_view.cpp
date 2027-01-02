#include "scene_view.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "anim/animation_data.h"
#include "gpu.h"
#include "menu_renderer.h"
#include "mods_report.h"
#include "pc/exe_tables.h"
#include "scene/faces.h"
#include "scene/player.h"
#include "scene_renderer.h"
#include "scene/stadium.h"

namespace pes::platform {
namespace {

using scene::Point;
constexpr uint32_t kWidth = 1280, kHeight = 720;
constexpr float kDegree = 0.0174532925f;
// Left and right go through these, up and down through all clips of the game.
constexpr std::array<const char*, 16> kChosen{"run_3_3", "run_4_4", "run_2_2", "run_1_1", "idle", "run_3_0_135", "dribblerun_3_3_000_y0_out_ver13", "feintrun_scissorsin_3_3_045_in",
                                              "kick_long_3_0_y0_stagger_l_000", "head_y04_3_0_000_crouch", "sliding_3_0_000", "tackleshoulder_3_3", "gkdeflect_s03_0_0_y06",
                                              "dm_goal_Knee_slide01", "dm_goal_archer", "idle_0_1_000_pain_sign"};
constexpr const char* kKeys =
    "left / right: next of 16 chosen clips     up / down: next of all clips     space: stop, go on     , / .: one frame back, on\n"
    "S: slow motion     C: next camera     drag with the mouse, wheel: turn and come closer     1 to 6: colour of the skin     K: next kit     Esc: close\n";

class Show {
 public:
  Show(const std::string& data_dir, const PlayerView& options) : assets_(files_) {
    files_.mount_game(data_dir);
    if (!options.mods.empty()) tell_mods(vfs::mount_mods(files_, options.mods), options.mods);
    names_ = read_clip_names(data_dir + "/../PES2021.exe");
    animation_ = anim::load_animation_data(files_, names_);
    rig_ = std::make_unique<scene::Rig>(assets_);
    const GestureNames gestures = read_gesture_names(data_dir + "/../PES2021.exe");
    faces_ = std::make_unique<scene::Faces>(assets_, *rig_, gestures.faces, gestures.face_adds);
    scene_.instances = {{}};
    const auto [stadium, occasion] = scene::ground_of(options.ground);
    const scene::Stadium around = scene::stadium(files_, assets_, stadium, occasion);
    for (const std::string& m : around.missing) std::printf("not there: %s\n", m.c_str());
    scene_.instances.insert(scene_.instances.end(), around.instances.begin(), around.instances.end());
    wardrobe_ = std::make_unique<scene::Wardrobe>(assets_);
    for (const auto& [name, record] : wardrobe_->records().all())
      if (const size_t end = name.find("_DEF_1st_realUni"); end != std::string::npos) teams_.push_back(uint32_t(std::stoul(name.substr(0, end))));
    std::ranges::sort(teams_);
    team_ = size_t(std::ranges::find(teams_, look_.team) - teams_.begin()) % std::max<size_t>(teams_.size(), 1);
    look_.number = 10, look_.name = "ORIGINAL";
    dress();
    camera_ = std::clamp(options.camera, 0, 3);
    if (options.clip.empty()) choose(0);
    else if (!play(options.clip)) throw std::runtime_error("no clip " + options.clip);
  }

  void choose(int step) { chosen_ = (chosen_ + step + int(kChosen.size())) % int(kChosen.size()); play(kChosen[size_t(chosen_)]); }
  void step_all(int step) { start((clip_ + animation_.clips.size() + size_t(step)) % animation_.clips.size()); }
  void dress(int kits = 0, int skin = 0) {
    if (skin) look_.skin = skin;
    if (!teams_.empty() && kits) team_ = (team_ + size_t(kits)) % teams_.size(), look_.team = teams_[team_];
    scene_.instances[0].model = scene::player(assets_, *rig_, *wardrobe_, look_);
    shape_ = scene::face_shape_of(assets_, look_.face);
  }
  void next_camera() { camera_ = (camera_ + 1) % 4; turn_ = 0, lift_ = 0, closer_ = 1; }
  void orbit(float x, float y) { turn_ -= x * 0.3f, lift_ = std::clamp(lift_ + y * 0.3f, -30.0f, 70.0f); }
  void zoom(float steps) { closer_ = std::clamp(closer_ * std::pow(0.9f, steps), 0.15f, 4.0f); }
  void stop_or_go() { stands_ = !stands_; }
  void slow() { speed_ = speed_ == 1 ? 0.2f : 1; }
  void one_frame(float step) { stands_ = true; frame_ = std::clamp(frame_ + step, 0.0f, float(clip().frames)); }

  const scene::Scene& at(float seconds) {
    if (!stands_) frame_ += seconds * speed_ * anim::kFramesPerSecond;
    while (frame_ >= float(clip().frames)) {  // he goes on from where the clip left him
      const auto [place, facing] = standing(float(clip().frames));
      from_ = place, facing_ = facing, frame_ -= float(std::max(clip().frames, 1));
      if (std::hypot(from_.x, from_.z) > 28) from_ = {0, 0, 0}, facing_ = 90;
    }
    const auto [place, facing] = standing(frame_);
    scene_.instances[0].bones = rig_->bend(clip().pose_at(frame_), place, facing);
    faces_->move(scene_.instances[0].bones, shape_, {}, {}, 0);  // at rest, his eyes at their own place
    look_at(place, facing);
    return scene_;
  }
  std::string title() const {
    char text[200];
    std::snprintf(text, sizeof text, "%s   %.0f / %d   kit of team %u", names_[clip_].c_str(), double(frame_), clip().frames, look_.team);
    return text;
  }

 private:
  const anim::Clip& clip() const { return animation_.clips[clip_]; }
  void start(size_t clip) { clip_ = clip, frame_ = 0, from_ = {0, 0, 0}, facing_ = 90; }
  bool play(const std::string& name) {
    const auto it = std::find(names_.begin(), names_.end(), name);
    if (it != names_.end()) start(size_t(it - names_.begin()));
    return it != names_.end();
  }
  std::pair<Point, float> standing(float frame) const {
    const Point way = clip().way_at(frame);
    const float s = std::sin(facing_ * kDegree), c = std::cos(facing_ * kDegree);
    return {{from_.x + way.x * c + way.z * s, 0, from_.z - way.x * s + way.z * c}, facing_ + clip().turn_at(frame)};
  }
  void look_at(const Point& place, float facing) {
    // Distance, height of the eye, direction from him in degrees, lens, height looked at: beside him, before him, his face, as television shows a match.
    struct View { float far, high, way, lens, at; bool with_him; };
    static constexpr View kViews[] = {{4.6f, 1.5f, 20, 32, 0.95f, false}, {3.6f, 1.2f, 15, 32, 0.95f, true}, {1.3f, 1.7f, 12, 28, 1.62f, true}, {34, 15, 0, 20, 0.5f, false}};
    const View& v = kViews[camera_];
    const float way = (v.way + turn_ + (v.with_him ? facing : 0)) * kDegree, far = v.far * closer_, lift = lift_ * kDegree;
    scene_.camera.target = {place.x, v.at, place.z};
    scene_.camera.eye = {place.x + far * std::sin(way) * std::cos(lift), std::max(0.1f, v.at + (v.high - v.at) * closer_ + far * std::sin(lift)), place.z + far * std::cos(way) * std::cos(lift)};
    scene_.camera.angle = v.lens;
    scene_.camera.nearest = std::min(0.3f, far * 0.2f);
    scene_.shadow_middle = {place.x, 0.9f, place.z};
    scene_.shadow_reach = 2.5f;
  }

  vfs::Vfs files_;
  scene::Assets assets_;
  std::vector<std::string> names_;
  std::vector<uint32_t> teams_;  // with textures of their own
  anim::AnimationData animation_;
  std::unique_ptr<scene::Rig> rig_;
  std::unique_ptr<scene::Faces> faces_;
  scene::FaceShape shape_;
  std::unique_ptr<scene::Wardrobe> wardrobe_;
  scene::Scene scene_;
  scene::Look look_;
  size_t clip_ = 0, team_ = 0;
  int chosen_ = 0, camera_ = 0;
  Point from_{};
  float facing_ = 90, frame_ = 0, speed_ = 1, turn_ = 0, lift_ = 0, closer_ = 1;
  bool stands_ = false;
};

void save(const std::vector<uint8_t>& rgba, const std::string& path) {
  SDL_Surface* s = SDL_CreateSurfaceFrom(int(kWidth), int(kHeight), SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(rgba.data()), int(kWidth * 4));
  const bool written = s && SDL_SaveBMP(s, path.c_str());
  SDL_DestroySurface(s);
  if (!written) gpu::fail(path.c_str());
  std::printf("wrote %s\n", path.c_str());
}

int without_window(Show& show, const PlayerView& o) {
  using Clock = std::chrono::steady_clock;
  SDL_GPUDevice* device = menu_device();
  {
    SceneRenderer renderer(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    std::vector<uint8_t> last;
    double all = 0, worst = 0;
    for (long i = 0; i < std::max(o.frames, 1L); ++i) {
      const auto begin = Clock::now();
      const scene::Scene& scene = show.at(1.0f / 60);
      last = gpu::picture_of(device, kWidth, kHeight, [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target) { renderer.draw(commands, scene, target, kWidth, kHeight); });
      const double ms = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
      if (i) all += ms, worst = std::max(worst, ms);  // the first brings everything to the card
    }
    std::printf("%s; %zu MB on the card", show.title().c_str(), renderer.bytes() >> 20);
    if (o.frames > 1) std::printf("; a picture took %.2f ms, at most %.2f ms, with fetching it back", all / double(o.frames - 1), worst);
    std::printf("\n");
    if (!o.snapshot.empty()) save(last, o.snapshot);
  }
  SDL_DestroyGPUDevice(device);
  return 0;
}

void key(Show& show, SDL_Keycode k, bool& open) {
  switch (k) {
    case SDLK_ESCAPE: open = false; break;
    case SDLK_LEFT: show.choose(-1); break;
    case SDLK_RIGHT: show.choose(1); break;
    case SDLK_UP: show.step_all(1); break;
    case SDLK_DOWN: show.step_all(-1); break;
    case SDLK_SPACE: show.stop_or_go(); break;
    case SDLK_COMMA: show.one_frame(-1); break;
    case SDLK_PERIOD: show.one_frame(1); break;
    case SDLK_S: show.slow(); break;
    case SDLK_C: show.next_camera(); break;
    case SDLK_K: show.dress(1); break;
    default: if (k >= SDLK_1 && k <= SDLK_6) show.dress(0, int(k - SDLK_0));
  }
}

int in_window(Show& show) {
  SDL_GPUDevice* device = menu_device();
  SDL_Window* window = gpu::need(SDL_CreateWindow("PES 2021", int(kWidth), int(kHeight), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), "window");
  if (!SDL_ClaimWindowForGPUDevice(device, window)) gpu::fail("window for the graphics card");
  std::printf("%s", kKeys);
  {
    SceneRenderer renderer(device, SDL_GetGPUSwapchainTextureFormat(device, window));
    uint64_t before = SDL_GetTicksNS(), counted = before;
    long all = 0;
    int pictures = 0;
    for (bool open = true; open;) {
      for (SDL_Event e; SDL_PollEvent(&e);) {
        if (e.type == SDL_EVENT_QUIT) open = false;
        if (e.type == SDL_EVENT_KEY_DOWN) key(show, e.key.key, open);
        if (e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_LMASK)) show.orbit(e.motion.xrel, e.motion.yrel);
        if (e.type == SDL_EVENT_MOUSE_WHEEL) show.zoom(e.wheel.y);
      }
      SDL_GPUCommandBuffer* commands = gpu::need(SDL_AcquireGPUCommandBuffer(device), "commands");
      SDL_GPUTexture* target = nullptr;
      uint32_t width = 0, height = 0;
      if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &target, &width, &height)) gpu::fail("picture of the window");
      const uint64_t now = SDL_GetTicksNS();
      const scene::Scene& scene = show.at(std::min(float(now - before) * 1e-9f, 0.1f));
      before = now;
      if (target) renderer.draw(commands, scene, target, width, height), ++pictures, ++all;
      else SDL_Delay(10);  // hidden
      if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("drawing");
      if (now - counted >= 500'000'000) {
        const std::string title = show.title() + "   " + std::to_string(int(std::lround(pictures * 1e9 / double(now - counted)))) + " pictures a second";
        SDL_SetWindowTitle(window, title.c_str());
        counted = now, pictures = 0;
      }
    }
    std::printf("%ld pictures\n", all);
  }
  SDL_ReleaseWindowFromGPUDevice(device, window);
  SDL_DestroyWindow(window);
  SDL_DestroyGPUDevice(device);
  return 0;
}

}  // namespace

int run_player_view(const std::string& data_dir, const PlayerView& options) {
  if (!SDL_Init(SDL_INIT_VIDEO)) gpu::fail("SDL_Init");
  const auto show = std::make_unique<Show>(data_dir, options);
  const int result = options.frames >= 0 || !options.snapshot.empty() ? without_window(*show, options) : in_window(*show);
  SDL_Quit();
  return result;
}

}  // namespace pes::platform
