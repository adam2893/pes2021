#include "match_scene.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "formats/pesdb/pesdb.h"
#include "match/pitch_math.h"
#include "match/pitch_view.h"
#include "pc/exe_tables.h"
#include "scene/stadium.h"
#include "vfs/mods.h"

namespace pes::platform {
namespace {

// Placeholder PH-G4: two clubs in their first kits, until the match gets the teams of a career. Their own players with names and numbers, in the order of the squads.
constexpr std::array<uint32_t, 2> kTeams{101, 108};
constexpr std::array<const char*, 4> kStrips{"1st", "2nd", "3rd", "4th"};   // the names of the records, in the order that UniColor.bin counts
const scene::Affine kOtherEnd = scene::affine({0, 1, 0, 0}, {0, 0, 0});  // half a turn: the files have the goal at -x

std::shared_ptr<scene::Model> model_of(scene::Assets& assets, const std::string& package, const std::string& file) {
  const auto p = assets.package(package);
  const fpk::File* f = p->find(file);
  if (!f) throw std::runtime_error("no " + file + " in " + package);
  const fmdl::Model from = fmdl::parse(p->bytes(*f));
  auto model = std::make_shared<scene::Model>();
  std::vector<uint16_t> bones(from.bones.size(), 0);  // stiff: all on the one matrix
  assets.add(*model, from, bones);
  return model;
}

// Two clubs with the men that the database gives them, in the order of their files.
Lineup trial_lineup(const std::vector<pesdb::PlayerAssignment>& squads, const std::string& ground) {
  Lineup lineup;
  lineup.ground = ground;
  for (size_t side = 0; side < 2; ++side) lineup.sides[side].team = kTeams[side];
  for (const pesdb::PlayerAssignment& a : squads) {
    const auto team = std::ranges::find(kTeams, a.team_id);
    if (team != kTeams.end() && a.order < kShapeMen) lineup.sides[size_t(team - kTeams.begin())].men[a.order] = {.id = a.player_id, .shirt = int(a.shirt), .name = {}};
  }
  return lineup;
}

}  // namespace

namespace {
std::string three_digits(int number) {
  const std::string text = std::to_string(number);
  return std::string(3 - std::min<size_t>(text.size(), 3), '0') + text;
}
}  // namespace

Lineup lineup_of(const Setup& setup, const std::function<Lineup::Man(size_t side, const SetupPlayer&)>& man) {
  Lineup lineup;
  for (size_t side = 0; side < 2; ++side) {
    const SetupSide& from = setup.sides[side];
    lineup.sides[side].team = from.id;
    lineup.sides[side].strip = from.strip.value_or(0);
    for (size_t place = 0; place < kShapeMen; ++place)
      if (from.places[place] >= 0) lineup.sides[side].men[place] = man(side, from.squad.at(size_t(from.places[place])));
  }
  lineup.ball = setup.ball.value_or(0);
  lineup.ground = "st" + three_digits(setup.stadium) + (setup.night ? ":night" : "") + (setup.weather == 1 ? ":rain" : "");
  return lineup;
}

MatchScene::MatchScene(const std::string& data_dir, const std::string& mods_dir, const std::string& ground) : MatchScene(data_dir, mods_dir, nullptr, ground) {}
MatchScene::MatchScene(const std::string& data_dir, const std::string& mods_dir, const Lineup& lineup) : MatchScene(data_dir, mods_dir, &lineup, lineup.ground) {}
MatchScene::MatchScene(const std::string& data_dir, const std::string& mods_dir, const Lineup* given, const std::string& ground) : assets_(files_) {
  files_.mount_game(data_dir);
  if (!mods_dir.empty()) vfs::mount_mods(files_, mods_dir);
  rig_ = std::make_unique<const scene::Rig>(assets_);
  const GestureNames gestures = read_gesture_names(data_dir + "/../PES2021.exe");
  hands_ = std::make_unique<const scene::Hands>(assets_, *rig_, gestures.hands);
  faces_ = std::make_unique<const scene::Faces>(assets_, *rig_, gestures.faces, gestures.face_adds);
  const auto steps = [&](const char* name) { return fpk::plain(files_.read(std::string("common/anime/FHSequence/bin/") + name + ".bin")); };
  sequences_ = [&] {
    const auto adds = steps("Faceadd"), faces = steps("Facebase"), left = steps("Handlbase"), right = steps("Handrbase"), hits = steps("Hitframes"), about = steps("Sequenceinfo");
    return std::make_unique<const scene::Sequences>(scene::Sequences::Files{adds, faces, left, right, hits, about});
  }();
  const auto table = [&](const char* name) { return files_.read(std::string("common/etc/pesdb/") + name + ".bin"); };
  const auto people = table("Player"), squads = table("PlayerAssignment");
  const auto all = pesdb::parse_players(people.data(), people.size());
  const Lineup lineup = given ? *given : trial_lineup(pesdb::parse_assignments(squads.data(), squads.size()), ground);
  auto [stadium, occasion] = scene::ground_of(ground);
  occasion.home = int(lineup.sides[0].team);
  scene_.instances = scene::stadium(files_, assets_, stadium, occasion).instances;
  const std::string common = "Asset/model/bg/common/";
  const auto posts = model_of(assets_, common + "goal/#Win/goal_post.fpk", "goal.fmdl");
  scene_.instances.push_back({posts, {scene::kStill}});
  scene_.instances.push_back({posts, {kOtherEnd}});
  scene_.instances.push_back({model_of(assets_, common + "goal/#Win/goalnet_l.fpk", "goal2L_net.fmdl"), {scene::kStill}});
  scene_.instances.push_back({model_of(assets_, common + "goal/#Win/goalnet_l.fpk", "goal2L_net.fmdl"), {kOtherEnd}});
  ball_ = scene_.instances.size();
  scene_.instances.push_back({model_of(assets_, "Asset/model/ball/ball" + three_digits(lineup.ball) + "/#Win/ball.fpk", "ball.fmdl"), {scene::kStill}});
  first_player_ = scene_.instances.size();
  const scene::Wardrobe wardrobe(assets_);
  for (size_t n = 0; n < kPlayers; ++n) {
    const Lineup::Side& side = lineup.sides[n / kShapeMen];
    const Lineup::Man& man = side.men[n % kShapeMen];
    if (man.id == 0) continue;
    const bool keeper = n % kShapeMen == 0;
    const auto him = std::ranges::find(all, man.id, &pesdb::Player::id);
    scene::Look look;
    look.team = side.team;
    look.kit = keeper ? "GK1st" : kStrips.at(size_t(side.strip));
    look.number = man.shirt;
    look.name = !man.name.empty() || him == all.end() ? man.name : him->names[1];
    const scene::Appearance seen = scene::appearance_of(assets_, man.id);
    look.skin = seen.skin;
    look.long_sleeves = seen.long_sleeves.value_or(false);  // the match view has no season (placeholder PH-G4)
    look.tucked = seen.tucked;
    look.socks = seen.socks;
    look.boots = seen.boots;
    if (keeper) look.gloves = seen.gloves;
    if (him != all.end()) {
      const auto tall = float(him->height_cm);
      figures_[n] = scene::figure_of({tall, scene::weight_for(tall, float(him->weight_kg)), seen.sliders}, rig_->skeleton());
    }
    figures_[n].carries.clear();  // his joints are where the match engine has them (placeholder PH-G4: it does not know yet who he is)
    if (files_.exists("Asset/model/character/face/real/" + std::to_string(man.id) + "/#Win/face.fpk")) look.face = int(man.id);
    else look.built = seen.row;
    look.eyes = seen.eyes;
    players_[n] = scene::player(assets_, *rig_, wardrobe, look);
    shapes_[n] = look.built ? scene::face_shape_of(scene::built_face(assets_, wardrobe, *look.built), *rig_) : scene::face_shape_of(assets_, look.face);
  }
  if (!given) for (const auto& p : players_) if (!p) throw std::runtime_error("a team of the test view has fewer than eleven players");
}

const std::vector<scene::Affine>* MatchScene::bones_of(int player) const {
  const size_t i = instance_.at(size_t(player));
  return i ? &scene_.instances[i].bones : nullptr;
}

// What his fingers and his face do goes by the clip that the rules count with, as in the original (0x1406F82F0), which also knows moods outside play and of a player who is
// worn out: placeholder PH-G3.
void MatchScene::follow_hands_and_face(const Practice& practice, size_t n, std::vector<scene::Affine>& bones) {
  const MatchState& state = practice.state();
  const PlayerBody& body = state.bodies[n];
  const PlayerMovement& motion = state.motion[n];
  const Performer him = practice.performer(int(n));
  const Vec3 to_ball = state.ball.now.position - motion.position;
  const bool near = to_ball.x * to_ball.x + to_ball.y * to_ball.y + to_ball.z * to_ball.z < 100;
  scene::Gestures& his = gestures_[n];
  if (plays(body, motion.clip, him))
    his.follow(*sequences_, motion.clip, seconds_played(body, motion.clip, him), motion.mirrored, near ? scene::Gestures::near_ball : scene::Gestures::calm, float(frames_passed_) / him.rate);
  hands_->bend(bones, his.hand(*sequences_, false), his.hand(*sequences_, true));
  // His eyes stay open until he has touched the ball for the last time in this clip, and four sixtieths of a second more.
  const auto& touches = him.animation.info.touches.of(motion.clip);
  const float played = seconds_played(body, motion.clip, him) * him.rate;
  const bool may_blink = touches.empty() || played >= float(anim::match_frames(touches.back().frame, 1.0f, him.rate)) + std::floor(him.rate * 4 / 60 + 0.5f);
  for (uint32_t i = 0; i < std::min(frames_passed_, 60u); ++i) blinks_[n].step(may_blink, his.clock(), 1 / him.rate);
  faces_->move(bones, shapes_[n], his.face(*sequences_), his.face_adds(*sequences_), blinks_[n].share);
}

const scene::Scene& MatchScene::of(const Practice& practice, bool near) {
  const MatchState& state = practice.state();
  const Vec3& ball = state.ball.now.position;
  const auto& turned = state.ball.now.rotation;
  scene_.instances[ball_].bones = {scene::affine({turned.x, turned.y, turned.z, turned.w}, {ball.x, ball.y, ball.z})};
  scene_.instances.resize(first_player_);
  if (state.frame < frame_) gestures_ = {}, blinks_ = {};  // another match
  frames_passed_ = state.frame < frame_ ? 0 : state.frame - frame_;
  frame_ = state.frame;
  for (size_t n = 0; n < kPlayers; ++n) {
    instance_[n] = 0;
    if (!practice.plays(int(n)) || !players_[n]) continue;
    const Performer him = practice.performer(int(n));
    const PlayerBody::Shown& shown = state.bodies[n].shown;
    instance_[n] = scene_.instances.size();
    const scene::Rig::Joints joints = anim::joints_of(shown.pose, him.skeleton());
    const auto& head = joints[anim::kHead].at;
    const Vec3 above = shown.at + math::turned(him.body * Vec3{head.x, head.y, head.z}, shown.facing);
    heads_[n] = {above.x, above.y, above.z};
    figures_[n].size = him.body;
    scene_.instances.push_back({players_[n], rig_->bend(joints, {shown.at.x, shown.at.y, shown.at.z}, shown.facing, figures_[n])});
    follow_hands_and_face(practice, n, scene_.instances.back().bones);
  }
  look_at(practice, near);
  return scene_;
}

// From the stand: the original's television camera, for open play only. Beside the ball: one of ours, placeholder PH-G5.
void MatchScene::look_at(const Practice& practice, bool near) {
  const MatchState& state = practice.state();
  const PitchMeasures& pitch = practice.ground().pitch;
  const Vec3& ball = state.ball.now.position;
  const bool other = near != was_near_ || frames_passed_ == 0 || (was_out_ && state.out_frames == 0);  // another view, another match, or a ball placed anew
  was_near_ = near, was_out_ = state.out_frames != 0;
  in_play_ = was_out_ ? 0 : in_play_ + frames_passed_;
  scene::Camera& c = scene_.camera;
  if (near) {
    const scene::Point target{std::clamp(ball.x, -pitch.goal.line, pitch.goal.line), 0.8f, std::clamp(ball.z, -pitch.half_width, pitch.half_width)};
    const float share = other || std::hypot(target.x - c.target.x, target.z - c.target.z) > 25 ? 1 : 0.08f;
    c.target = {c.target.x + (target.x - c.target.x) * share, target.y, c.target.z + (target.z - c.target.z) * share};
    c.eye = {c.target.x, 4.2f, c.target.z + 13};
    c.angle = 32, c.nearest = 0.5f;
  } else if (other || frames_passed_ > 0) {
    scene::TelevisionCamera::Play play;
    play.ball = {ball.x, ball.y, ball.z};
    const Vec3 step = ball - state.ball.last_position;
    play.ball_step = {step.x, step.y, step.z};
    for (size_t n = 0; n < kPlayers; ++n) {
      const Vec3& at = state.motion[n].position;
      play.men[n] = {practice.plays(int(n)), {at.x, at.y, at.z}};
    }
    play.side = state.history.side == 0 || state.history.side == 1 ? state.history.side : -1;
    play.keeper_holds = play.side >= 0 && state.control.held_by(play.side * int(kShapeMen));
    play.attacks = attack_sign(0);
    play.half_length = pitch.goal.line, play.half_width = pitch.half_width;
    play.area_x = pitch.penalty_area_x, play.area_half_width = pitch.penalty_area_half_width;
    play.frames = in_play_;
    if (other) television_.jump();
    for (uint32_t i = 0; i < std::clamp(frames_passed_, 1u, 60u); ++i) c = television_.follow(play);
  }
  c.farthest = 300;
  scene_.shadow_middle = c.target;
  scene_.shadow_reach = near ? 14 : 42;
}

}  // namespace pes::platform
