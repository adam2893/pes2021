# Best near-threshold fields (accuracy) separating run-21 loan returners from stayers.
exec(open('scratch/loandate22.py').read().split("print('--- threshold")[0])
recs={struct.unpack_from('<I',P,i*312+8)[0]: int.from_bytes(P[i*312:(i+1)*312],'little') for i in range(len(P)//312)}
arow={p: int.from_bytes(struct.pack('<IIII',*rows[p][0]),'little') for p in rows}
res=[]
N=len(r21)+len(s21)
for src,R,nbits in (('player',recs,312*8),('assign',arow,128)):
    for w in range(2,17):
        m=(1<<w)-1
        for b in range(0,nbits-w+1):
            a=sorted((R[p]>>b)&m for p in r21); s=sorted((R[p]>>b)&m for p in s21)
            vals=sorted(set(a)|set(s))
            if len(vals)<2: continue
            import bisect
            for T in vals:
                ra=bisect.bisect_right(a,T); ss=bisect.bisect_right(s,T)
                acc1=(ra+len(s)-ss)/N; acc2=(len(a)-ra+ss)/N
                acc,d=max((acc1,'ret<=T'),(acc2,'ret>T'))
                res.append((acc,src,b,w,T,d))
res.sort(reverse=True)
seen=set()
for x in res:
    k=(x[1],x[2]//8)
    if k in seen: continue
    seen.add(k); print(x)
    if len(seen)>=15: break
