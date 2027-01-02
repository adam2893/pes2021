#include "ui/library.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <set>

#include "formats/ftex/ftex.h"
#include "formats/dds/dds.h"
#include "formats/png/png.h"
#include "ui/text.h"

namespace pes::ui {
namespace {

std::string dashes_to_underscores(std::string s) {   // layouts write '_' where picture names have '-'
  for (char& c : s) if (c == '-') c = '_';
  return s;
}

constexpr const char* kMovements[] = {"cmnFrameAnime", "cmnFrameAnimeDialog", "cmnBlind"};   // the program itself reads these (shared_parts.cpp)

std::set<std::string> names_of(const afp::Timeline& t) {
  std::set<std::string> out;
  for (auto at = t.names.begin(); at != t.names.end();) {
    const auto end = std::find(at, t.names.end(), uint8_t(0));
    if (end != at) out.emplace(at, end);
    at = end == t.names.end() ? end : end + 1;
  }
  return out;
}

// Any file may lie in the game's wrapper, whose first bytes differ, or outside it; the makers of mods use that freely.
std::vector<uint8_t> opened(const std::vector<uint8_t>& stored) {
  return stored.size() >= 8 && std::memcmp(&stored[3], "WESYS", 5) == 0 ? afp::unwrap(stored.data(), stored.size()) : stored;
}

Image decode(const std::string& path, const std::vector<uint8_t>& stored) {
  const std::vector<uint8_t> raw = opened(stored);
  if (path.ends_with(".png")) {
    png::Picture p = png::parse(raw);
    return {p.width, p.height, std::move(p.rgba), path, Image::Form::rgba};
  }
  if (path.ends_with(".dds")) {
    dds::Picture p = dds::parse(raw);
    return {p.width, p.height, std::move(p.rgba), path, Image::Form::rgba};
  }
  if (path.ends_with(".ftex")) {
    ftex::Texture t = ftex::parse(raw.data(), raw.size());
    if (t.format == ftex::PixelFormat::BC3) return {int(t.width), int(t.height), std::move(t.mips.at(0)), path, Image::Form::bc3};
  }
  throw std::runtime_error("no reader for the picture " + path);
}

}  // namespace

Library::Library(Read read, std::string language, std::optional<Mods> mods) : read_(std::move(read)), language_(std::move(language)), mods_(std::move(mods)) {}

template <class Use>
auto Library::with_file(const std::string& path, Use use) -> decltype(use(std::vector<uint8_t>{})) {
  if (!is_from_mod(path)) return use(read_(path));
  try {
    return use(read_(path));
  } catch (const std::exception& e) {
    mods_->tell(path + " cannot be used (" + e.what() + ")");
    return use(mods_->game(path));
  }
}

std::pair<Library::Packs, Library::Layouts> Library::read_package(const std::vector<uint8_t>& raw) {
  const auto data = opened(raw);
  std::pair<Packs, Layouts> out;
  for (const auto& e : afp::parse_container(data)) {
    if (e.size < 4 || std::memcmp(&data[e.offset], "TXP2", 4) != 0) continue;
    auto p = std::make_unique<Pack>();
    p->package = std::make_unique<afp::Package>(std::vector<uint8_t>(data.begin() + long(e.offset), data.begin() + long(e.offset + e.size)));
    p->plates = afp::plate_index(*p->package);
    for (const auto& m : p->package->movies) {
      auto l = std::make_unique<Layout>();
      l->package = p->package.get();
      l->name = m.name;
      l->width = int(m.width);
      l->height = int(m.height);
      l->timeline = afp::load_timeline(*p->package, m);
      l->script = afp::load_script(*p->package, m);
      l->shapes = afp::decode_shapes(*p->package, m.name);
      out.second.emplace(m.name, std::move(l));
    }
    out.first.push_back(std::move(p));
  }
  return out;
}

void Library::open(const std::string& path) {
  if (packs_.count(path)) return;
  auto [packs, layouts] = with_file(path, read_package);
  // A mod's package can be older than the game's or lack a part: what the pages look for by name then comes from the game's own package.
  if (is_from_mod(path)) try {
    auto [own, own_layouts] = read_package(mods_->game(path));
    std::string lacks;
    const auto add = [&](const std::string& name) { lacks += (lacks.empty() ? "" : ", ") + name; };
    for (auto& [name, l] : own_layouts) {
      const auto it = layouts.find(name);
      if (it != layouts.end()) {
        const std::set<std::string> there = names_of(it->second->timeline);
        std::string lost;
        for (const std::string& n : names_of(l->timeline)) if (!there.count(n)) lost += (lost.empty() ? "" : ", ") + n;
        if (lost.empty()) continue;
        if (std::find(std::begin(kMovements), std::end(kMovements), name) == std::end(kMovements)) {   // what has no name here is not filled or moved
          mods_->tell(path + ": the layout " + name + " has no part or movement with the name " + lost);
          continue;
        }
      }
      add(name);
      layouts[name] = std::move(l);
    }
    for (auto& p : own) {
      for (const auto& [name, _] : p->plates)
        if (std::none_of(packs.begin(), packs.end(), [&](const auto& m) { return m->plates.count(name) != 0; })) add(name);
      packs.push_back(std::move(p));   // also holds the textures of the movies just taken
    }
    if (!lacks.empty()) mods_->tell(path + " lacks parts of the game's file, which are taken from the game: " + lacks);
  } catch (const std::exception&) {}   // the game has no such package: nothing to compare with
  for (auto& [name, l] : layouts) layouts_.emplace(name, std::move(l));
  packs_.emplace(path, std::move(packs));
}

const Layout* Library::layout(const std::string& movie) {
  const auto it = layouts_.find(movie);
  return it == layouts_.end() ? nullptr : it->second.get();
}

std::shared_ptr<const Image> Library::image(Pack& p, size_t record) {
  auto& slot = p.images[record];
  if (!slot) {
    afp::Texture t = p.package->decode_texture(record, true);
    const bool packed = !t.bc3.empty();
    slot = std::make_shared<const Image>(Image{int(t.width), int(t.height), std::move(packed ? t.bc3 : t.rgba), t.name, packed ? Image::Form::bc3 : Image::Form::rgba});
  }
  return slot;
}

std::optional<PlateImage> Library::plate(const afp::Package& first, const std::string& name, const std::string& second) {
  const std::string key = dashes_to_underscores(name);
  const auto in = [&](Pack& p) -> std::optional<PlateImage> {
    const auto it = p.plates.find(key);
    if (it == p.plates.end()) return std::nullopt;
    const auto& f = p.package->plates.at(it->second).f;   // texture, then the rectangle in half texels
    if (f[0] >= p.package->texture_records.size() || f[3] < f[1] || f[4] < f[2]) return std::nullopt;
    auto img = image(p, f[0]);
    const float w = 2.0f * float(img->width), h = 2.0f * float(img->height);
    // The picture is shown half a texel wider on every side than the part of the texture it samples.
    return PlateImage{std::move(img), float(f[3] - f[1]) / 2 + 1, float(f[4] - f[2]) / 2 + 1,
                      float(f[1]) / w, float(f[2]) / h, float(f[3]) / w, float(f[4]) / h};
  };
  for (auto& [path, packs] : packs_)
    for (auto& p : packs)
      if (p->package.get() == &first)
        if (auto r = in(*p)) return r;
  if (const auto it = packs_.find(second); it != packs_.end())
    for (auto& p : it->second)
      if (auto r = in(*p)) return r;
  for (auto& [path, packs] : packs_)
    for (auto& p : packs)
      if (auto r = in(*p)) return r;
  return std::nullopt;
}

const wfnt::Font* Library::font(int number) {
  if (number == 0) number = kDefaultFont;
  if (const auto it = fonts_.find(number); it != fonts_.end()) return it->second.get();
  auto& slot = fonts_[number];
  const FontInfo* info = font_info(number);
  if (!info) return nullptr;
  const std::string name = info->file;
  try {
    slot = with_file("common/menu/font/" + (name == "psm" ? "pes" : name) + "_fnt.bin", [&](const std::vector<uint8_t>& raw) -> std::unique_ptr<wfnt::Font> {
      const auto data = opened(raw);
      for (const auto& e : afp::parse_container(data))
        if (e.name.substr(0, e.name.find_first_of("_.")) == name)
          return std::make_unique<wfnt::Font>(std::vector<uint8_t>(data.begin() + long(e.offset), data.begin() + long(e.offset + e.size)));
      return nullptr;
    });
  } catch (const std::exception&) {}   // the language has no such font: the caller falls back
  return slot.get();
}

std::shared_ptr<const Image> Library::glyph(int number, const wfnt::Glyph& g, Edge edge) {
  auto& slot = glyphs_[{&g, edge}];
  if (!slot) {
    const wfnt::Font* f = font(number);
    if (!f) return nullptr;
    auto img = std::make_shared<Image>();
    img->width = letter_width(g, edge);
    img->height = letter_height(g, edge);
    img->name = "letter";
    img->bytes.assign(size_t(img->width) * img->height * 4, 0);
    const auto px = f->rgba(g);
    for (int y = 0; y < g.h; ++y)
      std::memcpy(&img->bytes[(size_t(y + edge.margin) * img->width + edge.margin) * 4], &px[size_t(y) * g.w * 4], size_t(g.w) * 4);
    if (edge.shadow) {   // the letter lies over its copy (measured in the captured letters)
      constexpr double kDark = 26;
      const size_t row = size_t(img->width) * 4;
      for (size_t i = img->bytes.size() - 4; i >= row; i -= 4) {
        uint8_t* p = &img->bytes[i];
        const double own = p[3] / 255.0, below = p[3 - std::ptrdiff_t(row)] / 255.0 * (1 - own), all = own + below;
        for (int c = 0; all > 0 && c < 3; ++c) p[c] = uint8_t(std::lround((p[c] * own + kDark * below) / all));
        p[3] = uint8_t(std::lround(all * 255));
      }
    }
    slot = std::move(img);
  }
  return slot;
}

std::optional<std::string_view> Library::text(uint32_t number) {
  const std::string path = language_ + "/string/all.str";
  if (!texts_) {
    texts_.emplace();
    const auto add = [&](const std::vector<uint8_t>& raw) { texts_->add(raw.data(), raw.size()); return true; };
    if (is_from_mod(path)) try { add(mods_->game(path)); } catch (const std::exception&) {}   // below the mod's, which may lack some
    with_file(path, add);
  }
  return texts_->find(number);
}

std::shared_ptr<const Image> Library::file(const std::string& path) {
  const auto [it, fresh] = files_.try_emplace(path);
  if (fresh) try { it->second = with_file(path, [&](const std::vector<uint8_t>& raw) { return std::make_shared<const Image>(decode(path, raw)); }); } catch (const std::exception&) {}   // the caller sees nullptr
  return it->second;
}

std::shared_ptr<const Image> Library::emblem(const std::string& path) {
  const size_t real = european_flags ? path.rfind("_r") : std::string::npos;
  if (real != std::string::npos) if (auto flag = file(path.substr(0, real + 2) + "_euro" + path.substr(real + 2))) return flag;   // only the nations of Europe have it (0x140E73F70, 0x140E75110)
  return file(path);
}

}  // namespace pes::ui
