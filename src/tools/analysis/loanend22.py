# Decode Player.bin +12 and +16 (packed YYYYMMDD-like) for loan groups.
exec(open('scratch/loandate22.py').read().split("for p in r22:")[0])
from collections import Counter
off={struct.unpack_from('<I',P,i*312+8)[0]: i*312 for i in range(len(P)//312)}
def f(p,o,b=0,w=25): return (struct.unpack_from('<I',P,off[p]+o)[0]>>b)&((1<<w)-1)
for b in (0,1,2,3,4):
  print('shift',b)
  for nm,g in (('R21',r21),('S21',s21),('R22',r22)):
    print(' ',nm,'+16',Counter(f(p,16,b,25-b) for p in g).most_common(6))
print('--- among end<=20200630: +12 date, +16 high bits, +12 high bits')
exp=lambda p: f(p,16)<=20200630
for nm,g in (('R21',[p for p in r21 if exp(p)]),('S21',[p for p in s21 if exp(p)])):
    print(nm,len(g),'+12',Counter(f(p,12) for p in g).most_common(6))
    print('  +12 hi7',Counter(f(p,12,25,7) for p in g).most_common(8))
    print('  +16 hi7',Counter(f(p,16,25,7) for p in g).most_common(8))
print('--- expired stayers: where in m21, owner squad size, file teams')
where={}
for t,ps in m21.items():
    for p in ps: where.setdefault(p,[]).append(t)
fro=lambda p:[q[2] for q in rows.get(p,[])]
S=[p for p in s21 if exp(p)]
print(Counter(len(m21[own[p]]) for p in S).most_common(8))
print('R owner sizes',Counter(len(m21[own[p]]) for p in r21 if exp(p)).most_common(8))
for p in S[:15]: print(p,'owner',own[p],'file',fro(p),'mem',where.get(p),'end',f(p,16))
print('--- clubs only (team id >= 100)')
def cls2(m):
    ret,stay=[],[]
    for p,o in own.items():
        if not o or o not in m: continue
        fr=[q[2] for q in rows.get(p,[]) if q[2]!=o and q[2]>=100 and q[2] in m]
        if not fr: continue
        (ret if p in m[o] else stay).append(p)
    return ret,stay
for nm,m in (('21',m21),('22',m22)):
    R,S=cls2(m)
    print(nm,'ret',len(R),'stay',len(S))
    print('  R end',Counter(f(p,16) for p in R).most_common(6))
    print('  S end',Counter(f(p,16) for p in S).most_common(6))
    Se=[p for p in S if f(p,16)<=20200630]
    print('  expired stayers owner sizes',Counter(len(m[own[p]]) for p in Se).most_common(6))
    for p in Se[:8]: print('   ',p,'owner',own[p],len(m[own[p]]),'file',fro(p),'end',f(p,16))
print('--- expired loans by loan-club competition (CompetitionEntry col3), run 21')
comp={}
for l in open('pesdb-dump-dt80/CompetitionEntry.txt'):
    a=l.split(); comp.setdefault(int(a[0]),set()).add(int(a[2]))
cname={int(l.split('\t')[0]):l.split('\t')[-1].strip() for l in open('pesdb-dump-dt80/Competition.txt')}
R,S=cls2(m21)
def lc(p): return [q[2] for q in rows.get(p,[]) if q[2]!=own[p] and q[2]>=100 and q[2] in m21]
tab={}
for nm,g in (('R',R),('S',S)):
    for p in g:
        if f(p,16)>20200630: continue
        for t in lc(p)[:1]:
            k=tuple(sorted(cname.get(c,c) for c in comp.get(t,{'none'})))[:2]
            tab.setdefault(k,Counter())[nm]+=1
for k,v in sorted(tab.items(),key=lambda x:-sum(x[1].values()))[:30]: print(dict(v),k)
