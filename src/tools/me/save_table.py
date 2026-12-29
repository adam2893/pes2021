"""Writes src/game/match/save_table.cpp: the movements of a goalkeeper's save and where each of them reaches, and how far the steps before a dive carry him.
save_table.py <exe> <out.cpp>
Read from the executable: table 0x14348DAC0, 448 rows of 28 bytes, and table 0x14348CB00, 48 rows of 21 numbers."""
import struct
import sys

TABLE, STEPS, BASE, ROWS, SIZE = 0x14348DAC0, 0x14348CB00, 0x140000000, 448, 28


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
