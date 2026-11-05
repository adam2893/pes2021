import re,itertools
L=open('tests/behaviour/competition/shuffle_2026-11-04.txt').read().splitlines()
IN=[int(x,16) for l in L if l.startswith('IN ') for x in l.split()[1:]]
OUT=[int(x,16) for l in L if l.startswith('OUT ') for x in l.split()[1:]]
S0=[int(x,16) for x in [l for l in L if l.startswith('S0')][0].split()[1:]]
def below(s,n):
    t=(s[0]^(s[0]<<11))&0xffffffff
    s0,s1,s2,s3=s
    n3=(s3^(s3>>19)^t^(t>>8))&0xffffffff
    s[:]=[s1,s2,s3,n3]
    return n3%n
def run(rival,related):
    s=S0[:];user=IN[0]
    pool=[t for t in IN if t!=user and t!=rival]
    o=[]
    p=pool[:]
    while p:
        k=below(s,len(p));o.append(p[k]);p[k]=p[-1];p.pop()
    pool=o
    n=len(IN);pos=below(s,5)+(n+1)//2
    if pos>=2:pos-=2
    out=[]
    for step in range(n-1):
        if rival is not None and len(out)+1==pos: out.append(rival);continue
        sel=None
        if rival is not None and len(out)+1<pos:
            for i,x in enumerate(pool):
                if x not in related and x not in out: sel=i;break
        if sel is None:
            for i,x in enumerate(pool):
                if x not in out: sel=i;break
        if sel is None: continue
        out.append(pool[sel]);pool[sel]=pool[-1];pool.pop()
    return [user]+out if len(out)+1==n else IN
others=IN[1:]
print("pos check rand5 state done")
# distinct configs: rival r, related-remaining R subset
hits=[]
for r in others:
    # R matters only via membership; test singletons/none/all-others-subset sizes<=1
    for R in [[]]+[[x] for x in others if x!=r]:
        if run(r,R)==OUT: hits.append((hex(r),[hex(x) for x in R]))
print("rival,R singles:",len(hits));print(hits)
print("no-rival:",run(None,[])==OUT)
# rival only, R=empty matches count
print("rivals with R=[] :",[hex(r) for r in others if run(r,[])==OUT])
# count of distinct outputs across all (r,R<=1)
outs=set()
for r in others:
    for R in [[]]+[[x] for x in others if x!=r]: outs.add(tuple(run(r,R)))
print("distinct outputs",len(outs))
print("OUT pos of rival 0x198004:",OUT.index(0x198004) if 0x198004 in OUT else None, "2cc010:",OUT.index(0x2cc010))
