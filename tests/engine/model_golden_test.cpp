// Data test over every model of the user's install (env PES_DATA = the Data folder; skips with 77 if unset): loose models, those in packages, and those in the
// archives of stadiums. Every one parses, or is listed and fails the test. Nothing is written out.
// usage: model_golden_test [stadiums]
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "formats/fmdl/fmdl.h"
#include "formats/fpk/fpk.h"
#include "formats/skl/skl.h"
#include "vfs/vfs.h"

namespace {

struct Count {
  size_t models = 0, packages = 0, skeletons = 0, meshes = 0, triangles = 0, nets = 0, failures = 0;
};
bool ends(const std::string& s, const std::string& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }

void check_model(std::span<const uint8_t> bytes, const std::string& name, Count& n) {
  try {
    const pes::fmdl::Model m = pes::fmdl::parse(bytes);
    ++n.models;
    n.meshes += m.meshes.size();
    for (const auto& mesh : m.meshes) n.nets += mesh.simulated;
    for (const auto& mesh : m.meshes) n.triangles += mesh.levels.empty() ? 0 : mesh.levels[0].count / 3;
  } catch (const std::exception& e) {
    if (++n.failures <= 200) std::printf("FAIL %s: %s\n", name.c_str(), e.what());
  }
}

void check_file(const pes::vfs::Vfs& files, const std::string& path, Count& n) {
  const bool model = ends(path, ".fmdl"), package = ends(path, ".fpk"), skeleton = ends(path, ".skl");
  if (!model && !package && !skeleton) return;
  try {
    auto bytes = pes::fpk::plain(files.read(path));
    if (model) return check_model(bytes, path, n);
    if (skeleton) { pes::skl::parse(bytes); ++n.skeletons; return; }
    const pes::fpk::Package p(std::move(bytes));
    ++n.packages;
    for (const auto& f : p.files()) {
      if (ends(f.path, ".fmdl")) check_model(p.bytes(f), path + "|" + f.path, n);
      if (ends(f.path, ".skl")) { pes::skl::parse(p.bytes(f)); ++n.skeletons; }
    }
  } catch (const std::exception& e) {
    if (++n.failures <= 200) std::printf("FAIL %s: %s\n", path.c_str(), e.what());
  }
}

}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("model_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  pes::vfs::Vfs files;
  files.mount_game(data);
  const auto paths = files.paths("");
  Count n;
  if (argc > 1 && std::string(argv[1]) == "stadiums") {
    size_t archives = 0;
    for (const auto& path : paths) {
      if (!ends(path, ".cpk")) continue;
      ++archives;
      try {
        const size_t number = files.archive_count();
        files.mount_inside(path);
        for (const auto& inner : files.contents(number)) check_file(files, inner, n);
      } catch (const std::exception& e) {
        ++n.failures;
        std::printf("FAIL %s: %s\n", path.c_str(), e.what());
      }
    }
    std::printf("archives inside archives: %zu with %zu models (%zu meshes, %zu triangles), %zu packages, %zu nets, %zu failures\n", archives, n.models, n.meshes, n.triangles, n.packages, n.nets, n.failures);
    return archives == 56 && n.nets == 8 && n.models > 9000 && !n.failures ? 0 : 1;
  }
  for (const auto& path : paths) check_file(files, path, n);
  std::printf("%zu models (%zu meshes, %zu triangles), %zu packages, %zu skeletons, %zu failures\n", n.models, n.meshes, n.triangles, n.packages, n.skeletons, n.failures);

  // The skeleton of the players: clean rotations, and the bones the clips turn are in it.
  size_t wrong = 0;
  const pes::fpk::Package common(files.read("Asset/model/character/#Win/common_package.fpk"));
  const auto* file = common.find("body.skl");
  const pes::skl::Skeleton body = file ? pes::skl::parse(common.bytes(*file)) : pes::skl::Skeleton{};
  for (const auto& b : body.bones)
    for (size_t i = 0; i < 3; ++i)
      for (size_t k = 0; k < 3; ++k) {
        float sum = 0;
        for (size_t c = 0; c < 3; ++c) sum += b.rest[i][c] * b.rest[k][c];
        wrong += std::fabs(sum - float(i == k)) > 1e-4f;
      }
  for (const char* name : {"dsk_hip", "sk_belly", "sk_foot_l", "sk_hand_r", "sk_head"}) wrong += body.find(name) < 0;
  std::printf("body.skl: %zu bones, %zu faults\n", body.bones.size(), wrong);
  const bool ok = !n.failures && !wrong && body.bones.size() == 175 && n.models > 7000 && !n.nets;
  std::printf("model golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
