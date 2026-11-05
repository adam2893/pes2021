import struct,sys,zlib,subprocess
E=open('probes/edit21.bin','rb').read()
def unwrap(b):
    return zlib.decompress(b[16:]) if b[3:8]==b'WESYS' else b
P=unwrap(open(sys.argv[1],'rb').read()); A=unwrap(open(sys.argv[2],'rb').read())
print('players',len(P)//312,'assign rows',len(A)//16)
ids={struct.unpack_from('<I',P,i*312+8)[0] for i in range(len(P)//312)}
ros={}
for i in range(len(A)//16):
    r=struct.unpack_from('<IIII',A,i*16); ros.setdefault(r[2],[]).append(r[1])
keys=[int(l.split()[1],16) for l in open('../tests/behaviour/competition/team_keys_2026-11-05.txt') if l.startswith('KEY')]
same=diff=0;miss=0
for h in keys:
    t=0xadf4bc+(h&0x3fff)*0x690
    n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    mem=sorted(struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n))
    tid=h>>14; fl=sorted(ros.get(tid,[]))
    if mem==fl: same+=1
    else:
        diff+=1
        if diff<8: print(hex(h),tid,'mem',len(mem),'file',len(fl),'only mem',sorted(set(mem)-set(fl))[:6],'only file',sorted(set(fl)-set(mem))[:6])
    miss+=sum(1 for p in fl if p not in ids)
print('same',same,'diff',diff,'file players missing from Player.bin',miss)
