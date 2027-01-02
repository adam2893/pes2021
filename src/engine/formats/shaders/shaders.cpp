#include "formats/shaders/shaders.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>

namespace pes::shaders {
namespace {

constexpr uint8_t kLock = 0x9c;  // on every byte of a program
constexpr size_t kMostNumbers = 128;

std::string small(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
  return s;
}

struct Bytes {
  std::span<const uint8_t> b;
  template <class T> T at(size_t o) const {
    if (o > b.size() || sizeof(T) > b.size() - o) throw Error("shader: behind the end");
    T v;
    std::memcpy(&v, b.data() + o, sizeof v);
    return v;
  }
  std::string text(size_t o) const {
    std::string s;
    for (; at<uint8_t>(o); ++o) s += char(b[o]);
    return s;
  }
  Bytes part(size_t o, size_t size) const {
    if (o > b.size() || size > b.size() - o) throw Error("shader: behind the end");
    return {b.subspan(o, size)};
  }
};

std::vector<Input> signature(const Bytes& b) {
  std::vector<Input> out;
  for (uint32_t i = 0, n = b.at<uint32_t>(0); i < n; ++i) {
    const size_t row = 8 + size_t(i) * 24;
    out.push_back({b.text(b.at<uint32_t>(row)), b.at<uint32_t>(row + 4), b.at<uint32_t>(row + 16), b.at<uint32_t>(row + 12) != 3, b.at<uint8_t>(row + 20)});
  }
  return out;
}

Slots resources(const Bytes& b) {
  Slots s;
  std::map<uint32_t, Shape> shapes;
  const uint32_t n = b.at<uint32_t>(8), first = b.at<uint32_t>(12);
  for (uint32_t i = 0; i < n; ++i) {
    const size_t row = size_t(first) + size_t(i) * 32;
    const uint32_t kind = b.at<uint32_t>(row + 4), slot = b.at<uint32_t>(row + 20), count = b.at<uint32_t>(row + 24);
    std::vector<uint32_t>* to = kind == 0 ? &s.constants : kind == 2 ? &s.textures : kind == 3 ? &s.samplers : kind == 5 ? &s.buffers : nullptr;
    if (!to || count > 32) throw Error("shader: a resource of a kind that is not known: " + std::to_string(kind));
    for (uint32_t k = 0; k < count; ++k) to->push_back(slot + k);
    if (to != &s.textures) continue;
    const uint32_t shape = b.at<uint32_t>(row + 12);  // D3D_SRV_DIMENSION
    for (uint32_t k = 0; k < count; ++k) shapes[slot + k] = shape == 4 ? Shape::flat : shape == 5 ? Shape::layers : shape == 8 ? Shape::solid : shape == 9 ? Shape::cube : Shape::other;
  }
  for (auto* v : {&s.textures, &s.samplers, &s.constants, &s.buffers}) std::sort(v->begin(), v->end());
  for (const auto& [slot, shape] : shapes) s.shapes.push_back(shape);
  return s;
}

// The tables are plain values: "text", numbers and { name = value, value, ... }.
struct Value {
  std::string text;  // also of a number
  std::vector<std::pair<std::string, Value>> in;
  const Value& operator[](std::string_view name) const {
    for (const auto& [key, v] : in) if (key == name) return v;
    throw Error("shader table: no " + std::string(name));
  }
  std::vector<std::string> texts() const {
    std::vector<std::string> out;
    for (const auto& [key, v] : in) out.push_back(v.text);
    return out;
  }
};
struct Reader {
  std::string_view s;
  size_t at = 0, depth = 0;
  [[noreturn]] void wrong() const { throw Error("shader table: not understood at " + std::to_string(at)); }
  char next() {
    for (; at < s.size(); ++at) {
      if (s.substr(at, 2) == "--") { at = std::min(s.find('\n', at), s.size() - 1); continue; }
      if (!std::strchr(" \t\r\n", s[at])) return s[at];
    }
    return 0;
  }
  bool take(char c) { return next() == c && ++at; }
  std::string word() {
    const size_t from = at;
    while (at < s.size() && (std::isalnum(uint8_t(s[at])) || std::strchr("_.-+", s[at]))) ++at;
    if (from == at) wrong();
    return std::string(s.substr(from, at - from));
  }
  Value value() {
    Value v;
    if (take('"')) {
      const size_t to = s.find('"', at);
      if (to == s.npos) wrong();
      v.text = s.substr(at, to - at);
      at = to + 1;
    } else if (take('{')) {
      if (++depth > 8) wrong();
      while (!take('}')) {
        const char c = next();
        std::string key;
        if (std::isalpha(uint8_t(c)) || c == '_') {
          key = word();
          if (!take('=')) wrong();
        }
        v.in.emplace_back(std::move(key), value());
        if (!take(',') && next() != '}') wrong();
      }
      --depth;
    } else if (next()) {
      v.text = word();
    } else {
      wrong();
    }
    return v;
  }
};

template <class T>
T number(const std::string& text) {
  char* end = nullptr;
  const double v = text.starts_with("0x") ? double(std::strtoul(text.c_str(), &end, 16)) : std::strtod(text.c_str(), &end);
  if (text.empty() || *end) throw Error("shader table: no number: " + text);
  return T(v);
}

}  // namespace

void read_programs(std::span<const uint8_t> file, std::map<std::string, Program>& programs) {
  const Bytes b{file};
  for (size_t at = 0; at < file.size();) {
    const size_t length = b.at<uint8_t>(at);  // with the zero at the end
    std::string name = b.part(at + 1, length).text(0);
    if (name.empty() || name.size() + 1 != length) throw Error("shader: a program without a proper name");
    at += 1 + length;
    Program p;
    for (Code* code : {&p.vertex, &p.pixel}) {
      const size_t size = b.at<uint32_t>(at);
      const Bytes locked = b.part(at + 4, size);
      code->resize(size);
      for (size_t i = 0; i < size; ++i) (*code)[i] = locked.b[i] ^ kLock;
      at += 4 + size;
    }
    programs.emplace(small(std::move(name)), std::move(p));
  }
}

Needs needs(std::span<const uint8_t> code) {
  const Bytes b{code};
  if (b.at<uint32_t>(0) != 0x43425844) throw Error("shader: no DXBC");
  Needs n;
  for (uint32_t i = 0, count = b.at<uint32_t>(28); i < count; ++i) {
    const size_t at = b.at<uint32_t>(32 + size_t(i) * 4);
    const uint32_t kind = b.at<uint32_t>(at);
    const Bytes body = b.part(at + 8, b.at<uint32_t>(at + 4));
    if (kind == 0x4e475349) n.inputs = signature(body);        // ISGN
    else if (kind == 0x4e47534f) n.outputs = signature(body);  // OSGN
    else if (kind == 0x46454452) n.slots = resources(body);    // RDEF
  }
  return n;
}

const std::string& Tables::used(const fmdl::Material& material) const {
  const auto at = exchanges.find(material.technique);
  if (at == exchanges.end()) return material.technique;
  uint32_t key = 0;
  for (size_t i = 0; i < at->second.tests.size(); ++i) {
    const auto& t = at->second.tests[i];
    const fmdl::Float4* p = material.parameter(t.parameter);
    if (p && (*p)[t.number] == t.value) key |= 1u << i;
  }
  for (const auto& [k, other] : at->second.instead) if (k == key) return other;
  return material.technique;
}

const std::string* Tables::program(const std::string& technique, const std::string& pass) const {
  const auto at = programs.find({technique, pass});
  return at == programs.end() ? nullptr : &at->second;
}

void read_tables(std::string_view text, Tables& tables) {
  Reader r{text};
  while (r.next()) {
    const std::string word = r.word();
    if (word != "local") break;  // what follows hands the tables to the program
    r.next();
    const std::string name = r.word();
    if (!r.take('=')) r.wrong();
    const Value list = r.value();
    for (const auto& [key, v] : list.in) {
      if (name == "ParameterPackingList") {
        Technique t{v["params"].texts(), {}, v["textures"].texts()};
        for (const std::string& place : v["packing"].texts()) t.places.push_back(number<uint8_t>(place));
        if (t.places.size() % 4 || t.places.size() > kMostNumbers) throw Error("shader table: rows of " + v["name"].text);
        if (!t.parameters.empty()) for (uint8_t place : t.places) if (place / 4u >= t.parameters.size()) throw Error("shader table: a place of " + v["name"].text);
        tables.techniques.insert_or_assign(v["name"].text, std::move(t));
      } else if (name == "ShaderAssignList") {
        tables.programs.insert_or_assign({v["technique"].text, v["type"].text}, small(v["shader"].text));
      } else if (name == "ShaderTechniqueReplaceInfoList") {
        Exchange e;
        for (const auto& [k, q] : v["equations"].in) e.tests.push_back({q["lValue"].text, std::min<size_t>(number<size_t>(q["lSwizzle"].text), 3), number<float>(q["rValue"].text)});
        for (const auto& [k, q] : v["conditions"].in) e.instead.emplace_back(number<uint32_t>(q["conditionFlag"].text), q["techniqueName"].text);
        tables.exchanges.insert_or_assign(v["techniqueName"].text, std::move(e));
      } else {
        throw Error("shader table: a list that is not known: " + name);
      }
    }
  }
}

std::vector<float> numbers(const Technique& technique, const fmdl::Material& material) {
  std::vector<float> out;
  if (technique.parameters.empty()) return out;
  for (const uint8_t place : technique.places) {
    const std::string& name = technique.parameters[place / 4u];
    const fmdl::Float4* p = material.parameter(name);
    out.push_back(p ? (*p)[place % 4u] / (name.starts_with("MatParamIndex_") ? 255.0f : 1.0f) : 0.0f);
  }
  return out;
}

}  // namespace pes::shaders
