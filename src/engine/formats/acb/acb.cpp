#include "formats/acb/acb.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "formats/cpk/error.h"
#include "formats/cpk/utf_table.h"

namespace pes::acb {
namespace {

using Bytes = std::vector<uint8_t>;
using cpk::UtfValue;

uint32_t be(const uint8_t* p, size_t n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
uint64_t le(const uint8_t* p, size_t n) { uint64_t v = 0; while (n) v = v << 8 | p[--n]; return v; }

// A table of the format; one that is not there is empty.
class Table {
 public:
  Table() = default;
  explicit Table(const Bytes& b) : t_(b.empty() ? cpk::UtfTable{} : cpk::parse_utf_table(b.data(), b.size())) {}
  size_t size() const { return t_.rows.size(); }
  const UtfValue& at(size_t row, const char* column) const {
    static const UtfValue none;
    const int c = t_.column(column);
    if (row >= size()) throw Error("sound bank: a row that is not there");
    return c < 0 ? none : t_.rows[row][size_t(c)];
  }
  uint32_t number(size_t row, const char* column, uint32_t otherwise = 0) const {
    const UtfValue& v = at(row, column);
    return v.kind == UtfValue::Kind::Int ? uint32_t(v.i) : otherwise;
  }
  float real(size_t row, const char* column, float otherwise) const {
    const UtfValue& v = at(row, column);
    return v.kind == UtfValue::Kind::Float ? float(v.f) : otherwise;
  }
  const std::string& text(size_t row, const char* column) const { return at(row, column).s; }
  const Bytes& data(size_t row, const char* column) const { return at(row, column).d; }
  Table table(size_t row, const char* column) const { return Table(data(row, column)); }

 private:
  cpk::UtfTable t_;
};

// Commands stand one behind the other: number of the command, length, values.
struct Command { uint16_t code; const uint8_t* p; size_t n; uint32_t word(size_t at) const { need(at + 2); return be(p + at, 2); }
  uint32_t dword(size_t at) const { need(at + 4); return be(p + at, 4); }
  void need(size_t k) const { if (k > n) throw Error("sound bank: a command is too short"); } };

std::vector<Command> commands(const Bytes& b) {
  std::vector<Command> out;
  for (size_t at = 0; at + 3 <= b.size();) {
    const size_t n = b[at + 2];
    if (at + 3 + n > b.size()) throw Error("sound bank: a command passes the end");
    out.push_back({uint16_t(be(&b[at], 2)), b.data() + at + 3, n});
    at += 3 + n;
  }
  return out;
}
std::vector<Command> commands(const Table& t, uint32_t row) { return row == 0xFFFF || row >= t.size() ? std::vector<Command>{} : commands(t.data(row, "Command")); }

// Numbers after FINDINGS "Sound"; the structure agrees with XV2-Tools (MIT).
enum Code : uint16_t { end = 0, pan = 11, distance = 14, band = 32, attack = 36, release = 40, category = 65, limit = 79, volume = 87, send = 111,
                       aisac = 999, loop_end = 1200, loop_start = 1201, play = 2000, wait = 2001, note_off = 4000 };
// Passed over on purpose: they only choose which of several cues goes first, or belong to choices that this reader does not make.
constexpr uint16_t kSilent[]{end, 81, aisac, 1253};

struct Shape { float gain = 1, low = 0, high = 1; uint32_t attack_ms = 0, release_ms = 0; };   // what a level of a cue does to all below it

class Reader {
 public:
  explicit Reader(const Table& head)
      : sequences_(head.table(0, "SequenceTable")), tracks_(head.table(0, "TrackTable")), events_(head.table(0, "TrackEventTable")), synths_(head.table(0, "SynthTable")),
        for_sequence_(head.table(0, "SeqCommandTable")), for_track_(head.table(0, "TrackCommandTable")), for_synth_(head.table(0, "SynthCommandTable")),
        strings_(head.table(0, "StringValueTable")), waves_(head.table(0, "WaveformTable").size()) {}

  void sequence(uint32_t row, Cue& cue, Shape shape, uint32_t start, int depth, bool* limited = nullptr) {
    if (depth > 8) throw Error("sound bank: cues that play each other");
    const bool first = cue.sends.empty();
    for (const Command& c : commands(for_sequence_, sequences_.number(row, "CommandIndex", 0xFFFF))) switch (c.code) {
      case category: for (size_t i = 0; i + 4 <= c.n; i += 4) cue.categories.push_back(c.dword(i)); break;
      case send: {
        const uint32_t name = c.word(0);
        if (name >= strings_.size()) throw Error("sound bank: a bus without a name");
        if (first) cue.sends[strings_.text(name, "StringValue")] = float(c.word(2)) / 10000;
        break; }
      case limit: if (limited) *limited = c.word(0) == 1; break;
      default: common(c, shape, cue);
    }
    if (sequences_.number(row, "Type") != 0) cue.not_read.push_back(0);   // one of several tracks is chosen; here the first
    const Bytes& list = sequences_.data(row, "TrackIndex");
    size_t n = std::min<size_t>(sequences_.number(row, "NumTracks"), list.size() / 2);
    if (sequences_.number(row, "Type") != 0) n = std::min<size_t>(n, 1);
    for (size_t i = 0; i < n; ++i) track(be(&list[2 * i], 2), cue, shape, start, depth);
  }

 private:
  void common(const Command& c, Shape& shape, Cue& cue) const {
    switch (c.code) {
      case volume: shape.gain *= float(c.word(0)) / 100; break;
      case band: shape.low = float(c.word(0)) / 10000; shape.high = float(c.word(2)) / 10000; break;
      case attack: shape.attack_ms = c.word(0); break;
      case release: shape.release_ms = c.word(0); break;
      default: if (std::find(std::begin(kSilent), std::end(kSilent), c.code) == std::end(kSilent)) cue.not_read.push_back(c.code);
    }
  }

  void track(uint32_t row, Cue& cue, Shape shape, uint32_t at, int depth) {
    for (const Command& c : commands(for_track_, tracks_.number(row, "CommandIndex", 0xFFFF))) common(c, shape, cue);
    const size_t first = cue.voices.size();
    size_t loop_from = first;
    uint32_t loop_at = at, times = 1;
    for (const Command& c : commands(events_, tracks_.number(row, "EventIndex", 0xFFFF))) switch (c.code) {
      case wait: at += c.dword(0); break;
      case play: if (c.word(0) == 2) synth(c.word(2), cue, shape, at, depth); else cue.not_read.push_back(play); break;
      case note_off: for (size_t i = first; i < cue.voices.size(); ++i) if (!cue.voices[i].release_ms_at) cue.voices[i].release_ms_at = at; break;
      case loop_start: loop_from = cue.voices.size(); loop_at = at; times = c.word(2) == 0xFFFF ? 0 : c.word(2); break;
      case loop_end:
        for (size_t i = loop_from; i < cue.voices.size() && at > loop_at; ++i) { cue.voices[i].again_ms = at - loop_at; cue.voices[i].times = times; }
        break;
      default: if (c.code != end && c.code != 1253) cue.not_read.push_back(c.code);
    }
  }

  void synth(uint32_t row, Cue& cue, Shape shape, uint32_t at, int depth) {
    for (const Command& c : commands(for_synth_, synths_.number(row, "CommandIndex", 0xFFFF))) common(c, shape, cue);
    const Bytes& refs = synths_.data(row, "ReferenceItems");
    if (synths_.number(row, "Type") != 0) cue.not_read.push_back(play);
    for (size_t i = 0; i + 4 <= refs.size(); i += 4) {
      const uint32_t kind = be(&refs[i], 2), index = be(&refs[i + 2], 2);
      if (kind == 1) {
        if (index >= waves_) throw Error("sound bank: a wave that is not there");
        cue.voices.push_back({index, at, std::nullopt, shape.gain, shape.low, shape.high, shape.attack_ms, shape.release_ms});
      } else if (kind == 2) {
        if (depth > 8) throw Error("sound bank: sounds that play each other");
        synth(index, cue, shape, at, depth + 1);
      } else if (kind == 7) {
        const size_t from = cue.voices.size();
        bool limited = false;
        sequence(index, cue, shape, at, depth + 1, &limited);
        for (size_t k = from; k < cue.voices.size(); ++k) cue.voices[k].alone |= limited;
      } else {
        cue.not_read.push_back(play);   // a cue of another file
      }
    }
  }

  Table sequences_, tracks_, events_, synths_, for_sequence_, for_track_, for_synth_, strings_;
  size_t waves_;
};

template <class F> auto reading(F f) { try { return f(); } catch (const cpk::Error& e) { throw Error(std::string("sound bank: ") + e.what()); } }

}  // namespace

size_t wave_list_size(const uint8_t* p, size_t n) {
  if (n < 16 || std::memcmp(p, "AFS2", 4) != 0) throw Error("not a list of waves");
  const size_t offset = p[5], number = p[6], count = size_t(le(p + 8, 4));
  if ((offset != 2 && offset != 4 && offset != 8) || number == 0 || number > 4 || count > 1'000'000) throw Error("a list of waves of an unknown kind");
  return 16 + count * number + (count + 1) * offset;
}

WaveList parse_wave_list(const uint8_t* p, size_t n, uint64_t whole) {
  const size_t size = wave_list_size(p, n);
  if (size > n) throw Error("a list of waves is cut off");
  const size_t offset = p[5], number = p[6], count = size_t(le(p + 8, 4));
  const uint64_t step = std::max<uint64_t>(1, le(p + 12, 2));
  const uint8_t *numbers = p + 16, *places = numbers + count * number;
  WaveList out;
  for (size_t i = 0; i < count; ++i) {
    const uint64_t from = (le(places + i * offset, offset) + step - 1) / step * step, to = le(places + (i + 1) * offset, offset);
    if (from > to || to > whole) throw Error("a wave lies outside its file");
    out.waves[uint32_t(le(numbers + i * number, number))] = {from, to - from};
  }
  return out;
}

const Cue* Bank::cue(std::string_view wanted) const {
  const auto at = std::find_if(cues.begin(), cues.end(), [&](const Cue& c) { return c.name == wanted; });
  return at == cues.end() ? nullptr : &*at;
}

Bank parse_bank(const Bytes& bytes) {
  return reading([&] {
    const Table head(bytes);
    if (head.size() != 1) throw Error("not a sound bank");
    Bank out;
    out.name = head.text(0, "Name");
    out.own = head.data(0, "AwbFile");
    const Table waves = head.table(0, "WaveformTable"), cues = head.table(0, "CueTable"), names = head.table(0, "CueNameTable");
    for (size_t i = 0; i < waves.size(); ++i) {
      const bool streamed = waves.number(i, "Streaming") != 0;
      const uint32_t coding = waves.number(i, "EncodeType");
      if (coding != 2) throw Error("sound bank: a wave of coding " + std::to_string(coding));
      out.waves.push_back({waves.number(i, streamed ? "StreamAwbId" : "MemoryAwbId"), streamed, uint8_t(waves.number(i, "NumChannels")), waves.number(i, "SamplingRate")});
    }
    Reader reader(head);
    const float volume = head.real(0, "AcbVolume", 1);
    for (size_t i = 0; i < cues.size(); ++i) {
      Cue& c = out.cues.emplace_back();
      c.number = cues.number(i, "CueId");
      c.length_ms = cues.number(i, "Length");
      if (cues.number(i, "ReferenceType") != 3) { c.not_read.push_back(play); continue; }
      reader.sequence(cues.number(i, "ReferenceIndex"), c, {volume}, 0, 0);
      const auto twice = [](auto& v) { std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); };
      twice(c.categories); twice(c.not_read);
    }
    for (size_t i = 0; i < names.size(); ++i)
      if (const uint32_t of = names.number(i, "CueIndex"); of < out.cues.size()) out.cues[of].name = names.text(i, "CueName");
    return out;
  });
}

const Project::Category* Project::category(std::string_view name, uint32_t* number) const {
  for (const auto& [id, c] : categories) if (c.name == name) { if (number) *number = id; return &c; }
  return nullptr;
}

Project parse_project(const Bytes& bytes) {
  return reading([&] {
    const Table head(bytes);
    if (head.size() != 1) throw Error("not a sound project");
    const Table categories = head.table(0, "CategoryTable"), names = head.table(0, "CategoryNameTable"), of_category = head.table(0, "CommandTable"),
                reactions = head.table(0, "ReactTable"), buses = head.table(0, "BusTable"), bus_names = head.table(0, "BusNameTable"), settings = head.table(0, "DspSettingTable");
    Project out;
    std::vector<uint32_t> ids;
    for (size_t i = 0; i < categories.size(); ++i) {
      Project::Category c;
      for (const Command& k : commands(of_category, categories.number(i, "CommandIndex", 0xFFFF))) if (k.code == volume) c.volume *= float(k.word(0)) / 100;
      ids.push_back(categories.number(i, "Id"));
      out.categories[ids.back()] = std::move(c);
    }
    for (size_t i = 0; i < names.size(); ++i)
      if (const uint32_t of = names.number(i, "Index"); of < ids.size()) out.categories[ids[of]].name = names.text(i, "Name");
    for (size_t i = 0; i < reactions.size(); ++i) {
      const uint32_t from = reactions.number(i, "Src"), to = reactions.number(i, "Dest");
      if (from >= ids.size() || to >= ids.size() || reactions.number(i, "ParameterId", 0xFFFF) != 0) continue;   // only those that change a volume
      out.reactions.push_back({ids[from], ids[to], reactions.real(i, "Level", 1), reactions.number(i, "DecrementTime"), reactions.number(i, "IncrementTime"), reactions.number(i, "HoldTime")});
    }
    const size_t n = settings.size() ? settings.number(0, "NumBuses") : 0;
    for (size_t i = 0; i < n && i < buses.size(); ++i)
      if (const uint32_t name = buses.number(i, "BusNameIndex"); name < bus_names.size()) out.buses[bus_names.text(name, "StringValue")] = buses.real(i, "Volume", 1);
    return out;
  });
}

float cutoff_hz(float scale) { return 24.0f * std::pow(1000.0f, std::clamp(scale, 0.0f, 1.0f)); }

}  // namespace pes::acb
