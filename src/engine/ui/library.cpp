#include "ui/library.h"

#include <cstring>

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

Image decode(const std::string& path, const std::vector<uint8_t>& raw) {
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

Library::Library(Read read, std::string language) : read_(std::move(read)), language_(std::move(language)) {}

void Library::open(const std::string& path) {
  if (packs_.count(path)) return;
  const auto raw = read_(path);
  const auto data = afp::unwrap(raw.data(), raw.size());
  std::vector<std::unique_ptr<Pack>> found;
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
      layouts_.emplace(m.name, std::move(l));
    }
    found.push_back(std::move(p));
  }
  packs_.emplace(path, std::move(found));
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

std::optional<PlateImage> Library::plate(const afp::Package& first, const std::string& name) {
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
    const auto raw = read_("common/menu/font/" + (name == "psm" ? "pes" : name) + "_fnt.bin");
    const auto data = afp::unwrap(raw.data(), raw.size());
    for (const auto& e : afp::parse_container(data))
      if (e.name.substr(0, e.name.find_first_of("_.")) == name) {
        slot = std::make_unique<wfnt::Font>(std::vector<uint8_t>(data.begin() + long(e.offset), data.begin() + long(e.offset + e.size)));
        break;
      }
  } catch (const std::exception&) {}   // the language has no such font: the caller falls back
  return slot.get();
}

std::shared_ptr<const Image> Library::glyph(int number, const wfnt::Glyph& g, int margin) {
  auto& slot = glyphs_[{&g, margin}];
  if (!slot) {
    const wfnt::Font* f = font(number);
    if (!f) return nullptr;
    auto img = std::make_shared<Image>();
    img->width = letter_width(g, margin);
    img->height = g.h + 2 * margin;
    img->name = "letter";
    img->bytes.assign(size_t(img->width) * img->height * 4, 0);
    const auto px = f->rgba(g);
    for (int y = 0; y < g.h; ++y)
      std::memcpy(&img->bytes[(size_t(y + margin) * img->width + margin) * 4], &px[size_t(y) * g.w * 4], size_t(g.w) * 4);
    slot = std::move(img);
  }
  return slot;
}

std::optional<std::string_view> Library::text(uint32_t number) {
  if (!texts_) {
    texts_.emplace();
    const auto raw = read_(language_ + "/string/all.str");
    texts_->add(raw.data(), raw.size());
  }
  return texts_->find(number);
}

std::shared_ptr<const Image> Library::file(const std::string& path) {
  const auto [it, fresh] = files_.try_emplace(path);
  if (fresh) try { it->second = std::make_shared<const Image>(decode(path, read_(path))); } catch (const std::exception&) {}   // the caller sees nullptr
  return it->second;
}

}  // namespace pes::ui
