"""Writes src/game/match/save_table.cpp and save_kick_table.cpp: the movements of a goalkeeper's save and where each of them reaches, how far the steps before a dive
carry him, and which way each movement turns the ball.
save_table.py <exe> <save_table.cpp> <save_kick_table.cpp>
Read from the executable: table 0x14348DAC0, 448 rows of 28 bytes; table 0x14348CB00, 48 rows of 21 numbers; tables 0x1425EFF40 and 0x1425F1050, rows of 4 numbers up to
0x1425F10F0; tables 0x1425EFDD0 and 0x1425EFF18, pairs of angles."""
import struct
import sys

TABLE, STEPS, BASE, ROWS, SIZE = 0x14348DAC0, 0x14348CB00, 0x140000000, 448, 28
SIDES, LIFTS, WAYS, HARD_WAYS, WAYS_END = 0x1425EFDD0, 0x1425EFF18, 0x1425EFF40, 0x1425F1050, 0x1425F10F0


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


data = read(sys.argv[1], TABLE, ROWS * SIZE)


def number(v: float) -> str:
    """The shortest decimal that is the same single-precision number."""
    for digits in range(1, 10):
        text = f"{v:.{digits}g}"
        if struct.pack("<f", float(text)) == struct.pack("<f", v): break
    return text + ("f" if any(c in text for c in ".e") else ".0f")


rows = []
for i in range(ROWS):
    clip, group, reach, height, depth, *box, x, y, z, ends = struct.unpack_from("<i4B4f3bB", data, SIZE * i)
    rows.append("{%d, %d, %d, %d, %d, %s, {%d, %d, %d}, %d}" % (clip, group, reach, height, depth, ", ".join(map(number, box)), x, y, z, ends))
steps = []
data = read(sys.argv[1], STEPS, 48 * 84)
for i in range(48):
    clip, *way = struct.unpack_from("<i20f", data, 84 * i)
    steps.append("{%d, {%s}, {%s}}" % (clip, ", ".join(map(number, way[:10])), ", ".join(map(number, way[10:]))))
with open(sys.argv[2], "w") as out:
    out.write("// The movements of a goalkeeper's save and where each of them reaches; how far the steps before a dive carry him.\n// Source: PES2021.exe 1.01.00, tables 0x14348DAC0 and 0x14348CB00.\n// Written by src/tools/me/save_table.py; do not edit.\n")
    out.write('#include "match/save_clips.h"\n#include "match/save_step.h"\n\nnamespace pes::match {\nnamespace {\n\nconstexpr SaveClip kClips[] = {\n')
    for i in range(0, ROWS, 3): out.write("    " + ", ".join(rows[i:i + 3]) + ",\n")
    out.write("};\n\nconstexpr StepWay kSteps[] = {\n")
    for row in steps: out.write("    " + row + ",\n")
    out.write("};\n\n}  // namespace\n\nstd::span<const SaveClip> save_clips() { return kClips; }\nstd::span<const StepWay> step_ways() { return kSteps; }\n\n}  // namespace pes::match\n")


def ways(at: int, end: int) -> list[str]:
    rows = struct.iter_unpack("<4i", read(sys.argv[1], at, end - at))
    return ["{%d, %d, %d, %d}" % row for row in rows]


def angles(at: int, end: int) -> list[str]:
    return ["{%.1ff, %.1ff}" % pair for pair in struct.iter_unpack("<2f", read(sys.argv[1], at, end - at))]


with open(sys.argv[3], "w") as out:
    out.write("// Which way each movement of a goalkeeper's save turns the ball, and how much of its speed it keeps.\n// Source: PES2021.exe 1.01.00, tables 0x1425EFDD0 to 0x1425F10F0.\n// Written by src/tools/me/save_table.py; do not edit.\n")
    out.write('#include "match/save_kick.h"\n\nnamespace pes::match {\nnamespace {\n')
    for kind, name, cells in (("SaveWayRow", "kWays", ways(WAYS, HARD_WAYS)), ("SaveWayRow", "kHardWays", ways(HARD_WAYS, WAYS_END)),
                              ("SaveAngles", "kSides", angles(SIDES, LIFTS)), ("SaveAngles", "kLifts", angles(LIFTS, WAYS))):
        out.write("\nconstexpr %s %s[] = {\n" % (kind, name))
        for i in range(0, len(cells), 8): out.write("    " + ", ".join(cells[i:i + 8]) + ",\n")
        out.write("};\n")
    out.write("\n}  // namespace\n\nstd::span<const SaveWayRow> save_way_rows(bool hard) { return hard ? std::span<const SaveWayRow>(kHardWays) : kWays; }\nstd::span<const SaveAngles> save_sides() { return kSides; }\nstd::span<const SaveAngles> save_lifts() { return kLifts; }\n\n}  // namespace pes::match\n")
