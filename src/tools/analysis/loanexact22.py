# Exact ML loan loader (FUN_14126A8F0) model vs probe 22 loaded loans. Run from private-reference/.
exec(open('scratch/loanload22.py').read().split("print('--- simulate loader')")[0])
import sys as _s
_s.argv=['x','../eFootball-PES-2021/eFootball PES 2021/PES2021.exe','probes/edit22.bin','../tests/behaviour/competition/team_keys_2026-11-05.txt']
g={}; exec(open('scratch/rating21.py').read().split('keys = {')[0],g)
moff={struct.unpack_from('<I',E,i*0x17c+0x30)[0]:i*0x17c for i in range(n)}
comp={}
for l in open('pesdb-dump-dt80/CompetitionEntry.txt'):
    a=l.split(); comp.setdefault(int(a[0]),set()).add(int(a[2]))
area={}
for l in open('pesdb-dump-dt80/Competition.txt'):
    a=l.rstrip('\n').split('\t'); area[int(a[0])]=int(a[1])
isnat=lambda t: t in comp and all(area.get(c)==25 for c in comp[t])
order=[struct.unpack_from('<I',P,i*312+8)[0] for i in range(len(P)//312)]
memorder=sorted(moff,key=lambda p:moff[p])
def club(p):
    for q in rows.get(p,[]):
        if q[2] in tid and not isnat(q[2]): return q[2]
    return None
pv={p:(g['player_value'](moff[p])&0xff if p in moff else 0) for p in rec}
for oname,seq in (('file order',order),('memory order',memorder)):
    out={}; inn={}
    for p in seq:
        if p not in rec: continue
        o=own(p); t=club(p)
        if not o or o not in tid or t is None or o==t: continue
        out.setdefault(o,[]).append(p); inn.setdefault(t,[]).append(p)
    loaded={p for v in out.values() for p in v}
    for o,v in out.items():
        k=sq.get(o,0)+len(v)-40
        if k>0:
            for p in sorted(v,key=lambda p:pv[p])[:k]: loaded.discard(p)
    for t,v in inn.items():
        ownn=sq.get(t,0)-len(v)
        if ownn<11:
            for p in sorted(v,key=lambda p:pv[p])[:11-ownn]: loaded.discard(p)
    Lf=set(L)|{47220,57312,57423,61211,105096,105098,113339,126068}
    print(oname,'both',len(loaded&Lf),'pred-only',len(loaded-Lf),'true-only',len(Lf-loaded))
    for p in sorted(loaded^Lf)[:40]: print('  ','PRED' if p in loaded else 'TRUE',nm.get(str(p)),'v',pv.get(p),'own',tn.get(own(p)),'club',tn.get(club(p)),'rows',[tn.get(q[2]) for q in rows.get(p,[])])
print('--- team 111')
for p in rec:
    o=own(p); t=club(p)
    if o and (o==111 or t==111): print(nm.get(str(p)),'owner',o,tn.get(o),'club',t,tn.get(t),'v',pv[p],'end',end(p),'loadedTrue',p in Lf,'rows',[q[2] for q in rows.get(p,[])])
print('sq111',sq.get(111))
