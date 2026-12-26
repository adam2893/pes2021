#include "match_cli.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>

#include "anim/animation_data.h"
#include "formats/afp/afp.h"
#include "match/kick_choice.h"
#include "match/match_frame.h"
#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "match/restart_aim.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

namespace pes::platform {
using namespace pes::match;

namespace {
// The constant files of the match: named sections, one per source file of the game.
class Tuning {
 public:
  Tuning(const vfs::Vfs& files, const std::string& name) {
    const std::vector<uint8_t> packed = files.read("common/match/constant/" + name + ".bin");
    bytes_ = afp::unwrap(packed.data(), packed.size());
    for (const afp::ContainerEntry& e : afp::parse_container(bytes_)) sections_[e.name] = std::span(bytes_).subspan(e.offset, e.size);
  }
  std::span<const uint8_t> operator[](const std::string& section) const { return sections_.at(section); }

 private:
  std::vector<uint8_t> bytes_;
  std::map<std::string, std::span<const uint8_t>> sections_;
};

// The game's measures of a pitch of 105 by 68 metres (seen in a running match; where it keeps them is not established).
constexpr PitchMeasures kPitch{{52.56f, 3.66f, 2.44f, 0.12f, 0.12f}, 34.06f, 47.06f, 9.16f, 36.14f, 20.12f, 2.5f, 54.32031f, 54.43359f, 9.15f};

KickTuning kick_tuning(const Tuning& match, const Tuning& player) {
  KickTuning t;
  t.ground = decode_ground_pass_constants(player["grounderpass.o"]), t.lofted = decode_lofted_pass_constants(player["flypass.o"]);
  t.cross = decode_cross_constants(player["centering.o"]), t.through = decode_through_pass_constants(player["throughpass.o"]);
  t.shot = decode_shot_constants(player["shoot.o"]), t.penalty = decode_penalty_constants(player["penaltykick.o"]);
  t.throw_in = decode_throw_in_constants(match["throwin.o"]);
  return t;
}

// What a line of the file can set, beside the defaults of the match engine.
struct Wanted {
  PitchMeasures pitch = kPitch;
  Vec3 ball{0, kBallRadius, 0};
  Kicker kicker;
  KickCommand command;
  int32_t aim_kind = 0, frames = 300, place_kicking = 70;
  std::optional<Vec3> player, receiver;
  bool aimed = false;
  uint32_t seed = 1;
};

// A text file: on each line a word and its values, which `words` read from `line`; # starts a comment.
using Words = std::map<std::string, std::function<void()>>;
void read_words(const std::string& path, std::istringstream& line, const Words& words) {
  std::ifstream file(path);
  if (!file) throw std::runtime_error("cannot read " + path);
  int number = 0;
  for (std::string text, word; std::getline(file, text);) {
    ++number;
    line.clear(), line.str(text.substr(0, text.find('#')));
    if (!(line >> word)) continue;
    const auto found = words.find(word);
    if (found != words.end()) found->second();
    if (found == words.end() || !line || line >> word) throw std::runtime_error(path + ", line " + std::to_string(number) + ": cannot read '" + text + "'");
  }
}

// The abilities of a kick, the same words in every file.
void middling(KickAbilities& a) { a.finishing = a.low_pass = a.lofted_pass = a.heading = a.curl = a.strength = a.kicking_power = 70; }
void add_words(Words& words, std::istringstream& line, KickAbilities& a) {
  const auto small = [&line](uint8_t& to) { return [&] { int v = 0; line >> v, to = static_cast<uint8_t>(v); }; };
  words.insert({{"finishing", small(a.finishing)}, {"low_pass", small(a.low_pass)}, {"lofted_pass", small(a.lofted_pass)}, {"heading", small(a.heading)}, {"curl_ability", small(a.curl)},
                {"strength", small(a.strength)}, {"kicking_power", small(a.kicking_power)}, {"skill", [&] { int n = 0; line >> n, a.skills |= uint64_t{1} << (n & 63); }}});
}

Wanted parse(const std::string& path) {
  Wanted w;
  KickAbilities& a = w.kicker.abilities;
  middling(a);
  w.kicker.motion = {0, 0, 9, 1};
  std::istringstream line;
  const auto vec = [&line](Vec3& v) { line >> v.x >> v.y >> v.z; };
  const auto small = [&line](auto& to) { int v = 0; line >> v, to = static_cast<std::remove_reference_t<decltype(to)>>(v); };
  Words words{
      {"action", [&] { line >> w.kicker.action; }}, {"aim_kind", [&] { line >> w.aim_kind; }}, {"ball", [&] { vec(w.ball); }},
      {"aim", [&] { vec(w.command.wish.note.aim), w.aimed = true; }}, {"direction", [&] { line >> w.command.direction; }}, {"power", [&] { line >> w.command.power; }},
      {"lift", [&] { line >> w.command.lift; }}, {"curl", [&] { line >> w.command.curl; }}, {"forward", [&] { line >> w.command.forward; }},
      {"loft", [&] { small(w.command.loft); }}, {"through", [&] { small(w.command.through); }}, {"as_aimed", [&] { small(w.command.as_aimed); }},
      {"chip", [&] { small(w.command.chip); }}, {"no_spin", [&] { small(w.command.no_spin); }}, {"receiver", [&] { vec(w.receiver.emplace()); }},
      {"player", [&] { vec(w.player.emplace()); }}, {"run", [&] { vec(w.kicker.run); }}, {"facing", [&] { line >> w.kicker.facing; }},
      {"left_foot", [&] { small(w.kicker.with_left); }}, {"left_footed", [&] { small(a.left_footed); }},
      {"movement", [&] { small(w.kicker.motion.type), small(w.kicker.motion.height_step), small(w.kicker.motion.zone), small(w.kicker.motion.swing); }},
      {"weak_foot", [&] { small(a.weak_foot); }}, {"place_kicking", [&] { small(w.place_kicking); }}, {"seed", [&] { line >> w.seed; }}, {"frames", [&] { line >> w.frames; }}};
  add_words(words, line, a);
  read_words(path, line, words);
  if (!w.aimed) throw std::runtime_error(path + ": the line 'aim' is missing");
  w.kicker.position = w.player.value_or(Vec3{w.ball.x, 0, w.ball.z});
  return w;
}

// The pitch with its goals, and nobody else on it.
class Ground {
 public:
  Ground(const vfs::Vfs& files, const Tuning& match, const PitchMeasures& measures) : pitch(measures), ball(decode_ball_constants(match["ball.o"])), net_(pitch) {
    for (const char* side : {"l", "r"})
      solids_.push_back(make_solid(ContactKind::Goal, geom::parse(files.read(std::string("common/render/model/bg/hit/goal/goal_") + side + ".geom"))));
    around.situation = {pitch.goal.line, pitch.half_width, 1, 1, 0};
    for (PlayerAtBall& p : around.players) p.may_touch = false;
  }
  Ground(const Ground&) = delete;
  Ground& operator=(const Ground&) = delete;

  void place_ball(MatchState& state, const Vec3& place) {
    begin_frame(state);
    state.ball.now.position = state.ball_body = place;
    around.in_scene = place;
    finish_ball_frame(state, stadium, around);
    around.in_scene.reset();
  }

  const PitchMeasures pitch;
  const BallConstants ball;

 private:
  const GoalNet net_;
  std::vector<Solid> solids_;

 public:
  const Stadium stadium{ball, pitch, net_, solids_, {.steps_per_second = 54}};  // as in every match seen so far
  AroundBall around;
};

int play(const std::string& data_dir, const std::string& kick_path) {
  Wanted w = parse(kick_path);
  vfs::Vfs files;
  files.mount_game(data_dir);
  const Tuning match(files, "constant_match"), player(files, "constant_player");
  const KickTuning tuning = kick_tuning(match, player);

  Ground ground(files, match, w.pitch);
  const BallConstants& constants = ground.ball;
  const Stadium& stadium = ground.stadium;
  AroundBall& around = ground.around;
  const auto state = std::make_unique<MatchState>();
  const int kicker = 0, mate = 1;
  state->random[kicker] = MatchRandom{w.seed};

  ground.place_ball(*state, w.ball);
  around.players[kicker] = {.may_touch = true, .x = w.kicker.position.x, .z = w.kicker.position.z, .height = 1.8f, .action = static_cast<uint8_t>(w.kicker.action)};

  begin_frame(*state);
  const Pitch pitch{w.pitch.goal.line, w.pitch.half_width, w.pitch.penalty_area_x, w.pitch.penalty_area_half_width, w.pitch.goal_area_x, w.pitch.goal_area_half_width};
  const BallPath& path = state->ball_path.published;
  if (w.kicker.action >= 22 && w.kicker.action <= 55) {  // restarts scatter their target first
    const RestartAim aim{.kicker = w.kicker, .place_kicking = static_cast<uint8_t>(w.place_kicking), .ball = w.ball, .goal = w.pitch.goal};
    set_up_restart(w.command, aim, state->random[kicker]);
  }
  KickSpinSetting spin{{path, stadium.world}, pitch};
  const float to_goal = math::length(Vec3{w.pitch.goal.line, 0, 0} - w.ball);
  spin.speed.aim = w.command.wish.note.aim, spin.speed.power = w.command.power, spin.goal_distance = to_goal, spin.cross = w.aim_kind == kAimCross;
  KickErrorSetting error{spin};
  error.goal_half_width = w.pitch.goal.half_width, error.goal_height = w.pitch.goal.height, error.stick_direction = w.command.direction;
  PitchView players;
  players.players[kicker].position = w.kicker.position, players.players[kicker].facing = w.kicker.facing;
  if (w.receiver) {
    players.players[mate].position = *w.receiver, w.command.wish.receiver = mate;
    for (const auto& [from, to] : {std::pair{kicker, mate}, std::pair{mate, kicker}}) {
      const Vec3 &a = players.players[from].position, &b = players.players[to].position;
      players.near[from][0][0] = {to, level_squared(a, b)}, players.bearing[from][to] = direction(a, b);
    }
  }
  const KickAbilities& a = w.kicker.abilities;
  const SetPieceSetting set_piece{.path = path, .world = stadium.world, .pitch = pitch, .taker = {.kicking_power = a.kicking_power, .place_kicking = static_cast<uint8_t>(w.place_kicking), .curl = a.curl, .left_footed = a.left_footed},
                                  .spot = w.ball, .match_frame = state->frame};
  KickScene scene{.player = kicker, .kicker = w.kicker, .aim_kind = w.aim_kind, .command = w.command, .error = error, .ball = constants, .goal = w.pitch.goal,
                  .pitch = players, .set_piece = set_piece, .tuning = tuning, .distance_to_goal = to_goal};
  if (w.receiver) scene.receiver_distance_squared = players.distance_squared(kicker, mate);
  const ChosenKick chosen = choose_kick(scene, state->random[kicker]);
  const PlayedKick played = play_kick(scene, chosen.kick, {}, Stumble{}, state->random[kicker]);
  state->kicks[kicker] = played.record;
  finish_ball_frame(*state, stadium, around);

  std::printf("# frame, place and speed of the ball (metres, metres per second, turns per second)\n");
  for (int frame = 0; frame < w.frames; ++frame) {
    const Ball& b = state->ball;
    std::printf("%4d  %8.3f %7.3f %8.3f  %6.2f %6.2f  %s\n", frame, b.now.position.x, b.now.position.y, b.now.position.z, math::length(b.now.velocity), b.spin_rate,
                b.hit_goal ? "goal frame or net" : b.kicked ? "kick" : "");
    begin_frame(*state);
    finish_ball_frame(*state, stadium, around);
  }
  std::printf("# state %016llx\n", static_cast<unsigned long long>(checksum(*state)));
  return std::isfinite(state->ball.now.position.x) ? 0 : 1;
}

struct Controlled {
  Vec3 place, ball{0, kBallRadius, 0};
  float facing = 0;
  bool with_ball = false;
  PlayerTraits traits{.runner = {.speed = 75, .acceleration = 75, .defence = 60},
                      .with_ball = {.dribbling = 75, .tight_possession = 75, .control = 75, .speed = 75, .acceleration = 75, .physical = 70, .weak_foot_use = 1, .weak_foot = 1}};
  uint32_t seed = 1;
  int32_t frames = 0;
  std::map<int32_t, Pad> pads;  // from this frame on
};

Controlled parse_control(const std::string& path) {
  Controlled c;
  Runner& r = c.traits.runner;
  DribbleAbilities& a = c.traits.with_ball;
  KickAbilities& kicking = c.traits.kicking;
  middling(kicking), c.traits.help = {.by_user = true, .level = kFullHelp};
  Pad pad;
  int32_t frame = 0;
  std::istringstream line;
  const auto vec = [&line](Vec3& v) { line >> v.x >> v.y >> v.z; };
  const auto small = [&line](uint8_t& to) { int v = 0; line >> v, to = static_cast<uint8_t>(v); };
  const auto stick = [&](size_t n) { return [&, n] { line >> pad.sticks[n].direction >> pad.sticks[n].strength, c.pads[frame] = pad; }; };
  const auto button = [&](bool down) {
    return [&, down] {
      static const std::map<std::string, Pad::Button> names{{"steady", Pad::steady}, {"modifier", Pad::modifier}, {"sprint", Pad::sprint}, {"close", Pad::close},
                                                             {"manual", Pad::manual}, {"short_pass", Pad::short_pass}, {"long_pass", Pad::long_pass}, {"through_pass", Pad::through_pass}, {"shoot", Pad::shoot}};
      std::string name;
      line >> name;
      const auto found = names.find(name);
      if (found == names.end()) return line.setstate(std::ios::failbit);
      pad.buttons = down ? pad.buttons | found->second : pad.buttons & ~static_cast<uint32_t>(found->second);
      c.pads[frame] = pad;
    };
  };
  Words words{{"player", [&] { vec(c.place); }}, {"facing", [&] { line >> c.facing; }}, {"ball", [&] { vec(c.ball); }}, {"seed", [&] { line >> c.seed; }},
                          {"height", [&] { line >> c.traits.height, r.body = c.traits.height / 180.0f; }}, {"speed", [&] { small(r.speed), a.speed = r.speed; }},
                          {"acceleration", [&] { small(r.acceleration), a.acceleration = r.acceleration; }}, {"with_ball", [&] { c.with_ball = true; }},
                          {"dribbling", [&] { small(a.dribbling); }}, {"tight_possession", [&] { small(a.tight_possession); }}, {"ball_control", [&] { small(a.control); }},
                          {"weak_foot", [&] { small(a.weak_foot), kicking.weak_foot = a.weak_foot; }}, {"weak_foot_use", [&] { small(a.weak_foot_use); }}, {"left_footed", [&] { a.left_footed = kicking.left_footed = true; }}, {"energy", [&] { small(r.energy), r.short_energy = r.energy; }},
                          {"at", [&] { line >> frame; }}, {"stick", stick(0)}, {"second_stick", stick(1)}, {"hold", button(true)}, {"release", button(false)},
                          {"frames", [&] { line >> c.frames; }}};
  add_words(words, line, kicking);
  read_words(path, line, words);
  return c;
}

int steer(const std::string& data_dir, const std::string& path) {
  const Controlled c = parse_control(path);
  vfs::Vfs files;
  files.mount_game(data_dir);
  const Tuning tuning(files, "constant_player"), match_tuning(files, "constant_match");
  const anim::AnimationData animation = anim::load_animation_data(files, read_clip_names(data_dir + "/../PES2021.exe"));
  const MoveConstants moving = decode_move_constants(tuning["freemove.o"]);
  const DribbleConstants dribbling = decode_dribble_constants(tuning["dribble.o"]);
  Ground ground(files, match_tuning, kPitch);
  const KickTuning kicking = kick_tuning(match_tuning, tuning);
  const PlayerSetting setting{animation, moving, dribbling, ground.ball, ground.stadium.world, kicking, decode_kick_gauge(match_tuning["pes15Test.o"])};
  const auto state = std::make_unique<MatchState>();
  const int player = 7;
  PlayerMovement& motion = state->motion[player];
  const PlayerAction& action = state->actions[player];
  motion.position = motion.position_before = c.place, motion.facing = motion.body_facing = motion.way = c.facing;
  motion.state = MoveState::standing;
  state->random[player] = MatchRandom{c.seed};
  if (c.with_ball) state->control.owner = player;
  ground.place_ball(*state, c.ball);
  MoveMatch match{.pitch = kPitch, .rate = 54.0f};
  PlayerAtBall& at_ball = ground.around.players[player];

  std::printf("# frame, the command, place (metres), speed (km/h), facing, action with its state, clip | the ball's place and speed\n");
  Pad pad;
  int not_ported = 0;
  for (; match.frame < c.frames; ++match.frame) {
    if (const auto now = c.pads.find(match.frame); now != c.pads.end()) pad = now->second;
    begin_frame(*state);
    PlayerOrder order;
    const PlayerFrame played = steer_player_frame(*state, player, pad, c.traits, match, setting, &order);
    at_ball = {.may_touch = true, .x = motion.position.x, .z = motion.position.z, .height = c.traits.height / 100.0f, .action = static_cast<uint8_t>(action.kind)};
    finish_ball_frame(*state, ground.stadium, ground.around);
    not_ported += played.missing;
    const Vec3& ball = state->ball.now.position;
    std::printf("%4d  %4.1f km/h %3.0f  %8.3f %8.3f  %5.2f  %6.2f  %2d %2d %4d | %8.3f %6.3f %8.3f  %5.1f%s%s\n", match.frame, order.move.kmh,
                order.move.speed ? direction(motion.position_before, order.move.target) : 0.0f, motion.position.x, motion.position.z,
                kmh_from(level(motion.position, motion.position_before), match.rate), motion.facing, action.kind,
                action.kind == 4 ? static_cast<int>(action.dribble.step) : is_open_play_kick(action.kind) ? static_cast<int>(action.kick.step) : static_cast<int>(motion.state), motion.clip, ball.x, ball.y, ball.z,
                3.6f * math::length(state->ball.now.velocity), played.touches ? "  touch" : "", played.missing ? "  NOT PORTED" : "");
  }
  if (not_ported) std::printf("# in %d frames the original does something that is not ported\n", not_ported);
  std::printf("# state %016llx\n", static_cast<unsigned long long>(checksum(*state)));
  return std::isfinite(motion.position.x) ? 0 : 1;
}

template <typename Run>
int reported(Run run) try {
  return run();
} catch (const std::exception& e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
}  // namespace

int run_kick(const std::string& data_dir, const std::string& kick_path) {
  return reported([&] { return play(data_dir, kick_path); });
}
int run_control(const std::string& data_dir, const std::string& control_path) {
  return reported([&] { return steer(data_dir, control_path); });
}

}  // namespace pes::platform
