# Memory player fields after ML setup (probe 23): owner handle +0x160, loan end +0x16C, flags +0x13C/+0x148.
import struct,sys
import os; E=open(os.environ.get('DUMP','probes/edit23.bin'),'rb').read()
n=struct.unpack_from('<I',E,0xd0bce8)[0]
idx={struct.unpack_from('<I',E,i*0x17c+0x30)[0]:i for i in range(n)}
def d(v): return f'{v&0xffff}-{v>>16&0xff:02}-{v>>24:02}'
for p in map(int,sys.argv[1:]):
    b=idx[p]*0x17c
    print(p,'own',hex(struct.unpack_from('<I',E,b+0x160)[0]),'end',d(struct.unpack_from('<I',E,b+0x16c)[0]),'138',d(struct.unpack_from('<I',E,b+0x138)[0]),'13c',hex(struct.unpack_from('<I',E,b+0x13c)[0]),'148',hex(struct.unpack_from('<I',E,b+0x148)[0]))
print('ML date',d(struct.unpack_from('<I',E,0x178946c)[0])) if len(E)>0x178946c else None
