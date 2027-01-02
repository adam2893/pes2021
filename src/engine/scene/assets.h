// The original's models and textures as parts of a scene, read through the layered file system: what a mod replaces is replaced here too.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "formats/fpk/fpk.h"
#include "scene/scene.h"
#include "vfs/vfs.h"

namespace pes::scene {

// Where a texture named in a model lies: /Assets/pes16/model/x/sourceimages/ + a.tga is Asset/model/x/sourceimages/#windx11/a.ftex.
std::string texture_path(const std::string& directory, const std::string& file);

class Assets {
 public:
  explicit Assets(const vfs::Vfs& files) : files_(files) {}

  const vfs::Vfs& files() const { return files_; }
  Picture picture(const std::string& path);                         // null when there is none; damaged: throws
  // One that the program puts together itself, kept under a name of its own until this object goes.
  Picture picture(const std::string& name, const std::function<Picture()>& make);
  std::shared_ptr<const fpk::Package> package(const std::string& path);  // throws when it is not there

  // The original's shader for a material. Without a program where the tables have none.
  Shading shading(const fmdl::Material& material);
  // One of the original's programs by its name, for passes that no material asks for. Null when there is none.
  std::shared_ptr<const shaders::Program> program(const std::string& name);

  // Adds the finest level of the meshes of `from` to `to`. `bone`: the number in `to` of each bone of `from`. `change` may change what the file says, and
  // leaves a mesh out by returning false.
  using Change = std::function<bool(const fmdl::Model& from, const fmdl::Mesh& mesh, Surface& surface)>;
  void add(Model& to, const fmdl::Model& from, const std::vector<uint16_t>& bone, const Change& change = {});

 private:
  struct Shaders {
    std::map<std::string, shaders::Program> programs;
    shaders::Tables tables;
    std::map<std::string, std::shared_ptr<const shaders::Program>> used;  // one for all materials that have it
  };
  Shaders& shaders();

  const vfs::Vfs& files_;
  std::map<std::string, Picture> pictures_;
  std::optional<Shaders> shaders_;  // read when the first asks
  std::map<std::string, std::shared_ptr<const fpk::Package>> packages_;
};

}  // namespace pes::scene
