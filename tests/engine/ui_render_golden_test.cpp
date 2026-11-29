// Data test of the software compositor (env PES_DATA; skips with 77 if unset). Nothing is written out.
// 1. topModeSelectDMMBg_areafillBg frame 0 covers all 1920x1080 stage pixels opaquely: a 6x6-texel plate scaled
//    320 x 180 (tests the plate rule: half-texel units with a one-unit border, 1 texel = 1 px, and the root frame table).
// 2. topModeSelectDMMBg_vi frame 60 with external package topModeSelectDMMBg_0_tex.bin: 32 plates, 0 unresolved
//    characters (0x83 name to external plate binding).
// 3. topModeSelectDMM_topMenuIcon frame 0 (126x126): one plate, the icon, paints a pinned number of pixels.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "formats/afp/afp.h"
#include "formats/cpk/cpk.h"
#include "ui/compositor.h"

namespace afp = pes::afp;

static afp::Package load(const pes::cpk::Archive& a, const std::string& path) {
  for (const auto& e : a.entries())
    if (e.path() == path) {
      auto raw = a.extract(e);
      auto un = afp::unwrap(raw.data(), raw.size());
      for (const auto& ce : afp::parse_container(un))
        if (ce.size >= 4 && std::memcmp(&un[ce.offset], "TXP2", 4) == 0)
          return afp::Package(std::vector<uint8_t>(un.begin() + ce.offset, un.begin() + ce.offset + ce.size));
    }
  throw std::runtime_error("missing " + path);
}

static const afp::Movie& movie(const afp::Package& p, const std::string& n) {
  for (const auto& m : p.movies) if (m.name == n) return m;
  throw std::runtime_error("no movie " + n);
}

static long count_alpha(const pes::ui::Canvas& c, float min) {
  long n = 0;
  for (size_t i = 3; i < c.rgba.size(); i += 4) n += c.rgba[i] > min;
  return n;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("ui_render_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  bool ok = true;
  try {
    auto a = pes::cpk::Archive::open(std::string(data) + "/dt11_x64.cpk");
    const std::string G = "common/menu/general/";
    auto bg = load(a, G + "topModeSelectDMMBg.bin");
    auto tex = load(a, G + "topModeSelectDMMBg_0_tex.bin");
    auto dmm = load(a, G + "topModeSelectDMM.bin");

    pes::ui::RenderOptions o;
    pes::ui::RenderStats s1;
    auto c1 = pes::ui::render_movie(bg, movie(bg, "topModeSelectDMMBg_areafillBg"), o, &s1);
    const long op1 = count_alpha(c1, 0.999f);
    std::printf("areafillBg %dx%d: plates %d unresolved %d opaque %ld\n", c1.w, c1.h, s1.plates, s1.unresolved, op1);
    ok &= c1.w == 1920 && c1.h == 1080 && s1.plates >= 1 && s1.unresolved == 0 && op1 == 1920L * 1080;

    o.external = {&tex};
    o.frame = 60;
    o.scale = 0.25;
    pes::ui::RenderStats s2;
    auto c2 = pes::ui::render_movie(bg, movie(bg, "topModeSelectDMMBg_vi"), o, &s2);
    std::printf("vi frame 60: plates %d clips %d unresolved %d painted %ld\n", s2.plates, s2.clips, s2.unresolved, count_alpha(c2, 0.01f));
    ok &= s2.plates == 32 && s2.unresolved == 0 && count_alpha(c2, 0.01f) > 0;

    pes::ui::RenderOptions o3;
    pes::ui::RenderStats s3;
    auto c3 = pes::ui::render_movie(dmm, movie(dmm, "topModeSelectDMM_topMenuIcon"), o3, &s3);
    const long p3 = count_alpha(c3, 0.5f);
    std::printf("topMenuIcon %dx%d: plates %d unresolved %d pixels alpha>0.5 %ld\n", c3.w, c3.h, s3.plates, s3.unresolved, p3);
    ok &= c3.w == 126 && c3.h == 126 && s3.plates == 1 && s3.unresolved == 0 && p3 == 5219;

    // 4. A slot movie is not bound into itself: topModeSelectDMM_topMenuIcon's root instance is named topMenuIcon, so
    //    binding root placements nested it 8 deep (85 slots on a 45-degree stair). With the binding limited to
    //    non-root placements, the DMM's slot count with the bindings below at the topMenu_wait rest state is pinned
    //    at 24 (2026-11-29; it was 85).
    pes::ui::RenderOptions o4;
    o4.scale = 0.25;
    o4.frame = 300;
    o4.label_stops = true;
    o4.play = {"dmmMain", "topMenu_wait", "text_wait", "menu_top", "footer_wait", "cursorOut", "topMenuIcon_0", "frameInProceed"};
    o4.slots["topMenuIcon"] = {&dmm, "topModeSelectDMM_topMenuIcon", {}};
    o4.slots["tileSubChoice"] = {&dmm, "topModeSelectDMM_tileSubChoice", {}};
    o4.slots["alertIcon"] = {&dmm, "topModeSelectDMM_alertIcon", {}};
    o4.slots["dmmFooter"] = {&dmm, "topModeSelectDMM_footer", {}};
    o4.slots["bg_vi"] = {&bg, "topModeSelectDMMBg_vi", {&tex}};
    o4.slots["bg_player"] = {&bg, "topModeSelectDMMBg_player", {}};
    pes::ui::RenderStats s4;
    pes::ui::render_movie(dmm, movie(dmm, "topModeSelectDMM"), o4, &s4);
    std::printf("topModeSelectDMM rest: slots %d plates %d unresolved %d\n", s4.slots, s4.plates, s4.unresolved);
    ok &= s4.slots == 24;
  } catch (const std::exception& e) { std::printf("error: %s\n", e.what()); ok = false; }
  std::printf("ui render golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
