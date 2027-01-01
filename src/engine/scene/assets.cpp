#include "scene/assets.h"

#include <stdexcept>

namespace pes::scene {
namespace {

constexpr const char* kFolder = "/Assets/pes16/";

bool begins(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

Kind kind_of(const std::string& technique) {
  if (technique.find("Skin") != std::string::npos) return Kind::skin;
  if (technique.find("Hair") != std::string::npos) return Kind::hair;
  if (technique.find("Pitch") != std::string::npos) return Kind::turf;
  for (const char* cloth : {"Shirt", "Pants", "Sleeve", "Collar", "Uniform", "Cloth"}) if (technique.find(cloth) != std::string::npos) return Kind::cloth;
  return Kind::plain;
}

}  // namespace

std::string texture_path(const std::string& directory, const std::string& file) {
  const std::string inner = begins(directory, kFolder) ? directory.substr(std::string(kFolder).size()) : directory;
  return (begins(inner, "model/") ? "Asset/" : "common/") + inner + "#windx11/" + file.substr(0, file.rfind('.')) + ".ftex";
}

Picture Assets::picture(const std::string& path) {
  const auto [at, fresh] = pictures_.try_emplace(path);
  if (fresh && files_.exists(path)) {
    const auto bytes = fpk::plain(files_.read(path));
    at->second = std::make_shared<ftex::Texture>(ftex::parse(bytes.data(), bytes.size()));
  }
  return at->second;
}

std::shared_ptr<const fpk::Package> Assets::package(const std::string& path) {
  auto& p = packages_[path];
  if (!p) p = std::make_shared<fpk::Package>(files_.read(path));
  return p;
}

void Assets::add(Model& to, const fmdl::Model& from, const std::vector<uint16_t>& bone, const Change& change) {
  for (const fmdl::Mesh& mesh : from.meshes) {
    if (mesh.simulated || mesh.indices.empty()) continue;
    const fmdl::Material& m = from.materials[mesh.material];
    const auto picture_of = [&](const char* role) {
      const fmdl::Texture* t = m.texture(role);
      return t && !t->file.empty() ? picture(texture_path(t->directory, t->file)) : nullptr;
    };
    const auto number = [&](const char* name) { const auto* p = m.parameter(name); return p ? (*p)[0] : 1.0f; };
    Surface s;
    s.technique = m.technique;
    s.kind = kind_of(m.technique);
    s.base = picture_of(s.kind == Kind::turf ? "Base_Tex_2_SRGB" : "Base_Tex_SRGB");
    s.normal = picture_of("NormalMap_Tex_NRM");
    s.gloss = picture_of("SpecularMap_Tex_LIN");
    if (s.kind == Kind::turf) s.grain = picture_of("Grain_Tex_LIN");
    if (s.kind == Kind::turf) s.repeat = {number("URepeat_UV"), number("VRepeat_UV")};  // hair has these too, but not for this picture
    s.two_sided = mesh.two_sided();
    s.cut_out = mesh.cut_out() && s.kind != Kind::turf;  // the opacity of the turf's picture is not one
    s.blended = m.technique.find("3DDC") != std::string::npos;  // laid over what is there
    if (change && !change(from, mesh, s)) continue;

    const auto first_vertex = uint32_t(to.vertices.size());
    for (fmdl::Vertex v : mesh.vertices) {
      if (mesh.skinned) for (size_t k = 0; k < 4; ++k) v.bones[k] = v.weights[k] ? bone.at(v.bones[k]) : 0;
      else v.bones = {}, v.weights = {255, 0, 0, 0};
      to.vertices.push_back(v);
    }
    const fmdl::Slice finest = mesh.levels.empty() ? fmdl::Slice{0, uint32_t(mesh.indices.size())} : mesh.levels[0];
    to.parts.push_back({std::move(s), uint32_t(to.indices.size()), finest.count});
    for (uint32_t k = 0; k < finest.count; ++k) to.indices.push_back(first_vertex + mesh.indices[finest.first + k]);
  }
}

Instance pitch(vfs::Vfs& files, Assets& assets, const std::string& stadium) {
  files.mount_inside("Asset/model/bg/common.cpk");
  files.mount_inside("Asset/model/bg/" + stadium + ".cpk");
  const auto package = assets.package("Asset/model/bg/" + stadium + "/pitch/#Win/pitch_" + stadium + ".fpk");
  const fpk::File* file = package->find(stadium + "_pitch.fmdl");
  if (!file) throw std::runtime_error("no pitch in the package of " + stadium);
  auto model = std::make_shared<Model>();
  assets.add(*model, fmdl::parse(package->bytes(*file)), {});
  return {std::move(model), {kStill}};
}

}  // namespace pes::scene
