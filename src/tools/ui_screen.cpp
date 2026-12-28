// Builds a menu screen of the original from the player's own game files and writes what it draws (offline tool; output
// stays in private-reference). usage:
//   ui_screen <screen> [--frame N] [--background N] [--png out.png] [--jsonl out.jsonl] [--boxes] [--set path=text ...]
//     screens: lineup (Choose Lineup Type)
//   ui_screen movie <package path> <movie> [same options] [--play path=label ...]
// $PES_DATA = the game's Data folder. The .jsonl has one draw per line in the form of the captures' files, for
// src/tools/ui_compare.py. Texts and pictures that the game's program chooses are set here and nowhere else.
#include <zlib.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "ui/raster.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"
#include "ui/text.h"
#include "vfs/vfs.h"

using namespace pes::ui;

namespace {

struct Layer { Scene scene; uint32_t frame; };
using Layers = std::vector<Layer>;

std::string text_of(Library& lib, uint32_t number) {
  const auto t = lib.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

// The moving background of most menus, and its picture packages.
void background(Library& lib, Layers& out, uint32_t frame) {
  lib.open("common/menu/system/systemBgAnime.bin");
  lib.open("common/menu/system/systemBgAnime_0_tex.bin");
  out.push_back({Scene(lib, "systemBgAnime"), frame});
}

// The game's name at the top left (cmnHeader): shown by itself, without a club's badge.
void header(Library& lib, Layers& out) {
  Scene s(lib, "cmnHeader");
  s.part("main/titleLogo").label = "title_pes";
  out.push_back({std::move(s), 0});
}

void lineup(Library& lib, Layers& out, uint32_t frame, uint32_t back) {
  background(lib, out, back);
  lib.open("common/menu/general/modeStartType.bin");
  Scene s(lib, "modeStartType");
  s.part("main/window/headline/title").text = text_of(lib, 1704253);   // the layout's own m_mainTextID
  s.part("main/window/helpBox/help_text").text = text_of(lib, 0xE1005F);
  const uint32_t item[2] = {0x1A013E, 0x1A013C}, description[2] = {0x11701B2, 0x11701B3};
  for (int i = 0; i < 2; ++i) {
    const std::string c = "main/window/page/choice_" + std::to_string(i);
    lib.open("common/menu/general/modeStartType_tex/modeStartTypeMl_" + std::to_string(i) + ".bin");
    s.part(c + "/item").text = text_of(lib, item[i]);
    s.part(c + "/descriptionMultiline0/description_0").text = text_of(lib, description[i]);
    s.part(c + "/image").picture = "modeStartTypeMl-" + std::to_string(i);
  }
  choice_plates(s, "main/window/page", 2, 2);
  focus_choice(s, "main/window/page/choice_0", {"item", "descriptionMultiline0/description_0"});
  out.push_back({std::move(s), frame});
  header(lib, out);
  Scene foot(lib, "cmnFooter");
  footer_hints(foot, lib, {{0x670003, text_of(lib, 0x6C0023)}, {0x670004, text_of(lib, 0x6C0029)}});   // confirm, return
  out.push_back({std::move(foot), 0});
}

void write_png(const std::string& path, const Canvas& c) {
  const auto px = c.rgba8();
  std::vector<uint8_t> raw;
  for (int y = 0; y < c.height; ++y) {
    raw.push_back(0);
    raw.insert(raw.end(), px.begin() + long(y) * c.width * 4, px.begin() + long(y + 1) * c.width * 4);
  }
  uLongf n = compressBound(uLong(raw.size()));
  std::vector<uint8_t> z(n);
  compress2(z.data(), &n, raw.data(), uLong(raw.size()), 6);
  std::ofstream f(path, std::ios::binary);
  const auto be = [](uint32_t v) { return std::string{char(v >> 24), char(v >> 16), char(v >> 8), char(v)}; };
  const auto chunk = [&](const std::string& type, const std::string& data) {
    const std::string body = type + data;
    f << be(uint32_t(data.size())) << body << be(uint32_t(crc32(0, reinterpret_cast<const Bytef*>(body.data()), uInt(body.size()))));
  };
  f << "\x89PNG\r\n\x1a\n";
  chunk("IHDR", be(uint32_t(c.width)) + be(uint32_t(c.height)) + std::string("\x08\x06\0\0\0", 5));
  chunk("IDAT", std::string(z.begin(), z.begin() + long(n)));
  chunk("IEND", "");
  if (!f) throw std::runtime_error("cannot write " + path);
}

void write_draws(std::ofstream& f, const DrawList& list, size_t layer) {
  static const char* const kMask[] = {"none", "open", "inside", "close"};
  for (const Draw& d : list) {
    f << "{\"layer\": " << layer << ", \"node\": \"" << d.node << "\", \"mask\": \"" << kMask[int(d.mask)] << "\", \"tex\": ";
    if (d.image) f << '[' << d.image->width << ", " << d.image->height << ", \"" << d.image->name << "\"]"; else f << "null";
    const auto four = [&](const char* n, const float* v) { f << ", \"" << n << "\": [" << v[0] << ", " << v[1] << ", " << v[2] << ", " << v[3] << ']'; };
    four("mul", d.mul);
    four("add", d.add);
    f << ", \"v\": [";
    for (size_t i = 0; i < d.vertices.size(); ++i) {
      const Vertex& v = d.vertices[i];
      f << (i ? ", [" : "[") << v.x << ", " << v.y << ", " << v.u << ", " << v.v;
      for (const uint8_t c : v.colour) f << ", " << int(c);
      f << ']';
    }
    f << "]}\n";
  }
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const std::vector<std::string> a(argv + 1, argv + argc);
    const char* data = std::getenv("PES_DATA");
    if (a.empty() || !data) { std::fprintf(stderr, "usage: ui_screen <screen> | movie <package> <movie> ...; needs PES_DATA\n"); return 2; }
    pes::vfs::Vfs files;
    files.mount_game(data);
    Library lib([&](const std::string& p) { return files.read(p); }, "use");   // the captures' language: American English
    for (const char* p : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"})
      lib.open("common/menu/system/" + std::string(p) + ".bin");

    uint32_t frame = 0, back = 0;
    std::string png, jsonl;
    bool boxes = false;
    std::vector<std::pair<std::string, std::string>> texts, plays;
    size_t i = 1 + (a[0] == "movie" ? 2 : 0);
    const auto next = [&] { if (++i >= a.size()) throw std::runtime_error("missing value"); return a[i]; };
    const auto pair = [&] { const std::string v = next(); const size_t e = v.find('='); if (e == std::string::npos) throw std::runtime_error("path=value expected"); return std::pair(v.substr(0, e), v.substr(e + 1)); };
    for (; i < a.size(); ++i) {
      if (a[i] == "--frame") frame = uint32_t(std::stoul(next()));
      else if (a[i] == "--background") back = uint32_t(std::stoul(next()));
      else if (a[i] == "--png") png = next();
      else if (a[i] == "--jsonl") jsonl = next();
      else if (a[i] == "--boxes") boxes = true;
      else if (a[i] == "--set") texts.push_back(pair());
      else if (a[i] == "--play") plays.push_back(pair());
      else throw std::runtime_error("unknown option " + a[i]);
    }

    Layers layers;
    if (a[0] == "movie") { lib.open(a.at(1)); layers.push_back({Scene(lib, a.at(2)), frame}); }
    else if (a[0] == "lineup") lineup(lib, layers, frame, back);
    else throw std::runtime_error("unknown screen " + a[0]);
    for (const auto& [p, t] : texts) layers.back().scene.part(p).text = t;
    for (const auto& [p, l] : plays) layers.back().scene.part(p).label = l;

    SceneReport report;
    DrawList all;
    std::ofstream out;
    if (!jsonl.empty()) out.open(jsonl);
    for (size_t n = 0; n < layers.size(); ++n) {
      DrawList d = layers[n].scene.draw(layers[n].frame, &report);
      if (out.is_open()) write_draws(out, d, n);
      if (boxes) for (const auto& [p, b] : layers[n].scene.boxes(layers[n].frame)) std::printf("%s %.2f %.2f %.2f %.2f\n", p.c_str(), b.x0, b.y0, b.x1, b.y1);
      all.insert(all.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end()));
    }
    std::printf("draws %zu, unresolved %zu, too wide %zu, missing letters %d\n", all.size(), report.unresolved.size(), report.too_wide.size(), report.missing_letters);
    for (const auto& u : report.unresolved) std::printf("  unresolved %s\n", u.c_str());
    for (const auto& u : report.too_wide) std::printf("  too wide %s\n", u.c_str());
    if (!png.empty()) { Canvas c(1920, 1080); for (size_t k = 3; k < c.rgba.size(); k += 4) c.rgba[k] = 1; rasterise(all, c); write_png(png, c); }
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "ui_screen: %s\n", e.what()); return 1; }
}
