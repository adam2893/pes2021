#include "screens/theme_background.h"

namespace pes::screens {
namespace {
constexpr const char* kPackage = "common/menu/general/topModeSelectDMMBg";
std::string pictures_of(int theme) { return kPackage + ("_" + std::to_string(theme)) + "_tex.bin"; }
}  // namespace

void open_background(ui::Library& lib, int pictures) {
  lib.open(std::string(kPackage) + ".bin");
  lib.open(pictures_of(pictures));
}

void show_background(ui::Scene& s, const std::string& rings, const std::string& player, const Background& b, const char* label, uint32_t now) {
  const std::string c = std::to_string(b.colours), n = std::to_string(b.footballer), stand = player + "/playerLayout_" + n;
  const auto play = [&](const std::string& part, const std::string& what) {
    s.part(part).label = what;
    s.part(part).since = now;
  };
  s.pictures_of(pictures_of(b.pictures));   // all themes use the same names
  play(rings, "vi_0_" + c);
  play(rings + "/vi_" + c, label);
  play(player, "playerLayout_" + n);
  play(stand, label);
  play(stand + "/bg_player_" + n + "/dmmBg_player_" + n, "player_0_" + n);
}

}  // namespace pes::screens
