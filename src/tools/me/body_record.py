#!/usr/bin/env python3
"""Takes from a recording what a player's body needs, for body_check: one row for every player and frame, little-endian, no header.

usage: body_record.py <prefix> <first frame> <frames> <output>
The row: u32 frame, player, match phase, stable; then the windows body (first 176 bytes), root 56, clip 8, clips 224, motion 120, move 104, action 44.
"""
import struct
import sys

import recording

ROW = (('body', 176), ('root', 56), ('clip', 8), ('clips', 224), ('motion', 120), ('move', 104), ('action', 44))


def main(prefix: str, first: str, frames: str, output: str) -> None:
    seen = 0
    with open(output, 'wb') as out:
        for f in recording.frames(prefix):
            if any('player0.' + name not in f.layout for name, _ in ROW): continue  # before the match
            seen += 1
            if seen <= int(first): continue
            if seen > int(first) + int(frames): break
            phase = struct.unpack_from('<I', f['info.state'], recording.PHASE)[0]
            for player in range(22):
                out.write(struct.pack('<4I', f.number, player, phase, f.stable))
                for name, size in ROW: out.write(f['player%d.%s' % (player, name)][:size].ljust(size, b'\0'))
    print('rows', max(0, min(seen - int(first), int(frames))) * 22)


if __name__ == '__main__':
    if len(sys.argv) != 5: sys.exit(__doc__)
    main(*sys.argv[1:])
