// Data test of the scene player and the software raster (env PES_DATA; skips with 77 if unset). Nothing is written out.
// 1. topModeSelectDMMBg_areafillBg frame 0 covers all 1920 x 1080 stage pixels: a 6 x 6 texel plate scaled 320 x 180.
// 2. topModeSelectDMMBg_vi frame 60 with the pictures of topModeSelectDMMBg_0_tex.bin: 32 pictures, none unresolved.
// 3. topModeSelectDMM_topMenuIcon with the focus (126 x 126; without it the picture has 30 % strength): one picture that paints a pinned number of pixels.
// The whole screens are compared with captures of the original by ui_screens_golden.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ui/raster.h"
#include "ui/scene.h"
#include "vfs/vfs.h"

using namespace pes::ui;

static long count_alpha(const Canvas& c, float min) {
  long n = 0;
  for (size_t i = 3; i < c.rgba.size(); i += 4) n += c.rgba[i] > min;
  return n;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("ui_render_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  bool ok = true;
  try {
    pes::vfs::Vfs files;
    files.mount_game(data);
    Library lib([&](const std::string& p) { return files.read(p); }, "use");
    for (const char* p : {"topModeSelectDMMBg", "topModeSelectDMMBg_0_tex", "topModeSelectDMM"})
      lib.open("common/menu/general/" + std::string(p) + ".bin");
    const auto draw = [&](const char* movie, const char* label, uint32_t frame, float scale, long pictures, float alpha, long painted) {
      SceneReport r;
      Scene scene(lib, movie);
      scene.part("").label = label;
      const DrawList d = scene.draw(frame, &r);
      const Layout& l = *lib.layout(movie);
      Canvas c(int(float(l.width) * scale), int(float(l.height) * scale));
      rasterise(d, c, scale);
      const long n = count_alpha(c, alpha);
      std::printf("%s %dx%d frame %u: draws %zu unresolved %zu painted %ld\n", movie, l.width, l.height, frame, d.size(), r.unresolved.size(), n);
      ok &= long(d.size()) == pictures && r.unresolved.empty() && (painted < 0 ? n > 0 : n == painted);
    };
    draw("topModeSelectDMMBg_areafillBg", "", 0, 1, 1, 0.999f, 1920L * 1080);
    draw("topModeSelectDMMBg_vi", "", 60, 0.25f, 32, 0.01f, -1);
    draw("topModeSelectDMM_topMenuIcon", "loopStart", 0, 1, 1, 0.5f, 5273);   // 131 texels on 132 pixels, as in the captures (the old drawer took them 1:1 and had 5219)
  } catch (const std::exception& e) { std::printf("error: %s\n", e.what()); ok = false; }
  std::printf("ui render golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
