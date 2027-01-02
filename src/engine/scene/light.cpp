#include "scene/light.h"

#include <algorithm>
#include <string_view>
#include <vector>

#include "formats/fox2/fox2.h"

namespace pes::scene {
namespace {

// Which span of the day a match has: the words its name ends in say so, and the last one that fits counts; a file without such words has its first one.
// As 0x14191C040 and 0x14191C800 of the original. Its further step, one span on later in the match, is not made yet (placeholder PH-G2).
const fox2::Entity* span_of(const fox2::File& file, const Occasion& o) {
  const std::string_view hour = o.night ? "_night" : "_day", year = o.winter ? "_w" : "_s";
  const auto day = std::ranges::find(file.entities, "TimeOfDay", &fox2::Entity::type);
  const fox2::Property* spans = day == file.entities.end() ? nullptr : day->find("timeSpans");
  const fox2::Entity* out = nullptr;
  for (const fox2::Value& v : spans ? spans->values : std::vector<fox2::Value>{}) {
    const fox2::Entity* span = file.at(v.entity);
    if (!span) continue;
    std::string_view name = (*span)["name"].text;
    if (!out) out = span;
    if (name.ends_with(year)) name.remove_suffix(year.size());
    if (name.ends_with(hour)) out = span;
  }
  return out;
}

// The settings of an hour: each group of them counts where its switch is on, otherwise what the file says for all hours.
struct Hour {
  const fox2::Entity *all = nullptr, *own = nullptr;
  const fox2::Value& value(const char* group, const char* name) const { return (own && (*own)[group].number ? *own : *all)[name]; }
};
Hour hour_of(const fox2::File& file, const Occasion& o) {
  Hour h;
  const fox2::Entity* span = span_of(file, o);
  for (const fox2::Entity& e : file.entities) {
    if (e.type != "TimeOfDaySettings") continue;
    if (const uint64_t parent = e["parent"].entity; !parent) h.all = &e;
    else if (span && parent == span->address) h.own = &e;
  }
  return h;
}

// /Assets/pes16/model/bg/common/lut/a.ftex lies at Asset/model/bg/common/lut/#windx11/a.ftex.
std::string table_path(const std::string& asset) {
  const size_t cut = asset.rfind('/') + 1;
  return texture_path(asset.substr(0, cut), asset.substr(cut));
}

}  // namespace

std::shared_ptr<const Finish> finish_of(Assets& assets, const std::string& stadium, const Occasion& occasion) {
  const auto path_of = [&](const char* weather) { return "Asset/model/bg/" + stadium + "/light/#Win/light_" + stadium + weather + ".fpkd"; };
  std::string path = path_of(occasion.rain ? "_ar" : "_af");
  if (!assets.files().exists(path)) path = path_of("_af");  // six stadiums have no file for rain; that the original then takes this one is a guess
  if (!assets.files().exists(path)) return nullptr;
  const auto package = assets.package(path);
  const auto scene = std::ranges::find_if(package->files(), [](const fpk::File& f) { return f.path.ends_with(".fox2"); });
  if (scene == package->files().end()) return nullptr;
  const fox2::File file = fox2::parse(package->bytes(*scene));
  const Hour now = hour_of(file, occasion);
  if (!now.all) return nullptr;

  auto out = std::make_shared<Finish>();
  if (const fox2::Entity* grading = file.at(now.value("overrideColorGrading", "colorGradingData").entity)) out->colours = assets.picture(table_path((*grading)["sdrGameGradingLut"].text));
  for (const fox2::Entity& e : file.entities)
    if (e.type == "PesPluginSettings") out->glow_from = float(e["bloomBrightnessExtraction"].number), out->glow = float(e["bloomWeight"].number);
  out->smaller = assets.program("DownSampleColorQuarterSize");
  out->bright = assets.program("TonemapBrightpass");
  out->blur = assets.program("blur_kawase");
  out->sum = assets.program("blur_kawase_copy");
  out->curve = assets.program("ColorCorrection_CubeLut");
  const bool whole = out->colours && out->smaller && out->bright && out->blur && out->sum && out->curve;
  return whole ? out : nullptr;
}

}  // namespace pes::scene
