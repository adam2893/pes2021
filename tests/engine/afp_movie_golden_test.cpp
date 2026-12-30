// Data test of the AFP timeline model over every dt11 menu package (env PES_DATA = the Data folder; skips with 77 if unset).
// Corpus as in private-reference/ui/night2_2026-11-28/report.md section 1: common/menu/**/*.bin of dt11_x64.cpk, every
// clip child 0x7f command. Acceptance: 262,898 commands parse and every one ends exactly at the payload end (with the
// bits 4/6/17 shared-word rule; the night-1 table missed 481), 57,510 carry bit 18 and/or 19 with the five pinned
// combinations; 805 movies, root frame count == max root B in 800; 1,935 bit-21 markers; every clip's display list
// builds at every frame; every GE2D shape decodes; 2,740 0x83 names resolve; every clip frame (113,029) and root
// frame (6,525, pre-A table) has word == 16 x the tags it owns; the 7,296 clip and 490 root table-1 entries are frame
// labels: frame < frame count and the offset is a string start in the name blob (9 labels at frame 0). Nothing is written out.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "formats/afp/afp.h"
#include "formats/afp/movie.h"
#include "formats/afp/script.h"
#include "formats/cpk/cpk.h"

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("afp_movie_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  namespace afp = pes::afp;
  long cmds = 0, exact = 0, b1819 = 0, both = 0, only18 = 0, only19 = 0, size19 = 0, b9_18 = 0, errors = 0;
  long colour_no3 = 0, b21 = 0, movies = 0, root_eq = 0, shapes = 0, lists = 0, names = 0, names_ok = 0;
  long frames = 0, frames_ok = 0, root_frames = 0, root_ok = 0, root_labels = 0, root_labels_ok = 0, clip_labels = 0, clip_labels_ok = 0, at0 = 0;
  long settings = 0, attributes = 0, settings_placed = 0, classes = 0, masks = 0, masks_ok = 0, shown = 0, package_shapes = 0, shapes_free = 0;
  std::map<std::string, long> builtin;
  auto owned = [](const afp::Clip& c, long& n, long& ok) {   // frame word == 16 x tags the frame owns (definitions included at the root)
    for (size_t g = 0; g < c.frames.size(); ++g) {
      const size_t lo = c.frames[g].first_child, hi = g + 1 < c.frames.size() ? c.frames[g + 1].first_child : c.children.size();
      ++n; ok += c.frames[g].word == 16 * (hi - lo);
    }
  };
  auto a = pes::cpk::Archive::open(std::string(data) + "/dt11_x64.cpk");
  for (const auto& e : a.entries()) {
    const std::string p = e.path();
    if (p.rfind("common/menu/", 0) != 0 || p.size() < 4 || p.compare(p.size() - 4, 4, ".bin") != 0) continue;
    try {
      auto raw = a.extract(e);
      auto un = afp::unwrap(raw.data(), raw.size());
      for (const auto& ce : afp::parse_container(un)) {
        if (ce.size < 4 || std::memcmp(&un[ce.offset], "TXP2", 4) != 0) continue;
        afp::Package pk(std::vector<uint8_t>(un.begin() + ce.offset, un.begin() + ce.offset + ce.size));
        package_shapes += long(pk.shapes.size());
        for (const auto& m : pk.movies) {
          ++movies;
          const auto t = afp::load_timeline(pk, m);
          const auto own = afp::decode_shapes(pk, m.name);
          shapes += long(own.size());
          for (const auto& [id, g] : own) shapes_free += !t.clips.count(uint16_t(id)) && !t.char_names.count(uint16_t(id));
          // Component settings: each named child they talk about is placed in the clip that has the class.
          const auto sc = afp::load_script(pk, m);
          classes += long(sc.classes.size());
          for (const auto& [cls, kids] : sc.children)
            for (const auto& [kid, set] : kids) {
              ++settings; attributes += long(set.size());
              bool placed = false;
              auto look = [&](const afp::Clip& c) {
                for (const auto& ch : c.children)
                  if (ch.tag == 0x7f) { const auto cmd = afp::parse_command(ch.payload); if (cmd.place() && cmd.has(5) && t.name_at(cmd.name_off) == kid) placed = true; }
              };
              bool known = false;
              for (const auto& [id, n] : sc.classes) if (n == cls) { known = true; if (!id) look(t.root_clip); else if (t.clips.count(id)) look(t.clips.at(id)); }
              if (!known) look(t.root_clip);
              settings_placed += placed;
              if (!placed && kid[0] != '#' && shown++ < 5) std::printf("%s: %s.%s has settings and no placement\n", m.name.c_str(), cls.c_str(), kid.c_str());
              if (kid[0] == '#') ++builtin[kid];
            }
          uint16_t maxb = 0;
          for (const auto& r : t.root) maxb = std::max(maxb, r.end);
          root_eq += t.root_frames == maxb;
          for (const auto& [id, n] : t.char_names) { ++names; names_ok += !n.empty(); }
          owned(t.root_clip, root_frames, root_ok);
          for (const auto& x : t.root_clip.labels) { ++root_labels; root_labels_ok += x.frame < t.root_frames && !x.name.empty(); at0 += x.frame == 0; }
          for (uint32_t f = 0; f < t.root_clip.frames.size(); ++f) { afp::display_list(t.root_clip, f); ++lists; }
          for (const auto& [id, c] : t.clips) {
            owned(c, frames, frames_ok);
            for (const auto& x : c.labels) { ++clip_labels; clip_labels_ok += x.frame < c.frames.size() && !x.name.empty(); at0 += x.frame == 0; }
            for (const auto& ch : c.children) {
              if (ch.tag != 0x7f) continue;
              ++cmds;
              try {
                const auto cmd = afp::parse_command(ch.payload);
                exact += cmd.trailing == 0;
                const bool s18 = cmd.has(18), s19 = cmd.has(19);
                if (s18 || s19) ++b1819;
                if (s18 && s19) ++both; else if (s18) ++only18; else if (s19) ++only19;
                if (s19 && cmd.has(8)) ++size19;
                if (s18 && cmd.has(9)) ++b9_18;
                colour_no3 += (cmd.has(13) || cmd.has(14)) && !cmd.has(3);
                b21 += cmd.layout_rect();
                if (cmd.has(6)) { ++masks; masks_ok += cmd.mask_until() > cmd.depth; }   // 45 with a name, 433 whose depth stands in the name's place
              } catch (const std::exception& ex) { if (errors++ < 5) std::printf("%s: %s\n", p.c_str(), ex.what()); }
            }
            for (uint32_t f = 0; f < c.frames.size(); ++f) { afp::display_list(c, f); ++lists; }
          }
        }
      }
    } catch (const std::exception& ex) { std::printf("%s: %s\n", p.c_str(), ex.what()); ++errors; }
  }
  std::printf("movies %ld root_frames==max root B %ld; commands %ld exact %ld errors %ld\n", movies, root_eq, cmds, exact, errors);
  std::printf("b18/b19 %ld (both %ld, b18 only %ld, b19 only %ld, size+b19 %ld, b9+b18 %ld); colour w/o bit3 %ld; bit21 %ld\n",
              b1819, both, only18, only19, size19, b9_18, colour_no3, b21);
  std::printf("display lists %ld; shapes %ld of %ld with a number of their own %ld; 0x83 names %ld resolved %ld\n", lists, shapes, package_shapes, shapes_free, names, names_ok);
  std::printf("frame word == 16 x owned tags: clips %ld of %ld, root %ld of %ld\n", frames_ok, frames, root_ok, root_frames);
  std::printf("labels resolved: clips %ld of %ld, root %ld of %ld; at frame 0: %ld\n", clip_labels_ok, clip_labels, root_labels_ok, root_labels, at0);
  std::printf("settings %ld (attributes %ld, child placed %ld); classes %ld; masks %ld with a later last depth %ld\n", settings, attributes, settings_placed, classes, masks, masks_ok);
  for (const auto& [k, n] : builtin) std::printf(" unnamed built-in %s x%ld", k.c_str(), n);
  std::printf("\n");
  const bool ok = errors == 0 && cmds == 262898 && exact == cmds && b1819 == 57510 && both == 37224 && only18 == 11110 &&
                  only19 == 9176 && size19 == 8681 && b9_18 == 524 && movies == 805 && root_eq == 800 && b21 == 1935 &&
                  names == 2740 && names_ok == 2740 && colour_no3 == 0 && frames == 113029 && frames_ok == frames &&
                  root_frames == 6525 && root_ok == root_frames && clip_labels == 7296 && clip_labels_ok == clip_labels &&
                  root_labels == 490 && root_labels_ok == root_labels && at0 == 9 &&
                  settings == 5382 && attributes == 64443 && settings_placed == 5382 && shown == 0 && masks == 478 && masks_ok == masks &&
                  shapes == package_shapes && shapes_free == shapes;
  std::printf("afp movie golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
