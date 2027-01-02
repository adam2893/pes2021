#include "scene/light.h"

#include <algorithm>

#include "formats/fox2/fox2.h"

namespace pes::scene {
namespace {

// A day is three o'clock, a night seven: the spans of the files with the words "day" and "night" in their names. What the original chooses for which match is
// not read yet (placeholder PH-G2).
int hour_of(const Occasion& o) { return o.night ? 19 : 15; }

// The settings of an hour: each group of them counts where its switch is on, otherwise what the file says for all hours.
struct Hour {
  const fox2::Entity *all = nullptr, *own = nullptr;
  const fox2::Value& value(const char* group, const char* name) const { return (own && (*own)[group].number ? *own : *all)[name]; }
};
Hour hour(const fox2::File& file, int wanted) {
  Hour h;
  for (const fox2::Entity& e : file.entities) {
    if (e.type != "TimeOfDaySettings") continue;
    if (!e["parent"].entity) h.all = &e;
    else if (e["dateTimeHour"].number == wanted) h.own = &e;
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
  const std::string path = "Asset/model/bg/" + stadium + "/light/#Win/light_" + stadium + (occasion.rain ? "_ar" : "_af") + ".fpkd";
  if (!assets.files().exists(path)) return nullptr;
  const auto package = assets.package(path);
  const auto scene = std::ranges::find_if(package->files(), [](const fpk::File& f) { return f.path.ends_with(".fox2"); });
  if (scene == package->files().end()) return nullptr;
  const fox2::File file = fox2::parse(package->bytes(*scene));
  const Hour now = hour(file, hour_of(occasion));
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
