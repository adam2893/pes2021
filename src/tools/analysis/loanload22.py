# Which Player.bin loans does ML load? loaded = memory +0x148 bit 16 (probe 22 dump, almost no moves). Compare with file fields.
import struct,zlib
from collections import Counter
E=open('probes/edit22.bin','rb').read()
P=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__Player.bin','rb').read()[16:])
n=struct.unpack_from('<I',E,0xd0bce8)[0]
mem={}
for i in range(n):
    b=i*0x17c; pid=struct.unpack_from('<I',E,b+0x30)[0]
    mem[pid]=(struct.unpack_from('<I',E,b+0x148)[0]>>16&1, struct.unpack_from('<I',E,b+0x160)[0], struct.unpack_from('<I',E,b+0x16c)[0])
rec={struct.unpack_from('<I',P,i*312+8)[0]: P[i*312:(i+1)*312] for i in range(len(P)//312)}
own=lambda p: struct.unpack_from('<I',rec[p],4)[0]
end=lambda p: struct.unpack_from('<I',rec[p],16)[0]&0x1ffffff
L=[p for p in rec if own(p) and p in mem and mem[p][0]]
N=[p for p in rec if own(p) and p in mem and not mem[p][0]]
print('file owner set:',len(L)+len(N),'loaded',len(L),'not',len(N),' loaded w/o file owner',sum(1 for p in mem if mem[p][0] and p in rec and not own(p)))
print('end loaded',Counter(end(p) for p in L).most_common(5)); print('end not',Counter(end(p) for p in N).most_common(5))
# owner handle low14 consistent with owner team id?
print('owner hi id match',sum(1 for p in L if mem[p][1]>>14==own(p)),'of',len(L))
recs={p:int.from_bytes(rec[p],'little') for p in L+N}
for w in range(1,17):
    m=(1<<w)-1
    for b in range(0,312*8-w):
        a={(recs[p]>>b)&m for p in L}; c={(recs[p]>>b)&m for p in N}
        if not a&c: print('separating bit',b,'w',w,sorted(a)[:6],sorted(c)[:6])
print('--- context of not-loaded')
A=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__PlayerAssignment.bin','rb').read()[16:])
rows={}
for i in range(len(A)//16):
    q=struct.unpack_from('<IIII',A,i*16); rows.setdefault(q[1],[]).append(q)
tid=set()
for ti in range(struct.unpack_from('<I',E,0xd0bcec)[0]):
    tid.add(struct.unpack_from('<I',E,0xadf4bc+ti*0x690)[0]>>14)
def ctx(p):
    o=own(p); fr=[q[2] for q in rows.get(p,[])]
    return (o in tid, tuple(sorted(t in tid for t in fr)), o in fr)
for nm,g in (('L',L),('N',N)): print(nm,Counter(ctx(p) for p in g).most_common(8))
print('--- unexplained')
nm=dict(l.rstrip('\n').split('\t',1) for l in open('scratch/pnames.tsv'))
tn={int(l.split('\t')[0]):l.rstrip('\n').split('\t')[-1] for l in open('pesdb-dump-dt80/Team.txt')}
U=[p for p in N if ctx(p)[0] and not ctx(p)[2]]
lc=lambda p:[q[2] for q in rows[p] if q[2]!=own(p)]
print('loan club of unexplained',Counter(tn.get(lc(p)[0]) for p in U).most_common(12))
print('loan club of loaded',Counter(tn.get(lc(p)[0]) for p in L).most_common(12))
print('owner of unexplained',Counter(tn.get(own(p)) for p in U).most_common(12))
print('--- per owner: loaded / not (owner in ML, owner not loan club)')
cl=Counter(own(p) for p in L); cu=Counter(own(p) for p in U)
for o,_ in (cl+cu).most_common(25): print(tn.get(o),o,'loaded',cl[o],'not',cu[o])
print('max loaded per owner',max(cl.values()), 'owners with not>0 and their loaded counts',sorted(Counter(cl[o] for o in cu).items()))
print('--- owner squad + loaded loans')
sq={}
for ti in range(struct.unpack_from('<I',E,0xd0bcec)[0]):
    t=0xadf4bc+ti*0x690; sq[struct.unpack_from('<I',E,t)[0]>>14]=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
full=Counter(); part=Counter()
for o in set(cl)|set(cu):
    (part if cu[o] else full)[sq.get(o,0)+cl[o]]+=1
print('owners with all loaded: squad+loaded',sorted(full.items())); print('owners with some not loaded: squad+loaded',sorted(part.items()))
print('--- partial owners below 40')
for o in cu:
    if sq.get(o,0)+cl[o]<40:
        nl=[p for p in U if own(p)==o]
        print(tn.get(o),o,'squad',sq.get(o),'loaded',cl[o],'not',[(nm.get(str(p)),tn.get(lc(p)[0]),sq.get(lc(p)[0]),end(p)) for p in nl][:4])
print('--- simulate loader')
nat={int(l.split('\t')[0]) for l in open('pesdb-dump-dt80/Team.txt') if False}
# club = team in ML with a squad and id not a national team: national teams have ids < 100 or listed as such; use memory flag? approximate: team with handle in ML and at least one club league entry
comp={}
for l in open('pesdb-dump-dt80/CompetitionEntry.txt'):
    a=l.split(); comp.setdefault(int(a[0]),set()).add(int(a[2]))
cname={int(l.split('\t')[0]):l.rstrip('\n').split('\t')[-1] for l in open('pesdb-dump-dt80/Competition.txt')}
natc={c for c,nm_ in cname.items() if any(k in nm_ for k in ('WORLD_CUP','EURO','COPA_AMERICA','NATIONS','ASIA_CUP','GOLD_CUP','FRIENDLY_NATION'))}
isnat=lambda t: t in comp and comp[t]<=natc
order=[struct.unpack_from('<I',P,i*312+8)[0] for i in range(len(P)//312)]
memorder=[struct.unpack_from('<I',E,i*0x17c+0x30)[0] for i in range(n)]
for cap in (40,):
  for oname,seq in (('file',order),('mem',memorder)):
    cnt=Counter(); pred=set()
    for p in seq:
        if p not in rec or not own(p): continue
        o=own(p)
        if o not in tid: continue
        clubs=[q[2] for q in rows.get(p,[]) if q[2]!=o and q[2] in tid and not isnat(q[2])]
        if not clubs or o in [q[2] for q in rows.get(p,[])]: continue
        if sq.get(o,0)+cnt[o]>=cap: continue
        cnt[o]+=1; pred.add(p)
    Ls=set(L)
    print(oname,'cap',cap,'pred',len(pred),'true',len(Ls),'both',len(pred&Ls),'pred-only',len(pred-Ls),'true-only',len(Ls-pred))
    po=list(pred-Ls)[:5]; to=list(Ls-pred)[:5]
    print('  pred-only',[(nm.get(str(p)),tn.get(own(p)),[tn.get(q[2]) for q in rows[p]]) for p in po])
    print('  true-only',[(nm.get(str(p)),tn.get(own(p)),[tn.get(q[2]) for q in rows[p]]) for p in to])
print('--- order search within cap')
bits=lambda p,b,w:(int.from_bytes(rec[p],'little')>>b)&((1<<w)-1)
cand=[p for p in rec if own(p) and own(p) in tid and [q for q in rows.get(p,[]) if q[2]!=own(p) and q[2] in tid and not isnat(q[2])] and own(p) not in [q[2] for q in rows.get(p,[])]]
def run(key,rev):
    cnt=Counter(); pred=set()
    for p in sorted(cand,key=key,reverse=rev):
        o=own(p)
        if sq.get(o,0)+cnt[o]>=40: continue
        cnt[o]+=1; pred.add(p)
    return len(pred&set(L)),len(pred^set(L))
keys={'id':lambda p:p,'age':lambda p:bits(p,408,6),'end':end,'contract':lambda p:struct.unpack_from('<I',rec[p],12)[0]&0x1ffffff,
 'ovr_reg':lambda p:sum(bits(p,b,6) for b in (370,275,326,352,281,416,396,263,402,288,312,384,250,332,364,269,320,300,306,390,376,358,344,294,338))}
for k,f in keys.items():
    for rev in (False,True): print(k,'desc' if rev else 'asc',run(f,rev))
print('--- order by in-game player value (rating21 replica)')
import sys as _s
_s.argv=['x','../eFootball-PES-2021/eFootball PES 2021/PES2021.exe','probes/edit22.bin','../tests/behaviour/competition/team_keys_2026-11-05.txt']
src=open('scratch/rating21.py').read().split('keys = {')[0]
g={}; exec(src,g)
moff={struct.unpack_from('<I',E,i*0x17c+0x30)[0]:i*0x17c for i in range(n)}
pv={p:g['player_value'](moff[p]) for p in cand if p in moff}
for tie in ('id','-id'):
    for rev in (True,False):
        k=(lambda p:(pv.get(p,0), p if tie=='id' else -p))
        print('value', 'desc' if rev else 'asc', 'tie',tie, run(k,rev))
print('--- residual')
cnt=Counter(); pred=set()
for p in sorted(cand,key=lambda p:(pv.get(p,0),-p),reverse=True):
    o=own(p)
    if sq.get(o,0)+cnt[o]>=40: continue
    cnt[o]+=1; pred.add(p)
Ls=set(L)
for p in sorted(pred^Ls,key=own):
    o=own(p); print('PRED' if p in pred else 'TRUE', nm.get(str(p)),'v',pv.get(p),'owner',tn.get(o),'sq',sq.get(o),'loadedT',cl[o],'clubs',[tn.get(q[2]) for q in rows[p]],'end',end(p))
print('--- fixed: loan club may be outside ML; run-22 movers count as loaded')
movers={47220,57312,57423,61211,105096,105098,113339,126068}
Lf=set(L)|movers
cand2=[p for p in rec if own(p) and own(p) in tid and own(p) not in [q[2] for q in rows.get(p,[])] and [q for q in rows.get(p,[]) if not isnat(q[2])]]
pv2={p:(g['player_value'](moff[p]) if p in moff else 0) for p in cand2}
for tie in (1,-1):
    cnt=Counter(); pred=set()
    for p in sorted(cand2,key=lambda p:(pv2[p],tie*p),reverse=True):
        o=own(p)
        if sq.get(o,0)+cnt[o]>=40: continue
        cnt[o]+=1; pred.add(p)
    print('tie',tie,'both',len(pred&Lf),'pred-only',len(pred-Lf),'true-only',len(Lf-pred))
    for p in sorted(pred^Lf,key=own)[:12]:
        o=own(p); print('  ','PRED' if p in pred else 'TRUE', nm.get(str(p)),'v',pv2.get(p),'owner',tn.get(o),'sq',sq.get(o),'clubs',[tn.get(q[2]) for q in rows.get(p,[])],'inmem',p in moff)
