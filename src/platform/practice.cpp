#include "practice.h"

#include "formats/afp/afp.h"
#include "pc/exe_tables.h"

namespace pes::platform {

Tuning::Tuning(const vfs::Vfs& files, const std::string& name) {
  const std::vector<uint8_t> packed = files.read("common/match/constant/" + name + ".bin");
  bytes_ = afp::unwrap(packed.data(), packed.size());
  for (const afp::ContainerEntry& e : afp::parse_container(bytes_)) sections_[e.name] = std::span(bytes_).subspan(e.offset, e.size);
}

KickTuning kick_tuning(const Tuning& match, const Tuning& player) {
  KickTuning t;
  t.ground = decode_ground_pass_constants(player["grounderpass.o"]), t.lofted = decode_lofted_pass_constants(player["flypass.o"]);
  t.cross = decode_cross_constants(player["centering.o"]), t.through = decode_through_pass_constants(player["throughpass.o"]);
  t.shot = decode_shot_constants(player["shoot.o"]), t.penalty = decode_penalty_constants(player["penaltykick.o"]);
  t.throw_in = decode_throw_in_constants(match["throwin.o"]);
  return t;
}

Ground::Ground(const vfs::Vfs& files, const Tuning& match, const PitchMeasures& measures) : pitch(measures), ball(decode_ball_constants(match["ball.o"])), net_(pitch) {
  for (const char* side : {"l", "r"})
    solids_.push_back(make_solid(ContactKind::Goal, geom::parse(files.read(std::string("common/render/model/bg/hit/goal/goal_") + side + ".geom"))));
  around.situation = {pitch.goal.line, pitch.half_width, 1, 1, 0};
  for (PlayerAtBall& p : around.players) p.may_touch = false;
}

void Ground::place_ball(MatchState& state, const Vec3& place) {
  begin_frame(state);
  state.ball.now.position = state.ball_body = place;
  around.in_scene = place;
  finish_ball_frame(state, stadium, around);
  around.in_scene.reset();
}

namespace {
vfs::Vfs mounted(const std::string& data_dir) {
  vfs::Vfs files;
  files.mount_game(data_dir);
  return files;
}
}  // namespace

Practice::Practice(const std::string& data_dir, const PlayerTraits& traits, uint32_t seed)
    : traits_(traits), files_(mounted(data_dir)), player_tuning_(files_, "constant_player"), match_tuning_(files_, "constant_match"),
      animation_(anim::load_animation_data(files_, read_clip_names(data_dir + "/../PES2021.exe"))), moving_(decode_move_constants(player_tuning_["freemove.o"])),
      dribbling_(decode_dribble_constants(player_tuning_["dribble.o"])), trapping_(decode_trap_constants(player_tuning_["trap.o"])),
      skills_(decode_skill_constants(player_tuning_["feint.o"], player_tuning_["dribble.o"])),
      gestures_(decode_skill_gestures(match_tuning_["feintCommand.o"], kRate)), kicking_(kick_tuning(match_tuning_, player_tuning_)),
      ground_(files_, match_tuning_, kPitch), setting_{animation_, moving_, dribbling_, trapping_, skills_, ground_.ball, ground_.stadium.world, kicking_, decode_kick_gauge(match_tuning_["pes15Test.o"]), gestures_},
      match_{.pitch = kPitch, .rate = kRate}, state_(std::make_unique<MatchState>()) {
  state_->random[kPlayer] = MatchRandom{seed};
}

void Practice::place_player(const Vec3& place, float facing) {
  PlayerMovement& motion = state_->motion[kPlayer] = {};
  state_->bodies[kPlayer] = {}, state_->actions[kPlayer] = {}, state_->commands[kPlayer] = {};
  motion.position = motion.position_before = place, motion.facing = motion.body_facing = motion.way = facing;
  motion.state = MoveState::standing;
  state_->users = {};
}

void Practice::place_ball(const Vec3& place, bool his) {
  state_->control = {};
  if (his) state_->control.owner = kPlayer;
  ground_.place_ball(*state_, place);
}

PlayerFrame Practice::frame(const Pad& pad, PlayerOrder* order) {
  begin_frame(*state_);
  MoveMatch match = match_;
  match.frame = static_cast<int32_t>(state_->frame);
  const PlayerFrame played = steer_player_frame(*state_, kPlayer, pad, traits_, match, setting_, order);
  const PlayerMovement& motion = state_->motion[kPlayer];
  ground_.around.players[kPlayer] = {.may_touch = true, .x = motion.position.x, .z = motion.position.z, .height = traits_.height / 100.0f, .action = static_cast<uint8_t>(state_->actions[kPlayer].kind)};
  finish_ball_frame(*state_, ground_.stadium, ground_.around);
  return played;
}

}  // namespace pes::platform
