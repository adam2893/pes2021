"""Writes src/game/match/keeper_move_tables.cpp and keeper_move_feet.cpp: the clips a goalkeeper moves with, how they lead into each other, and where his feet are in them.
keeper_table.py <exe> <keeper_move_tables.cpp> <keeper_move_feet.cpp>
Read from the executable: rows of eight clips from 0x1425E4FE0 to 0x1425E5720; table 0x143484B90, 678 rows of 48 bytes; tables 0x14345C550 (667 rows) and 0x143484110 (11), 244 bytes each."""
import struct
import sys

BASE = 0x140000000
FIRST_ROW, ROWS_END, LINKS, FEET = 0x1425E4FE0, 0x1425E5720, (0x143484B90, 678), ((0x14345C550, 667), (0x143484110, 11))
# style 0, 1; 2; 3 and 6; 4; 5: the going rows, the stopping rows, the braking ones
SETS = {'kUpright': (0x4FE0, 0x51E0, 0x5160), 'kReady': (0x5260, 0x52E0, 0x5160), 'kKeeper': (0x5060, 0x5360, 0x5160), 'kStyle4': (0x54A0, 0x55A0, 0x50E0),
        'kStyle5': (0x5520, 0x5620, 0x5160)}
STARTS = {'kStartsInPlay': (0x56A0, 0x56C0, 0x53E0, 0x5400, 0x5420), 'kStartsOtherwise': (0x56E0, 0x5700, 0x5440, 0x5460, 0x5480)}
NONE = 4389


def read(path: str, address: int, size: int) -> bytes:
    with open(path, "rb") as f:
        head = f.read(4096)
        pe = struct.unpack_from("<I", head, 60)[0]
        first = pe + 24 + struct.unpack_from("<H", head, pe + 20)[0]
        for i in range(struct.unpack_from("<H", head, pe + 6)[0]):
            _, there, length, at = struct.unpack_from("<4I", head, first + 40 * i + 8)
            if there <= address - BASE < there + length:
                f.seek(at + address - BASE - there)
                return f.read(size)
    raise SystemExit("the executable has no such place")


single = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]


def number(v: float) -> str:
    text = ("%.3f" % v).rstrip("0")
    if single(float(text)) != v: raise SystemExit("more than three decimals")
    return (text + "0" if text.endswith(".") else text) + "f"


exe = sys.argv[1]
row = lambda at: "{%s}" % ", ".join(str(v) for v in struct.unpack("<8i", read(exe, 0x1425E0000 + at, 32)))
rows = lambda at, n: "{{%s}}" % ", ".join(row(at + 32 * i) for i in range(n))
links = list(struct.iter_unpack("<ii9f4b", read(exe, LINKS[0], 48 * LINKS[1])))
feet = [r for at, n in FEET for r in struct.iter_unpack("<i60f", read(exe, at, 244 * n))]
if [r[0] for r in feet] != [r[0] for r in links]: raise SystemExit("the places of the feet are in another order")
SOURCE = "// Written by src/tools/me/keeper_table.py; do not edit.\n"
with open(sys.argv[2], "w") as out:
    out.write("// The clips a goalkeeper moves with, and how they lead into each other.\n// Source: PES2021.exe 1.01.00, rows 0x1425E4FE0 to 0x1425E5700 and table 0x143484B90.\n" + SOURCE)
    out.write('#include "match/keeper_move_tables.h"\n\n#include <algorithm>\n\nnamespace pes::match {\nnamespace {\n\nusing Rows = std::array<KeeperRow, 4>;\nstruct Steps {\n  Rows going, stopping, braking;\n};\n')
    for name, (going, stopping, braking) in SETS.items():
        out.write("constexpr Steps %s = {\n    %s,\n    %s,\n    %s};\n" % (name, *(rows(at, 4) for at in (going, stopping, braking))))
    out.write("struct Starts {\n  KeeperRow into_run, into_sprint;\n  std::array<KeeperRow, 3> turning_back;\n};\n")
    for name, (run, sprint, *back) in STARTS.items():
        out.write("constexpr Starts %s = {\n    %s,\n    %s,\n    {{%s}}};\n" % (name, row(run), row(sprint), ", ".join(row(at) for at in back)))
    out.write("\nconstexpr KeeperLink kLinks[] = {\n")
    for clip, kind, *values, came, goes, a, b in links:
        if a or b: raise SystemExit("a part of a link that is not read")
        out.write("    {%d, %d, %d, %d, %s},\n" % (clip, kind, came, goes, ", ".join(map(number, values))))
    out.write("""};
static_assert(std::size(kLinks) == kKeeperLinks);
constexpr const Steps* kSteps[] = {&kUpright, &kReady, &kKeeper, &kStyle4, &kStyle5};

bool among(const KeeperRow& row, int32_t clip) { return std::find(row.begin(), row.end(), clip) != row.end(); }

}  // namespace

// 0x140712250
KeeperRows keeper_rows(int32_t style, bool only_ahead) {
  const bool in_play = style < 4 || style > 6;
  const Steps& steps = in_play ? (style == 3 || only_ahead ? kKeeper : style <= 1 ? kUpright : kReady) : style == 4 ? kStyle4 : style == 6 ? kKeeper : kStyle5;
  const Starts& starts = in_play ? kStartsInPlay : kStartsOtherwise;
  return {steps.going, steps.stopping, steps.braking, starts.into_run, starts.into_sprint, starts.turning_back};
}

bool keeper_stops(int32_t clip, size_t direction) {
  for (const Steps* steps : {&kUpright, &kReady, &kKeeper})
    for (size_t gait = 1; gait < 4; ++gait)
      if (steps->stopping[gait][direction] == clip) return true;
  return false;
}

bool keeper_sprints(int32_t clip) {
  return among(kStartsInPlay.into_sprint, clip) || among(kStartsOtherwise.into_sprint, clip) ||
         std::any_of(std::begin(kSteps), std::end(kSteps), [&](const Steps* steps) { return among(steps->going[3], clip); });
}

std::span<const KeeperLink, kKeeperLinks> keeper_links() { return kLinks; }

const KeeperLink* keeper_link(int32_t clip) {
  const auto found = std::find_if(std::begin(kLinks), std::end(kLinks), [&](const KeeperLink& link) { return link.clip == clip; });
  return found == std::end(kLinks) ? nullptr : &*found;
}

}  // namespace pes::match
""")
with open(sys.argv[3], "w") as out:
    out.write("// Where a goalkeeper's feet are in the clips that he moves with.\n// Source: PES2021.exe 1.01.00, tables 0x14345C550 and 0x143484110.\n" + SOURCE)
    out.write('#include "match/keeper_move_tables.h"\n\nnamespace pes::match {\nnamespace {\n\nconstexpr KeeperFeet kFeet[] = {\n')
    for r in feet:
        whole = [round(v * 1000) for v in r[1:]]
        if any(single(w / 1000) != v for w, v in zip(whole, r[1:])): raise SystemExit("a place that is no whole millimetre")
        out.write("    {{%s}},\n" % ", ".join("{%s}" % ", ".join(map(str, whole[10 * i:10 * i + 10])) for i in range(6)))
    out.write("};\nstatic_assert(std::size(kFeet) == kKeeperLinks);\n\n}  // namespace\n\nconst KeeperFeet& keeper_feet(const KeeperLink& link) { return kFeet[&link - keeper_links().data()]; }\n\n}  // namespace pes::match\n")
