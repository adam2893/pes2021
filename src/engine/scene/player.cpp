#include "scene/player.h"

#include <array>
#include <cstring>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "scene/marking.h"

namespace pes::scene {
namespace {

constexpr const char* kCommon = "Asset/model/character/#Win/common_package.fpk";
constexpr const char* kUniform = "Asset/model/character/uniform/nocloth/#Win/";
constexpr const char* kTeams = "common/character0/model/character/uniform/team/";
constexpr const char* kSkin = "Asset/model/character/common/sourceimages/#windx11/";
constexpr const char* kJoints = "common/anime/FoxAnim/Body/CharacterAssets/body_anim_skel.ask";
constexpr const char* kAxes = "common/demo/anime/FoxAnim/FixDemo/CharacterAssets/body_render_skel.ask";

// The joints of a clip in the order of its file (formats/anim/clip.h).
enum Joint : size_t { root, hip, thigh_l, leg_l, foot_l, thigh_r, leg_r, foot_r, belly, chest, neck, head, shoulder_l, arm_l, forearm_l, hand_l, shoulder_r, arm_r, forearm_r, hand_r };
constexpr std::array<const char*, anim::kBones> kNames{"", "dsk_hip", "sk_thigh_l", "sk_leg_l", "sk_foot_l", "sk_thigh_r", "sk_leg_r", "sk_foot_r", "sk_belly", "sk_chest", "sk_neck", "sk_head",
                                                       "sk_shoulder_l", "sk_upperarm_l", "sk_forearm_l", "sk_hand_l", "sk_shoulder_r", "sk_upperarm_r", "sk_forearm_r", "sk_hand_r"};

// Placeholder PH-G3: which joint a helper bone goes with, and how far it follows the next one. Ours, chosen by where the bones are; the original's rules
// are in its program and not read. The longest beginning of a name counts. Left side; the right one is the same.
struct Follow { std::string_view name; Joint on, next; float share; };
constexpr Follow kFollow[] = {
    {"dsk_back", chest, chest, 0}, {"dsk_belly", belly, belly, 0}, {"dsk_scm", neck, head, 0.5f}, {"dsk_neckback", neck, head, 0.5f},
    {"dsk_ear", head, head, 0}, {"dsk_clavicle", chest, shoulder_l, 0.5f}, {"dsk_collar", chest, shoulder_l, 0.5f}, {"dsk_trapezius", chest, shoulder_l, 0.5f},
    {"dsk_sternum", chest, chest, 0}, {"dsk_pectoralis", chest, arm_l, 0.25f}, {"dsk_scapula", chest, arm_l, 0.25f},
    {"dsk_underarm", chest, arm_l, 0.4f}, {"dsk_deltoid", shoulder_l, arm_l, 0.6f}, {"dsk_sleeve", shoulder_l, arm_l, 0.9f},
    {"pos_arm_target", shoulder_l, arm_l, 1}, {"dsk_upperarm", shoulder_l, arm_l, 1}, {"dsk_upperarm_skin", shoulder_l, arm_l, 0.8f}, {"dsk_elbow", arm_l, forearm_l, 0.5f},
    {"dsk_forearm", arm_l, forearm_l, 1}, {"dsk_wrist", forearm_l, hand_l, 0.5f}, {"dsk_hip_", hip, thigh_l, 0.5f}, {"dsk_pants", hip, thigh_l, 0.8f},
    {"dsk_hem", hip, thigh_l, 1}, {"dsk_thigh", hip, thigh_l, 1}, {"dsk_knee", thigh_l, leg_l, 0.5f},
    {"dsk_leg", thigh_l, leg_l, 1}, {"dsk_foot", leg_l, foot_l, 1}, {"dsk_toe", leg_l, foot_l, 1}};

bool ends(std::string_view s, std::string_view with) { return s.size() >= with.size() && s.substr(s.size() - with.size()) == with; }
size_t on_side(size_t joint, bool right) {  // the same joint of the other side
  if (!right) return joint;
  return joint >= thigh_l && joint <= foot_l ? joint + 3 : joint >= shoulder_l && joint <= hand_l ? joint + 4 : joint;
}

// Boots are made on straight legs, his body with the legs apart: brings corners from the one pose at rest to the other, so that one matrix serves both.
// `bone`: the number in the body of each bone of the model.
void take_over(fmdl::Model& model, const std::vector<uint16_t>& bone, const skl::Skeleton& made_on, const skl::Skeleton& body) {
  std::vector<Affine> way(body.bones.size(), kStill);
  for (const skl::Bone& b : made_on.bones) if (const int to = body.find(b.name); to >= 0) way[size_t(to)] = after(body.bones[size_t(to)].rest, inverse(b.rest));
  for (fmdl::Mesh& mesh : model.meshes) for (fmdl::Vertex& v : mesh.vertices) {
    const auto turned = [&](const fmdl::Float3& p, bool place) {
      fmdl::Float3 sum{};
      for (size_t k = 0; k < 4; ++k)
        for (size_t i = 0; i < 3 && v.weights[k]; ++i) {
          const auto& r = way[bone.at(v.bones[k])][i];
          sum[i] += float(v.weights[k]) / 255 * (r[0] * p[0] + r[1] * p[1] + r[2] * p[2] + (place ? r[3] : 0.0f));
        }
      return sum;
    };
    v.at = turned(v.at, true);
    v.normal = turned(v.normal, false);
    const fmdl::Float3 t = turned({v.tangent[0], v.tangent[1], v.tangent[2]}, false);
    v.tangent = {t[0], t[1], t[2], v.tangent[3]};
  }
}

}  // namespace

Rig::Rig(Assets& assets) {
  const auto common = assets.package(kCommon);
  const fpk::File* file = common->find("body.skl");
  if (!file) throw std::runtime_error("no skeleton of the players");
  body_ = skl::parse(common->bytes(*file));
  joints_ = anim::read_skeleton(fpk::plain(assets.files().read(kJoints)));

  // How the model's bones are turned at the pose at rest of the clips: the turns of the second skeleton, in the space of the model. 44 bytes a bone from byte 8.
  const auto axes = fpk::plain(assets.files().read(kAxes));
  if (axes.size() < 8 + 44 * anim::kBones) throw std::runtime_error("the skeleton with the axes is too short");
  for (size_t j = 0; j < anim::kBones; ++j) {
    bone_of_joint_[j] = j == root ? -1 : body_.find(kNames[j]);
    if (j != root && bone_of_joint_[j] < 0) throw std::runtime_error(std::string("the players' skeleton has no ") + kNames[j]);
    if (j == root) continue;
    anim::Rotation r;
    std::memcpy(&r, &axes[8 + 44 * j + 28], sizeof r);
    to_joint_[j] = after(affine(r, {}), inverse(body_.bones[size_t(bone_of_joint_[j])].rest));
  }

  for (size_t b = 0; b < body_.bones.size(); ++b) {
    std::string name = body_.bones[b].name;
    bool is_joint = false;
    for (const int joint : bone_of_joint_) is_joint |= joint == int(b);
    if (is_joint) continue;
    if (name.rfind("tip_", 0) == 0) name.erase(0, 4);           // the far end of the bone it is called after
    if (name.rfind("dsk_pos_", 0) == 0) name.erase(4, 4);       // the place such a bone aims at
    Helper h{int(b), belly, belly, 0};
    size_t longest = 0;
    for (size_t j = 1; j < anim::kBones; ++j) if (name == kNames[j]) h.on = h.next = j, longest = name.size();
    for (const Follow& f : kFollow)
      if (f.name.size() > longest && name.substr(0, f.name.size()) == f.name) longest = f.name.size(), h = {int(b), on_side(f.on, ends(name, "_r")), on_side(f.next, ends(name, "_r")), f.share};
    if (!longest) throw std::runtime_error("the players' skeleton has an unknown bone " + body_.bones[b].name);
    helpers_.push_back(h);
  }
}

std::vector<Affine> Rig::bend(const Joints& joints, const Point& at, float facing, float size) const {
  std::array<Affine, anim::kBones> by_joint{};  // first as he stands in the middle, then all to his place
  std::vector<Affine> out(body_.bones.size());
  for (size_t j = 1; j < anim::kBones; ++j) {
    by_joint[j] = after(affine(joints[j].turned, joints[j].at), to_joint_[j]);
    out[size_t(bone_of_joint_[j])] = by_joint[j];
  }
  for (const Helper& h : helpers_) {
    Affine& to = out[size_t(h.bone)];
    if (h.share == 0 || h.on == h.next) { to = by_joint[h.on]; continue; }
    if (h.share == 1) { to = by_joint[h.next]; continue; }
    // Turned in between, with the joint that lies between the two staying where it is.
    const auto& rest = body_.bones[size_t(bone_of_joint_[h.next])].rest;
    const Point pivot{rest[0][3], rest[1][3], rest[2][3]}, there = moved(by_joint[h.next], pivot);
    to = affine(between(rotation_of(by_joint[h.on]), rotation_of(by_joint[h.next]), h.share), {});
    const Point turned = moved(to, pivot);
    to[0][3] = there.x - turned.x, to[1][3] = there.y - turned.y, to[2][3] = there.z - turned.z;
  }
  const float half = facing * 0.00872664626f;
  Affine stands = affine({0, std::sin(half), 0, std::cos(half)}, at);
  for (auto& row : stands) for (size_t k = 0; k < 3; ++k) row[k] *= size;
  for (Affine& a : out) a = after(stands, a);
  return out;
}

int skin_of(Assets& assets, uint32_t player) {
  // 60 bytes for each player, in the order of their numbers; the number first. That byte 37 is the skin: docs/gfx/plan.md.
  constexpr size_t kRow = 60, kSkinAt = 37;
  const auto rows = fpk::plain(assets.files().read("common/character0/model/character/appearance/PlayerAppearance.bin"));
  for (size_t at = 0; at + kRow <= rows.size(); at += kRow) {
    uint32_t number;
    std::memcpy(&number, &rows[at], sizeof number);
    const int skin = rows[at + kSkinAt] & 7;
    if (number == player && skin >= 1 && skin <= 6) return skin;
  }
  return 3;
}

Wardrobe::Wardrobe(Assets& assets)
    : records_(fpk::plain(assets.files().read(std::string(kTeams) + "UniformParameter.bin"))), letters_([&] {
        const auto common = assets.package(kCommon);
        const fpk::File* plain = common->find("info_name_font.bin");
        if (!plain) throw std::runtime_error("no list of the letters for shirts");
        return Letters(common->bytes(*plain), fpk::plain(assets.files().read(std::string(kTeams) + "UniNameFontPermissions.bin")));
      }()) {}

std::shared_ptr<const Model> player(Assets& assets, const Rig& rig, const Wardrobe& wardrobe, const Look& look) {
  const std::string record = std::to_string(look.team) + "_DEF_" + look.kit + "_realUni.bin";
  const auto made = kit::parse(wardrobe.records().find(record));
  if (!made) throw std::runtime_error("no kit " + record);
  auto model = std::make_shared<Model>();
  model->bones = rig.skeleton().bones.size();
  const std::string skin = std::to_string(look.skin), folder = "Asset/model/character/uniform/texture/#windx11/";
  const auto of_kit = [&](const std::string& name) { return name.empty() ? nullptr : assets.picture(folder + name + ".ftex"); };
  const Picture colours = of_kit(made->colours), gloss = of_kit(made->colours + "_srm");
  const Sheets sheets{of_kit(made->back_file), of_kit(made->chest_file), of_kit(made->leg_file), of_kit(made->name_file), of_kit(made->name_file + "_ex")};
  const auto shirt = shirt_marking(*made, sheets, look.number, wardrobe.letters().of(look.name, look.team, sheets.name_more != nullptr));
  const auto shorts = shorts_marking(*made, sheets, look.number);
  const Picture arms = assets.picture(kSkin + ("arm_" + skin) + "_bsm.ftex");
  if (!colours) throw std::runtime_error("no kit " + made->colours);

  const Picture stain = assets.picture(std::string(kSkin) + "uni_stain_g.ftex"), stain_mask = assets.picture(std::string(kSkin) + "uni_stain_mask_g.ftex");
  const Picture folds = assets.picture(std::string(kSkin) + (made->tight ? "shirts_tight_normal.ftex" : "shirts_normal.ftex"));

  // What the original changes in the materials of cloth, as read from its drawing calls (docs/formats/kit.md, "Materials").
  const auto dress = [&](Surface& s, const std::shared_ptr<const Marking>& marking) {
    const std::string& technique = s.material.technique;
    const auto is = [&](const char* part) { return technique.find(part) != std::string::npos; };
    if (is("Skin") || is("SleeveInner")) { s.pictures["Base_Tex_SRGB"] = arms; return; }
    s.pictures["Base_Tex_SRGB"] = colours;
    if (gloss) s.pictures["SpecularMap_Tex_LIN"] = gloss;
    else s.pictures.erase("SpecularMap_Tex_LIN");
    s.pictures["Stain_Tex_LIN"] = stain;
    s.pictures["StainMask_Tex_LIN"] = stain_mask;
    s.set("Stain", {0.001f, 0.001f, 0.001f, 0.001f});
    const float pattern = float(made->pattern);
    if (is("Pants")) {
      s.set("MatParamIndex_0", {148 + pattern, 0, 0, 0});
      s.set("RepetitionParam", {35, 0, 7, 0});
      s.set("BlendNormalXParam", {});
    } else if (is("Uniform")) {
      s.set("RepetitionParam", {50, 0, 8, 0});
    } else {
      s.pictures["NormalMap_Tex_NRM"] = folds;
      s.set("MatParamIndex_0", {150 + pattern, 0, 0, 0});
      s.set("RepetitionParam", {25, 50, pattern, 0});
      s.set("BlendNormalXParam", {0, 2, 0, 0});  // which folds show follows his movement in the original (placeholder PH-G3)
    }
    if (!marking) return;
    s.marking = marking;
    for (const auto& [name, place] : marking->places) s.set(name, place);
  };
  using Dress = std::function<void(Surface&)>;
  const Dress cloth = [&](Surface& s) { dress(s, nullptr); }, on_shirt = [&](Surface& s) { dress(s, shirt); }, on_shorts = [&](Surface& s) { dress(s, shorts); }, as_it_is = [](Surface&) {};
  const auto of_skin = [](const Picture& base) { return [base](Surface& s) { s.pictures["Base_Tex_SRGB"] = base; }; };

  const auto add = [&](std::span<const uint8_t> bytes, const Dress& change, const skl::Skeleton* made_on = nullptr) {
    fmdl::Model from = fmdl::parse(bytes);
    std::vector<uint16_t> bones;
    for (const fmdl::Bone& b : from.bones) {
      // Fingers, jaw and the like are bones of their own skeletons: they stay as they are on the hand and the head (placeholder PH-G3).
      const bool right = ends(b.name, "_r"), finger = b.name.rfind("skh_", 0) == 0;
      const int known = rig.skeleton().find(b.name);
      bones.push_back(uint16_t(known >= 0 ? known : rig.bone_of_joint(finger ? (right ? hand_r : hand_l) : head)));
    }
    if (made_on) take_over(from, bones, *made_on, rig.skeleton());
    assets.add(*model, from, bones, [&](const fmdl::Model&, const fmdl::Mesh& mesh, Surface& s) {
      if (from.groups[mesh.group].name == "MESH_dirt") return false;  // the same skin again, for mud: later
      change(s);
      return true;
    });
  };
  const auto common = assets.package(kCommon);
  const auto part = [&](const std::string& name, const Dress& change) {
    const fpk::File* f = common->find(name + ".fmdl");
    if (!f) throw std::runtime_error("no part " + name);
    add(common->bytes(*f), change);
  };
  const auto uniform = [&](const std::string& name, const Dress& change) { add(fpk::plain(assets.files().read(kUniform + name + ".fmdl")), change); };
  const std::string tight = made->tight ? "_tight" : "";
  const auto three = [](int n) { return std::string(n < 10 ? "_00" : n < 100 ? "_0" : "_") + std::to_string(n); };
  const auto sleeve = [&](const kit::Sleeve& s) {
    constexpr std::array<const char*, 4> kKinds{"sleeve_short", "sleeve_long", "sleeve_half", "s_inner"};
    uniform(kKinds[size_t(s.kind)] + tight + three(s.number), cloth);
  };
  // Bare arms only where no sleeve covers them. That the original chooses so is a guess from the names and shapes of the parts (placeholder PH-G4), as are the shorts' parts below.
  const kit::Sleeve& worn = look.long_sleeves ? made->long_sleeve : made->short_sleeve;
  if (worn.kind == kit::SleeveKind::half) part("arm_half", of_skin(arms));
  else if (worn.kind == kit::SleeveKind::short_one) part("arm", of_skin(arms));
  part("hand_l", of_skin(arms));
  part("hand_r", of_skin(arms));
  part("thigh_" + look.socks, of_skin(assets.picture(kSkin + ("thigh_" + skin) + "_bsm.ftex")));
  part("socks_" + look.socks, cloth);
  part(look.tucked ? "pants_in_sub" : made->tight ? "pants_out_sub_tight" : "pants_out_sub", on_shorts);  // the shorts down to their hem, which is a part of its own
  part("eye_new", as_it_is);
  const std::string collar = "collar" + three(look.long_sleeves ? made->long_collar : made->short_collar);
  uniform((look.tucked ? "shirt_in" : "shirt_out") + tight, on_shirt);
  uniform(collar, on_shirt);
  sleeve(worn);
  if (worn.kind == kit::SleeveKind::inner) sleeve(made->short_sleeve);
  uniform("pants" + three(made->shorts), on_shorts);
  const Picture under_collar = assets.picture("Asset/model/character/uniform/nocloth/#windx11/" + collar + "_alp.ftex");
  const Dress of_his_own = [&](Surface& s) {
    if (s.material.name == "collar_ao") s.pictures["Base_Tex_SRGB"] = under_collar;  // the shade it throws on the neck
  };
  const auto package = [&](const std::string& path) {
    const auto p = assets.package(path);
    for (const fpk::File& f : p->files()) {
      if (!ends(f.path, ".fmdl") || ends(f.path, "oral.fmdl")) continue;
      const size_t name = f.path.rfind('/') + 1;
      const fpk::File* own = p->find(f.path.substr(name, f.path.size() - name - 4) + "skl");
      const auto made_on = own ? std::optional(skl::parse(p->bytes(*own))) : std::nullopt;
      add(p->bytes(f), of_his_own, made_on ? &*made_on : nullptr);
    }
  };
  package("Asset/model/character/face/real/" + std::to_string(look.face) + "/#Win/face.fpk");
  package("Asset/model/character/boots/" + look.boots + "/#Win/boots.fpk");
  return model;
}

}  // namespace pes::scene
