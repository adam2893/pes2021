#include "scene/light.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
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

// The colour of something that glows at so many degrees Kelvin, with brightness 1 and 6500 as white (Kang and others, 2002).
std::array<double, 3> glowing(double t) {
  const auto colour = [](double k) {
    const double x = k <= 4000 ? -0.2661239e9 / (k * k * k) - 0.2343589e6 / (k * k) + 0.8776956e3 / k + 0.179910 : -3.0258469e9 / (k * k * k) + 2.1070379e6 / (k * k) + 0.2226347e3 / k + 0.240390;
    const double y = k <= 2222 ? ((-1.1063814 * x - 1.34811020) * x + 2.18555832) * x - 0.20219683 : k <= 4000 ? ((-0.9549476 * x - 1.37418593) * x + 2.09137015) * x - 0.16748867 : ((3.0817580 * x - 5.87338670) * x + 3.75112997) * x - 0.37001483;
    const double a = x / y, b = (1 - x - y) / y;
    return std::array{3.2404542 * a - 1.5371385 - 0.4985314 * b, -0.9692660 * a + 1.8760108 + 0.0415560 * b, 0.0556434 * a - 0.2040259 + 1.0572252 * b};
  };
  const auto one = colour(t), white = colour(6500);
  return {one[0] / white[0], one[1] / white[1], one[2] / white[2]};
}

}  // namespace

std::optional<fox2::File> light_file(Assets& assets, const std::string& stadium, const Occasion& occasion) {
  const auto path_of = [&](const char* weather) { return "Asset/model/bg/" + stadium + "/light/#Win/light_" + stadium + weather + ".fpkd"; };
  std::string path = path_of(occasion.rain ? "_ar" : "_af");
  if (!assets.files().exists(path)) path = path_of("_af");  // six stadiums have no file for rain; that the original then takes this one is a guess
  if (!assets.files().exists(path)) return std::nullopt;
  const auto package = assets.package(path);
  const auto scene = std::ranges::find_if(package->files(), [](const fpk::File& f) { return f.path.ends_with(".fox2"); });
  if (scene == package->files().end()) return std::nullopt;
  return fox2::parse(package->bytes(*scene));
}

std::optional<double> clock_of(const fox2::File& file, const Occasion& occasion) {
  const Hour now = hour_of(file, occasion);
  if (!now.all) return std::nullopt;
  return now.value("overrideDateTime", "dateTimeHour").number + now.value("overrideDateTime", "dateTimeMinute").number / 60;
}

std::optional<Shine> shine_of(const fox2::File& file, const Occasion& occasion) {
  const Hour now = hour_of(file, occasion);
  const auto number = [&](const char* name) { return float(now.value("overrideModelIntensity", name).number); };
  if (!now.all || (!(*now.all)["overrideModelIntensity"].number && !(now.own && (*now.own)["overrideModelIntensity"].number))) return std::nullopt;
  return Shine{number("modelIntensityTvBox"), number("modelIntensityBillNormal"), number("modelIntensityAd")};
}

std::vector<Lamp> lamps_of(const fox2::File& file, const Occasion& occasion) {
  // Each span has a list of what shows in it. What stands on any such list, or hangs on something that does, shows only in the spans that name it.
  const fox2::Entity* span = span_of(file, occasion);
  std::set<uint64_t> switched, now;
  for (const fox2::Entity& e : file.entities)
    if (const fox2::Property* objects = e.type == "TimeOfDayObjectProxy" ? e.find("targetObjects") : nullptr)
      for (const fox2::Value& v : objects->values) {
        switched.insert(v.entity);
        if (span && e["parent"].entity == span->address) now.insert(v.entity);
      }
  const auto shows = [&](const fox2::Entity* e) {
    for (int depth = 0; e && depth < 16; ++depth, e = file.at((*e)["parent"].entity)) if (switched.contains(e->address) && !now.contains(e->address)) return false;
    return true;
  };
  std::vector<Lamp> out;
  for (const fox2::Entity& e : file.entities) {
    if (e.type != "SpotLight" || !e["enable"].number || !e["showObject"].number || e["dimmer"].number || !shows(&e)) continue;
    const auto number = [&](const char* name) { return e[name].number; };
    const auto half = [&](const char* name) { return std::cos(number(name) * std::numbers::pi / 360); };
    Lamp l;
    const Affine place = place_of(file, e);
    const Point down = moved(place, {0, -1, 0});
    l.at = moved(place, {});
    const double x = down.x - l.at.x, y = down.y - l.at.y, z = down.z - l.at.z, length = std::sqrt(x * x + y * y + z * z);
    l.towards = {float(x / length), float(y / length), float(z / length)};
    l.reach = float(number("outerRange"));
    l.inner = float(number("innerRange"));
    const double edge = half("umbraAngle"), full = half("penumbraAngle");
    if (!(length > 0 && l.reach > 0 && full > edge)) continue;
    l.edge = float(edge);
    l.sharp = float(1 / (full - edge));
    l.fall = float(number("attenuationExponent"));
    const double size = number("lightSize");
    l.size = float(size / std::sqrt(size * size + 4));
    l.mirrors = e["hasSpecular"].number;
    // All its light spread over the cone. Where the last number comes from is not known; every captured lamp has it, whatever its cone.
    const double strength = number("lumen") * number("powerScale") / (2 * std::numbers::pi * (1 - edge)) * 0.6889179;
    const auto colour = glowing(number("temperature"));
    for (size_t i = 0; i < 3; ++i) l.colour[i] = float(strength * colour[i] * e["color"].four[i]);
    out.push_back(l);
  }
  return out;
}

std::shared_ptr<const Finish> finish_of(Assets& assets, const std::string& stadium, const Occasion& occasion) {
  const auto read = light_file(assets, stadium, occasion);
  if (!read) return nullptr;
  const fox2::File& file = *read;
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
