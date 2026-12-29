// Builds a menu screen of the original from the player's own game files and writes what it draws (offline tool; output
// stays in private-reference). usage:
//   ui_screen <screen> [--frame N (frames since the focus came)] [--png out.png] [--scale S] [--jsonl out.jsonl] [--list out.pul] [--boxes] [--set path=text ...]
//     screens: lineup (Choose Lineup Type), main (main menu), ml (its Master League page), kickoff (its Kick Off page),
//     below (what lies under the main menu; --frame counts from the press of the button)
//   ui_screen movie <package path[,path...]> <movie> [same options] [--play path=label ...]
// $PES_DATA = the game's Data folder. The .jsonl has one draw per line in the form of the captures' files, for
// src/tools/ui_compare.py. Texts and pictures that the game's program chooses are set here and nowhere else.
#include <zlib.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "screens/main_menu_view.h"
#include "ui/raster.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"
#include "ui/text.h"
#include "vfs/vfs.h"
#include "ui_trial/list_file.h"

using namespace pes::ui;

namespace {

struct Layer { Scene scene; uint32_t frame; };
using Layers = std::vector<Layer>;

std::string text_of(Library& lib, uint32_t number) {
  const auto t = lib.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

constexpr uint32_t kAtRest = 1000;   // a frame at which every movement in has ended
// The same for the main menu, at the start of a round of the glow: 6 pictures from "cursorOver" to "loopStart", then rounds of 84;
// on a page behind it the rounds are 90 and begin at "cursorOver" itself.
constexpr uint32_t kTopGlow = 6 + 12 * 84, kSubGlow = 12 * 90;

// The moving background of most menus, and its picture packages.
void background(Library& lib, Layers& out) {
  lib.open("common/menu/system/systemBgAnime.bin");
  lib.open("common/menu/system/systemBgAnime_0_tex.bin");
  Scene s(lib, "systemBgAnime");
  s.part("main").label = "bg_wait";
  out.push_back({std::move(s), 0});
}

// The game's name at the top left (cmnHeader): shown by itself, without a club's badge.
void header(Library& lib, Layers& out) {
  Scene s(lib, "cmnHeader");
  out.push_back({std::move(s), kAtRest});
}

void lineup(Library& lib, Layers& out, uint32_t frame) {
  background(lib, out);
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
  out.push_back({std::move(foot), kAtRest});
}

// The main menu as the captures show it: at rest, the glow of the focus running for `glow` pictures (0 = the glow's first).
// `main`: the first visit with its news; `ml`: the page of Master League with nothing to continue; `kickoff`: the page of Kick Off (no capture).
DrawList main_menu(Library& lib, const std::string& which, uint32_t glow, SceneReport& report) {
  const bool below = which == "below", sub = which != "main" && !below;
  pes::menu::MainMenu menu([](const pes::menu::MainChoice& c) { return c.kind != pes::menu::MainChoice::Kind::mode_from || c.from != pes::menu::MainChoice::From::automatic_save; });
  if (sub) {
    const auto page = menu.page();
    for (size_t i = 0; i < page.size(); ++i) if (which == "ml" && page[i]->text == 60948637) menu.set_focus(i);   // Master League
    menu.confirm();
  }
  std::optional<pes::screens::MainMenuView::Notice> news;
  if (!sub) news = {0, 0x3A20119, 0xC80189, 0xC8018C};
  pes::screens::MainMenuView view(lib, menu, {sub ? 2 : 0}, 0, news);
  if (below) {
    for (int i = 0; !view.is_below() && i < 9; ++i) view.move({pes::ui::Direction::down}, kTopGlow);
    if (!view.is_below()) throw std::runtime_error("no way down");
  }
  return view.draw((sub ? kSubGlow : kTopGlow) + glow, &report);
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

    uint32_t frame = 0;
    std::string png, jsonl, list;
    float scale = 1;   // of the picture; the captured window is 2/3 of 1920 x 1080
    bool boxes = false;
    std::vector<std::pair<std::string, std::string>> texts, plays;
    size_t i = 1 + (a[0] == "movie" ? 2 : 0);
    const auto next = [&] { if (++i >= a.size()) throw std::runtime_error("missing value"); return a[i]; };
    const auto pair = [&] { const std::string v = next(); const size_t e = v.find('='); if (e == std::string::npos) throw std::runtime_error("path=value expected"); return std::pair(v.substr(0, e), v.substr(e + 1)); };
    for (; i < a.size(); ++i) {
      if (a[i] == "--frame") frame = uint32_t(std::stoul(next()));
      else if (a[i] == "--png") png = next();
      else if (a[i] == "--scale") scale = std::stof(next());
      else if (a[i] == "--jsonl") jsonl = next();
      else if (a[i] == "--list") list = next();   // for the renderer trials (src/tools/ui_trial)
      else if (a[i] == "--boxes") boxes = true;
      else if (a[i] == "--set") texts.push_back(pair());
      else if (a[i] == "--play") plays.push_back(pair());
      else throw std::runtime_error("unknown option " + a[i]);
    }

    Layers layers;
    SceneReport report;
    std::optional<DrawList> made;   // by a screen of the program itself
    if (a[0] == "movie") { std::stringstream paths(a.at(1));
      for (std::string p; std::getline(paths, p, ',');) lib.open(p);
      layers.push_back({Scene(lib, a.at(2)), frame}); }
    else if (a[0] == "lineup") lineup(lib, layers, frame);
    else if (a[0] == "main" || a[0] == "ml" || a[0] == "kickoff" || a[0] == "below") made = main_menu(lib, a[0], frame, report);
    else throw std::runtime_error("unknown screen " + a[0]);
    if (made && !(texts.empty() && plays.empty() && !boxes)) throw std::runtime_error("this screen takes no --set, --play or --boxes");
    for (const auto& [p, t] : texts) layers.back().scene.part(p).text = t;
    for (const auto& [p, l] : plays) layers.back().scene.part(p).label = l;

    DrawList all;
    std::ofstream out;
    if (!jsonl.empty()) out.open(jsonl);
    if (made) { if (out.is_open()) write_draws(out, *made, 0); all = std::move(*made); }
    for (size_t n = 0; n < layers.size(); ++n) {
      DrawList d = layers[n].scene.draw(layers[n].frame, &report);
      if (out.is_open()) write_draws(out, d, n);
      if (boxes) for (const auto& [p, b] : layers[n].scene.boxes(layers[n].frame)) std::printf("%s %.2f %.2f %.2f %.2f\n", p.c_str(), b.x0, b.y0, b.x1, b.y1);
      all.insert(all.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end()));
    }
    std::printf("draws %zu, unresolved %zu, too wide %zu, missing letters %d\n", all.size(), report.unresolved.size(), report.too_wide.size(), report.missing_letters);
    for (const auto& u : report.unresolved) std::printf("  unresolved %s\n", u.c_str());
    for (const auto& u : report.too_wide) std::printf("  too wide %s\n", u.c_str());
    if (!list.empty()) trial::write_list(list, all);
    if (!png.empty()) { Canvas c(int(1920 * scale + 0.5f), int(1080 * scale + 0.5f)); for (size_t k = 3; k < c.rgba.size(); k += 4) c.rgba[k] = 1; rasterise(all, c, scale); write_png(png, c); }
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "ui_screen: %s\n", e.what()); return 1; }
}
