# usage: xfer40.py <EditData dump before> <EditData dump after>
# Classifies every club roster change between two dumps by player id (national teams 555-656 and the exhibition
# teams 657/658 excluded) from the player record before and after: permanent, new loan, loan return, regen in an old id,
# left all clubs, new id. Also checks that +0x160 holds the old club after a move.
import struct, sys, collections
def teams(E):
    out={}; rec={}
    for t in range(659):
        o=0xADF4BC+t*0x690; n=E[o+0x426]&0x7F
        for k in range(n):
            q=struct.unpack_from('<Q',E,o+0x14C+8*k)[0]; out.setdefault(q>>32,[]).append(t); rec[q>>32]=q&0xFFFF
    return out,rec
A=open(sys.argv[1],'rb').read(); B=open(sys.argv[2],'rb').read()
ta,ra=teams(A); tb,rb=teams(B)
club=lambda d,i: [t for t in d.get(i,[]) if not 555<=t<=658]
u16=lambda E,o: struct.unpack_from('<H',E,o)[0]; u32=lambda E,o: struct.unpack_from('<I',E,o)[0]
def f(E,r):
    p=r*0x17C
    return dict(cy=u16(E,p+0x138), cm=E[p+0x13A], loan=u32(E,p+0x160)&0x3FFF, ly=u16(E,p+0x16C), lm=E[p+0x16E], sal=u32(E,p+0x15C), val=u32(E,p+0x174), f14a=E[p+0x14A], age=struct.unpack_from('<I',E,p+28)[0]&0x3F)
C=collections.Counter(); ex=collections.defaultdict(list)
for i in set(ta)|set(tb):
    a,b=club(ta,i),club(tb,i)
    if a==b: continue
    r=rb.get(i,ra.get(i)); x=f(A,ra.get(i,r)); y=f(B,rb.get(i,r)); r=(ra.get(i),rb.get(i))
    if a and b:
        if x['loan']!=0x3FFF and x['loan']==b[0]: k='loan return (to A.+0x160)'
        elif y['loan']!=0x3FFF and y['loan']==a[0]: k='loan out (B.+0x160 = old club)'
        elif x['cy']!=y['cy']: k='move, new contract'
        else: k='move, same contract'
    elif a: k='gone, A contract end %d/%d'%(x['cy'],x['cm'])
    else: k='new'
    C[k]+=1; ex[k].append((i,r,a,b,x,y))
for k,v in C.most_common(): print(v,k)
print('=== refined')
C2=collections.Counter(); ly=collections.Counter(); ages=collections.defaultdict(list); s=collections.defaultdict(list)
for k,v in ex.items():
    for i,r,a,b,x,y in v:
        if a and b:
            if x['ly']!=0xFFFF and x['loan']==b[0]: kk='loan return'
            elif y['ly']!=0xFFFF: kk='new loan'; ly[(y['ly'],y['lm'])]+=1
            elif y['age']<x['age']: kk='regen in old id (age %s->16?)'%('old' if x['age']>=29 else 'young')
            else: kk='permanent'
        elif a:
            kk='left clubs, record now age %s'%('16' if y['age']==16 else 'other')
        else: kk='new id'
        C2[kk]+=1; ages[kk].append(x['age'] if a else y['age']); s[kk].append((x['val'],y['val'],x['sal'],y['sal'],x['cy'],y['cy']))
for k,v in C2.most_common():
    a=sorted(ages[k]); print(v,k,'age median',a[len(a)//2],'range',a[0],a[-1])
print('new loan end dates',ly.most_common(5))
import statistics
for k in [k for k in C2 if k[0] in 'pnlr']:
    vals=s[k]; print(k,'value A median',statistics.median(x[0] for x in vals),'salary A->B median',statistics.median(x[2] for x in vals),statistics.median(x[3] for x in vals),'contract y +',collections.Counter(x[5]-x[4] for x in vals).most_common(4))
print('=== +0x160 after move == old club')
n=ok=0
for k,v in ex.items():
    for i,r,a,b,x,y in v:
        if a and b and not (x['ly']!=0xFFFF and x['loan']==b[0]) and not y['age']<x['age']:
            n+=1; ok+= y['loan']==a[0]
print(ok,'of',n)
odd=collections.Counter()
for k,v in ex.items():
    for i,r,a,b,x,y in v:
        if a and b and not (x['ly']!=0xFFFF and x['loan']==b[0]) and not y['age']<x['age'] and y['loan']!=a[0]:
            odd[('after==A.loan' if y['loan']==x['loan'] else 'other', 'A on loan' if x['ly']!=0xFFFF else 'A owned', 'B loan' if y['ly']!=0xFFFF else 'B owned')]+=1
print(odd)
