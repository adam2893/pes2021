#include "scene/player.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "scene/built_head.h"
#include "scene/faces.h"
#include "scene/marking.h"
#include "scene/painted_kit.h"

namespace pes::scene {
namespace {

constexpr const char* kCommon = "Asset/model/character/#Win/common_package.fpk";
constexpr const char* kUniform = "Asset/model/character/uniform/nocloth/#Win/";
constexpr const char* kTeams = "common/character0/model/character/uniform/team/";
constexpr const char* kHeads = "Asset/model/character/face/common/#windx11/";
constexpr const char* kMontage = "Asset/model/character/face/montage/";
constexpr const char* kHair = "Asset/model/character/face/edithair/";
constexpr const char* kSkin = "Asset/model/character/common/sourceimages/#windx11/";
constexpr const char* kJoints = "common/anime/FoxAnim/Body/CharacterAssets/body_anim_skel.ask";
constexpr const char* kHand = "common/anime/FoxAnim/Hand/CharacterAssets/hand_anim_skel.ask";
constexpr const char* kFace = "common/anime/FoxAnim/Face/CharacterAssets/face_anim_skel.ask";
constexpr const char* kFaceTurns = "common/anime/FoxAnim/Face/CharacterAssets/face_render_skel.ask";
constexpr const char* kAxes = "common/demo/anime/FoxAnim/FixDemo/CharacterAssets/body_render_skel.ask";

// The joints of a clip in the order of its file (formats/anim/clip.h).
enum Joint : size_t { root, hip, thigh_l, leg_l, foot_l, thigh_r, leg_r, foot_r, belly, chest, neck, head, shoulder_l, arm_l, forearm_l, hand_l, shoulder_r, arm_r, forearm_r, hand_r };
constexpr std::array<const char*, anim::kBones> kNames{"", "dsk_hip", "sk_thigh_l", "sk_leg_l", "sk_foot_l", "sk_thigh_r", "sk_leg_r", "sk_foot_r", "sk_belly", "sk_chest", "sk_neck", "sk_head",
                                                       "sk_shoulder_l", "sk_upperarm_l", "sk_forearm_l", "sk_hand_l", "sk_shoulder_r", "sk_upperarm_r", "sk_forearm_r", "sk_hand_r"};

Point operator+(const Point& a, const Point& b) { return anim::sum(a, b); }
Point operator-(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point operator*(const Point& a, const Point& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
bool ends(std::string_view s, std::string_view with) { return s.size() >= with.size() && s.substr(s.size() - with.size()) == with; }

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

// The lists of boots and gloves: pairs of a player's number and that of what he wears, in the order of the players.
std::optional<uint32_t> number_in(std::span<const uint8_t> list, uint32_t player) {
  for (size_t at = 0; at + 8 <= list.size(); at += 8) {
    std::array<uint32_t, 2> row;
    std::memcpy(row.data(), &list[at], sizeof row);
    if (row[0] == player) return row[1];
  }
  return std::nullopt;
}

}  // namespace

Rig::Rig(Assets& assets)
    : body_([&] {
        const auto common = assets.package(kCommon);
        const fpk::File* file = common->find("body.skl");
        if (!file) throw std::runtime_error("no skeleton of the players");
        return skl::parse(common->bytes(*file));
      }()),
      helpers_(body_),
      joints_(anim::read_skeleton(fpk::plain(assets.files().read(kJoints)))),
      hand_(anim::read_part_skeleton(fpk::plain(assets.files().read(kHand)))),
      face_(anim::read_part_skeleton(fpk::plain(assets.files().read(kFace)))) {
  // The same joints with the axes of the model's bones: where each is on the one before, and how it is turned at the pose at rest of the clips. 44 bytes a joint
  // from byte 8: nothing, way to the name, the one it hangs on, place, nothing, turn.
  const auto axes = fpk::plain(assets.files().read(kAxes));
  if (axes.size() < 8 + 44 * anim::kBones) throw std::runtime_error("the skeleton with the axes is too short");
  for (size_t j = 0; j < anim::kBones; ++j) {
    bone_of_joint_[j] = j == root ? -1 : body_.find(kNames[j]);
    if (j != root && bone_of_joint_[j] < 0) throw std::runtime_error(std::string("the players' skeleton has no ") + kNames[j]);
    std::memcpy(&rest_[j].at, &axes[8 + 44 * j + 12], sizeof rest_[j].at);
    std::memcpy(&rest_[j].turned, &axes[8 + 44 * j + 28], sizeof rest_[j].turned);
  }
  // No clip moves these four: the eyes look where he wants, and what is under the lip and the chin goes with its neighbours.
  const auto common = assets.package(kCommon);
  const fpk::File* file = common->find("face.skl");
  if (!file) throw std::runtime_error("no skeleton of the faces");
  const skl::Skeleton all = skl::parse(common->bytes(*file));
  const auto place = [&](const char* name) {
    const int bone = all.find(name);
    if (bone < 0) throw std::runtime_error(std::string("the faces' skeleton has no ") + name);
    const Affine& m = all.bones[size_t(bone)].rest;
    return Point{m[0][3], m[1][3], m[2][3]};
  };
  const Affine to_head = inverse(all.bones[size_t(all.find("sk_head") < 0 ? 0 : all.find("sk_head"))].rest);
  for (const auto& [name, on] : {std::pair{"skf_eye_l", "skf_head"}, {"skf_eye_r", "skf_head"}, {"skf_lip_volume", "skf_lip_t_c"}, {"skf_doublechin", "skf_jaw"}}) {
    const auto parent = std::ranges::find(face_.bones, on, &anim::PartSkeleton::Bone::name);
    if (parent == face_.bones.end()) throw std::runtime_error(std::string("the clips' face has no ") + on);
    const Point p = place(name);
    Point at{to_head[0][0] * p.x + to_head[0][1] * p.y + to_head[0][2] * p.z + to_head[0][3], to_head[1][0] * p.x + to_head[1][1] * p.y + to_head[1][2] * p.z + to_head[1][3],
             to_head[2][0] * p.x + to_head[2][1] * p.y + to_head[2][2] * p.z + to_head[2][3]};
    const int index = int(parent - face_.bones.begin());
    for (int b = index; b > 0; b = face_.bones[size_t(b)].on) at = at - face_.bones[size_t(b)].at;
    face_.bones.push_back({name, index, at, {}});
  }
  // The models have the lids open, the clips count their turn from shut eyes on.
  const anim::PartSkeleton turns = anim::read_part_skeleton(fpk::plain(assets.files().read(kFaceTurns)));
  for (const auto& b : turns.bones) {
    if (!b.name.starts_with("skf_eyelid_")) continue;
    const int lid = find(b.name) - int(first_of_face()), in_model = all.find(b.name);
    if (lid < 0 || in_model < 0) throw std::runtime_error("no lid " + b.name);
    const Affine open = after(to_head, all.bones[size_t(in_model)].rest);
    const float half = std::atan2(open[1][0], open[0][0]) / 2 - std::atan2(b.turn.z, b.turn.w);
    face_.bones[size_t(lid)].turn = {0, 0, std::sin(half), std::cos(half)};
  }
}

int Rig::find(std::string_view name) const {
  if (const int bone = body_.find(std::string(name)); bone >= 0) return bone;
  // The file has the bones of a left hand; the right hand's are named alike.
  for (size_t i = 0; i < hand_.bones.size(); ++i) {
    const std::string& its = hand_.bones[i].name;
    if (its.size() == name.size() && its.compare(0, its.size() - 1, name, 0, name.size() - 1) == 0 && (name.back() == 'l' || name.back() == 'r')) return int(first_of_hand(name.back() == 'r') + i);
  }
  for (size_t i = 1; i < face_.bones.size(); ++i) if (face_.bones[i].name == name) return int(first_of_face() + i);
  return -1;
}

void Rig::lift(std::span<Stance> bones, const Figure& figure, float ground, bool right) const {
  const size_t upper = right ? thigh_r : thigh_l, lower = upper + 1, end = upper + 2;
  Stance &thigh = bones[size_t(bone_of_joint_[upper])], &leg = bones[size_t(bone_of_joint_[lower])], &foot = bones[size_t(bone_of_joint_[end])];
  const Point wide = figure.carries.empty() ? Point{1, 1, 1} : figure.carries[size_t(bone_of_joint_[end])];
  const auto height = [&](const Point& of_foot) { return foot.at.y + anim::turned(foot.turn, of_foot * wide).y; };
  constexpr Point kHeel{0, -0.1f, 0}, kToes{0.18f, 0.03f, 0};
  const float below = ground - std::min(height(kHeel), height(kToes));
  if (!(below > 0)) return;
  // Half the way from the knee, half from the hip: each part of the leg leans as far as makes it that much lower, 30 degrees at most.
  const auto way_to = [&](size_t joint, const Stance& on, const Stance& own) {
    return figure.carries.empty() ? anim::turned(anim::inverse(on.turn), own.at - on.at) : rest_[joint].at * figure.carries[size_t(bone_of_joint_[joint - 1])];
  };
  const Point to_leg = way_to(lower, thigh, leg), to_foot = way_to(end, leg, foot);
  const auto lean = [&](const Point& way, float drop) {
    const float length = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    // The original takes the cosine of slightly more than 1 for an upright part and then bends nothing or loses the leg; 1 here.
    return std::min(0.52359879f, std::abs(std::acos(std::min(drop / length, 1.0f)) - std::acos(std::clamp((drop - below / 2) / length, -1.0f, 1.0f))));
  };
  const float at_hip = lean(to_leg, std::abs(thigh.at.y - leg.at.y)) / 2, at_knee = lean(to_foot, std::abs(leg.at.y - foot.at.y)) / 2;
  thigh.turn = anim::after(thigh.turn, {0, 0, std::sin(at_hip), std::cos(at_hip)});
  leg.at = thigh.at + anim::turned(thigh.turn, to_leg);
  leg.turn = anim::after(leg.turn, {0, 0, -std::sin(at_knee), std::cos(at_knee)});
  foot.at = leg.at + anim::turned(leg.turn, to_foot);
}

std::vector<Stance> Rig::stand(const Joints& joints, const Figure& figure, float ground) const {
  std::vector<Stance> bones(body_.bones.size());
  for (size_t b = 0; b < bones.size(); ++b) {
    bones[b] = helpers_.rest(b);  // a few helper bones have no rule in the original and stay so; none of its models uses them
    if (!figure.drawn.empty()) bones[b].scale = figure.drawn[b];
  }
  for (size_t j = 1; j < anim::kBones; ++j) {
    Stance& own = bones[size_t(bone_of_joint_[j])];
    own.turn = anim::after(joints[j].turned, rest_[j].turned);
    own.at = joints[j].at;
    if (const int on = joints_[j].on; on != int(root) && !figure.carries.empty()) {
      const size_t bone = size_t(bone_of_joint_[size_t(on)]);
      own.at = bones[bone].at + anim::turned(bones[bone].turn, rest_[j].at * figure.carries[bone]);
    }
  }
  for (const bool right : {false, true}) lift(bones, figure, ground, right);
  helpers_.follow(bones, figure.grow);
  return bones;
}

std::vector<Affine> Rig::bend(const Joints& joints, const Point& at, float facing, const Figure& figure) const {
  const float half = facing * 0.00872664626f;
  Affine stands = affine({0, std::sin(half), 0, std::cos(half)}, at);
  for (auto& row : stands) for (size_t k = 0; k < 3; ++k) row[k] *= figure.size;
  const std::vector<Stance> bones = stand(joints, figure, -at.y / figure.size);
  std::vector<Affine> out;
  for (size_t b = 0; b < bones.size(); ++b) {
    Affine own = affine(bones[b].turn, bones[b].at);
    for (auto& row : own) row[0] *= bones[b].scale.x, row[1] *= bones[b].scale.y, row[2] *= bones[b].scale.z;
    out.push_back(after(stands, after(own, inverse(body_.bones[b].rest))));
  }
  for (const size_t on : {hand_l, hand_r}) out.insert(out.end(), hand_.bones.size(), Affine(out[size_t(bone_of_joint_[on])]));
  out.insert(out.end(), face_.bones.size(), Affine(out[size_t(bone_of_joint_[head])]));
  return out;
}

Appearance appearance_of(Assets& assets, uint32_t player) {
  // 60 bytes for each player, in the order of their numbers; the number first, then the sliders. That byte 37 is the skin: docs/gfx/plan.md. What he wears is read
  // as the original reads it (0x141AD9220); the lengths of the socks in the order of its table of parts (0x141A91D70), the shirt as at 0x141A8A830.
  constexpr size_t kRow = 60, kSlidersAt = 4, kWearsAt = 12, kSkinAt = 37;
  const auto rows = fpk::plain(assets.files().read("common/character0/model/character/appearance/PlayerAppearance.bin"));
  Appearance out;
  for (size_t at = 0; at + kRow <= rows.size(); at += kRow) {
    uint32_t number;
    std::memcpy(&number, &rows[at], sizeof number);
    if (number != player) continue;
    if (const int skin = rows[at + kSkinAt] & 7; skin >= 1 && skin <= 6) out.skin = skin;
    out.sliders = sliders_of(std::span<const uint8_t, 8>(&rows[at + kSlidersAt], 8));
    uint32_t wears;
    std::memcpy(&wears, &rows[at + kWearsAt], sizeof wears);
    if (const uint32_t sleeves = wears >> 6 & 3) out.long_sleeves = sleeves != 1;
    constexpr std::array<const char*, 4> kSocks{"middle", "long", "short", "middle"};
    out.socks = kSocks[wears >> 10 & 3];
    out.tucked = !(wears >> 14 & 1);
    std::memcpy(out.row.emplace().data(), &rows[at + 4], kRow - 4);
    out.eyes = eye_colour(*out.row);
    break;
  }
  const auto four = [](uint32_t n) { const std::string s = std::to_string(n); return std::string(s.size() < 4 ? 4 - s.size() : 0, '0') + s; };
  const std::string folder = "common/character0/model/character/";
  if (const auto n = number_in(fpk::plain(assets.files().read(folder + "boots/BootsList.bin")), player)) out.boots = "k" + four(*n);
  if (const auto n = number_in(fpk::plain(assets.files().read(folder + "glove/GloveList.bin")), player)) out.gloves = "g" + four(*n).substr(1);
  return out;
}

Wardrobe::Wardrobe(Assets& assets)
    : records_(fpk::plain(assets.files().read(std::string(kTeams) + "UniformParameter.bin"))), letters_([&] {
        const auto common = assets.package(kCommon);
        const fpk::File* plain = common->find("info_name_font.bin");
        if (!plain) throw std::runtime_error("no list of the letters for shirts");
        return Letters(common->bytes(*plain), fpk::plain(assets.files().read(std::string(kTeams) + "UniNameFontPermissions.bin")));
      }()),
      faces_{montage::read_skull(fpk::plain(assets.files().read(std::string(kMontage) + "skull/skull.bin"))),
             montage::read_stands(fpk::plain(assets.files().read(std::string(kMontage) + "skull/preset/resetFaceData.bin"))),
             montage::read_part_lists(fpk::plain(assets.files().read(std::string(kMontage) + "parts/parts.bin"))),
             montage::read_part_lists(fpk::plain(assets.files().read(std::string(kMontage) + "facebonepoint.bin")))} {}

namespace {

// A file named with one folder before it: face_skin/a is face_skin/#windx11/a.ftex.
std::string picture_in(const char* where, const std::string& name) {
  const size_t cut = name.find('/');
  return where + name.substr(0, cut) + "/#windx11" + name.substr(cut) + ".ftex";
}

fmdl::Model common_face(Assets& assets) {
  const auto common = assets.package(kCommon);
  const fpk::File* file = common->find("facial.fmdl");
  if (!file) throw std::runtime_error("no common face");
  return fmdl::parse(common->bytes(*file));
}

// The common face with its points as this player has them.
fmdl::Model with_points(fmdl::Model model, const std::vector<FacePoint>& points) {
  auto p = points.begin();
  for (fmdl::Mesh& mesh : model.meshes) for (fmdl::Vertex& v : mesh.vertices) v.at = p->at, v.normal = p->normal, v.tangent = p->tangent, ++p;
  return model;
}

// What the materials of his skin, his face and his hair get (0x141A79C30, 0x141A7CF90), by their names.
void dress_head(Assets& assets, AppearanceRow row, int colour, Surface& s) {
  const std::string& name = s.material.name;
  const auto set = [&](const char* role, const std::string& path) {
    if (const Picture p = assets.picture(path)) s.pictures[role] = p;
    else s.pictures.erase(role);
  };
  if (name == "fox_skin_mat" || name == "fox_skin_edit_mat" || name == "skin_head") {
    if (name == "fox_skin_mat") {
      std::string key = "built face";
      for (const size_t word : {8, 9, 11, 12}) key += ' ' + std::to_string(row[word]);
      s.pictures["Base_Tex_SRGB"] = assets.picture(key, [&] { return painted_face(face_layers(row), [&](const std::string& file) { return assets.picture(picture_in(kMontage, file)); }); });
    } else {
      set("Base_Tex_SRGB", std::string(kHeads) + "head_color_" + "wyordb"[colour - 1] + ".ftex");
    }
    set("NormalMap_Tex_NRM", picture_in(kMontage, face_normals(row)));
    set("SpecularMap_Tex_LIN", std::string(kHeads) + "head_" + std::to_string(colour) + "_srm.ftex");
    set("Translucent_Tex_LIN", std::string(kHeads) + "head_translucent_1.ftex");
  } else if (name == "fox_eyeOcclusion_mat") {
    set("Base_Tex_SRGB", std::string(kHeads) + "EyeOcclusion00.ftex");
  } else if (const bool scalp = name == "fox_head_shell_edit_mat" || name == "fox_head_shell_mat", band = name == "fox_hair_accessory_mat"; scalp || band || name == "fox_hair_mat") {
    const Hair hair = hair_of(row);
    const std::string where = scalp ? "shell/" : "parts/", others = scalp ? "S_" + hair.wave : hair.strands.substr(0, hair.strands.find("_sb"));
    set("Base_Tex_SRGB", picture_in(kHair, where + (scalp ? hair.scalp : hair.strands) + "_bsm_alp"));
    set("NormalMap_Tex_NRM", picture_in(kHair, where + others + "_nrm"));
    set("SpecularMap_Tex_LIN", picture_in(kHair, where + others + "_srm"));
    set("Translucent_Tex_LIN", picture_in(kHair, where + others + "_trm"));
    const HairColours dye = hair_colours(row);
    if (band) s.set("SelfColor", dye.band);
    else s.set("HairColor", dye.colour), s.set("HairColor_Screen", dye.screen), s.set("HairColor_Multiply", dye.multiply);
  }
}

// How much light the skin throws back at a flat angle, by its colour (0x141A86CA0 and the same in two more places).
void shine_of_skin(Surface& s, int colour) {
  if (s.material.technique.find("Skin") == std::string::npos || std::ranges::none_of(s.material.parameters, [](const fmdl::Parameter& p) { return p.name == "Incidence_Color"; })) return;
  s.set("Incidence_Color", colour <= 2 ? fmdl::Float4{0.725f, 0.61f, 0.555f, 0.7f} : colour <= 4 ? fmdl::Float4{0.659f, 0.572f, 0.542f, 0.7f} : fmdl::Float4{0.524f, 0.44f, 0.39f, 0.7f});
  const float rough = colour <= 4 ? 6.5f : 4.825f;
  s.set("Incidence_Roughness", {rough, rough, rough, rough});
}

}  // namespace

BuiltFace built_face(Assets& assets, const Wardrobe& wardrobe, AppearanceRow row) {
  std::vector<FacePoint> points;
  const fmdl::Model common = common_face(assets);
  for (const fmdl::Mesh& mesh : common.meshes) for (const fmdl::Vertex& v : mesh.vertices) points.push_back({v.at, v.normal, v.tangent});
  const auto names = face_files(row);
  std::array<montage::Surface, 8> surfaces;
  std::array<const montage::Surface*, 8> chosen;
  for (size_t i = 0; i < names.size(); ++i) surfaces[i] = montage::read_surface(fpk::plain(assets.files().read(kMontage + names[i]))), chosen[i] = &surfaces[i];
  return build_face(points, wardrobe.faces(), chosen, face_values(row));
}

std::shared_ptr<const Model> player(Assets& assets, const Rig& rig, const Wardrobe& wardrobe, const Look& look) {
  // A club has one of the two; where the files hold both, the kit with textures of its own is taken.
  const std::string record = std::to_string(look.team) + "_DEF_" + look.kit;
  auto made = kit::parse(wardrobe.records().find(record + "_realUni.bin"));
  if (!made) made = kit::parse(wardrobe.records().find(record + ".bin"));
  if (!made) throw std::runtime_error("no kit " + record);
  auto model = std::make_shared<Model>();
  model->bones = rig.bones();
  const std::string skin = std::to_string(look.skin), folder = "Asset/model/character/uniform/texture/#windx11/";
  const auto of_kit = [&](const std::string& name) { return name.empty() ? nullptr : assets.picture(folder + name + ".ftex"); };
  Picture colours, gloss;
  Sheets sheets;
  if (made->paint) {
    const PatternFile pattern = [&](const std::string& name) {
      const size_t slash = name.find('/');
      return assets.picture("Asset/model/character/uniform/edit/" + (slash == name.npos ? "#windx11/" + name : name.substr(0, slash) + "/#windx11/" + name.substr(slash + 1)) + ".ftex");
    };
    const auto letters = [&](const char* of, const kit::Layer& l) { return assets.picture("painted " + record + of, [&] { return coloured(l, pattern); }); };
    colours = assets.picture("painted " + record, [&] { return painted(made->paint->cloth, pattern); });
    sheets = {letters(" back", made->paint->back), letters(" chest", made->paint->chest), letters(" leg", made->paint->leg), letters(" name", made->paint->name), nullptr};
  } else {
    colours = of_kit(made->colours), gloss = of_kit(made->colours + "_srm");
    sheets = {of_kit(made->back_file), of_kit(made->chest_file), of_kit(made->leg_file), of_kit(made->name_file), of_kit(made->name_file + "_ex")};
  }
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

  const auto add_model = [&](fmdl::Model from, const Dress& change, const skl::Skeleton* made_on = nullptr, const Point& moved = {}) {
    for (fmdl::Mesh& mesh : from.meshes) for (fmdl::Vertex& v : mesh.vertices) v.at = {v.at[0] + moved.x, v.at[1] + moved.y, v.at[2] + moved.z};
    std::vector<uint16_t> bones;
    for (const fmdl::Bone& b : from.bones) {
      const int known = rig.find(b.name);
      bones.push_back(uint16_t(known >= 0 ? known : rig.bone_of_joint(head)));
    }
    if (made_on) take_over(from, bones, *made_on, rig.skeleton());
    assets.add(*model, from, bones, [&](const fmdl::Model&, const fmdl::Mesh& mesh, Surface& s) {
      if (from.groups[mesh.group].name == "MESH_dirt") return false;  // the same skin again, for mud: later
      change(s);
      shine_of_skin(s, look.skin);
      return true;
    });
  };
  const auto add = [&](std::span<const uint8_t> bytes, const Dress& change, const skl::Skeleton* made_on = nullptr, const Point& moved = {}) { add_model(fmdl::parse(bytes), change, made_on, moved); };
  const auto common = assets.package(kCommon);
  const auto part = [&](const std::string& name, const Dress& change, const Point& moved = {}) {
    const fpk::File* f = common->find(name + ".fmdl");
    if (!f) throw std::runtime_error("no part " + name);
    add(common->bytes(*f), change, nullptr, moved);
  };
  const auto uniform = [&](const std::string& name, const Dress& change) { add(fpk::plain(assets.files().read(kUniform + name + ".fmdl")), change); };
  const std::string tight = made->tight ? "_tight" : "";
  const auto three = [](int n) { return std::string(n < 10 ? "_00" : n < 100 ? "_0" : "_") + std::to_string(n); };
  const auto sleeve = [&](const kit::Sleeve& s) {
    constexpr std::array<const char*, 4> kKinds{"sleeve_short", "sleeve_long", "sleeve_half", "s_inner"};
    uniform(kKinds[size_t(s.kind)] + tight + three(s.number), cloth);
  };
  // Bare arms only where no sleeve covers them, as in the original (0x141A8D940), which draws them under long sleeves too while a flag not read yet is off (placeholder PH-G4).
  const kit::Sleeve& worn = look.long_sleeves ? made->long_sleeve : made->short_sleeve;
  if (worn.kind == kit::SleeveKind::half) part("arm_half", of_skin(arms));
  else if (worn.kind == kit::SleeveKind::short_one) part("arm", of_skin(arms));
  if (look.gloves.empty()) for (const char* hand : {"hand_l", "hand_r"}) part(hand, of_skin(arms));  // a glove takes the place of the hand, as in the original (0x141A90200)
  part("thigh_" + look.socks, of_skin(assets.picture(kSkin + ("thigh_" + skin) + "_bsm.ftex")));
  part("socks_" + look.socks, cloth);
  // The shorts down to their hem, which is a part of its own (0x141A8AE3C).
  part(look.tucked ? "pants_in_sub" : made->tight ? "pants_out_sub_tight" : worn.kind == kit::SleeveKind::inner ? "pants_out_inner_sub" : "pants_out_sub", on_shorts);
  part("eye_new", [&](Surface& s) {
    constexpr std::array kColours{"00_darkbrown", "01_brown", "02_lightbrown", "03_amber", "04_darkgray", "05_gray", "06_lightgray", "07_blue", "08_hazel", "09_green", "10_violet"};
    s.pictures["Base_Tex2_SRGB"] = assets.picture(std::string(kSkin) + "eye_color_sub_" + kColours.at(size_t(look.eyes)) + ".ftex");  // 0x1435164E0
  });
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
      if (!ends(f.path, ".fmdl")) continue;
      const size_t name = f.path.rfind('/') + 1;
      const fpk::File* own = p->find(f.path.substr(name, f.path.size() - name - 4) + "skl");
      const auto made_on = own ? std::optional(skl::parse(p->bytes(*own))) : std::nullopt;
      add(p->bytes(f), of_his_own, made_on ? &*made_on : nullptr, ends(f.path, "oral.fmdl") ? face_shape_of(assets, look.face).mouth : Point{});
    }
  };
  if (look.built) {
    const Dress head = [&](Surface& s) { dress_head(assets, *look.built, look.skin, s); };
    const BuiltFace face = built_face(assets, wardrobe, *look.built);
    add_model(with_points(common_face(assets), face.points), head);
    const auto hair = assets.package(kHair + ("model/" + hair_of(*look.built).model) + "/#Win/face.fpk");
    for (const fpk::File& f : hair->files()) if (ends(f.path, ".fmdl")) add(hair->bytes(f), head);
    part("neck", [&](Surface& s) { head(s), of_his_own(s); });
    part("mouth", as_it_is, {face.mouth[0], face.mouth[1], face.mouth[2]});
  } else {
    package("Asset/model/character/face/real/" + std::to_string(look.face) + "/#Win/face.fpk");
  }
  package("Asset/model/character/boots/" + look.boots + "/#Win/boots.fpk");
  if (!look.gloves.empty()) package("Asset/model/character/glove/" + look.gloves + "/#Win/glove.fpk");
  return model;
}

}  // namespace pes::scene
