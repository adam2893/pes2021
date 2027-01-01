// A scene file put together here: entities, every kind of value and container that stadiums use, and files that are cut short or wrong.
// Then the rules of the boards and the words for a ground. Made-up data only.
#include <cstdio>
#include <cstring>

#include "formats/fox2/fox2.h"
#include "scene/stadium.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

namespace {

struct Bytes : std::vector<uint8_t> {
  template <class T> void put(T v) { const auto* p = reinterpret_cast<const uint8_t*>(&v); insert(end(), p, p + sizeof v); }
  template <class T> void set(size_t at, T v) { std::memcpy(&this->at(at), &v, sizeof v); }
  void fill(size_t to) { while (size() % to) push_back(0); }
};
struct Maker {
  Bytes b, texts;
  uint32_t count = 0;
  size_t entity = 0;
  uint64_t text(const char* s) {
    uint64_t h = 1469598103934665603ull;
    for (const char* p = s; *p; ++p) h = (h ^ uint8_t(*p)) * 1099511628211ull;
    texts.put(h), texts.put(uint32_t(std::strlen(s)));
    texts.insert(texts.end(), s, s + std::strlen(s));
    return h;
  }
  void begin() { b.put(0x786f62f2u), b.put(53u); b.resize(32); }
  void add(const char* type, uint32_t address, int properties) {
    end();
    entity = b.size(), ++count;
    b.resize(entity + 64);
    b.set(entity, uint16_t(64)), b.set(entity + 10, address), b.set(entity + 28, text(type)), b.set(entity + 36, uint16_t(properties)), b.set(entity + 40, 64u);
  }
  template <class F> void property(const char* name, uint8_t type, uint8_t container, int values, F put) {
    const size_t at = b.size();
    b.put(text(name)), b.put(type), b.put(container), b.put(uint16_t(values)), b.put(uint16_t(32)), b.put(uint16_t(0));
    b.resize(at + 32);
    put();
    b.fill(16);
    b.set(at + 14, uint16_t(b.size() - at));
  }
  void end() { if (count) b.set(entity + 48, uint32_t(b.size() - entity)); }
  Bytes done() {
    end();
    Bytes all = b;
    all.set(8, count), all.set(12, uint32_t(b.size())), all.set(16, 32u);
    all.insert(all.end(), texts.begin(), texts.end());
    all.put(uint64_t(0)), all.put(0u);
    return all;
  }
};
bool refused(std::span<const uint8_t> file) { try { fox2::parse(file); } catch (const fox2::Error&) { return true; } return false; }

}  // namespace

int main() {
  Maker m;
  m.begin();
  m.add("StadiumModel", 0x200, 6);
  m.property("modelFile", 20, 0, 1, [&] { m.b.put(m.text("/a/stand.fmdl")); });
  m.property("flags", 5, 0, 1, [&] { m.b.put(7u); });
  m.property("transform", 13, 0, 1, [&] { m.b.put(uint64_t(0x300)); });
  m.property("name", 11, 0, 1, [&] { m.b.put(uint64_t(0xb8a0bf169f98)); });  // the empty text is not in the table
  m.property("lods", 8, 1, 3, [&] { for (const float f : {1.0f, 2.5f, -3.0f}) m.b.put(f); });
  m.property("isDynamic", 10, 0, 1, [&] { m.b.push_back(1); });
  m.add("TransformEntity", 0x300, 3);
  m.property("transform_translation", 14, 0, 1, [&] { for (const float f : {1.0f, 2.0f, 3.0f, 0.0f}) m.b.put(f); });
  m.property("parts", 13, 2, 2, [&] { m.b.put(m.text("one")), m.b.put(uint64_t(0x200)), m.b.put(m.text("two")), m.b.put(uint64_t(0)); });
  m.property("elsewhere", 22, 0, 1, [&] { m.b.put(m.text("")), m.b.put(m.text("/a/other.fox2")), m.b.put(m.text("")), m.b.put(uint64_t(0x900)); });
  const Bytes file = m.done();
  const fox2::File f = fox2::parse(file);
  CHECK(f.entities.size() == 2);
  const fox2::Entity& stand = f.entities[0];
  CHECK(stand.type == "StadiumModel" && stand.address == 0x200 && stand["modelFile"].text == "/a/stand.fmdl" && stand["flags"].number == 7 && stand["isDynamic"].number == 1);
  CHECK(stand.find("lods")->values.size() == 3 && stand.find("lods")->values[1].number == 2.5 && stand["name"].text.empty() && !stand.find("colour") && stand["colour"].text.empty());
  const fox2::Entity* place = f.at(stand["transform"].entity);
  CHECK(place && (*place)["transform_translation"].four[1] == 2 && !f.at(0) && !f.at(5));
  const auto& parts = place->find("parts")->values;
  CHECK(parts.size() == 2 && parts[0].key == "one" && parts[0].entity == 0x200 && parts[1].key == "two" && parts[1].entity == 0);
  CHECK((*place)["elsewhere"].text == "/a/other.fox2" && (*place)["elsewhere"].entity == 0x900);
  for (size_t size = 0; size < file.size() - 12; size += 7) CHECK(refused(std::span(file).first(size)));
  Bytes odd = file;
  odd[32 + 64 + 8] = 99;
  CHECK(refused(odd));
  odd = file, odd[4] = 54;
  CHECK(refused(odd));

  const std::string rules = R"(<bill><condition stid="2" compeid="10" hometeamid="-1" pattern="league" />
    <condition stid="2" onlinestatus="0" pattern="online" /><condition stid="3" hometeamid="50" teamexclusion="0" pattern="club" />
    <condition stid="3" hometeamid="50" teamexclusion="1" pattern="guests" /><condition compeid="-1" pattern="all" /></bill>)";
  scene::Occasion o;
  CHECK(scene::board_set(rules, 2, o) == "all" && scene::board_set("", 2, o).empty());
  o.competition = 10;
  CHECK(scene::board_set(rules, 2, o) == "league" && scene::board_set(rules, 3, o) == "guests");
  o.home = 50;
  CHECK(scene::board_set(rules, 3, o) == "club");
  const auto [name, when] = scene::ground_of("st010:night:rain");
  CHECK(name == "st010" && when.night && when.rain && !when.snow && scene::ground_of("st002").first == "st002");
  bool no = false;
  try { scene::ground_of("st002:fog"); } catch (const std::runtime_error&) { no = true; }
  CHECK(no);
  std::printf("%s\n", failures ? "fox2_unit: failed" : "fox2_unit: ok");
  return failures != 0;
}
