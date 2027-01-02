#include "scene/stadium.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <optional>
#include <set>
#include <stdexcept>

#include "formats/fox2/fox2.h"
#include "scene/light.h"

namespace pes::scene {
namespace {

constexpr const char* kBackgrounds = "Asset/model/bg/";

// The numbers of the original's class StadiumModel; the program gives them these names itself (docs/formats/stadium.md).
enum { kDemo = 15 };                              // StadiumModel_Kind: only in cut scenes
enum { kShadowOnly = 1, kDisableShadow = 2 };     // StadiumModel_DrawMode
enum { kVisible = 2 };                            // one of the flags of an entity with a place

struct Maker {
  vfs::Vfs& files;
  Assets& assets;
  const Occasion& occasion;
  std::optional<Shine> shine;
  Stadium out;

  // Everything that the scene files of a package place. `path`: without its ending. False when there is no such package.
  bool add(const std::string& path) {
    if (!files.exists(path + ".fpk") || !files.exists(path + ".fpkd")) return false;
    const auto models = assets.package(path + ".fpk"), scenes = assets.package(path + ".fpkd");
    std::map<std::pair<std::string, int>, std::shared_ptr<const Model>> made;  // one model may stand in many places
    for (const fpk::File& f : scenes->files()) {
      if (!f.path.ends_with(".fox2")) continue;
      const fox2::File scene = fox2::parse(scenes->bytes(f));
      for (const fox2::Entity& e : scene.entities) {
        const std::string& file = e["modelFile"].text;
        if (file.empty() || !e.type.ends_with("Model") || !(int(e["flags"].number) & kVisible) || int(e["kind"].number) == kDemo) continue;
        if (!occasion.snow && e["name"].text.find("_ForSnow") != std::string::npos) continue;
        const int mode = int(e["drawMode"].number);
        auto& model = made[{file, mode}];
        if (!model) model = read(*models, file, mode);
        if (model && !model->indices.empty()) out.instances.push_back({model, {place_of(scene, e)}, true});
      }
    }
    return true;
  }
  std::shared_ptr<const Model> read(const fpk::Package& package, const std::string& path, int mode) {
    const auto f = std::ranges::find(package.files(), path, &fpk::File::path);
    if (f == package.files().end()) { out.missing.push_back(path); return std::make_shared<Model>(); }
    auto model = std::make_shared<Model>();
    const fmdl::Model from = fmdl::parse(package.bytes(*f));
    const std::vector<uint16_t> still(from.bones.size(), 0);
    assets.add(*model, from, still, [&](const fmdl::Model&, const fmdl::Mesh&, Surface& s) {
      if (!occasion.rain && s.material.technique.find("Puddle") != std::string::npos) return false;
      if (mode == kShadowOnly) s.seen = false;
      if (mode == kDisableShadow) s.casts = false;
      if (shine && s.material.technique == "pes3DFW_Constant_SRGB_Bill")
        for (fmdl::Parameter& p : s.material.parameters)
          if (p.name == "SelfColorIntensity") p.value[0] = s.material.name.starts_with("bill") ? shine->boards : s.material.name.starts_with("tv") ? shine->screens : shine->adverts;
      return true;
    });
    return model;
  }
  void want(const std::string& path) { if (!add(path)) out.missing.push_back(path + ".fpk"); }
};

// The value of name="..." in an element; -1 as the original when it is not there.
std::optional<std::string_view> attribute(std::string_view element, std::string_view name) {
  for (size_t at = 0; (at = element.find(name, at)) != std::string_view::npos; at += name.size()) {
    const std::string_view rest = element.substr(at + name.size());
    if (!at || element[at - 1] != ' ' || !rest.starts_with("=\"")) continue;
    return rest.substr(2, rest.find('"', 2) - 2);
  }
  return std::nullopt;
}
int number(std::string_view element, std::string_view name) {
  int value = -1;
  if (const auto text = attribute(element, name)) std::from_chars(text->data(), text->data() + text->size(), value);
  return value;
}

}  // namespace

Affine place_of(const fox2::File& scene, const fox2::Entity& e, int depth) {
  if (depth > 16) throw std::runtime_error("the entities of a scene file hang on each other in a ring");
  Affine own = kStill;
  if (const fox2::Entity* t = scene.at(e["transform"].entity)) {
    const auto &scale = (*t)["transform_scale"].four, &turn = (*t)["transform_rotation_quat"].four, &at = (*t)["transform_translation"].four;
    own = affine({turn[0], turn[1], turn[2], turn[3]}, {at[0], at[1], at[2]});
    for (auto& row : own) for (size_t k = 0; k < 3; ++k) row[k] *= scale[k];
  }
  if (const fox2::Entity* p = scene.at(e["pivotTransform"].entity)) {  // the point that turn and scale leave where it is
    const auto &pivot = (*p)["pivotTransform_pivot"].four, &moved = (*p)["pivotTransform_pivotTranslation"].four;
    for (size_t r = 0; r < 3; ++r) own[r][3] += moved[r] + pivot[r] - own[r][0] * pivot[0] - own[r][1] * pivot[1] - own[r][2] * pivot[2];
  }
  const fox2::Entity* parent = scene.at(e["parent"].entity);
  return parent ? after(place_of(scene, *parent, depth + 1), own) : own;
}

std::pair<std::string, Occasion> ground_of(const std::string& words) {
  std::pair<std::string, Occasion> out;
  size_t end = words.find(':');
  out.first = words.substr(0, end);
  while (end != std::string::npos) {
    const size_t from = end + 1;
    end = words.find(':', from);
    const std::string word = words.substr(from, end == std::string::npos ? end : end - from);
    if (word == "night") out.second.night = true;
    else if (word == "rain") out.second.rain = true;
    else if (word == "snow") out.second.snow = true;
    else if (word == "winter") out.second.winter = true;
    else if (word != "day" && word != "summer") throw std::runtime_error("a ground is a stadium with :day, :night, :rain, :snow, :summer or :winter, not :" + word);
  }
  return out;
}

std::string board_set(std::string_view rules, int stadium, const Occasion& o) {
  const auto fits = [](int wanted, int is) { return wanted == -1 || wanted == is; };
  for (size_t at = 0; (at = rules.find("<condition", at)) != std::string_view::npos;) {
    const size_t end = std::min(rules.find('>', at), rules.size());
    const std::string_view rule = rules.substr(at, end - at);
    at = end;
    const int team = number(rule, "hometeamid"), others = number(rule, "teamexclusion");
    if (!fits(number(rule, "stid"), stadium) || !fits(number(rule, "compeid"), o.competition)) continue;
    if (team != -1 && others != -1 && !(others == 0 ? team == o.home : others == 1 && team != o.home)) continue;
    // Region, language, title and the state of the line are not known here: a rule that asks for one is passed over (placeholder PH-G9).
    if (number(rule, "region") != -1 || number(rule, "language") != -1 || number(rule, "title") != -1 || number(rule, "onlinestatus") != -1) continue;
    return std::string(attribute(rule, "pattern").value_or(""));
  }
  return {};
}

std::vector<std::string> stadiums(const vfs::Vfs& files) {
  std::set<std::string> out;
  const std::string begin = std::string(kBackgrounds) + "st";
  for (const std::string& path : files.paths(begin)) {
    const std::string name = path.substr(begin.size() - 2, path.find_first_of("./", begin.size()) - begin.size() + 2);
    if (name.size() == 5 && std::all_of(name.begin() + 2, name.end(), [](char c) { return c >= '0' && c <= '9'; })) out.insert(name);
  }
  return {out.begin(), out.end()};
}

Stadium stadium(vfs::Vfs& files, Assets& assets, const std::string& name, const Occasion& occasion) {
  for (const std::string& archive : {std::string("common"), std::string("common_ext"), name})
    if (files.exists(kBackgrounds + archive + ".cpk")) files.mount_inside(kBackgrounds + archive + ".cpk");
  const std::string folder = kBackgrounds + name + "/", main = folder + "#Win/" + name;
  if (!files.exists(main + ".fpk")) throw std::runtime_error("there is no stadium " + name);
  const auto light = light_file(assets, name, occasion);
  Maker make{files, assets, occasion, light ? shine_of(*light, occasion) : std::nullopt, {}};
  make.want(main);
  if (!make.add(folder + "pitch/#Win/pitch_" + name) && !make.add(folder + "#Win/pitch_" + name)) make.out.missing.push_back("the pitch of " + name);
  make.add(main + (occasion.night ? "_n" : "_d") + (occasion.rain ? "r" : "f"));
  make.add(folder + "tv/#Win/tv_" + name);
  if (occasion.people) make.add(folder + "scarecrow/#Win/scarecrow_" + name);

  const std::string common = std::string(kBackgrounds) + "common/";
  make.add(common + "ad/#Win/ad_" + name + "_normal");
  const std::string rules = "common/bg/model/bg/bill/config/config.xml";
  if (files.exists(rules)) {
    const auto text = fpk::plain(files.read(rules));
    const std::string set = board_set({reinterpret_cast<const char*>(text.data()), text.size()}, std::stoi(name.substr(2)), occasion);
    if (!set.empty()) make.want(common + "bill/" + set + "/#Win/" + set);
  }
  // The flags at the corners: a home team's own, or the ones all stadiums share, which have no scene file.
  char own[16];
  std::snprintf(own, sizeof own, "%05d", std::max(occasion.home, 0));
  if (!make.add(folder + "cornerflag/#Win/cornerflag_" + own)) {
    const auto package = assets.package(common + "cornerflag/#Win/cornerflag.fpk");
    if (const fpk::File* f = package->find("cf_common_2019A.fmdl")) {
      const auto flag = make.read(*package, f->path, 0);
      for (const float x : {-52.5f, 52.5f}) for (const float z : {-34.0f, 34.0f}) make.out.instances.push_back({flag, {affine(x < 0 ? anim::Rotation{} : anim::Rotation{0, 1, 0, 0}, {x, 0, z})}});
    }
  }
  return std::move(make.out);
}

}  // namespace pes::scene
