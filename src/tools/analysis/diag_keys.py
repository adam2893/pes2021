import struct,sys,zlib,re
exe=open('../eFootball-PES-2021/eFootball PES 2021/PES2021.exe','rb').read()
d=exe; pe=struct.unpack_from('<I',d,0x3c)[0]; ns=struct.unpack_from('<H',d,pe+6)[0]; oh=struct.unpack_from('<H',d,pe+20)[0]
def off(va):
    for i in range(ns):
        s=pe+24+oh+i*40; vs,vaddr,rs,ro=struct.unpack_from('<IIII',d,s+8)
        if vaddr<=va-0x140000000<vaddr+rs: return ro+va-0x140000000-vaddr
def ints(va,n): return list(struct.unpack_from(f'<{n}i',d,off(va)))
PAIRS=[tuple(ints(0x14297bd10+8*i,2)) for i in range(0x27)]
POS=ints(0x142b47ad0,13);SLOTS=ints(0x142b47b10,23);W=ints(0x142b47b70,23*13);B=ints(0x142b48020,13);S22=ints(0x142b480d0,22);T=ints(0x142b48130,100)
M=[(434,4,0),(470,2,0),(478,2,0),(472,2,0),(476,2,0),(464,2,0),(414,2,0),(456,2,0),(466,2,0),(460,2,0),(468,2,0),(318,2,0),(474,2,0),(350,2,0)]
m6=[370,275,326,352,281,416,396,263,402,288,312,384,250,332,364,269,320,300]
M+= [(b,6,40) for b in m6]+[(462,2,0)]+[(b,6,40) for b in [306,390,376,358,344,294,338]]+[(438,3,0)]
assert len(M)==41
P=open('scratch/P.bin','rb').read(); A=open('scratch/A.bin','rb').read(); E=open('probes/edit21.bin','rb').read()
def unw(b): return zlib.decompress(b[16:]) if b[3:8]==b'WESYS' else b
P=unw(P);A=unw(A)
pl={}
for i in range(len(P)//312):
    r=P[i*312:(i+1)*312]; n=int.from_bytes(r,'little'); pid=struct.unpack_from('<I',r,8)[0]
    pl[pid]=[((n>>b)&((1<<w)-1))+a for b,w,a in M]
E2={0:0xc,1:9,2:10,3:0xb,4:5,5:6,6:7,7:8,8:4,9:2,10:3,11:1}
def val(a,k):
    if k==0x21:return (a[0x21]+a[0x25])>>1
    if k==0x22:return (a[0x26]+a[0x28]+a[0x27])//3
    return a[k] if k<0x29 else 0xffffffff
def pv(g):
    a=[-1]*41;P_=E2.get(g[0],0);a[0]=P_
    for gid,slot in PAIRS:
        if slot<0x29:a[slot]=g[gid]
    if P_ not in POS:return 0x46
    u=POS.index(P_);s=0
    for k,sl in enumerate(SLOTS):
        v=val(a,sl)
        if sl!=0x24:v=1 if v<25 else v-25
        s+=W[u+13*k]*v
    r=(s+50)//100+B[u]
    if P_!=0xc:
        t=sum(val(a,k) for k in S22);t3=t*100//22+50
        r=((T[t3//100] if t3<10000 else 0x46)*40+50+r*60)//100
    return max(40,min(0x6d,r))
def key(ids):
    v=sorted([pv(pl[p])&0xff if p in pl else 0 for p in ids]+[0]*(40-len(ids)),reverse=True)
    q=sum(v[:11])//11
    return 99 if q>98 else max(q,40)
ros={}
for i in range(len(A)//16):
    r=struct.unpack_from('<IIII',A,i*16); ros.setdefault(r[2],[]).append(r[1])
keys={int(l.split()[1],16):int(l.split()[2]) for l in open('../tests/behaviour/competition/team_keys_2026-11-05.txt') if l.startswith('KEY')}
mm=fm=0;rows=[]
for h,k in keys.items():
    t=0xadf4bc+(h&0x3fff)*0x690; n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    mem=[struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n)]
    f=ros.get(h>>14,[])
    a=key(mem);b=key(f);mm+=a==k;fm+=b==k
    rows.append((h>>14,k,a,b,len(mem),len(f),len(set(mem)^set(f))))
print('mem roster + Player.bin:',mm,'file roster:',fm)
bad=[r for r in rows if r[1]!=r[2]]
print('mem-roster mismatches:',bad[:10])
print('file mismatches where mem matches:',sum(1 for r in rows if r[1]!=r[3] and r[1]==r[2]),'of',sum(1 for r in rows if r[1]!=r[3]))
print('file-mismatch with identical roster sets:',sum(1 for r in rows if r[1]!=r[3] and r[6]==0))
print('size diff among file-mismatch:',sum(1 for r in rows if r[1]!=r[3] and r[4]!=r[5]))
print('mem players absent from Player.bin:',sum(1 for h in keys for _ in [0]) and 0)
rowsA={}
for i in range(len(A)//16):
    r=struct.unpack_from('<IIII',A,i*16); rowsA.setdefault(r[1],[]).append(r[2])
inA=other=none=0; fonly_in_mem_elsewhere=0; ex=[]
memall={}
for h in keys:
    t=0xadf4bc+(h&0x3fff)*0x690; n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    for i in range(n): memall.setdefault(struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32,[]).append(h>>14)
for h in keys:
    t=0xadf4bc+(h&0x3fff)*0x690; n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    mem=set(struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n)); f=set(ros.get(h>>14,[]))
    for p in mem-f:
        if p not in rowsA: none+=1
        else: other+=1; ex.append((h>>14,p,rowsA[p]))
print('mem-only players: no assignment row',none,'row on other team',other, ex[:6])
print('players in >1 mem team',sum(1 for v in memall.values() if len(v)>1))
print('file-only players also in some mem team:',sum(1 for h in keys for p in set(ros.get(h>>14,[]))-set(memall_p for memall_p in [] ) if p in memall and (h>>14) not in memall[p]), 'not in any mem team:', sum(1 for h in keys for p in ros.get(h>>14,[]) if p not in memall))
