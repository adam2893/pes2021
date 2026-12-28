"""Writes src/game/match/trap_tables.cpp: the lists of movements for a first touch and what the executable says about single clips.
trap_tables.py <exe> <match image> <crt> <out.cpp>
The row lists are read from the executable. The per-clip values are switch statements in the original: every function is run for every clip number."""
import struct
import sys

sys.path[:0] = ["src/tools/me", "src/tools/oracle"]
from match_frames import MatchFrames

exe, image, crt, out = sys.argv[1:5]
m = MatchFrames(exe, image, crt)
CLIPS = 4390
number = lambda at: struct.unpack("<i", m.read(at, 4))[0]
address = lambda at: m.pointer(at)

# --- rows: how the ball comes, set, pace, pace afterwards, height -> lists of rows
lists, cells, groups, group_of = [], [], [], {}


def rows(at):
    n = number(at)
    return struct.unpack("<%dh" % n, m.read(address(at + 8), 2 * n)) if n else ()


def cell(at):
    n = number(at)
    first = address(at + 8)
    return [rows(first + 16 * i) for i in range(n)]


def group(at):
    if at not in group_of:
        group_of[at] = len(groups)
        groups.append([cell(at + 16 * h) for h in range(6)])
    return group_of[at]


kinds = {}
EMPTY = 0x143496700
for name, table in (("ahead", 0x1434962C8), ("slow", 0x1434962E0), ("to_side_7", 0x1434962F8), ("to_side_9", 0x143496310), ("dribble", 0x143496328)):
    kinds[name] = [[[group(address(address(address(table + 8 * way) + 8 * pace) + 8 * out_)) for out_ in range(3)] for pace in range(5)] for way in range(3)]
kinds["fast"] = [[[group(address(address(0x143495F78 + 8 * pace) + 8 * out_)) for out_ in range(3)] for pace in range(5)]]
empty = group(EMPTY)

# --- clips
box = m.synthetic("trap tables", 256)
m.define(box, bytes(256), "trap tables", "results")
f32 = lambda at, n: struct.unpack("<%df" % n, m.read(at, 4 * n))


def run(at, *args):
    result = m.call(at, *args)
    assert result.ok, (hex(at), args, result.stop)
    return result.rax & 0xFF


FLAGS = [("juggles", 0x140852850, 1), ("not_from_above", 0x1408522C0, 0), ("needs_control_skill", 0x140851980, 1), ("needs_room", 0x140852240, 0),
         ("stands", 0x140851BE0, 1), ("stretches", 0x1408514C0, 1)]
flags = {name: [c for c in range(CLIPS) if bool(run(at, c)) == bool(want)] for name, at, want in FLAGS}
lower = [c for c in range(CLIPS) if run(0x1408530E0, c) or run(0x140852DE0, c)]
flags["ball_meets_from_above"] = lower
flags["ball_meets_level"] = [c for c in range(CLIPS) if c not in lower and run(0x140853440, c)]
flags["ball_meets_from_below"] = [c for c in range(CLIPS) if run(0x140853900, c) or run(0x1408542B0, c) or run(0x140854080, c)]

ball, pace, turns = {}, {}, {}
for c in range(CLIPS):
    m.write(box, bytes(64))
    if run(0x140849D70, c, box, 0):
        ball[c] = f32(box, 6)
    m.write(box, bytes(64))
    if run(0x140864720, box, c, 0):
        pace[c] = f32(box, 6)
    m.write(box, bytes(64))
    if run(0x140854BE0, c, box, box + 4, 0):
        turns[c] = f32(box, 2)

# how far the first touch goes: the general length plus something, or a length of its own
BASE = 0.0
length = {}
original = {}
state = {"clip": 0, "base": 0.0}
m.replace(0x14084B310, lambda e: e.reg("rax", state["clip"]))


def general(e):
    e.write(e.reg("r8"), struct.pack("<f", state["base"]))
    e.reg("rax", 1)


m.replace(0x140855D70, general)
thing = m.synthetic("trap clip", 256)
m.define(thing, bytes(256), "trap clip", "an empty one: only clip and height kind are set")
for c in range(CLIPS):
    got = []
    for kind in (0, 14):
        for base in (0.0, 64.0):
            state.update(clip=c, base=base)
            m.write(thing + 108, struct.pack("<i", kind)); m.write(box, bytes(4))
            got.append((run(0x140855230, thing, 0, box, 0, 0), *f32(box, 1)))
    if any(g[0] for g in got):
        kind = 0 if got[0][0] and got[2][0] else 1 if got[0][0] else 2   # always; not after the dribble kind; only with it
        a, b = (got[0], got[1]) if got[0][0] else (got[2], got[3])
        length[c] = (kind, a[1], b[1] == a[1])

# --- the file
w = []
p = w.append
p("// The movements for a first touch: which rows of the clip table belong to which situation, and what is particular to single clips.")
p("// Source: PES2021.exe 1.01.00, tables 0x143495F78 and 0x1434962C8 to 0x143496328; the switch statements 0x140849D70, 0x140864720, 0x140854BE0, 0x140855230,")
p("// 0x140852850, 0x1408522C0, 0x140851980, 0x140852240, 0x140851BE0, 0x1408514C0, 0x1408530E0 to 0x1408542B0, run for every clip.")
p("// Written by src/tools/me/trap_tables.py; do not edit.")
p('#include "match/trap_tables.h"\n')
p("#include <algorithm>\n#include <iterator>\n")
p("namespace pes::match {\nnamespace {\n")


def lines(items, per_line):
    items = [str(i) for i in items]
    return ",\n".join("    " + ", ".join(items[i:i + per_line]) for i in range(0, len(items), per_line))


flat, spans, cell_spans = [], [], []
for g in groups:
    for c in g:
        cell_spans.append((len(spans), len(c)))
        for r in c:
            spans.append((len(flat), len(r)))
            flat += r
p("constexpr int16_t kRows[] = {\n%s};\n" % lines(flat, 24))
p("struct Part {\n  uint16_t first, count;\n};")
p("constexpr Part kLists[] = {\n%s};\n" % lines(["{%d, %d}" % s for s in spans], 16))
p("constexpr Part kHeights[][6] = {\n%s};\n" % ",\n".join("    {" + ", ".join("{%d, %d}" % s for s in cell_spans[6 * i:6 * i + 6]) + "}" for i in range(len(groups))))
for name, table in kinds.items():
    p("constexpr uint8_t k%s[%d][5][3] = {\n%s};" % ("".join(x.capitalize() for x in name.split("_")), len(table),
      ",\n".join("    {" + ", ".join("{" + ", ".join(map(str, o)) + "}" for o in way) + "}" for way in table)))
p("constexpr uint8_t kNothing = %d;\n" % empty)


def c_float(v):
    """The shortest decimal that is this 32-bit number."""
    for digits in range(1, 10):
        text = "%.*g" % (digits, v)
        if struct.pack("<f", float(text)) == struct.pack("<f", v):
            return text + ("f" if "." in text or "e" in text else ".0f")


order = list(flags)
bits = {}
for i, name in enumerate(order):
    for c in flags[name]:
        bits[c] = bits.get(c, 0) | 1 << i
p("struct Flags {\n  int16_t clip;\n  uint16_t of;\n};")
p("constexpr Flags kFlags[] = {\n%s};\n" % lines(["{%d, %d}" % (c, bits[c]) for c in sorted(bits)], 14))
for name, table in (("BallMargins", ball), ("PaceMargins", pace)):
    p("struct %s {\n  int16_t clip;\n  std::array<float, 6> of;\n};" % name)
    p("constexpr %s k%s[] = {\n%s};\n" % (name, name, lines(["{%d, {%s}}" % (c, ", ".join(map(c_float, v))) for c, v in sorted(table.items())], 3)))
p("struct Turn {\n  int16_t clip;\n  TrapTurnRange of;\n};")
p("constexpr Turn kTurns[] = {\n%s};\n" % lines(["{%d, {%s, %s}}" % (c, c_float(v[0]), c_float(v[1])) for c, v in sorted(turns.items())], 6))
p("struct Length {\n  int16_t clip;\n  TrapLength of;\n};")
WHEN = ("always", "not_in_dribble", "in_dribble")
p("using enum TrapLength::When;")
p("constexpr Length kLengths[] = {\n%s};\n" % lines(["{%d, {%s, %s, %s}}" % (c, WHEN[v[0]], c_float(v[1]), "true" if v[2] else "false") for c, v in sorted(length.items())], 4))
p("""template <typename T, size_t N>
const T* entry(const T (&table)[N], int32_t clip) {
  const auto* found = std::lower_bound(std::begin(table), std::end(table), clip, [](const T& t, int32_t c) { return t.clip < c; });
  return found != std::end(table) && found->clip == clip ? found : nullptr;
}

}  // namespace

TrapRowLists trap_rows(BallComes comes, bool left, int32_t set, int32_t pace, int32_t pace_after, int32_t height) {
  if (set < 0 || set > 2 || pace < 0 || pace > 4 || pace_after < 0 || pace_after > 2 || height < 0 || height > 5) return {};
  const auto of = [&](const auto& table) { return table[set][pace][pace_after]; };
  uint8_t group = kNothing;
  switch (comes) {
    case BallComes::ahead: group = of(kAhead); break;
    case BallComes::fast: group = set == 1 ? kFast[0][pace][pace_after] : kNothing; break;
    case BallComes::to_side_7: group = of(left ? kToSide9 : kToSide7); break;
    case BallComes::to_side_9: group = of(left ? kToSide7 : kToSide9); break;
    case BallComes::slow: group = of(kSlow); break;
    case BallComes::dribble: group = of(kDribble); break;
    default: break;
  }
  return TrapRowLists(group, height);
}

int32_t TrapRowLists::size() const { return group_ < 0 ? 0 : kHeights[group_][height_].count; }
std::span<const int16_t> TrapRowLists::operator[](int32_t list) const {
  if (size() == 0) return {};
  const Part& all = kHeights[group_][height_];
  const Part& one = kLists[all.first + (list < 0 || list >= all.count ? 0 : list)];
  return {kRows + one.first, one.count};
}

bool is_trap_clip(int32_t clip, TrapClipFlag flag) {
  const Flags* found = entry(kFlags, clip);
  return found && (found->of >> static_cast<int32_t>(flag) & 1);
}
std::optional<std::array<float, 6>> trap_ball_margins(int32_t clip) {
  const auto* found = entry(kBallMargins, clip);
  return found ? std::optional(found->of) : std::nullopt;
}
std::optional<std::array<float, 6>> trap_pace_margins(int32_t clip) {
  const auto* found = entry(kPaceMargins, clip);
  return found ? std::optional(found->of) : std::nullopt;
}
std::optional<TrapTurnRange> trap_turn_range(int32_t clip) {
  const auto* found = entry(kTurns, clip);
  return found ? std::optional(found->of) : std::nullopt;
}
std::optional<TrapLength> trap_length(int32_t clip) {
  const auto* found = entry(kLengths, clip);
  return found ? std::optional(found->of) : std::nullopt;
}

}  // namespace pes::match""")
open(out, "w").write("\n".join(w) + "\n")
print(len(groups), "groups", len(spans), "lists", len(flat), "rows;", {k: len(v) for k, v in flags.items()}, len(ball), len(pace), turns and len(turns), len(length))
print(order)
