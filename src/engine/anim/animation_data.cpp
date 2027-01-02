#include "anim/animation_data.h"

#include "formats/strcode/strcode.h"
#include "vfs/vfs.h"

namespace pes::anim {
namespace {

constexpr const char* kFolder = "common/anime/";

std::vector<Clip> load_clips(const vfs::Vfs& files, const std::vector<std::string>& names) {
  std::unordered_map<uint32_t, Clip> found;
  for (int archive = 0;; ++archive) {
    const std::string path = std::string(kFolder) + "FoxAnim/Body/body_anime_file" + std::to_string(archive) + ".mtar";
    if (!files.exists(path)) break;
    for (Clip& clip : read_clips(files.read(path))) found.insert_or_assign(clip.key, std::move(clip));
  }
  std::vector<Clip> clips;
  for (const std::string& name : names) {
    const auto clip = found.find(strcode32(name));
    if (clip == found.end()) throw Error("no body clip with the name " + name);
    clips.push_back(clip->second);
  }
  return clips;
}

}  // namespace

AnimationData load_animation_data(const vfs::Vfs& files, const std::vector<std::string>& names) {
  const auto table = [&](std::string_view name) { return files.read(std::string(kFolder) + "AnimeTable/bin/" + std::string(name) + ".bin"); };
  const auto rig = files.read(std::string(kFolder) + "FoxAnim/Body/CharacterAssets/body_skel.frig");
  return {load_clips(files, names),
          read_skeleton(files.read(std::string(kFolder) + "FoxAnim/Body/CharacterAssets/body_anim_skel.ask")),
          read_rest_turns(files.read(std::string(kFolder) + "FoxAnim/Body/CharacterAssets/body_render_skel.ask")),
          read_motion_info([&](std::string_view name) { return files.read(std::string(kFolder) + "Mbinfo/bin/" + std::string(name) + ".bin"); }),
          ClipChoices(table("Animetable")),
          DribbleClips(table("Slidedribble")),
          read_blends(table("Parametricblendtable")),
          KickRows(table("Idletable"), table("Movetable")),
          PersonalClips(files.read(std::string(kFolder) + "playerID/bin/Derivationdatatable.bin")),
          PersonalTricks(files.read(std::string(kFolder) + "playerID/bin/Definedatatable.bin")),
          {read_mask(rig, "UBody"), read_mask(rig, "UBodyLArm"), read_mask(rig, "UBodyRArm"), read_mask(rig, "LRArm")}};
}

}  // namespace pes::anim
