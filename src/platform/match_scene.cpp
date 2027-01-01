#include "match_scene.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "match/pitch_math.h"
#include "vfs/mods.h"

namespace pes::platform {
namespace {

// Placeholder PH-G4: some players with a face of their own and two clubs' kits, until the match gets the teams of a career. 0 and 11 are the goalkeepers.
constexpr std::array<uint32_t, kPlayers> kFaces{44211, 7511,  40340, 42721, 58595, 61693, 104594, 113065, 100429, 41163, 118650,
                                                36625, 34140, 45575, 47162, 37527, 60391, 102619, 107674, 110577, 38856, 115231};
constexpr std::array<std::array<const char*, 2>, 2> kKits{{{"u0101p1", "u0101g1"}, {"u0108p1", "u0108g1"}}};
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

}  // namespace

MatchScene::MatchScene(const std::string& data_dir, const std::string& mods_dir) : assets_(files_) {
  files_.mount_game(data_dir);
  if (!mods_dir.empty()) vfs::mount_mods(files_, mods_dir);
  rig_ = std::make_unique<const scene::Rig>(assets_);
  scene_.instances.push_back(scene::pitch(files_, assets_, "st048"));
  const std::string common = "Asset/model/bg/common/";
  const auto posts = model_of(assets_, common + "goal/#Win/goal_post.fpk", "goal.fmdl"), flag = model_of(assets_, common + "cornerflag/#Win/cornerflag.fpk", "cf_common_2019A.fmdl");
  scene_.instances.push_back({posts, {scene::kStill}});
  scene_.instances.push_back({posts, {kOtherEnd}});
  scene_.instances.push_back({model_of(assets_, common + "goal/#Win/goalnet_l.fpk", "goal2L_net.fmdl"), {scene::kStill}});
  scene_.instances.push_back({model_of(assets_, common + "goal/#Win/goalnet_l.fpk", "goal2L_net.fmdl"), {kOtherEnd}});
  for (const float x : {-kPitch.goal.line, kPitch.goal.line})
    for (const float z : {-kPitch.half_width, kPitch.half_width}) scene_.instances.push_back({flag, {scene::affine(x < 0 ? anim::Rotation{} : anim::Rotation{0, 1, 0, 0}, {x, 0, z})}});
  ball_ = scene_.instances.size();
  scene_.instances.push_back({model_of(assets_, "Asset/model/ball/ball000/#Win/ball.fpk", "ball.fmdl"), {scene::kStill}});
  first_player_ = scene_.instances.size();
  for (size_t n = 0; n < kPlayers; ++n) {
    scene::Look look;
    look.kit = kKits[n / kShapeMen][n % kShapeMen == 0];
    look.face = int(kFaces[n]);
    look.skin = scene::skin_of(assets_, kFaces[n]);
    players_[n] = scene::player(assets_, *rig_, look);
  }
}

const std::vector<scene::Affine>* MatchScene::bones_of(int player) const {
  const size_t i = instance_.at(size_t(player));
  return i ? &scene_.instances[i].bones : nullptr;
}

const scene::Scene& MatchScene::of(const Practice& practice, bool near) {
  const MatchState& state = practice.state();
  const Vec3& ball = state.ball.now.position;
  const auto& turned = state.ball.now.rotation;
  scene_.instances[ball_].bones = {scene::affine({turned.x, turned.y, turned.z, turned.w}, {ball.x, ball.y, ball.z})};
  scene_.instances.resize(first_player_);
  for (size_t n = 0; n < kPlayers; ++n) {
    instance_[n] = 0;
    if (!practice.plays(int(n))) continue;
    const Performer him = practice.performer(int(n));
    const PlayerBody::Shown& shown = state.bodies[n].shown;
    instance_[n] = scene_.instances.size();
    const scene::Rig::Joints joints = anim::joints_of(shown.pose, him.skeleton());
    const auto& head = joints[anim::kHead].at;
    const Vec3 above = shown.at + math::turned(him.body * Vec3{head.x, head.y, head.z}, shown.facing);
    heads_[n] = {above.x, above.y, above.z};
    scene_.instances.push_back({players_[n], rig_->bend(joints, {shown.at.x, shown.at.y, shown.at.z}, shown.facing, him.body)});
  }
  look_at(ball, practice.ground().pitch, near);
  return scene_;
}

// Placeholder PH-G5: two cameras of ours, one like television from the stand behind the near touchline, one beside the ball. They follow it softly.
void MatchScene::look_at(const Vec3& ball, const PitchMeasures& pitch, bool near) {
  const float x = std::clamp(ball.x, -pitch.goal.line, pitch.goal.line), z = std::clamp(ball.z, -pitch.half_width, pitch.half_width);
  const scene::Point target = near ? scene::Point{x, 0.8f, z} : scene::Point{x * 0.9f, 0, z * 0.6f + 5};
  scene::Camera& c = scene_.camera;
  const bool jump = near != was_near_ || std::hypot(target.x - c.target.x, target.z - c.target.z) > 25;
  const float share = jump ? 1 : 0.08f;
  was_near_ = near;
  c.target = {c.target.x + (target.x - c.target.x) * share, target.y, c.target.z + (target.z - c.target.z) * share};
  c.eye = near ? scene::Point{c.target.x, 4.2f, c.target.z + 13} : scene::Point{c.target.x * 0.85f, 17, pitch.half_width + 26};
  c.angle = near ? 32 : 20;
  c.nearest = 0.5f, c.farthest = 300;
  scene_.shadow_middle = c.target;
  scene_.shadow_reach = near ? 14 : 42;
}

}  // namespace pes::platform
