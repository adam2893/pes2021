#include "scene/assets.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace pes::scene {
namespace {

constexpr const char* kFolder = "/Assets/pes16/";

bool begins(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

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

Picture Assets::picture(const std::string& name, const std::function<Picture()>& make) {
  const auto [at, fresh] = pictures_.try_emplace(name);
  if (fresh) at->second = make();
  return at->second;
}

std::shared_ptr<const fpk::Package> Assets::package(const std::string& path) {
  auto& p = packages_[path];
  if (!p) p = std::make_shared<fpk::Package>(files_.read(path));
  return p;
}

Assets::Shaders& Assets::shaders() {
  if (!shaders_) {
    shaders_.emplace();
    for (const std::string& path : files_.paths("shaders/dx11/")) {
      const auto bytes = path.ends_with(".fsop") || path.ends_with("NoLnm_dx11.lua") ? files_.read(path) : std::vector<uint8_t>{};
      if (path.ends_with(".fsop")) shaders::read_programs(bytes, shaders_->programs);
      else if (!bytes.empty()) shaders::read_tables({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, shaders_->tables);
    }
  }
  return *shaders_;
}

std::shared_ptr<const shaders::Program> Assets::program(const std::string& name) {
  Shaders& all = shaders();
  std::string small = name;
  for (char& c : small) c = char(std::tolower(static_cast<unsigned char>(c)));
  const auto at = all.programs.find(small);
  if (at == all.programs.end()) return nullptr;
  auto& program = all.used[small];
  if (!program) program = std::make_shared<shaders::Program>(at->second);
  return program;
}

Shading Assets::shading(const fmdl::Material& material) {
  const shaders::Tables& tables = shaders().tables;
  Shading s;
  const std::string& technique = tables.used(material);
  for (const auto& [pass, layer] : {std::pair{"Deferred", Layer::solid}, {"Deferred_Decal", Layer::sticker}, {"Forward", Layer::clear}}) {
    const std::string* name = tables.program(technique, pass);
    if (!name || !(s.program = program(*name))) continue;
    s.layer = layer;
    break;
  }
  if (const auto packing = tables.techniques.find(technique); packing != tables.techniques.end()) {
    s.numbers = shaders::numbers(packing->second, material);
    s.roles = packing->second.textures;
  }
  return s;
}

void Assets::add(Model& to, const fmdl::Model& from, const std::vector<uint16_t>& bone, const Change& change) {
  for (const fmdl::Mesh& mesh : from.meshes) {
    if (mesh.indices.empty()) continue;
    Surface s;
    s.material = from.materials[mesh.material];
    for (const fmdl::Texture& t : s.material.textures) if (!t.file.empty()) if (auto p = picture(texture_path(t.directory, t.file))) s.pictures.emplace(t.role, std::move(p));
    const std::string& technique = s.material.technique;
    const bool turf = technique.find("Pitch") != std::string::npos;
    s.two_sided = mesh.two_sided();
    s.cut_out = mesh.cut_out() && !turf;  // the opacity of the turf's picture is not one
    s.casts = !turf;
    if (change && !change(from, mesh, s)) continue;
    s.shading = shading(s.material);
    if (mesh.net) s.shading.program = nullptr;  // the original's shader divides the net's triangles; not done yet (placeholder PH-G1)
    if (!s.shading.program) s.shading.layer = mesh.net ? Layer::clear : technique.find("3DDC") != std::string::npos ? Layer::sticker : technique.find("3DFW") != std::string::npos ? Layer::clear : Layer::solid;
    s.faint = mesh.laid_over();
    s.casts &= s.shading.layer == Layer::solid;

    Part part{std::move(s), uint32_t(to.indices.size()), 0, {}};
    const auto here = [&](uint16_t of_model) {
      const auto at = std::ranges::find(part.bones, of_model);
      if (at == part.bones.end()) {
        if (part.bones.size() == kPartBones) throw std::runtime_error("a part of a model with too many bones");
        part.bones.push_back(of_model);
        return uint16_t(part.bones.size() - 1);
      }
      return uint16_t(at - part.bones.begin());
    };
    const bool bends = mesh.skinned && to.bones > 1;
    const auto first_vertex = uint32_t(to.vertices.size());
    for (fmdl::Vertex v : mesh.vertices) {
      for (size_t k = 0; k < 4; ++k) v.bones[k] = bends && v.weights[k] ? here(bone.at(v.bones[k])) : 0;
      if (!bends) v.weights = {255, 0, 0, 0};
      to.vertices.push_back(v);
    }
    const fmdl::Slice finest = mesh.levels.empty() ? fmdl::Slice{0, uint32_t(mesh.indices.size())} : mesh.levels[0];
    part.count = finest.count;
    to.parts.push_back(std::move(part));
    for (uint32_t k = 0; k < finest.count; ++k) to.indices.push_back(first_vertex + mesh.indices[finest.first + k]);
  }
}

}  // namespace pes::scene
