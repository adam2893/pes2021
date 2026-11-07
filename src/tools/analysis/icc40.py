# usage: icc40.py   (probe 40 dump 14 and run40.log, fixed paths)
# Reproduces the season 2 International Champions Cup entrants and groups (ICC_SelectEntrants 0x141358BD0) from
# EditData and the logged generator state: fixed picks (reg 4 winner, champions of regs 0x11, 0x13, 0x14, 0x12
# outside the reg 4 winner's association, reg 19 by head-to-head, the first kind-0x45 club of the ranking table),
# then the 10 listed champions through Random_ShuffleTeams, filled from the back, then the deal (shuffle_msvc,
# club i to group i % 2; reg 107 = group 0, reg 105 = group 1). Shortcut: the champions are hard-coded from the
# printed tables (head-to-head was checked by hand for reg 19).
import struct,sys,collections
sys.path.insert(0,'src/tools/analysis')
E=open('private-reference/probe40/edit40_14.bin','rb').read()
def recs(reg):
    out=[]
    for i in range(13000):
        o=0xE9FF08+i*0x254; w=struct.unpack_from('<I',E,o+4)[0]
        if w&0xFFFF==reg: out.append((i,w,struct.unpack_from('<II',E,o+0x14),E[o+0x1C:o+0x22]))
    return out
def champion(reg):
    t=collections.defaultdict(lambda:[0,0,0])
    for i,w,(h,a),g in recs(reg):
        if not (w>>30&1) or h==0xFFFFFFFF: continue
        for tm,f,gg in ((h,g[0],g[3]),(a,g[3],g[0])):
            r=t[tm]; r[1]+=f; r[2]+=gg; r[0]+=3 if f>gg else 1 if f==gg else 0
    if not t: return None
    return sorted(t.items(), key=lambda kv:(-kv[1][0],-(kv[1][1]-kv[1][2]),-kv[1][1]))[0][0]
def cup_winner(reg):
    rs=[r for r in recs(reg) if r[1]>>30&1 and r[2][0]!=0xFFFFFFFF]
    if not rs: return None
    i,w,(h,a),g=max(rs,key=lambda r:r[0])
    th,ta=g[0]+g[1],g[3]+g[4]
    return h if (th,g[2])>(ta,g[5]) else a
tid=lambda h: h>>14 if h is not None else None
print('reg4 winner',hex(cup_winner(4) or 0),tid(cup_winner(4)),'reg10 winner',hex(cup_winner(10) or 0),tid(cup_winner(10)))
for r in (0x11,0x14,0x12,0x13,0x15,0x16,0x74,0x76,0x75,0x73,0x1e,0x85,0x8d,0x32):
    c=champion(r); print('reg',hex(r),r,'champion',hex(c) if c else None,tid(c))
t=collections.defaultdict(lambda:[0,0,0,0])
for i,w,(h,a),g in recs(19):
    if not (w>>30&1) or h==0xFFFFFFFF: continue
    for tm,f,gg in ((h,g[0],g[3]),(a,g[3],g[0])):
        r=t[tm]; r[1]+=f; r[2]+=gg; r[3]+=1; r[0]+=3 if f>gg else 1 if f==gg else 0
print('reg 19 rows', len(recs(19)), 'played', sum(1 for r in recs(19) if r[1]>>30&1))
for k,v in sorted(t.items(), key=lambda kv:(-kv[1][0],-(kv[1][1]-kv[1][2])))[:4]: print(hex(k),k>>14,v)
print('legs/tags', collections.Counter(r[1]>>28&3 for r in recs(19)))
A,B=0x1b4031,0x1b002b
for i,w,(h,a),g in recs(19):
    if {h,a}=={A,B}: print('h2h', hex(h), g[0], '-', g[3], hex(a))
cnt=struct.unpack_from('<I',E,0x1673488)[0]
first45=None
for k in range(cnt):
    h=struct.unpack_from('<I',E,0x16705a8+k*0x10)[0]
    t=0xADF4BC+(h&0x3FFF)*0x690
    if (h&0x3FFF)<659 and E[t+0x41C]&0x7F==0x45: first45=(k,hex(h),h>>14); break
print('ranking table entries',cnt,'first kind-0x45 club',first45)
ent={103,108,114,119,1706,116,191,127}
for k in range(min(cnt,40)):
    h=struct.unpack_from('<I',E,0x16705a8+k*0x10)[0]
    if h>>14 in ent: print('  ranking',k,hex(h),h>>14, 'kind',E[0xADF4BC+(h&0x3FFF)*0x690+0x41C]&0x7F)
import re
def step(s):
    t=(s[0]^(s[0]<<11))&0xFFFFFFFF
    return [s[1],s[2],s[3],(s[3]^(s[3]>>19)^t^(t>>8))&0xFFFFFFFF]
L=open('private-reference/probe40/run40.log',errors='replace').read().splitlines()
spans=[];cur=None
for i,l in enumerate(L):
    if l.startswith('DAY '): cur={'s':[int(x,16) for x in L[i+1].split()[1:5]],'d':[]}; spans.append(cur)
    elif cur and l.startswith('B '): b,r=l.split()[1:3]; cur['d'].append((int(b),r))
    elif cur and l.startswith('N '): cur['d'].append((None,l.split()[1]))
sp=spans[13]; s=sp['s']; vals=[]
for b,r in sp['d']:
    s=step(s); vals.append((b,r,(s[3]%b) if b else s[3]))
picks=[v[2] for v in vals if v[1].endswith('14152cd70')]
nexts=[v[2] for v in vals if v[1].endswith('140f621e5')]
print('shuffle values',picks,'deal nexts',len(nexts))
INV=0xFFFFFFFF
cands=[0x1d0051,0x2fc063,0x1308163,0x1f2c178,0x1aa8164,INV,0x22809a,INV,INV,0x31c0a0]
pool=list(cands); out=[]
for r in picks:
    k=r%len(pool); out.append(pool[k]); pool[k]=pool[-1]; pool.pop()
print('shuffled candidates',[hex(x)[2:] for x in out])
fixed=[0x19c00a,0x1b002b,0x1c804a,0x1dc01b,0x1fc1e7]
fill=[x for x in out if x!=INV][:8-len(fixed)]
print('filled with',[hex(x>>14) for x in fill], 'ids', [x>>14 for x in fill])
def shuffle_msvc(a, ns):
    a=list(a); it=iter(ns)
    for k in range(1,len(a)):
        i=k+1
        while True:
            r=next(it)
            if not (0xFFFFFFFF//i <= r//i and 0xFFFFFFFF % i != i-1): break
        j=r%i; a[k],a[j]=a[j],a[k]
    return a
back=[x for x in reversed(out) if x!=INV][:3]
for name,o in (('fixed+back',fixed+back),('fixed+back reversed fill',fixed+back[::-1])):
    sh=shuffle_msvc(o,nexts)
    g0=[sh[i] for i in range(0,8,2)]; g1=[sh[i] for i in range(1,8,2)]
    r107=set(x>>14 for x in g0); r105=set(x>>14 for x in g1)
    print(name,'reg105',sorted(r105),'reg107',sorted(r107), 'match', r105=={114,191,108,1706} and r107=={119,116,127,103})
