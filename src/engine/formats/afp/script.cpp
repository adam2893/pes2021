#include "formats/afp/script.h"

#include <bit>
#include <cstdio>
#include <optional>
#include <vector>

namespace pes::afp {
namespace {

// Reader over the movie's bytes; every access is bounds checked. The largest byte comes first, in the scripts of some movies the smallest (byte_order.h).
struct Bytes {
  std::span<const uint8_t> b;
  size_t small_first_from = size_t(-1);
  const uint8_t* at(size_t o, size_t n) const {
    if (o > b.size() || n > b.size() - o) throw Error("afp script: read out of range at " + std::to_string(o));
    return b.data() + o;
  }
  uint8_t u8(size_t o) const { return *at(o, 1); }
  bool small(size_t o) const { return o >= small_first_from; }
  uint16_t u16(size_t o) const { auto p = at(o, 2); return small(o) ? uint16_t(p[1] << 8 | p[0]) : uint16_t(p[0] << 8 | p[1]); }
  uint32_t u32(size_t o) const { return small(o) ? uint32_t(u16(o + 2)) << 16 | u16(o) : uint32_t(u16(o)) << 16 | u16(o + 2); }
  uint64_t u64(size_t o) const { return small(o) ? uint64_t(u32(o + 4)) << 32 | u32(o) : uint64_t(u32(o)) << 32 | u32(o + 4); }
};

class Block {
 public:
  Block(const Package& pkg, const Movie& m)
      : d_{pkg.span(m.offset, m.size)}, names_(pkg.name_blob(m)), base_(size_t(d_.u32(0x3c)) + 8), pool_(base_ + 0x30) {
    if (m.scripts_small_first) d_.small_first_from = base_ - 8;
  }

  Script read() {
    Script out;
    const uint32_t n = d_.u32(0x40);
    for (uint32_t i = 0; i < n; ++i) out.classes[d_.u16(0x44 + size_t(i) * 4)] = last_part(blob(d_.u16(0x46 + size_t(i) * 4)));

    const size_t instances = base_ + d_.u32(base_ + 0x1c), bodies = base_ + d_.u32(base_ + 0x28);
    const uint16_t instance_count = d_.u16(base_ + 14), body_count = d_.u16(base_ + 18);
    std::map<uint16_t, size_t> body;   // method -> body record
    for (size_t i = 0; i < body_count; ++i) {
      const size_t q = bodies + 2 * size_t(body_count) + d_.u16(bodies + 2 * i);
      body[d_.u16(q + 6)] = q;
    }
    for (size_t i = 0; i < instance_count; ++i) {
      const size_t q = instances + 2 * size_t(instance_count) + d_.u16(instances + 2 * i);
      const uint8_t traits = d_.u8(q + 3);   // four single bytes stand here: a movie with the smallest byte first has them in the same order
      const std::string name = multiname(d_.u16(q + 4));
      for (size_t t = 0; t < traits; ++t) {
        const size_t r = q + 12 + 8 * t;
        if ((d_.u16(r) & 15) != 1) continue;
        const std::string method = multiname(d_.u16(r + 2));
        const uint32_t frame = frame_number(method);
        if (!frame && method.rfind("__setProp", 0) != 0) continue;
        const auto it = body.find(d_.u16(r + 6));
        if (it == body.end()) throw Error("afp script: method without a body");
        const size_t code = it->second + d_.u16(it->second + 8), end = code + d_.u16(it->second + 10);
        if (!frame) run(code, end, out.children[name]);
        else if (auto f = frame_script(code, end)) out.frames[name][frame - 1] = std::move(*f);
      }
    }
    return out;
  }

 private:
  static std::string last_part(const std::string& s) { return s.substr(s.rfind('.') + 1); }   // npos + 1 = 0

  std::string blob(size_t off) const {
    std::string s;
    while (off < names_.size() && names_[off]) s += char(names_[off++]);
    return s;
  }
  size_t table(int i) const { return pool_ + d_.u16(pool_ + 0x16 + 2 * size_t(i)); }
  std::string string(uint32_t i) const {
    const uint16_t v = d_.u16(table(4) + 2 * size_t(i));
    if (i >= d_.u16(pool_ + 4 + 2 * 5)) return blob(v);   // the movie's own names; lower indices are built-in numbers
    switch (v) {   // from the names of the children these settings belong to, and the attribute the program asks for
      case 0x162: return "text";
      case 0x1a6: return "url";
      case 0x1cf: return "p";
      case 0x1ec: return "position";
      case 0x217: return "difference";
      case 0x37f: return "Font";
      case 0x747: return "date";
      case 0x754: return "time";
      case 0x7b9: return "description";
      case 0x7c4: return "rect";
      case 0x80b: return "ready";
      case 0xa8d: return "timer";
      case 0xaad: return "textInput";
    }
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%x", v);
    return buf;
  }
  uint32_t multiname_word(uint32_t i) const { return d_.u32(table(8) + 4 * size_t(i)); }
  std::string multiname(uint32_t i) const {
    const uint32_t w = multiname_word(i);
    return w >> 28 == 1 ? string(w & 0x3fff) : std::string();
  }

  uint32_t u30(size_t& p) const {
    uint32_t r = 0;
    for (int s = 0; s < 35; s += 7) {
      const uint8_t x = d_.u8(p++);
      r |= uint32_t(x & 127) << s;
      if (x < 128) return r;
    }
    throw Error("afp script: bad number");
  }

  // "frame12" -> 12 (the scripts count from 1), 0 for other methods.
  static uint32_t frame_number(const std::string& method) {
    if (method.size() < 6 || method.size() > 10 || method.rfind("frame", 0) != 0) return 0;
    uint32_t n = 0;
    for (const char c : method.substr(5)) { if (c < '0' || c > '9') return 0; n = n * 10 + uint32_t(c - '0'); }
    return n;
  }

  // Nearly all frame scripts are one of: nothing; stop(); gotoAndPlay("label"); gotoAndPlay(currentLabel); each may first set
  // "isCursorOver", which only the script itself reads. The numbers are the player's built-in words.
  std::optional<FrameScript> frame_script(size_t p, size_t end) const {
    using Do = FrameScript::Do;
    FrameScript out;
    std::string word;
    bool known = false, current = false;
    while (p < end) {
      switch (d_.u8(p++)) {
        case 0x73: case 0x28: case 0x1f: case 0x20: break;             // this, push scope, true, false
        case 0x46: if (multiname(u30(p)) != "isCursorOver") return FrameScript{}; break;
        case 0x3d: u30(p); break;                                      // where the function lives
        case 0x25: word = string(u30(p)); known = true; break;
        case 0x2c: word = string(d_.u8(p++)); known = true; break;
        case 0x3f: if (multiname(u30(p)) != "#5ce") return FrameScript{}; current = true; break;   // currentLabel
        case 0x35: {                                                   // call
          const std::string f = multiname(u30(p));
          const uint32_t arguments = u30(p);
          if (f == "#440" && arguments == 0) out.what = Do::stop;
          else if (f == "#442" && arguments == 1 && (known || current)) out = {known ? Do::jump : Do::repeat, word};
          else return FrameScript{};
          break;
        }
        case 0x2f: return out.what == Do::other ? std::nullopt : std::optional(out);
        default: return FrameScript{};
      }
    }
    return FrameScript{};
  }

  // An operand on the stack: a constant, "this", or "this.<name>".
  struct Operand { Value v; bool self = false, path = false; };

  void run(size_t p, size_t end, std::map<std::string, Settings>& out) const {
    std::vector<Operand> st;
    auto pop = [&] {
      if (st.empty()) throw Error("afp script: empty stack");
      Operand o = std::move(st.back());
      st.pop_back();
      return o;
    };
    const auto u30 = [&] { return this->u30(p); };
    auto push = [&](Value v) { st.push_back({std::move(v)}); };
    while (p < end) {
      const uint8_t op = d_.u8(p++);
      switch (op) {
        case 0x73: st.push_back({0.0, true}); break;
        case 0x28: pop(); break;                                       // push scope
        case 0x45: {                                                   // get property: only this.<child>
          const uint32_t k = u30();
          if (!pop().self) throw Error("afp script: property of something else than this");
          st.push_back({multiname(k), false, true});
          break;
        }
        case 0x1d: push(double(int8_t(d_.u8(p++)))); break;
        case 0x24: push(double(int16_t(u30()))); break;
        case 0x25: push(string(u30())); break;
        case 0x26: push(double(int32_t(d_.u32(table(0) + 4 * size_t(u30()))))); break;
        case 0x27: { const size_t q = table(3) + 8 * size_t(u30()); push(std::bit_cast<double>(d_.u64(q))); break; }
        case 0x89: push(0.0); break;
        case 0x1f: push(true); break;
        case 0x20: push(false); break;
        case 0x40: {                                                   // set property
          const uint32_t k = u30();
          Value v = pop().v;
          std::string name = multiname(k);
          if (multiname_word(k) >> 28 != 1) { const Operand n = pop(); if (auto s = std::get_if<std::string>(&n.v)) name = *s; }
          const Operand target = pop();
          if (target.path && name != "componentInspectorSetting") out[std::get<std::string>(target.v)][name] = std::move(v);
          break;
        }
        case 0x0b: {                                                   // jump over the exception handler
          const int32_t rel = int32_t(uint32_t(d_.u8(p)) << 8 | uint32_t(d_.u8(p + 1)) << 16 | uint32_t(d_.u8(p + 2)) << 24) >> 8;
          if (rel < 0) throw Error("afp script: backward jump");
          p += 3 + size_t(rel);
          break;
        }
        case 0x2f: return;
        default: throw Error("afp script: unknown operation " + std::to_string(op));
      }
    }
  }

  Bytes d_;
  std::vector<uint8_t> names_;
  size_t base_, pool_;
};

}  // namespace

double number(const Settings& s, const char* name, double fallback) {
  const auto it = s.find(name);
  if (it == s.end()) return fallback;
  if (auto d = std::get_if<double>(&it->second)) return *d;
  if (auto b = std::get_if<bool>(&it->second)) return *b;
  return fallback;
}
std::string text(const Settings& s, const char* name) {
  const auto it = s.find(name);
  const auto* v = it == s.end() ? nullptr : std::get_if<std::string>(&it->second);
  return v ? *v : std::string();
}

const FrameScripts& Script::frames_of(uint16_t char_id) const {
  static const FrameScripts none;
  const auto c = classes.find(char_id);
  const auto f = frames.find(c == classes.end() ? (char_id ? std::string() : "MainTimeline") : c->second);
  return f == frames.end() ? none : f->second;
}

const Settings* Script::of(uint16_t char_id, const std::string& name) const {
  const auto c = classes.find(char_id);
  const auto k = children.find(c == classes.end() ? (char_id ? std::string() : "MainTimeline") : c->second);
  if (k == children.end()) return nullptr;
  const auto s = k->second.find(name);
  return s == k->second.end() ? nullptr : &s->second;
}

Script load_script(const Package& pkg, const Movie& m) { return Block(pkg, m).read(); }

}  // namespace pes::afp
