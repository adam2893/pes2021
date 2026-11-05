# usage: loan21.py -> predicted ML squads (PlayerAssignment + loan reset by Player.bin +4) vs probe-21 memory squads
import struct, zlib
from collections import Counter
E=open('probes/edit21.bin','rb').read()
P=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__Player.bin','rb').read()[16:])
A=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__PlayerAssignment.bin','rb').read()[16:])
own={struct.unpack_from('<I',P,i*312+8)[0]: struct.unpack_from('<I',P,i*312+4)[0] for i in range(len(P)//312)}
fileros={}
for i in range(len(A)//16):
    r=struct.unpack_from('<IIII',A,i*16); fileros.setdefault(r[2],[]).append(r[1])
mem={}
for ti in range(659):
    t=0xadf4bc+ti*0x690; h=struct.unpack_from('<I',E,t)[0]; n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    mem[h>>14]=sorted(struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n))
def predict(rule):
    ros={t:list(ps) for t,ps in fileros.items()}
    for p,o in own.items():
        if o and rule(p,o):
            for t in ros:
                if p in ros[t] and t!=o and t<1000 if False else (p in ros[t] and t!=o and (t>>0) and t not in NATIONAL): ros[t].remove(p)
            ros.setdefault(o,[]).append(p) if p not in ros.get(o,[]) else None
    return ros
NATIONAL={t for t in fileros if t < 100 or t > 1500}  # guess; refined below
r=predict(lambda p,o: o in mem)
same=sum(1 for t in mem if sorted(r.get(t,[]))==mem[t]); print('teams equal', same, 'of', len(mem))
bad=[(t,len(mem[t]),len(r.get(t,[])),sorted(set(mem[t])-set(r.get(t,[])))[:4],sorted(set(r.get(t,[]))-set(mem[t]))[:4]) for t in mem if sorted(r.get(t,[]))!=mem[t]]
print(bad[:10])
where={}
for t,ps in mem.items():
    for p in ps: where.setdefault(p,[]).append(t)
ext=[(p,t) for t in mem for p in set(r.get(t,[]))-set(mem[t])]
c=Counter('nowhere' if p not in where else 'elsewhere' for p,t in ext); print('extras', len(ext), dict(c))
# for extras, compare their file club and fields
name=dict(l.rstrip('\n').split('\t',1) for l in open('scratch/pnames.tsv'))
import itertools
rows={}
for i in range(len(A)//16):
    q=struct.unpack_from('<IIII',A,i*16); rows.setdefault(q[1],[]).append((q[2],q[3]>>16,q[3]>>10&63))
for p,t in ext[:12]: print(p,name.get(str(p)),'owner',t,'file rows',rows.get(p),'mem at',where.get(p))
# returned players that DID make it: their file-row flags
ok=[(p,t) for t in mem for p in set(r.get(t,[]))&set(mem[t]) if own.get(p)==t and t not in [x[0] for x in rows.get(p,[])]]
print('returned ok', len(ok), Counter(f for p,_ in ok for _,f,_ in rows.get(p,[])).most_common(5))
print('extras flags', Counter(f for p,_ in ext for _,f,_ in rows.get(p,[])).most_common(5))
print('--- discriminant')
recs={struct.unpack_from('<I',P,i*312+8)[0]: int.from_bytes(P[i*312:(i+1)*312],'little') for i in range(len(P)//312)}
ret=[p for p,_ in ok]; stay=[p for p,t in ext if p in where]
for w in range(1,13):
    for b in range(64, 312*8-w):
        m=(1<<w)-1
        A_={(recs[p]>>b)&m for p in ret}; B_={(recs[p]>>b)&m for p in stay}
        if not (A_ & B_) and len(A_)<6: print('bit',b,'w',w,'returned',sorted(A_)[:6],'stayed',sorted(B_)[:8])
