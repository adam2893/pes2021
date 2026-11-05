# usage (from repo root): ranking_fixture.py <edit.bin> <rank.bin> <out>
# Writes the club-ranking replay fixture: RECORD lines (team id, record index, team +0x420 bits 26-28, +0x41C & 0x7F)
# in team-record order, then RANK handle rank strength from the ranking dump.
import struct, sys
E = open(sys.argv[1], 'rb').read(); rk = open(sys.argv[2], 'rb').read()
nt = struct.unpack_from('<I', E, 0xd0bcec)[0]
out = ['# Club ranking fixture (Competition_Ranking_Build). RECORD id index flags420 b41c in team-record order (probe 23 dump);',
       '# RANK handle rank strength from the ranking dump at the continental draw (probe 27). Built by ranking_fixture.py.']
for i in range(nt):
    o = 0xADF4BC + i * 0x690
    h = struct.unpack_from('<I', E, o)[0]
    out.append('RECORD %d %d %d %d' % (h >> 14, h & 0x3FFF, struct.unpack_from('<I', E, o + 0x420)[0] >> 26 & 7, E[o + 0x41C] & 0x7F))
n = struct.unpack_from('<I', rk, 0x2EE0)[0]
for i in range(n):
    h, r, a, b = struct.unpack_from('<IIHH', rk, i * 16)
    out.append('RANK %08x %d %d' % (h, r, b))
open(sys.argv[3], 'w').write('\n'.join(out) + '\n')
print('records', nt, 'ranks', n)
