#include "scene/faces.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

#include "formats/anim/bytes.h"

namespace pes::scene {
namespace {

constexpr size_t kShutting = 2;          // the addition with the shut eyes, always shown at this moment
constexpr float kShutAt = 0.1f;
constexpr std::array<size_t, 15> kMaskOfAdd{2, 1, 3, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 1, 1};  // 0x141ED7D80
constexpr float kDegree = 0.0174532925f;

Point less(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float length(const Point& p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

}  // namespace

FaceShape read_face_shape(std::span<const uint8_t> file) {
  const auto number = [&](size_t at) { return std::bit_cast<float>(anim::u32(file, at)); };
  const auto point = [&](size_t at) { return Point{number(at), number(at + 4), number(at + 8)}; };
  const uint32_t version = anim::u32(file, 4);
  if (anim::u32(file, 0) != 0x45434146 || version < 5 || version > 6 || anim::u32(file, 72) != kShaped.size()) throw std::runtime_error("shape of a face: a file of another kind");
  FaceShape out;
  out.eyes = point(8), out.mouth = point(60);
  for (size_t i = 0; i < 4; ++i) out.lids[i] = number(44 + 4 * i);
  for (size_t i = 0; i < kShaped.size(); ++i) out.moved.push_back(point(anim::u32(file, 80 + 4 * i)));
  return out;
}

FaceShape face_shape_of(Assets& assets, int face) {
  const auto package = assets.package("Asset/model/character/face/real/" + std::to_string(face) + "/#Win/face.fpk");
  const fpk::File* file = package->find("face_diff.bin");
  return file ? read_face_shape(package->bytes(*file)) : FaceShape{};
}

FaceShape face_shape_of(const BuiltFace& face, const Rig& rig) {
  FaceShape out;
  out.eyes = {face.eye_size, face.eye_size, face.eye_size};
  out.lids = face.lids;
  out.mouth = {face.mouth[0], face.mouth[1], face.mouth[2]};
  out.moved.resize(kShaped.size());
  const Affine to_head = inverse(rig.skeleton().bones[size_t(rig.bone_of_joint(anim::kHead))].rest);
  const auto move = [&](std::string_view bone, const montage::Vec3& by) {
    Point& to = out.moved[size_t(std::ranges::find(kShaped, bone) - kShaped.begin())];
    std::array<float, 3> turned;
    for (size_t i = 0; i < 3; ++i) turned[i] = to_head[i][0] * by[0] + to_head[i][1] * by[1] + to_head[i][2] * by[2];
    to = {turned[0], turned[1], turned[2]};
  };
  move("skf_eye_l", face.left_eye), move("skf_eye_r", face.right_eye);
  for (size_t i = 0; i < kBuiltLips.size(); ++i) move(kBuiltLips[i], face.lips[i]);
  return out;
}

float lid_of(float turn, float open, bool lower) {
  if (!lower) {
    if (turn > 0 && turn < 50) turn = turn >= 25 ? (turn - 25) / 25 * (50 - open) + open : turn / 25 * open;
    return turn - (open - 25);
  }
  if (turn < 0 && turn > -35) turn = turn <= -5 ? open - (turn + 5) / 30 * (-35 - open) : -(turn / 5) * open;
  return turn - (open + 5);
}

Faces::Faces(Assets& assets, const Rig& rig, const std::vector<std::string>& names, const std::vector<std::string>& adds) : rig_(rig) {
  const std::string folder = "common/anime/FoxAnim/Face/";
  const auto read = [&](const std::string& path) { return fpk::plain(assets.files().read(folder + path)); };
  const auto& skeleton = rig.face().bones;
  const auto file = read("CharacterAssets/face_skel.frig");
  const anim::PartRig channels = anim::read_part_rig(file, skeleton.size());
  for (const std::string& name : names) clips_.push_back(anim::read_part_clip(read("Animations/Base/" + name + ".gani"), channels));
  for (const std::string& name : adds) {
    if (adds_.size() == kMaskOfAdd.size()) break;  // the last name in the program stands for none
    adds_.push_back(anim::read_part_clip(read("Animations/Add/" + name + ".gani"), channels));
  }
  if (adds_.size() <= kShutting) throw std::runtime_error("no clip of shut eyes");
  masks_[0].assign(skeleton.size(), 1);
  for (size_t m = 1; m < masks_.size(); ++m) {
    const auto parts = anim::read_mask_parts(file, std::array{"", "Eye", "Mouth", "Eyelid"}[m]);
    for (const auto& c : channels.bones) masks_[m].push_back(c.part < 0 ? 0 : parts.at(size_t(c.part)));
  }
  const auto find = [&](const char* name) {
    const int bone = rig.find(name);
    if (bone < int(rig.first_of_face())) throw std::runtime_error(std::string("the faces' skeleton has no ") + name);
    return size_t(bone) - rig.first_of_face();
  };
  std::ranges::transform(kShaped, shaped_.begin(), find);
  lids_ = {find("skf_eyelid_t_l"), find("skf_eyelid_t_r"), find("skf_eyelid_b_l"), find("skf_eyelid_b_r")};
  eye_l_ = find("skf_eye_l"), eye_r_ = find("skf_eye_r"), lip_ = find("skf_lip_volume"), lip_middle_ = find("skf_lip_t_c"), lip_end_l_ = find("skf_lip_s_l"), lip_end_r_ = find("skf_lip_s_r");
}

void Faces::move(std::vector<Affine>& bones, const FaceShape& shape, const Layers& face, const Layers& adds, float shut) const {
  const auto& skeleton = rig_.face().bones;
  // Without a clip he looks as his model does; the lids count from shut eyes on.
  // A share of a clip laid over what was there, as far as the mask lets it.
  std::vector<anim::Joint> own(skeleton.size());  // against its place at rest
  if (face.count == 0) for (size_t b = 1; b < own.size(); ++b) own[b].turned = skeleton[b].turn;
  const auto lay = [&](const anim::PartClip& clip, float seconds, float share, const std::vector<float>& mask) {
    const float frame = seconds * anim::kFramesPerSecond;
    for (size_t b = 1; b < clip.bones.size(); ++b) {
      const float by = share * mask[b];
      if (by <= 0) continue;
      const auto& tracks = clip.bones[b];
      const anim::Rotation turn = tracks.turn.empty() ? anim::Rotation{} : anim::value_at(tracks.turn, frame);
      const Point place = tracks.place.empty() ? Point{} : anim::value_at(tracks.place, frame);
      if (by >= 1) { own[b] = {place, turn}; continue; }
      own[b].turned = between(own[b].turned, turn, by);
      own[b].at = {own[b].at.x + (place.x - own[b].at.x) * by, own[b].at.y + (place.y - own[b].at.y) * by, own[b].at.z + (place.z - own[b].at.z) * by};
    }
  };
  // The first layer is the ground and shows whole, unless it has no share and another one has (hands.cpp). No layer at all: a face at rest.
  const bool grounded = face.count > 0 && (face.on[0].share > 0 || std::ranges::none_of(face.on, [](const Showing& s) { return s.share > 0.05f; }));
  for (size_t i = 0; i < face.on.size(); ++i) lay(clips_.at(size_t(face.on[i].clip)), face.on[i].seconds, i > 0 ? face.on[i].share : float(grounded), masks_[0]);
  for (const Showing& s : adds.on) lay(adds_.at(size_t(s.clip)), s.seconds, s.share, masks_[kMaskOfAdd[size_t(s.clip)]]);
  lay(adds_[kShutting], kShutAt, shut, masks_[1]);
  for (size_t i = 0; i < lids_.size(); ++i) {
    anim::Rotation& turn = own[lids_[i]].turned;
    const float now = 2 * std::atan2(turn.z, turn.w) / kDegree, half = (lid_of(now, shape.lids[i], i >= 2) - now) * kDegree / 2;
    turn = anim::after({0, 0, std::sin(half), std::cos(half)}, turn);
  }

  // In the axes of the head, as on the common face; a shape only moves places.
  std::vector<anim::Joint> now(skeleton.size());
  std::vector<Point> rest(skeleton.size()), moved(skeleton.size());
  for (size_t b = 1; b < skeleton.size(); ++b) {
    const size_t on = size_t(skeleton[b].on);
    now[b] = {anim::sum(now[on].at, anim::turned(now[on].turned, anim::sum(skeleton[b].at, own[b].at))), anim::after(now[on].turned, own[b].turned)};
    rest[b] = anim::sum(rest[on], skeleton[b].at);
  }
  for (size_t i = 0; i < shape.moved.size(); ++i) moved[shaped_[i]] = shape.moved[i];

  const size_t head = size_t(rig_.bone_of_joint(anim::kHead)), first = rig_.first_of_face();
  const Affine &stands = rig_.skeleton().bones[head].rest, on_pitch = after(bones[head], stands), back = inverse(stands);
  for (size_t b = 1; b < skeleton.size(); ++b) {
    Affine way = affine(anim::after(now[b].turned, anim::inverse(skeleton[b].turn)), anim::sum(now[b].at, moved[b]));
    Point wide{1, 1, 1};
    Point from = anim::sum(rest[b], moved[b]);  // models of faces are made on the shape
    if (b == eye_l_ || b == eye_r_) {
      wide = shape.eyes, from = rest[b];        // the eyes are the same model for everybody
    } else if (b == lip_) {
      // The wider the mouth, the flatter the lip: by the way from its middle to both ends.
      const float ends = length(less(now[lip_middle_].at, now[lip_end_l_].at)) + length(less(now[lip_middle_].at, now[lip_end_r_].at));
      wide.x = wide.y = std::min(1.0f, 1 - (ends * 100 - 5.781f) / 4);
    }
    for (auto& row : way) {
      row[0] *= wide.x, row[1] *= wide.y, row[2] *= wide.z;
      row[3] -= row[0] * from.x + row[1] * from.y + row[2] * from.z;
    }
    bones[first + b] = after(after(on_pitch, way), back);
  }
}

}  // namespace pes::scene
