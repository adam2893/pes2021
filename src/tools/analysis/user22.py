import struct,zlib
# Per team: squad in dumps 21 and 22 vs PlayerAssignment file roster. Lists teams that equal the file.
A=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__PlayerAssignment.bin','rb').read()[16:])
ros={}
for i in range(len(A)//16):
    r=struct.unpack_from('<IIII',A,i*16); ros.setdefault(r[2],set()).add(r[1])
keys=[int(l.split()[1],16) for l in open('../tests/behaviour/competition/team_keys_2026-11-05.txt') if l.startswith('KEY')]
def sq(E,h):
    t=0xadf4bc+(h&0x3fff)*0x690
    n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    return {struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n)}
for nm in ('21','22'):
    E=open(f'probes/edit{nm}.bin','rb').read()
    eq=[hex(h) for h in keys if sq(E,h)==ros.get(h>>14,set())]
    print(nm,'equal-to-file',len(eq),eq)
