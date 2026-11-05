# Simulate: loans with Player.bin +16 end date <= D return to owner (+4) if owner squad below cap. Compare to run-21 squads.
exec(open('scratch/loandate22.py').read().split("for p in r22:")[0])
order=[struct.unpack_from('<I',P,i*312+8)[0] for i in range(len(P)//312)]
end={p:struct.unpack_from('<I',P,i*312+16)[0]&0x1ffffff for i,p in enumerate(order)}
base={}
for i in range(len(A)//16):
    q=struct.unpack_from('<IIII',A,i*16); base.setdefault(q[2],[]).append(q[1])
def sim(m,D,cap,seq):
    ros={t:list(v) for t,v in base.items()}
    for p in seq:
        o=own.get(p,0)
        if not o or o not in m or end[p]>D: continue
        src=[t for t in ros if t!=o and t in m and t>=100 and p in ros[t]]
        if not src or p in ros.get(o,[]): continue
        if len(ros.setdefault(o,[]))>=cap: continue
        for t in src: ros[t].remove(p)
        ros[o].append(p)
    ok=sum(1 for t in m if set(ros.get(t,[]))==m[t])
    return ok
for cap in (40,99):
    for nm,seq in (('rec',order),('id',sorted(order))):
        print('cap',cap,nm,'21:',sim(m21,20200630,cap,seq),'of',len(m21),' 22 D=0:',sim(m22,0,cap,seq))
keys=[int(l.split()[1],16)>>14 for l in open('../tests/behaviour/competition/team_keys_2026-11-05.txt') if l.startswith('KEY')]
name=dict(l.rstrip('\n').split('\t',1) for l in open('scratch/pnames.tsv'))
def sim2(m,D,cap):
    ros={t:list(v) for t,v in base.items()}
    for p in order:
        o=own.get(p,0)
        if not o or o not in m or end[p]>D: continue
        src=[t for t in ros if t!=o and t in m and t>=100 and p in ros[t]]
        if not src or p in ros.get(o,[]) or len(ros.setdefault(o,[]))>=cap: continue
        for t in src: ros[t].remove(p)
        ros[o].append(p)
    return ros
ros=sim2(m21,20200630,40)
bad=[t for t in keys if set(ros.get(t,[]))!=m21[t]]
print('keyed ok',len(keys)-len(bad),'of',len(keys))
for t in bad[:12]:
    a,b=set(ros.get(t,[])),m21[t]
    print(t,len(a),len(b),'sim-only',[(p,name.get(str(p)),own.get(p),end[p]) for p in sorted(a-b)][:3],'mem-only',[(p,name.get(str(p)),own.get(p),end[p]) for p in sorted(b-a)][:3])
