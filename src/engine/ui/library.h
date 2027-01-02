// The menu resources a screen is built from, read from the player's own game files: layouts, pictures, fonts, texts.
// Movies are found by name in the packages opened so far, as the original's menus name each other (SwfName).
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "formats/afp/movie.h"
#include "formats/afp/script.h"
#include "formats/strtab/strtab.h"
#include "formats/wfnt/wfnt.h"
#include "ui/draw_list.h"
#include "ui/text.h"

namespace pes::ui {

struct Layout {
  const afp::Package* package = nullptr;
  std::string name;
  int width = 0, height = 0;
  afp::Timeline timeline;
  afp::Script script;
  std::map<uint32_t, afp::ShapeGeom> shapes;
};

// A plate = a named rectangle of a package's texture.
struct PlateImage { std::shared_ptr<const Image> image; float width, height, u0, v0, u1, v1; };   // stage pixels, 0..1

class Library {
 public:
  using Read = std::function<std::vector<uint8_t>(const std::string& path)>;   // throws if the file is not there
  // What to do about the files of mods. `game` gives the game's own version of a file and throws when a file is not from a mod; it takes the place of a
  // mod's file that cannot be read, and of what such a file lacks and the pages need. `tell` gets a sentence about it, once for each file.
  struct Mods { std::function<bool(const std::string& path)> is_from; Read game; std::function<void(const std::string&)> tell; };
  Library(Read read, std::string language, std::optional<Mods> mods = std::nullopt);   // the language's folder in the game's files, "eng"

  void open(const std::string& path);                 // a layout package; opening it again does nothing
  const Layout* layout(const std::string& movie);     // nullptr if no opened package has it
  // `first`, then the package with the path `second` if it is open, then every package.
  std::optional<PlateImage> plate(const afp::Package& first, const std::string& name, const std::string& second = "");
  const wfnt::Font* font(int number);                 // nullptr if the language has no such font
  std::shared_ptr<const Image> glyph(int font, const wfnt::Glyph& g, Edge edge);
  std::optional<std::string_view> text(uint32_t number);
  const std::string& language() const { return language_; }
  // A picture that is a file of its own (club emblems, logos), by its path in the game's files; nullptr if there is none or it cannot be read.
  std::shared_ptr<const Image> file(const std::string& path);
  // While a page of the European championship shows, its nations have another set of flags (files with "_euro" after the "_r"). Set by who draws the page.
  bool european_flags = false;
  std::shared_ptr<const Image> emblem(const std::string& path);   // a picture file, or the other flag in its place

 private:
  struct Pack {
    std::unique_ptr<afp::Package> package;
    std::map<std::string, size_t> plates;
    std::map<size_t, std::shared_ptr<const Image>> images;
  };
  using Packs = std::vector<std::unique_ptr<Pack>>;
  using Layouts = std::map<std::string, std::unique_ptr<Layout>>;
  static std::pair<Packs, Layouts> read_package(const std::vector<uint8_t>& raw);
  template <class Use> auto with_file(const std::string& path, Use use) -> decltype(use(std::vector<uint8_t>{}));   // the mod's file, or the game's own
  bool is_from_mod(const std::string& path) const { return mods_ && mods_->is_from(path); }
  std::shared_ptr<const Image> image(Pack& p, size_t record);

  Read read_;
  std::string language_;
  std::optional<Mods> mods_;
  std::map<std::string, Packs> packs_;   // by path
  Layouts layouts_;
  std::map<int, std::unique_ptr<wfnt::Font>> fonts_;
  std::map<std::pair<const wfnt::Glyph*, Edge>, std::shared_ptr<const Image>> glyphs_;
  std::map<std::string, std::shared_ptr<const Image>> files_;
  std::optional<strtab::TextTable> texts_;
};

}  // namespace pes::ui
