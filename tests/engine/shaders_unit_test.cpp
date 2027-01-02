// The readers of shader containers and tables (formats/shaders), with made-up files: names, order of the numbers, exchanges, and damaged files that must be refused.
#include <cstdio>
#include <cstring>

#include "formats/shaders/shaders.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

template <class F>
static bool refused(F&& f) {
  try { f(); } catch (const shaders::Error&) { return true; }
  return false;
}
static void add(std::vector<uint8_t>& to, uint32_t v) { for (int i = 0; i < 4; ++i) to.push_back(uint8_t(v >> 8 * i)); }
static void add_program(std::vector<uint8_t>& to, const std::string& name, const std::string& vertex, const std::string& pixel) {
  to.push_back(uint8_t(name.size() + 1));
  to.insert(to.end(), name.begin(), name.end());
  to.push_back(0);
  for (const auto& code : {vertex, pixel}) {
    add(to, uint32_t(code.size()));
    for (const char c : code) to.push_back(uint8_t(c) ^ 0x9c);
  }
}
// A compiled program that reads one place and the third number of another, picture 3 (an array), sampler 11 and block 4.
static std::vector<uint8_t> compiled() {
  std::vector<uint8_t> in, res, out;
  add(in, 2), add(in, 8);
  for (const uint32_t v : {56u, 0u, 1u, 3u, 0u, 3u}) add(in, v);   // name, number, system value, kind, register, mask
  for (const uint32_t v : {56u, 2u, 0u, 1u, 5u, 4u}) add(in, v);
  for (const char c : std::string("UV")) in.push_back(uint8_t(c));
  in.insert(in.end(), 2, 0);
  for (const uint32_t v : {0u, 0u, 3u, 16u}) add(res, v);
  for (const uint32_t v : {0u, 2u, 5u, 5u, 0u, 3u, 1u, 0u}) add(res, v);  // name, kind, returns, shape, samples, slot, count, flags
  for (const uint32_t v : {0u, 3u, 0u, 0u, 0u, 11u, 1u, 0u}) add(res, v);
  for (const uint32_t v : {0u, 0u, 0u, 0u, 0u, 4u, 1u, 0u}) add(res, v);
  add(out, 0x43425844);
  out.resize(28);
  add(out, 2), add(out, 40), add(out, uint32_t(48 + in.size()));
  add(out, 0x4e475349), add(out, uint32_t(in.size()));
  out.insert(out.end(), in.begin(), in.end());
  add(out, 0x46454452), add(out, uint32_t(res.size()));
  out.insert(out.end(), res.begin(), res.end());
  return out;
}

int main() {
  std::vector<uint8_t> file;
  add_program(file, "Cloth_A", "corner", "point");
  add_program(file, "cloth_a", "later", "later");
  std::map<std::string, shaders::Program> programs;
  shaders::read_programs(file, programs);
  CHECK(programs.size() == 1 && programs.at("cloth_a").pixel == shaders::Code({'p', 'o', 'i', 'n', 't'}));  // the first stays
  for (const size_t size : {size_t(1), size_t(5), file.size() - 1}) CHECK(refused([&] { shaders::read_programs({file.data(), size}, programs); }));

  const auto code = compiled();
  const shaders::Needs n = shaders::needs(code);
  CHECK(n.inputs.size() == 2 && n.inputs[0].semantic == "UV" && n.inputs[0].parts == 3 && !n.inputs[0].whole);
  CHECK(n.inputs.size() == 2 && n.inputs[1].index == 2 && n.inputs[1].place == 5 && n.inputs[1].whole && n.inputs[1].parts == 4);
  CHECK(n.slots.textures == std::vector<uint32_t>{3} && n.slots.shapes == std::vector{shaders::Shape::layers});
  CHECK(n.slots.samplers == std::vector<uint32_t>{11} && n.slots.constants == std::vector<uint32_t>{4});
  CHECK(refused([&] { shaders::needs({code.data(), code.size() - 4}); }));
  CHECK(refused([&] { shaders::needs({code.data(), 3}); }));

  shaders::Tables tables;
  shaders::read_tables(R"(-- a remark
local ParameterPackingList = { { name = "T", params = { "Shine", "MatParamIndex_0" }, packing = { 0, 1, 4, 2 }, textures = { "Base" } }, }
local ShaderAssignList = { { technique = "T", type = "Deferred", shader = "Cloth_A" } }
local ShaderTechniqueReplaceInfoList = { { techniqueName = "T", equations = { { lValue = "Shine", lSwizzle = 2, rValue = 0 } }, conditions = { { conditionFlag = 0x1, techniqueName = "Plain" } } } }
Somebody():Takes( ParameterPackingList );)", tables);
  CHECK(tables.program("T", "Deferred") && *tables.program("T", "Deferred") == "cloth_a" && !tables.program("T", "Forward"));
  fmdl::Material m;
  m.technique = "T";
  m.parameters = {{"Shine", {1, 2, 3, 4}}, {"MatParamIndex_0", {51, 0, 0, 0}}};
  CHECK(shaders::numbers(tables.techniques.at("T"), m) == std::vector<float>({1, 2, 51 / 255.0f, 3}));
  CHECK(tables.used(m) == "T");
  m.parameters[0].value[2] = 0;
  CHECK(tables.used(m) == "Plain");
  CHECK(refused([&] { shaders::read_tables("local ParameterPackingList = { { name = ", tables); }));
  CHECK(refused([&] { shaders::read_tables("local Another = { { 1 } }", tables); }));
  CHECK(refused([&] { shaders::read_tables(R"(local ParameterPackingList = { { name = "U", params = { "A" }, packing = { 0, 1, 2, 9 }, textures = { } } })", tables); }));
  std::printf(failures ? "shaders_unit: failed\n" : "shaders_unit: ok\n");
  return failures != 0;
}
