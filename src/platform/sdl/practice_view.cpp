#include "practice_view.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <stdexcept>
#include <vector>

#include "match/pitch_math.h"
#include "gpu.h"
#include "match_cli.h"
#include "match_picture.h"
#include "menu_renderer.h"
#include "pc/career_names.h"

namespace pes::platform {
namespace {
constexpr int kWidth = 1280, kHeight = 860;
constexpr float kWhole = 11.0f, kNear = 32.0f;   // pixels per metre
constexpr float kDeadZone = 0.12f;
constexpr float kCircle = 9.15f;                 // metres, from the laws of the game; only drawn
constexpr int kTraces = 54;                      // frames of the ball's way that stay visible
constexpr float kKeeperX = 51.0f;                // where he stands when no file says it

struct Colour { uint8_t r, g, b, a = 255; };
constexpr Colour kGrass{38, 110, 52}, kLine{225, 235, 225}, kShirt{40, 90, 220}, kKeepers{215, 90, 30}, kOther{200, 50, 50}, kSkin{235, 200, 170}, kBoot{20, 20, 20}, kBall{255, 255, 255}, kShadow{15, 50, 22}, kText{255, 255, 255}, kWarning{255, 210, 60};

struct Key { SDL_Scancode key; SDL_GamepadButton button; Pad::Button is; const char* word; };
constexpr std::array<Key, 9> kKeys{{{SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH, Pad::short_pass, "short_pass"}, {SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST, Pad::long_pass, "long_pass"},
                                    {SDL_SCANCODE_I, SDL_GAMEPAD_BUTTON_NORTH, Pad::through_pass, "through_pass"}, {SDL_SCANCODE_J, SDL_GAMEPAD_BUTTON_WEST, Pad::shoot, "shoot"},
                                    {SDL_SCANCODE_LSHIFT, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, Pad::sprint, "sprint"}, {SDL_SCANCODE_Q, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, Pad::modifier, "modifier"},
                                    {SDL_SCANCODE_C, SDL_GAMEPAD_BUTTON_RIGHT_STICK, Pad::close, "close"},
                                    {SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH, Pad::press, "press"}, {SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST, Pad::slide, "slide"}}};   // the same buttons without the ball
struct Trigger { SDL_Scancode key; SDL_GamepadAxis axis; Pad::Button is; const char* word; };
constexpr std::array<Trigger, 2> kTriggers{{{SDL_SCANCODE_SPACE, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, Pad::steady, "steady"}, {SDL_SCANCODE_E, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, Pad::manual, "manual"}}};

// Up on the stick is the far touchline, right the goal at +x: a direction on the pitch is counted from z towards x, and z points down on the screen.
Stick stick_of(float right, float down) {
  const float strength = std::min(std::hypot(right, down), 1.0f);
  if (strength < kDeadZone) return {};
  return {math::wrapped_degrees(std::atan2(right, down) * 57.29578f), strength};
}

Pad held(SDL_Gamepad* controller, bool keyboard) {
  static constexpr std::array<bool, SDL_SCANCODE_COUNT> kNone{};
  const bool* keys = keyboard ? SDL_GetKeyboardState(nullptr) : kNone.data();
  const auto axis = [&](SDL_GamepadAxis a) { return controller ? static_cast<float>(SDL_GetGamepadAxis(controller, a)) / 32767.0f : 0.0f; };
  const auto pair = [&](SDL_Scancode less, SDL_Scancode more) { return static_cast<float>(keys[more]) - static_cast<float>(keys[less]); };
  Pad pad;
  for (const Key& k : kKeys)
    if (keys[k.key] || (controller && SDL_GetGamepadButton(controller, k.button))) pad.buttons |= k.is;
  for (const Trigger& t : kTriggers)
    if (keys[t.key] || axis(t.axis) > 0.5f) pad.buttons |= t.is;
  pad.sticks[0] = stick_of(axis(SDL_GAMEPAD_AXIS_LEFTX) + pair(SDL_SCANCODE_A, SDL_SCANCODE_D),
                           axis(SDL_GAMEPAD_AXIS_LEFTY) + pair(SDL_SCANCODE_W, SDL_SCANCODE_S));
  pad.sticks[1] = stick_of(axis(SDL_GAMEPAD_AXIS_RIGHTX) + pair(SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT), axis(SDL_GAMEPAD_AXIS_RIGHTY) + pair(SDL_SCANCODE_UP, SDL_SCANCODE_DOWN));
  return pad;
}

constexpr const char* kPositions[] = {"GK", "CB", "LB", "RB", "DMF", "CMF", "LMF", "RMF", "AMF", "LWF", "RWF", "SS", "CF"};

const char* name_of(int32_t action) {
  switch (action) {
    case 2: return "runs";
    case 3: return "runs, eyes on the ball";
    case 4: return "dribbles";
    case 7: return "takes the ball";
    case 8: return "kicks high";
    case 9: return "passes along the ground";
    case 10: return "shoots";
    case 11: case 12: return "slides";
    case 13: return "tackles";
    case 14: return "blocks";
    case 16: return "staggers";
    case 17: return "falls";
    case 18: return "skill move";
    case 20: return "is surprised";
    case 21: return "gets out of the way";
    case 53: return "waits at the penalty mark";
    case 54: return "takes the penalty";
    case 72: return "in a duel";
    default: return "?";
  }
}

class Picture {
 public:
  Picture(SDL_Renderer* renderer, const Practice& practice) : r(renderer), practice(practice), pitch(practice.ground().pitch) {}

  bool near = true;
  bool scripted = false;                // a file steers the player, the user his opponent
  const ViewedMatch* match = nullptr;   // whose players stand on the pitch; nullptr: the practice alone
  size_t who = 0;                       // of the user's eleven: the one he steers
  MatchPicture* original = nullptr;     // draws the match with the original's models; nullptr: lines and discs
  void draw(const PlayerFrame& played, bool paused);

 private:
  SDL_Renderer* r;
  const Practice& practice;
  const PitchMeasures& pitch;
  float scale = kNear, middle_x = 0, middle_z = 0;
  std::array<SDL_FPoint, kTraces> trace{};   // metres
  size_t traces = 0;

  SDL_FPoint at(float x, float z) const { return {kWidth / 2.0f + (x - middle_x) * scale, kHeight / 2.0f + (z - middle_z) * scale}; }
  void colour(const Colour& c) const { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }
  void line(float x1, float z1, float x2, float z2) const {
    const SDL_FPoint a = at(x1, z1), b = at(x2, z2);
    SDL_RenderLine(r, a.x, a.y, b.x, b.y);
  }
  void box(float x1, float z1, float x2, float z2) const { line(x1, z1, x2, z1), line(x2, z1, x2, z2), line(x2, z2, x1, z2), line(x1, z2, x1, z1); }
  void ring(float x, float z, float radius) const {
    for (int n = 0; n < 48; ++n) {
      const float a = static_cast<float>(n) * 0.1308997f, b = a + 0.1308997f;
      line(x + radius * std::cos(a), z + radius * std::sin(a), x + radius * std::cos(b), z + radius * std::sin(b));
    }
  }
  void disc(float x, float z, float radius, const Colour& c) const {   // radius in pixels
    const SDL_FPoint m = at(x, z);
    colour(c);
    for (float y = -radius; y <= radius; y += 1.0f) {
      const float half = std::sqrt(std::max(radius * radius - y * y, 0.0f));
      SDL_RenderLine(r, m.x - half, m.y + y, m.x + half, m.y + y);
    }
  }
  template <typename... T>
  void text(float x, float y, float size, const Colour& c, const char* format, T... values) const {
    colour(c);
    SDL_SetRenderScale(r, size, size);
    SDL_RenderDebugTextFormat(r, x / size, y / size, format, values...);
    SDL_SetRenderScale(r, 1, 1);
  }
  void plain(int32_t mine);
  void lines() const;
  void player(const MatchState& state, int number, const Colour& shirt) const;
  void others() const;
  void words() const;
};

void Picture::lines() const {
  colour(kLine);
  const float line_x = pitch.goal.line, wide = pitch.half_width;
  box(-line_x, -wide, line_x, wide), line(0, -wide, 0, wide), ring(0, 0, kCircle);
  for (const float side : {-1.0f, 1.0f}) {
    box(side * line_x, -pitch.penalty_area_half_width, side * pitch.penalty_area_x, pitch.penalty_area_half_width);
    box(side * line_x, -pitch.goal_area_half_width, side * pitch.goal_area_x, pitch.goal_area_half_width);
    box(side * line_x, -pitch.goal.half_width, side * pitch.net_back_at_ground, pitch.goal.half_width);
  }
}

void Picture::player(const MatchState& state, int number, const Colour& shirt) const {
  const PlayerMovement& motion = state.motion[static_cast<size_t>(number)];
  const Stance& stance = state.bodies[static_cast<size_t>(number)].stance;
  const auto placed = [&](const Vec3& joint) { return motion.position + math::turned(joint, motion.facing); };
  const Vec3 left = placed(stance.left_foot), right = placed(stance.right_foot), head = placed(stance.head), middle = placed(stance.belly), front = plus(motion.position, 0.7f, math::turned({0, 0, 1}, motion.facing));
  disc(left.x, left.z, 0.12f * scale, kBoot), disc(right.x, right.z, 0.12f * scale, kBoot);
  if (number % kShapeMen == 0) {   // a goalkeeper: a dive carries his body and hands away from where he stands
    const Vec3 hands[] = {placed(stance.left_hand), placed(stance.right_hand)};
    for (const Vec3& hand : hands) disc(hand.x, hand.z, 0.12f * scale, kText);
    disc(middle.x, middle.z, 0.26f * scale, shirt);
  } else {
    disc(motion.position.x, motion.position.z, 0.26f * scale, shirt);
  }
  disc(head.x, head.z, 0.13f * scale, kSkin);
  colour(kWarning), line(motion.position.x, motion.position.z, front.x, front.z);
}

void Picture::others() const {
  for (size_t side = 0; side < 2; ++side)
    for (size_t n = 0; n < match->sides[side].size(); ++n) {
      const ViewedPlayer& p = match->sides[side][n];
      if (side == match->user && n == who) continue;
      disc(p.place.x, p.place.z, 0.35f * scale, side == match->user ? kShirt : kOther);
      const std::string name = fold_name(p.name);   // SDL's small font has no accents
      const SDL_FPoint under = at(p.place.x, p.place.z);
      text(under.x - 4.0f * static_cast<float>(name.size()), under.y + 0.4f * scale + 2, 1, kLine, "%s", name.c_str());
    }
}

void Picture::words() const {
  const Vec3& ball = practice.state().ball.now.position;
  if (std::abs(ball.x) > pitch.goal.line || std::abs(ball.z) > pitch.half_width) text(16, 86, 2, kWarning, "%s", "The ball is out. Backspace or Start brings it back.");
  if (!match) {
    text(16, kHeight - 80, 1.5f, kText, "%s", practice.has_teams() ? "Test view: two teams, no referee. Ball out: both begin again. Marked: the man at the ball." : practice.plays(Practice::kKeeper) ? "Test view. The goalkeeper decides for himself; no team mates, no referee." : "Test view: no goalkeeper, no team mates, no referee.");
  } else {
    const ViewedPlayer& p = match->eleven()[who];
    text(16, kHeight - 124, 2, kText, "%s  %s   (N or cross right: start again with the next player)", kPositions[p.position], fold_name(p.name).c_str());
    text(16, kHeight - 100, 1.5f, kText, "speed %d  acceleration %d  dribbling %d  ball control %d  low pass %d  finishing %d  kicking power %d", p.traits.with_ball.speed, p.traits.with_ball.acceleration,
         p.traits.with_ball.dribbling, p.traits.with_ball.ball_control, p.traits.kicking.low_pass, p.traits.kicking.finishing, p.traits.kicking.kicking_power);
    text(16, kHeight - 80, 1.5f, kWarning, "%s", "You play alone. The others are only marks: nobody receives a pass or takes the ball. Run after it.");
  }
  text(16, kHeight - 60, 1.5f, kText, "%s", "Move: left stick/WASD   Sprint: RB/Shift   Skill moves: right stick/arrows (held: slow close dribble)");
  text(16, kHeight - 40, 1.5f, kText, "%s", "Pass, press the ball: A/K   Through: Y/I   Long pass, slide: B/L   Shoot: X/J");
  text(16, kHeight - 20, 1.5f, kText, "%s", "Ball back: Start/Backspace   View: Back/Tab   Pause: P   End: Esc   Defending, face the ball: RT/Space");
}

// The match from above, as lines and discs.
void Picture::plain(int32_t mine) {
  const MatchState& state = practice.state();
  const bool teams = practice.has_teams();
  const PlayerMovement& motion = state.motion[static_cast<size_t>(mine)];
  const Vec3& ball = state.ball.now.position;
  colour(kGrass), SDL_RenderClear(r);
  lines();
  if (match) others();
  trace[traces++ % trace.size()] = {ball.x, ball.z};
  colour({200, 220, 200, 90});
  for (const SDL_FPoint& p : trace) {
    const SDL_FPoint q = at(p.x, p.y);
    SDL_RenderPoint(r, q.x, q.y);
  }

  if (teams) {
    for (int n = 0; n < kPlayers; ++n) {   // the small marks: where the shape of his team wants him
      const Vec3& place = state.teams[static_cast<size_t>(team_of(n))].formed.shape.places[static_cast<size_t>(n % kShapeMen)];
      if (n % kShapeMen != 0) disc(place.x, place.z, 2.0f, team_of(n) == 0 ? kShirt : kOther);
    }
    for (int n = 0; n < kPlayers; ++n) player(state, n, n % kShapeMen == 0 ? kKeepers : team_of(n) == 0 ? kShirt : kOther);
    if (on_pitch(practice.men_at_ball()[0])) colour(kWarning), ring(motion.position.x, motion.position.z, 1.2f);
  } else {
    if (practice.plays(Practice::kKeeper)) player(state, Practice::kKeeper, kKeepers);
    if (practice.plays(Practice::kOpponent)) player(state, Practice::kOpponent, kOther);
    player(state, Practice::kPlayer, kShirt);
  }
  if (match && !near) ring(motion.position.x, motion.position.z, 1.5f);   // small there, among 21 others
  if (const Vec3& there = state.motion[static_cast<size_t>(practice.user_keeper())].position; practice.keeper_has_ball()) colour(kWarning), ring(there.x, there.z, 1.5f);

  const float size = std::max(kBallRadius * scale, 3.0f);
  disc(ball.x, ball.z, size, kShadow);
  disc(ball.x, ball.z - ball.y * 0.5f, size * (1.0f + std::min(ball.y, 10.0f) * 0.12f), kBall);   // a high ball is drawn larger, away from its shadow
}

void Picture::draw(const PlayerFrame& played, bool paused) {
  const MatchState& state = practice.state();
  const bool teams = practice.has_teams();
  const int32_t his = practice.men_at_ball()[0], mine = on_pitch(his) ? his : Practice::kPlayer;
  const PlayerMovement& motion = state.motion[static_cast<size_t>(mine)];
  const PlayerAction& action = state.actions[static_cast<size_t>(mine)];
  const Vec3& ball = state.ball.now.position;
  const float half_x = kWidth / 2.0f / kNear, half_z = kHeight / 2.0f / kNear;
  scale = near ? kNear : kWhole;
  const bool keeper = practice.keeper_has_ball();   // the user has him then
  const Vec3& seen = keeper || teams || practice.plays(Practice::kOpponent) ? ball : motion.position;   // two users look at the same picture
  middle_x = near ? std::clamp(seen.x, half_x - pitch.net_back_at_ground - 3.0f, pitch.net_back_at_ground + 3.0f - half_x) : 0;
  middle_z = near ? std::clamp(seen.z, half_z - pitch.half_width - 5.0f, pitch.half_width + 5.0f - half_z) : 0;

  if (original) original->draw(practice, near, kWidth, kHeight), colour(kWarning), original->mark(keeper ? practice.user_keeper() : mine, kWidth, kHeight);
  else plain(mine);

  text(16, 14, 2, kText, "%s   %.1f km/h", name_of(action.kind), static_cast<double>(kmh_from(level(motion.position, motion.position_before), Practice::kRate)));
  text(16, 38, 2, kText, "ball %.1f km/h, %.1f m high", static_cast<double>(3.6f * math::length(state.ball.now.velocity)), static_cast<double>(std::max(ball.y - kBallRadius, 0.0f)));
  if (!teams && practice.plays(Practice::kOpponent)) text(kWidth - 510, 14, 2, kText, "opponent %s", name_of(state.actions[Practice::kOpponent].kind));
  if (scripted) text(kWidth - 510, 38, 2, kWarning, "%s", "YOU STEER THE RED MAN");
  if (played.missing) text(16, 62, 2, kWarning, "%s", "the original does something here that is not ported yet");
  if (keeper) text(16, 112, 2, kWarning, "%s", "THE GOALKEEPER IS YOURS. Walk: stick/WASD   Throw: A/K   Into space: Y/I"), text(16, 136, 2, kWarning, "%s", "Punt: B/L   Put the ball down: RB/Shift twice   After 6 s he punts by himself");
  if (const KickPress& press = state.commands[static_cast<size_t>(keeper ? practice.user_keeper() : mine)].kick; press.phase != 0) {
    SDL_FRect bar{16, 90, 200, 14};
    colour(kShadow), SDL_RenderFillRect(r, &bar);
    bar.w *= std::clamp(press.gauge, 0.0f, 1.0f);
    colour(kWarning), SDL_RenderFillRect(r, &bar);
  }
  if (paused) text(kWidth / 2.0f - 50, 14, 2, kWarning, "%s", "PAUSED");
  words();
}

// The user's buttons as lines of a control file.
class Recording {
 public:
  Recording(const std::string& path, const std::string& start) : file_(path.empty() ? nullptr : std::fopen(path.c_str(), "w")) {
    if (!file_) {
      if (!path.empty()) std::fprintf(stderr, "practice: %s cannot be written; nothing is recorded\n", path.c_str());
      return;
    }
    std::fprintf(file_.get(), "# recorded by pes_host --practice; run again with --control\n");
    if (FILE* from = start.empty() ? nullptr : std::fopen(start.c_str(), "r")) {   // player, abilities and ball: all lines before the first button
      for (char row[512]; std::fgets(row, sizeof row, from) && std::string(row).rfind("at ", 0) != 0;)
        if (std::string(row).rfind("frames", 0) != 0) std::fputs(row, file_.get());
      std::fclose(from);
    }
    if (start.empty()) std::fprintf(file_.get(), "keeper %g 0 0\n", static_cast<double>(kKeeperX));
    std::fputc('\n', file_.get());
  }
  void frame(int32_t number, const Pads& pads, bool reset) {
    if (!file_) return;
    last_ = number;
    for (size_t user = 0; user < pads.size(); ++user) pressed(number, user, pads[user], reset && user == 0);
  }
  ~Recording() {
    if (file_) std::fprintf(file_.get(), "frames %d\n", last_ + 1);
  }
  Recording(const Recording&) = delete;
  Recording& operator=(const Recording&) = delete;

 private:
  void pressed(int32_t number, size_t user, const Pad& pad, bool reset) {
    Pad& before = before_[user];
    const bool same = pad.buttons == before.buttons && pad.sticks[0].direction == before.sticks[0].direction && pad.sticks[0].strength == before.sticks[0].strength &&
                      pad.sticks[1].direction == before.sticks[1].direction && pad.sticks[1].strength == before.sticks[1].strength;
    if (same && !reset) return;
    std::fprintf(file_.get(), "at %d\nuser %zu\n", number, user + 1);
    if (reset) std::fprintf(file_.get(), "reset\n");
    std::fprintf(file_.get(), "stick %.9g %.9g\nsecond_stick %.9g %.9g\n", static_cast<double>(pad.sticks[0].direction), static_cast<double>(pad.sticks[0].strength), static_cast<double>(pad.sticks[1].direction),
                 static_cast<double>(pad.sticks[1].strength));
    const auto change = [&](Pad::Button b, const char* word) {
      if (pad.holds(b) != before.holds(b)) std::fprintf(file_.get(), "%s %s\n", pad.holds(b) ? "hold" : "release", word);
    };
    for (const Key& k : kKeys) change(k.is, k.word);
    for (const Trigger& t : kTriggers) change(t.is, t.word);
    before = pad;
  }

  struct Close { void operator()(FILE* f) const { std::fclose(f); } };
  std::unique_ptr<FILE, Close> file_;
  Pads before_;
  int32_t last_ = -1;
};

struct Release { void operator()(SDL_GPUDevice* device) const { SDL_DestroyGPUDevice(device); } };

bool save(SDL_Renderer* renderer, const std::string& path) {
  SDL_Surface* picture = SDL_RenderReadPixels(renderer, nullptr);
  const bool saved = picture && SDL_SaveBMP(picture, path.c_str());
  SDL_DestroySurface(picture);
  if (saved) std::printf("wrote %s\n", path.c_str());
  else std::fprintf(stderr, "%s: %s\n", path.c_str(), SDL_GetError());
  return saved;
}

// Without a window, for checks: the buttons of the file.
int run_unseen(const std::string& data_dir, Practice& practice, const Controlled& start, const PracticeOptions& options) {
  if (options.original && !SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "practice: %s\n", SDL_GetError()), 1;
  const std::unique_ptr<SDL_GPUDevice, Release> device(options.original ? menu_device() : nullptr);
  SDL_Surface* surface = device ? nullptr : SDL_CreateSurface(kWidth, kHeight, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer* renderer = device ? SDL_CreateGPURenderer(device.get(), nullptr) : surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
  if (!renderer) return std::fprintf(stderr, "practice: %s\n", SDL_GetError()), 1;
  if (device) SDL_SetRenderTarget(renderer, SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, kWidth, kHeight));   // the renderer frees it
  auto original = device ? std::make_unique<MatchPicture>(renderer, data_dir, options.mods_dir, options.ground) : nullptr;
  Picture picture(renderer, practice);
  picture.near = !practice.has_teams(), picture.original = original.get();
  Pads pads;
  bool saved = true;
  for (int32_t n = 0; n < options.frames; ++n) {
    if (start.resets.contains(n)) set_up(practice, start);
    press(start, n, pads);
    const PlayerFrame played = play_frame(practice, start, pads);
    picture.draw(played, false);
    SDL_FlushRenderer(renderer);                          // what a window does with every picture that it shows; or else the orders of all pictures pile up,
    if (device) SDL_WaitForGPUIdle(device.get());         // and the card's memory for the pictures that it has not drawn yet
  }
  if (!options.snapshot.empty()) saved = save(renderer, options.snapshot);
  std::printf("practice: %ld frames, state %016llx\n", options.frames, static_cast<unsigned long long>(checksum(practice.state())));
  original.reset();
  SDL_DestroyRenderer(renderer), SDL_DestroySurface(surface);
  return saved ? 0 : 1;
}

// Returns the frames that were played. `match`: whose eleven the user steers in turn, or nullptr; `reset_to` puts the player and the ball back
// to where they begin, with a match the player of that number; `play`: one frame with what the users hold; `script`: a file that steers the player,
// from the last reset on, while the first user steers his opponent.
long run_seen(const std::string& data_dir, Practice& practice, const ViewedMatch* match, const PracticeOptions& options, const std::function<void(size_t)>& reset_to, const std::function<PlayerFrame(const Pads&)>& play,
              const Controlled* script = nullptr) {
  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;
  const char* title = match ? "PES 2021 match engine: test view" : "PES 2021 match engine: practice";
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) throw std::runtime_error(SDL_GetError());
  std::unique_ptr<SDL_GPUDevice, Release> device(options.original ? menu_device() : nullptr);
  if (device) {
    window = gpu::need(SDL_CreateWindow(title, kWidth, kHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), "window");
    renderer = gpu::need(SDL_CreateGPURenderer(device.get(), window), "window");
  } else if (!SDL_CreateWindowAndRenderer(title, kWidth, kHeight, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
    throw std::runtime_error(SDL_GetError());
  }
  SDL_SetRenderVSync(renderer, 1);
  SDL_SetRenderLogicalPresentation(renderer, kWidth, kHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
  auto original = device ? std::make_unique<MatchPicture>(renderer, data_dir, options.mods_dir, options.ground) : nullptr;
  Picture picture(renderer, practice);
  picture.near = !practice.has_teams(), picture.original = original.get();
  picture.match = match, picture.who = match ? match->first() : 0, picture.scripted = script != nullptr;
  Recording recording(options.recording, options.start);
  std::array<SDL_Gamepad*, 2> controllers{};   // with an opponent and one controller, the keyboard is his
  Pads pads;
  int32_t since_reset = 0;
  PlayerFrame played;
  bool runs = true, paused = false, reset = false;
  constexpr double kStep = 1e9 / static_cast<double>(Practice::kRate);
  double due = 0;
  uint64_t last = SDL_GetTicksNS();
  int32_t frame = 0;
  const auto next = [&] { if (match) picture.who = (picture.who + 1) % match->eleven().size(), reset = true; };
  while (runs) {
    for (SDL_Event e; SDL_PollEvent(&e);) {
      if (e.type == SDL_EVENT_QUIT) runs = false;
      if (e.type == SDL_EVENT_GAMEPAD_ADDED)
        if (const auto free = std::find(controllers.begin(), controllers.end(), nullptr); free != controllers.end()) *free = SDL_OpenGamepad(e.gdevice.which);
      if (e.type == SDL_EVENT_GAMEPAD_REMOVED)
        for (SDL_Gamepad*& c : controllers)
          if (c && SDL_GetGamepadID(c) == e.gdevice.which) SDL_CloseGamepad(c), c = nullptr;
      if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) reset = true;
        if (e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK) picture.near = !picture.near;
        if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) next();
      }
      if (e.type != SDL_EVENT_KEY_DOWN || e.key.repeat) continue;
      if (e.key.scancode == SDL_SCANCODE_ESCAPE) runs = false;
      if (e.key.scancode == SDL_SCANCODE_BACKSPACE) reset = true;
      if (e.key.scancode == SDL_SCANCODE_TAB) picture.near = !picture.near;
      if (e.key.scancode == SDL_SCANCODE_V) picture.original = picture.original ? nullptr : original.get();
      if (e.key.scancode == SDL_SCANCODE_P) paused = !paused;
      if (e.key.scancode == SDL_SCANCODE_N) next();
    }
    const uint64_t now = SDL_GetTicksNS();
    due = std::min(due + static_cast<double>(now - last), 5 * kStep), last = now;   // after a pause of the machine the match does not catch up
    for (; due >= kStep; due -= kStep) {
      if (paused) continue;
      if (script) {
        if (reset) since_reset = 0, pads[0] = {};
        pads[1] = held(controllers[0], true);
        press(*script, since_reset++, pads);
      } else {
        const bool shared = !practice.has_teams() && practice.plays(Practice::kOpponent) && controllers[0] && !controllers[1];
        pads = {held(controllers[0], !shared), held(controllers[1], shared)};
      }
      if (reset) reset_to(picture.who);
      recording.frame(frame++, pads, reset);
      reset = false;
      played = play(pads);
    }
    picture.draw(played, paused);
    SDL_RenderPresent(renderer);
  }
  if (!options.snapshot.empty()) picture.draw(played, paused), save(renderer, options.snapshot);
  for (SDL_Gamepad* c : controllers)
    if (c) SDL_CloseGamepad(c);
  original.reset();
  SDL_DestroyRenderer(renderer), SDL_DestroyWindow(window), device.reset(), SDL_Quit();
  return frame;
}
}  // namespace

int run_practice(const std::string& data_dir, const PracticeOptions& options) try {
  Controlled start;
  if (options.start.empty()) start.keeper = Vec3{kKeeperX, 0, 0};
  else start = parse_control(options.start);
  Practice practice(data_dir, start.traits, start.seed);
  set_up(practice, start);
  if (options.frames >= 0) return run_unseen(data_dir, practice, start, options);
  run_seen(data_dir, practice, nullptr, options, [&](size_t) { set_up(practice, start); }, [&](const Pads& pads) { return play_frame(practice, start, pads); },
           start.opponent && !start.pads.empty() ? &start : nullptr);
  return 0;
} catch (const std::exception& e) {
  std::fprintf(stderr, "practice: %s\n", e.what());
  return 1;
}

double run_match_view(const std::string& data_dir, const ViewedMatch& match) {
  const auto practice = std::make_unique<Practice>(data_dir, match.eleven().at(match.first()).traits, 1);
  take_over(*practice, match.eleven()[match.first()]);
  return static_cast<double>(run_seen(data_dir, *practice, &match, {}, [&](size_t who) { take_over(*practice, match.eleven()[who]); }, [&](const Pads& pads) { return practice->frame(pads[0]); })) /
         static_cast<double>(Practice::kRate);
}

void save_match_view(const std::string& data_dir, const ViewedMatch& match, const std::string& path) {
  const auto practice = std::make_unique<Practice>(data_dir, match.eleven().at(match.first()).traits, 1);
  take_over(*practice, match.eleven()[match.first()]);
  SDL_Surface* surface = SDL_CreateSurface(kWidth, kHeight, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
  if (!renderer) throw std::runtime_error(SDL_GetError());
  Picture picture(renderer, *practice);
  picture.match = &match, picture.who = match.first(), picture.near = false;
  picture.draw({}, false);
  const bool saved = save(renderer, path);
  SDL_DestroyRenderer(renderer), SDL_DestroySurface(surface);
  if (!saved) throw std::runtime_error(path + " was not written");
}

}  // namespace pes::platform
